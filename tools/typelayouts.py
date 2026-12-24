"""Exact layouts of every class, struct, union and enum in include/, for typed Ghidra drafts.

    python tools/typelayouts.py [-o build/ghidra-typed/types.json]

Parses one translation unit that includes every header under include/ (and AngelScript's
source headers) with libclang 13.0.0, the version of the build's clang, so the layouts are
the build's. Field names, offsets, bit-fields and canonical field types come from libclang.
libclang 13 cannot give base-class offsets, so the same TU is also compiled with the build's
clang and -fdump-record-layouts, every record forced to be laid out with a sizeof; bases and
vtable pointers are read from that dump.

The output (JSON) is read by tools/ghidra/TtydTypes.java. Type descriptors:
    ["p", <name>, size]  primitive          ["*", desc]     pointer or reference
    ["a", n, desc]       array              ["r", name]     record (key into "records")
    ["e", name]          enum               ["f"]           function pointer
    ["u", size]          anything else (member pointers, vectors): undefined bytes
Needs libclang 13.0.0 under compilers/libclang-13.0.0
(pip install --target compilers/libclang-13.0.0 libclang==13.0.0).
"""
import argparse
import glob
import json
import os
import re
import subprocess
import sys
import tempfile
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from paths import COMPILERS, MAIN_CHECKOUT, ROOT, zig_install  # noqa: E402

ZIG, ZIG_EXE = zig_install()
OUT = os.path.join(MAIN_CHECKOUT, "build", "ghidra-typed", "types.json")

PRIMS = {
    "bool": ("bool", 1), "char": ("char", 1), "signed char": ("schar", 1),
    "unsigned char": ("uchar", 1), "short": ("short", 2), "unsigned short": ("ushort", 2),
    "int": ("int", 4), "unsigned int": ("uint", 4), "long": ("long", 8),
    "unsigned long": ("ulong", 8), "long long": ("longlong", 8),
    "unsigned long long": ("ulonglong", 8), "float": ("float", 4), "double": ("double", 8),
    "long double": ("longdouble", 16), "wchar_t": ("wchar_t", 4), "char16_t": ("wchar16", 2),
    "char32_t": ("wchar32", 4), "char8_t": ("uchar", 1), "__int128": ("int16", 16),
    "unsigned __int128": ("uint16", 16), "__fp16": ("ushort", 2), "_Float16": ("ushort", 2),
}


def clang_args(angelscript=False):
    """The build's flags for game sources, or for AngelScript's (no libc++, stub system headers)."""
    z = ZIG.replace("\\", "/")
    common = ["-x", "c++", "--target=aarch64-linux-gnu", "-mcpu=cortex-a57", "-fPIC",
              "-fno-exceptions", "-w", "-nostdinc++", "-nostdlibinc", "-fsigned-char",
              "-DNN_NINTENDO_SDK", "-DNDEBUG"]
    if angelscript:
        return common + ["-std=gnu++14", "-isystem", os.path.join(ROOT, "tools", "stubsys", "include"),
                         "-isystem", z + "/lib/include",
                         "-I" + os.path.join(ROOT, "lib", "angelscript", "include"),
                         "-I" + os.path.join(ROOT, "lib", "angelscript", "source")]
    return common + ["--target=aarch64-linux-musl", "-std=gnu++17",
                     "-isystem", os.path.join(ROOT, "tools", "libcxx"),
                     "-isystem", z + "/lib/libcxx/include", "-isystem", z + "/lib/include",
                     "-isystem", z + "/lib/libc/include/aarch64-linux-musl",
                     "-isystem", z + "/lib/libc/include/generic-musl",
                     "-isystem", z + "/lib/libc/include/any-linux-any",
                     "-I" + os.path.join(ROOT, "include"),
                     "-I" + os.path.join(ROOT, "lib", "angelscript", "include")]


def umbrellas():
    """(source, angelscript?) for the two translation units: include/, AngelScript's headers."""
    inc = os.path.join(ROOT, "include")
    game = ['#include "%s"' % os.path.relpath(p, inc).replace("\\", "/")
            for p in sorted(glob.glob(os.path.join(inc, "**", "*.h"), recursive=True))]
    # AngelScript's headers are not self-contained; start the way as_scriptengine.cpp does.
    first = ["as_config.h", "as_scriptengine.h", "as_builder.h", "as_context.h", "as_module.h"]
    rest = [os.path.basename(p) for p in sorted(glob.glob(os.path.join(ROOT, "lib", "angelscript",
                                                                         "source", "as_*.h")))]
    ash = ['#include "%s"' % h for h in first + [h for h in rest if h not in first]]
    return [("\n".join(game) + "\n", False), ("\n".join(ash) + "\n", True)]


def anon_name(spelling):
    """'(anonymous struct at C:/x/y.h:12:3)' -> 'anon_struct_y_12'."""
    def rep(m):
        base = os.path.splitext(os.path.basename(m.group(2)))[0]
        return "anon_%s_%s_%s" % (m.group(1), base, m.group(3))
    s = re.sub(r"\((?:anonymous|unnamed) (struct|union|class|enum) at (.+?):(\d+):\d+\)", rep, spelling)
    return s.replace("(anonymous namespace)", "anon_ns")


