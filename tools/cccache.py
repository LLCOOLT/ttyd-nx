"""A compile cache that several checkouts can share (off by default, see configure.py --cc-cache).

    python -I tools/cccache.py CACHE_DIR <compiler command ... -MMD -MF DEP -c SRC -o OUT>

Runs the compiler's preprocessor on the same command, hashes the preprocessed source together with
the command (output paths left out) and the compiler binary, and reuses the object and depfile that
an earlier compile with the same hash stored. A miss compiles normally and stores the result.

Every input of a compile is in that hash: the preprocessed text holds every header, and every path
in the command is relative to the tree or names the shared Zig install, so the same source in two
checkouts gives the same key and, the compiler being deterministic, the same bytes.

Direct mode skips the preprocessor on a repeat compile. A manifest, keyed on the command, the
compiler, the tree's own system-header directories and the source's contents, lists the headers
that earlier compiles read (from their depfiles) with their content hashes, and the result key of
each. When every listed header still has its hash, that result is used without preprocessing. The
depfile has only user headers (-MMD), so the -isystem directories inside the tree are hashed whole
into the manifest key; those outside it belong to the compiler install, covered by its identity.

Trees building at the same time share work in progress too: a miss takes a lock on its key, and a tree that
needs a key another one is compiling waits for that result instead of compiling it again.
"""
import hashlib
import json
import os
import random
import shutil
import subprocess
import sys
import tempfile
import time

try:
    import fcntl
except ImportError:  # Windows: no waiting, both trees compile
    fcntl = None

VERSION = b"cccache 1\n"
MANIFEST_VERSION = b"cccache manifest 1\n"
MAX_ENTRIES = 8  # header sets kept per manifest, newest first
LIMIT = int(os.environ.get("CCCACHE_LIMIT_MB", "8192")) << 20  # pruned to this size, least recently used first


def main():
    if len(sys.argv) < 3 or sys.argv[1].startswith("-"):
        sys.exit(__doc__.strip())
    cache, cmd = sys.argv[1], sys.argv[2:]
    out = cmd[cmd.index("-o") + 1]
    dep = cmd[cmd.index("-MF") + 1]
    src = cmd[cmd.index("-c") + 1]

    # The preprocessor command: drop the dependency and output options, preprocess to stdout.
    pre, skip = [], 0
    for a in cmd:
        if skip:
            skip -= 1
            continue
        if a in ("-MF", "-o"):
            skip = 1
            continue
        if a in ("-MMD", "-c"):
            continue
        pre.append(a)
    # Compiler driver: "zig.exe clang" or a clang executable.
    exe = cmd[0]
    st = os.stat(exe)
    ident = f"{os.path.abspath(exe)}\0{st.st_size}\0{int(st.st_mtime)}\0".encode()

    mpath = manifest_path(cache, ident, pre, src)
    if mpath:
        key = lookup(mpath)
        if key and restore(cache, key, out, dep):
            return 0

    h = hashlib.sha256(VERSION)
    h.update(ident)
    h.update("\0".join(pre).encode())
    r = subprocess.run(pre + ["-E", "-o", "-"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
    if r.returncode != 0:
        # Let the real compile report the error.
        sys.exit(subprocess.call(cmd))
    h.update(b"\0")
    h.update(r.stdout)
    key = h.hexdigest()

    if restore(cache, key, out, dep):
        record(mpath, key, dep)
        return 0

    lock = lock_key(cache, key)  # held until this process ends
    if lock and restore(cache, key, out, dep):  # another tree compiled it while this one waited
        record(mpath, key, dep)
        return 0

    rc = subprocess.call(cmd)
    if rc != 0:
        return rc
    # Store atomically: other trees may read or write the same key at the same time.
    obj = entry_path(cache, key)
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    for s, d in ((dep, obj[:-2] + ".d"), (out, obj)):
        fd, tmp = tempfile.mkstemp(dir=os.path.dirname(obj))
        os.close(fd)
        shutil.copyfile(s, tmp)
        if not replace(tmp, d):  # another tree holds the entry open; its copy is the same
            os.remove(tmp)
    record(mpath, key, dep)
    if random.randrange(64) == 0:
        try:
            prune(cache)
        except OSError:  # never fail a compile over the cache's upkeep
            pass
    return 0


def lock_key(cache, key):
    """Wait for the lock of this key (1 of 4096 files); None where locks are not available."""
    if not fcntl:
        return None
    try:
        path = os.path.join(cache, "l", key[:3])
        os.makedirs(os.path.dirname(path), exist_ok=True)
        f = open(path, "w")
        fcntl.flock(f, fcntl.LOCK_EX)
        return f
    except OSError:
        return None


def replace(src, dst, tries=20):
    """os.replace, retried: on Windows it fails while another process has dst open."""
    for i in range(tries):
        try:
            os.replace(src, dst)
            return True
        except PermissionError:
            time.sleep(0.05 * (i + 1))
    return False


def entry_path(cache, key):
    return os.path.join(cache, key[:2], key + ".o")


def restore(cache, key, out, dep):
    """Copy a stored object and depfile to the build's paths; False if the entry is missing."""
    obj = entry_path(cache, key)
    tmp = out + ".cctmp"
    try:
        os.makedirs(os.path.dirname(out) or ".", exist_ok=True)
        shutil.copyfile(obj, tmp)
        shutil.copyfile(obj[:-2] + ".d", dep)
    except OSError:
        return False
    if not replace(tmp, out):
        os.remove(tmp)
        return False
    try:
        os.utime(obj)  # most recently used, for pruning
    except OSError:
        pass
    return True


def file_hash(path):
    with open(path, "rb") as f:
        return hashlib.sha256(f.read()).hexdigest()


def manifest_path(cache, ident, pre, src):
    """The manifest file for this command and source, or None if an input cannot be read."""
    h = hashlib.sha256(MANIFEST_VERSION)
    h.update(ident)
    h.update("\0".join(pre).encode())
    try:
        # System-header directories inside the tree are not in the depfile: hash them whole.
        for i, a in enumerate(pre[:-1]):
            if a == "-isystem" and not os.path.isabs(pre[i + 1]):
                for root, dirs, files in os.walk(pre[i + 1]):
                    dirs.sort()
                    for name in sorted(files):
                        p = os.path.join(root, name)
                        h.update(f"\0{p}\0{file_hash(p)}".replace(os.sep, "/").encode())
        h.update(b"\0src\0" + file_hash(src).encode())
    except OSError:
        return None
    key = h.hexdigest()
    return os.path.join(cache, "m", key[:2], key + ".json")


def lookup(mpath):
    """The result key of the first manifest entry whose headers all still hash the same."""
    try:
        with open(mpath) as f:
            entries = json.load(f)
    except (OSError, ValueError):
        return None
    for e in entries:
        try:
            if all(file_hash(p) == d for p, d in e["deps"].items()):
                return e["key"]
        except (OSError, KeyError, AttributeError):
            continue
    return None


def depfile_inputs(dep):
    """The paths a make-style depfile lists, its target left out."""
    with open(dep) as f:
        text = f.read().replace("\\\n", " ").replace("\\\r\n", " ")
    _, sep, rest = text.partition(": ")
    if not sep:
        raise OSError("unreadable depfile")
    paths, cur, i = [], "", 0
    while i < len(rest):
        c = rest[i]
        if c == "\\" and rest[i + 1:i + 2] == " ":  # an escaped space inside a path
            cur += " "
            i += 2
            continue
        if c.isspace():
            if cur:
                paths.append(cur)
            cur = ""
        else:
            cur += c
        i += 1
    if cur:
        paths.append(cur)
    return paths


def record(mpath, key, dep):
    """Put this compile's headers and result key at the front of its manifest."""
    if not mpath:
        return
    try:
        deps = {p: file_hash(p) for p in depfile_inputs(dep)}
        try:
            with open(mpath) as f:
                entries = json.load(f)
        except (OSError, ValueError):
            entries = []
        entries = [{"deps": deps, "key": key}] + [e for e in entries if e.get("deps") != deps]
        os.makedirs(os.path.dirname(mpath), exist_ok=True)
        fd, tmp = tempfile.mkstemp(dir=os.path.dirname(mpath))
        with os.fdopen(fd, "w") as f:
            json.dump(entries[:MAX_ENTRIES], f)
        if not replace(tmp, mpath):
            os.remove(tmp)
    except OSError:
        pass


def prune(cache, limit=LIMIT):
    """Delete the least recently used entries until the cache is under its size limit."""
    entries = []
    for d in os.scandir(cache):
        if d.is_dir() and d.name not in ("m", "l"):
            for e in os.scandir(d.path):
                if e.name.endswith(".o"):
                    try:
                        st = e.stat()
                    except OSError:  # another build pruned it in the meantime
                        continue
                    entries.append((st.st_mtime, st.st_size, e.path))
    total = sum(s for _, s, _ in entries)
    for _, size, path in sorted(entries):
        if total <= limit:
            break
        for p in (path, path[:-2] + ".d"):
            try:
                os.remove(p)
            except OSError:
                pass
        total -= size


if __name__ == "__main__":
    sys.exit(main())