class Extractor:
    def __init__(self, ci):
        self.ci = ci
        self.K = ci.CursorKind
        self.T = ci.TypeKind
        self.records = {}
        self.enums = {}
        self.pending = []

    # --- types ----------------------------------------------------------------------
    def desc(self, t):
        T = self.T
        t = t.get_canonical()
        k = t.kind
        if k in (T.POINTER, T.LVALUEREFERENCE, T.RVALUEREFERENCE):
            p = t.get_pointee().get_canonical()
            if p.kind in (T.FUNCTIONPROTO, T.FUNCTIONNOPROTO):
                return ["f"]
            return ["*", self.desc(p)]
        if k == T.CONSTANTARRAY:
            return ["a", t.get_array_size(), self.desc(t.get_array_element_type())]
        if k == T.RECORD:
            return ["r", self.record(t)]
        if k == T.ENUM:
            return ["e", self.enum(t)]
        if k == T.VOID:
            return ["p", "void", 0]
        name = re.sub(r"^(const |volatile )+", "", t.spelling)
        if name in PRIMS:
            return ["p"] + list(PRIMS[name])
        size = t.get_size()
        return ["u", size if size > 0 else 8]

    def tname(self, t):
        return anon_name(re.sub(r"^(const |volatile )+", "", t.get_canonical().spelling))

    def enum(self, t):
        name = self.tname(t)
        if name not in self.enums:
            d = t.get_declaration()
            size = t.get_size()
            vals = []
            for c in d.get_children():
                if c.kind == self.K.ENUM_CONSTANT_DECL:
                    vals.append([c.spelling, c.enum_value])
            self.enums[name] = {"size": size if size > 0 else 4, "values": vals}
        return name

    def record(self, t):
        name = self.tname(t)
        if name not in self.records:
            d = t.get_declaration()
            size = t.get_size()
            self.records[name] = None  # placeholder while recursing
            if size < 0 or not d.is_definition():
                self.records[name] = {"size": -1}
            else:
                self.pending.append((name, t, d))
        return name

    def fill(self, name, t, d):
        K = self.K
        rec = {"size": t.get_size(), "align": t.get_align(),
               "union": d.kind == K.UNION_DECL, "fields": [], "bases": [], "dynamic": False}
        for c in d.get_children():
            # Implicit template instantiations have no children here; the dump gives their bases.
            if c.kind == K.CXX_BASE_SPECIFIER:
                rec["bases"].append({"name": self.record(c.type.get_canonical()), "virtual": False})
            elif c.kind in (K.CXX_METHOD, K.DESTRUCTOR) and c.is_virtual_method():
                rec["dynamic"] = True
        # Fields through the type, which works for template instantiations too.
        anon = 0
        for c in t.get_fields():
            fname = c.spelling
            off = c.get_field_offsetof()
            if not fname:
                fname = "anon_%d" % anon  # an anonymous struct or union member
                anon += 1
            f = {"name": fname, "bit": off, "desc": self.desc(c.type)}
            if c.is_bitfield():
                f["width"] = c.get_bitfield_width()
            rec["fields"].append(f)
        self.records[name] = rec

    def walk(self, cur):
        K = self.K
        for c in cur.get_children():
            k = c.kind
            if k in (K.NAMESPACE, K.LINKAGE_SPEC, K.UNEXPOSED_DECL):
                self.walk(c)
            elif k in (K.STRUCT_DECL, K.CLASS_DECL, K.UNION_DECL) and c.is_definition():
                if c.type.get_size() >= 0:
                    self.record(c.type)
                self.walk(c)
            elif k == K.ENUM_DECL and c.is_definition():
                if c.type.get_size() > 0:
                    self.enum(c.type)
            elif k == K.TYPEDEF_DECL or k == K.TYPE_ALIAS_DECL:
                u = c.underlying_typedef_type.get_canonical()
                if u.kind == self.T.RECORD and u.get_size() >= 0:
                    self.record(u)
            elif k == K.CLASS_TEMPLATE_PARTIAL_SPECIALIZATION or k == K.CLASS_TEMPLATE:
                continue
        while self.pending:
            self.fill(*self.pending.pop())


# --- clang -fdump-record-layouts: bases and vtable pointers ---------------------------------

DUMP_LINE = re.compile(r"^\s*(\d+)(?::(\d+)-(\d+))? \|( *)(.*)$")


def norm(name):
    name = re.sub(r"\b(class|struct|union|enum) ", "", name)
    name = name.replace("std::__1::", "std::")
    return anon_name(name)


def dump_layouts(names, src_text, work, angelscript):
    """{record: {"bases": [(offset, name)], "vptr": [offsets], "nvsize": n}} from clang's dump."""
    forced = [src_text]
    for i, n in enumerate(names):
        if "anon_" in n or "(" in n or "$" in n:
            continue
        forced.append("extern char __td_%d[sizeof(::%s)];" % (i, n))
    path = os.path.join(work, "td_force%d.cpp" % angelscript)
    with open(path, "w") as f:
        f.write("\n".join(forced) + "\n")
    cmd = [os.path.join(ZIG, ZIG_EXE), "clang", "-fsyntax-only",
           "-ferror-limit=0", "-Xclang", "-fdump-record-layouts"] + clang_args(angelscript) + [path]
    out = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True,
                         errors="replace").stdout
    res = {}
    cur = None
    for block in out.split("*** Dumping AST Record Layout")[1:]:
        lines = block.strip("\n").splitlines()
        m = DUMP_LINE.match(lines[0])
        if not m:
            continue
        cur = {"bases": [], "vptr": []}
        res[norm(m.group(5).replace(" (empty)", ""))] = cur
        for l in lines[1:]:
            m = DUMP_LINE.match(l)
            if m:
                depth = len(m.group(4)) // 2
                if depth != 1:
                    continue
                text = m.group(5)
                off = int(m.group(1))
                if text.endswith("vtable pointer)"):
                    cur["vptr"].append(off)
                elif text.endswith("(primary base)") or text.endswith("(base)") or \
                        text.endswith("(virtual base)") or text.endswith("(primary virtual base)"):
                    bname = re.sub(r" \((primary )?(virtual )?base\)$", "", text)
                    bname = bname.replace(" (empty)", "")
                    cur["bases"].append([off, norm(bname)])
            else:
                mm = re.search(r"nvsize=(\d+)", l)
                if mm:
                    cur["nvsize"] = int(mm.group(1))
                mm = re.search(r"dsize=(\d+)", l)
                if mm:
                    cur["dsize"] = int(mm.group(1))
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-o", "--out", default=OUT)
    args = ap.parse_args()
    sys.path.insert(0, os.path.join(COMPILERS, "libclang-13.0.0"))
    try:
        import clang.cindex as ci
    except ImportError:
        sys.exit("typelayouts: libclang 13.0.0 missing: pip install --target %s libclang==13.0.0"
                 % os.path.join(COMPILERS, "libclang-13.0.0"))
    t0 = time.time()
    work = tempfile.mkdtemp(prefix="typelayouts-")
    ex = Extractor(ci)
    dump = {}
    for src, angelscript in umbrellas():
        # Bases of template instantiations are only in the dump; name them in the TU (as
        # typedefs) and parse again so libclang gives their layouts too.
        extra = []
        for _round in range(3):
            text = src + "".join("typedef ::%s __td_base_%d;\n" % (n, i) for i, n in enumerate(extra))
            path = os.path.join(work, "td_all%d.cpp" % angelscript)
            with open(path, "w") as f:
                f.write(text)
            tu = ci.Index.create().parse(path, args=clang_args(angelscript),
                                         options=ci.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
            if _round == 0:
                for d in [d for d in tu.diagnostics if d.severity >= 3][:20]:
                    print("typelayouts: %s" % d, file=sys.stderr)
            before = set(ex.records)
            ex.walk(tu.cursor)
            new = [n for n, r in ex.records.items() if n not in before and r and r["size"] >= 0]
            for n, d in dump_layouts(new, text, work, angelscript).items():
                dump.setdefault(n, d)
            missing = sorted({bn for d in dump.values() for _, bn in d["bases"]
                              if bn not in ex.records and "anon_" not in bn and bn not in extra})
            if not missing:
                break
            extra += missing
    print("typelayouts: libclang: %d records, %d enums (%.0f s)"
          % (len(ex.records), len(ex.enums), time.time() - t0))
    matched = 0
    for n, r in ex.records.items():
        if not r or r["size"] < 0:
            continue
        d = dump.get(n)
        if d is not None:
            matched += 1
            r["vptr"] = d["vptr"]
            r["dsize"] = d.get("dsize", r["size"])
            offs = {}
            for off, bn in d["bases"]:
                offs.setdefault(bn, off)
            if not r["bases"]:
                r["bases"] = [{"name": bn, "virtual": False} for _, bn in d["bases"]]
            for b in r["bases"]:
                if b["name"] in offs:
                    b["offset"] = offs[b["name"]]
        # Bases the dump did not give: lay them out in order (exact for simple cases).
        pos = 8 if r.get("dynamic") and not r.get("vptr") and not any(
            ex.records.get(b["name"], {}) and ex.records[b["name"]].get("vptr") for b in r["bases"]) else 0
        for b in r["bases"]:
            if "offset" not in b:
                br = ex.records.get(b["name"]) or {}
                al = br.get("align", 8) or 1
                pos = (pos + al - 1) // al * al
                b["offset"] = pos
                b["guessed"] = True
                pos += max(br.get("dsize", br.get("size", 0)), 0)
    print("typelayouts: clang dump matched %d records" % matched)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w") as f:
        json.dump({"records": ex.records, "enums": ex.enums}, f, separators=(",", ":"))
    print("typelayouts: wrote %s in %.0f s" % (args.out, time.time() - t0))


if __name__ == "__main__":
    main()
