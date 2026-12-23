#!/usr/bin/env python3
"""Generate build.ninja for the TTYD (Switch) decomp.

  python configure.py [--version 1.0.1|1.0.0] [--compiler PATH_TO_CLANG_OR_ZIG] [--clang-headers DIR] [--zig-lib DIR]

Every .cpp under src/ and lib/ is compiled with the original toolchain's flags (LLVM 13,
see docs/TOOLCHAIN.md). AngelScript and as::string become build/obj/<same path>.o. The rest
of the game code was built with ThinLTO: it is compiled to bitcode (build/bc/<same path>.bc)
and linked as one position-independent executable, like main; the linker's code-generation
output, one object per unit (build/lto/game.elf<N>.lto.o), holds its functions. tools/check.py
then checks the functions one by one against the original main (build/check_objects.txt lists
the objects). It also writes compile_commands.json, so that editors with clangd know each file's flags.

--version picks the target (default 1.0.1, the gated one; 1.0.0 is informational): remembered in
build/version.txt, read by tools/paths.py (main.elf, functions.csv). The 1.0.0 build adds
-DTTYD_VERSION=100 to the game code; 1.0.1's command lines carry no define (include/version.h
defaults to 101), so they did not change with the switch.
"""
import argparse
import glob
import json
import os
import shutil
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tools"))
import ninja_syntax  # noqa: E402

ROOT = os.path.dirname(os.path.abspath(__file__))
from paths import COMPILERS, MAIN_CHECKOUT, VERSIONS  # noqa: E402


def _default_zig():
    """The Zig 0.9.1 install: the Windows release, the Linux/macOS release, or `pip install ziglang==0.9.1`."""
    for name, exe in (("zig-windows-x86_64-0.9.1", "zig.exe"), ("zig-linux-x86_64-0.9.1", "zig"),
                      ("zig-macos-x86_64-0.9.1", "zig"), ("zig-macos-aarch64-0.9.1", "zig")):
        if os.path.exists(os.path.join(COMPILERS, name, exe)):
            return os.path.join(COMPILERS, name), exe
    try:
        import importlib.util
        spec = importlib.util.find_spec("ziglang")
        if spec and spec.origin:
            return os.path.dirname(spec.origin), "zig"
    except (ImportError, ValueError):
        pass
    return os.path.join(COMPILERS, "zig-windows-x86_64-0.9.1"), "zig.exe"


DEFAULT_ZIG, DEFAULT_ZIG_EXE = _default_zig()


def _default_clang():
    """The patched clang 13 (tools/llvm13/build.bat, docs/TOOLCHAIN.md "Patched clang 13"): this
    checkout's compilers/, then the main checkout's, so every worktree finds the shared build."""
    exe = "clang.exe" if os.name == "nt" else "clang"
    for base in (COMPILERS, os.path.join(MAIN_CHECKOUT, "compilers")):
        path = os.path.join(base, "llvm-13-patched", "bin", exe)
        if os.path.exists(path):
            return path
    return None


DEFAULT_CLANG = _default_clang()
# Back-end options always passed to the patched clang and the ThinLTO link (docs/TOOLCHAIN.md):
# the SDK fork's trap word 0xe7ffdefe for llvm.trap instead of brk #1.
DEFAULT_MLLVM = ["-aarch64-trap-a32-udf", "-aarch64-compress-jt-empty-asm"]

# Code generation flags shared by every unit (measured, docs/TOOLCHAIN.md).
CODEGEN = [
    "--target=aarch64-linux-gnu", "-mcpu=cortex-a57", "-fPIC",
    "-O3", "-fno-strict-aliasing", "-mno-implicit-float",
    "-fno-exceptions", "-ffunction-sections", "-fdata-sections",
    "-std=gnu++14", "-w",
]

# The original source root, so that __FILE__ (assert messages) matches the strings in main.
AS_ORIGINAL_ROOT = "D:/NX/GogoS_New/common/inside/program/library/angelscript2_35_0/"

# Game code: a non-GNU target. On GNU targets clang treats fma() as a pure builtin and emits
# fmadd; the game calls fmaf (math::Fma). The C headers are musl's either way. main imports
# memcmp but no bcmp, so clang must not turn equality-only memcmp calls into bcmp.
# -fno-finite-loops, as for AngelScript: Renderer::_addImpl keeps the scan loop of an inlined
# nn::util::Strlcpy whose result is unused.
# -fsigned-char: main.elf uses signed char in src/ (<regex>, toupper callers, SetReadFlag/ClearSkipFlag, g3d_SkeletonObj),
# whereas lib/angelscript/ (--target=aarch64-linux-gnu) keeps unsigned char.
# --no-matching: -DMATCHING=0 turns every FAKE macro (include/fake.h) into nothing. Read from argv here because the
# unit table below is built at import.
NO_MATCHING = "--no-matching" in sys.argv
GAME_FLAGS = ["--target=aarch64-linux-musl", "-fsigned-char", "-fno-builtin-bcmp", "-std=gnu++17", "-fno-finite-loops", "-DNN_NINTENDO_SDK", "-Iinclude", "-Ilib/angelscript/include", "-DNDEBUG"] + (["-DMATCHING=0"] if NO_MATCHING else [])

# The sound library (namespace snd, 0x7100016de8-0x71000b4ee0) was linked from a library built
# without LTO: it calls operator new/delete instead of inlining them and reaches its own vtables
# through the GOT. These snd units are the game's own sound code, after the library, built with
# LTO like the rest of the game.
SND_GAME = ["battle", "battle_data", "custom_bgm", "custom_ff", "fnd/vec3", "fx/fx_sample", "fx/fx_sample_target_owner", "gobj", "gogo_s", "memory",
            "proxy_mem_snd", "ray_voice", "sound3_d_engine_gogo_s", "target_elf_file", "target_file",
            "target_sound3_d_engine", "target_vibration"]

# Per-area settings: (glob, header set, extra flags, LTO). The first match wins.
# Header sets (docs/TOOLCHAIN.md, "System headers"):
#   stubs  - tools/stubsys: minimal hand-written C headers, no C++ standard library.
#   libcxx - libc++ 13 + musl C headers from the Zig install, configured by tools/libcxx/__config_site.
ARGTEMP_UNITS = ["ui_bakugame", "ui_power_gauge_lv2", "ui_deka", "ui_button_down", "ui_signal_timing",
                 "ui_repeat_dly_lv", "ui_ring_command"]
ARGTEMP_START_ONLY = ["-mllvm", "-clang-argtemp-lifetime=9"]
AREAS = [
    # -fno-finite-loops: the game keeps empty loops that C++11 forward-progress rules let clang delete.
    # -fno-builtin-bcmp: as for the game, main has no bcmp. -fno-rtti: the typeinfo slot of every vtable of the
    # library and its add-ons is empty in main.
    ("lib/angelscript/source/*.cpp", "stubs", ["-DNN_NINTENDO_SDK", "-DNDEBUG", "-fno-finite-loops",
                                               "-fno-builtin-bcmp", "-fno-rtti",
                                               "-Ilib/angelscript/include"], False),
    # The add-ons keep their asserts: main has their __assert_fail calls with these file names.
    ("lib/angelscript/add_on/**/*.cpp", "libcxx", ["-DNN_NINTENDO_SDK", "-fno-builtin-bcmp", "-fno-rtti",
                                                   "-Ilib/angelscript/include",
                                                   f"-fmacro-prefix-map=lib/angelscript/={AS_ORIGINAL_ROOT}"], False),
    # as::string is built with the AngelScript library, outside the LTO set: game code never inlines it.
    # The rest of src/as (as::Variable, the script manager) is game code, built with LTO.
    ("src/as/string.cpp", "libcxx", GAME_FLAGS, False),
    # g3d's frame-controller play policies: SDK code linked as is (its -O3 tail duplication shows).
    ("src/unknown/71001e8b18.cpp", "libcxx", GAME_FLAGS, False),
    *[(f"src/snd/{name}.cpp", "libcxx", GAME_FLAGS, True) for name in SND_GAME],
    ("src/snd/**/*.cpp", "libcxx", GAME_FLAGS, False),
    # LibMessageStudio (msg/lms*.cpp): middleware built at -O2, as its label search shows (the
    # loop of LMSi_SearchLabelByName is not unswitched in main, -O3's non-trivial unswitching
    # would version it on the label length).
    ("src/msg/lms*.cpp", "libcxx", GAME_FLAGS + ["-O2"], True),
    # fs::CacheFile's unit was built as C++14: main's copy of list<CacheEntry>::emplace_back
    # (0x710093dbec) is the pre-C++17 one that returns void (mangled `Ev`), beside the C++17 copy
    # (0x7100302a8c) that fs::File's unit uses.
    ("src/fs/cache_file.cpp", "libcxx", [f if f != "-std=gnu++17" else "-std=gnu++14" for f in GAME_FLAGS], True),
    # Units whose main frames show every snd::Fade temporary (by-value argument or bound to a
    # reference) with a lifetime start and no end: the patched
    # clang's -clang-argtemp-lifetime=9 (tools/llvm13/fork-options.patch, CGCall.cpp/CGExpr.cpp).
    *[(f"src/wld/btl/ui/{name}.cpp", "libcxx", GAME_FLAGS + ARGTEMP_START_ONLY, True) for name in ARGTEMP_UNITS],
    ("src/**/*.cpp", "libcxx", GAME_FLAGS, True),
]

# The ThinLTO link: a position-independent
# executable like main, code-generated per unit at lld's default level. The version script keeps
# the functions main has (--export-dynamic), code not decompiled yet stays undefined, and
# --save-temps keeps each unit's code-generation output (.lto.o).
LTO_FLAG = "-flto=thin"
LTO_LINK = ["-m", "aarch64linux", "-pie", "--export-dynamic", "--unresolved-symbols=ignore-all",
            "--lto-O2", "--save-temps"]
LTO_OUT = "build/lto/game.elf"


def lto_jobs():
    """--thinlto-jobs=$TTYD_LTO_JOBS, or nothing (lld's default, one thread per core). A cap of 4
    made a private link up to 3x slower on a quiet machine, so it is opt-in. The code generated
    does not depend on it (each unit is code-generated alone; the outputs keep their unit order)."""
    v = os.environ.get("TTYD_LTO_JOBS", "").strip()
    return [f"--thinlto-jobs={int(v)}"] if v.isdigit() and int(v) > 0 else []


# The ThinLTO cache: code generation is skipped for every unit
# whose bitcode, imports and link options are unchanged since some earlier link, in any worktree.
# Only with an ld.lld that keeps --save-temps' .lto.o for cached units (tools/llvm13/lld-cache.patch,
# marked by ld.lld.features beside it): stock lld 13 writes them empty, and check.py reads them.
LTO_CACHE_FEATURE = "save-temps-cache"
LTO_CACHE_POLICY = "prune_interval=30m:prune_after=72h:cache_size_bytes=3g"


def lto_cache(ld_exe, mllvm):
    """The cache directory for this linker and these -mllvm options, or None.

    $TTYD_LTO_CACHE: a directory (default: the main checkout's build/lto-cache), or off/0 for none.
    lld's cache keys hold the bitcode, imports and LTO options but not -mllvm options or the linker
    binary, so those pick a subdirectory: a build trying a back-end option never shares objects with
    the default build. Subdirectories unused for a week are removed."""
    import hashlib
    import shutil
    import time
    v = os.environ.get("TTYD_LTO_CACHE", "").strip()
    if v.lower() in ("off", "0", "no", "none"):
        return None
    feat = os.path.join(os.path.dirname(ld_exe), "ld.lld.features")
    try:
        if LTO_CACHE_FEATURE not in open(feat).read().split():
            return None
        st = os.stat(ld_exe + (".exe" if os.name == "nt" else ""))
    except OSError:
        return None
    base = os.path.abspath(v) if v else os.path.join(MAIN_CHECKOUT, "build", "lto-cache")
    tag = hashlib.sha256(f"{st.st_size}|{int(st.st_mtime)}|{' '.join(mllvm)}".encode()).hexdigest()[:12]
    try:
        for d in os.listdir(base):
            p = os.path.join(base, d)
            if d != tag and os.path.isdir(p) and time.time() - os.path.getmtime(p) > 7 * 86400:
                shutil.rmtree(p, ignore_errors=True)
    except OSError:
        pass
    return posix(os.path.join(base, tag))

# Debug information. main was compiled with -g, so every unit is: the
# DBG_VALUEs of named locals end the multiply chains of the A57 FP load-balancing pass, which decides
# some float registers, and where the scheduler moves an instruction of another (inlined) scope into
# a block, the debug values re-emitted after it do the same. TTYD_DEBUG_FLAGS replaces the flags for
# experiments (e.g. "-gline-tables-only").
DEBUG_FLAGS = os.environ.get("TTYD_DEBUG_FLAGS", "-g").split()

# Units still built without -g: matched before the switch, and not yet rematched under it (their
# functions' named locals do not follow main's yet). Remove a unit once its rows pass with -g.
NO_DEBUG_INFO = [
    "src/snd/coef/low_shelf.cpp",  # LowShelf::Calc (stale DBG_VALUE of y)
    "src/math/quat_ypr.cpp",  # Quat::FromYawPitchRoll (SinCosEstQuat FAKE, cosine steps 2/3)
    "src/wld/fld/party/state/end_slit_mode.cpp",  # EndSlitMode::update (depth product rename)
]


# Units built at another level than CODEGEN's -O3.
# curve_editor: the debug curve editor's static tables. Main's initialiser shows -O1: every copy loop
# of a braced list stays rolled, and the zero stores of a vector stay in front of its allocation.
OPT_LEVEL = {"src/wld/curve_editor.cpp": ["-O1"]}


def debug_flags(src):
    return [] if src in NO_DEBUG_INFO else DEBUG_FLAGS


# Units that are not built yet.
DISABLED = []


def read_link_order(sources):
    """[(source, bitcode file)] in link order from data/link_order.txt, which must name every LTO source once."""
    with open(os.path.join(ROOT, "data", "link_order.txt")) as f:
        lines = [line.split() for line in f if line.strip() and not line.startswith("#")]
    listed = [f"src/{words[0]}.cpp" for words in lines]
    # The last name of a line, a second one if there is one, is the bitcode file's.
    bitcode = [f"build/bc/src/{words[-1]}.bc" for words in lines]
    problems = [f"{x} is there twice" for x in sorted({x for x in listed if listed.count(x) > 1}
                                                      | {x for x in bitcode if bitcode.count(x) > 1})]
    problems += [f"{src} doesn't exist or isn't built with LTO" for src in sorted(set(listed) - set(sources))]
    problems += [f"{src} is missing (a renamed file keeps its line, a new one goes to the end)"
                 for src in sorted(set(sources) - set(listed))]
    if problems:
        sys.exit("\n".join("data/link_order.txt: " + p for p in problems))
    return list(zip(listed, bitcode))


def posix(p):
    return p.replace("\\", "/")


def write_compile_commands(units, cflags, clang_inc):
    """compile_commands.json, for editors with clangd: the command of every unit, without the options of the
    patched clang (-mllvm) and without clang 13's own headers (another clang version must use its own)."""
    def plain(flags):
        out, i = [], 0
        while i < len(flags):
            if flags[i] == "-mllvm" or flags[i:i + 2] == ["-isystem", clang_inc]:
                i += 2
            else:
                out.append(flags[i])
                i += 1
        return out

    commands = [{
        "directory": posix(ROOT),
        "file": src,
        "output": out,
        "arguments": ["clang", *plain(cflags + extra), "-c", src, "-o", out],
    } for src, extra, out in units]
    with open(os.path.join(ROOT, "compile_commands.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump(commands, f, indent=2)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--compiler", default=os.environ.get("TTYD_COMPILER") or DEFAULT_CLANG,
                    help="zig.exe (used as 'zig clang') or a clang 13 executable with ld.lld beside it "
                         "(default: $TTYD_COMPILER, else the patched clang 13 in compilers/llvm-13-patched/bin)")
    ap.add_argument("--mllvm", action="append", default=None,
                    help="an -mllvm option for both clang and the LTO link, for the patched clang 13 "
                         "(docs/TOOLCHAIN.md, \"Patched clang 13\"); repeatable. Default: $TTYD_MLLVM, space-separated")
    ap.add_argument("--mllvm-cc", action="append", default=None,
                    help="an -mllvm option for clang only (a front-end option that ld.lld does not know, "
                         "e.g. -clang-this-attrs=0); repeatable. Default: $TTYD_MLLVM_CC, space-separated")
    ap.add_argument("--clang-headers", default=os.path.join(DEFAULT_ZIG, "lib", "include"),
                    help="clang builtin headers (stddef.h, stdarg.h, ...)")
    ap.add_argument("--zig-lib", default=os.path.join(DEFAULT_ZIG, "lib"),
                    help="Zig 0.9.1 lib directory, for the libc++ (libcxx/include) and musl (libc/include) headers")
    ap.add_argument("--libcxx-include", default=None,
                    help="a complete libc++ include directory (already configured) used instead of "
                         "tools/libcxx + the Zig install's libc++ 13; for libc++ version experiments")
    ap.add_argument("--cc-cache", default=None,
                    help="directory of a compile cache shared by worktrees (tools/cccache.py); '' turns it off. "
                         "Remembered in build/cc_cache.txt, so later runs without the option keep it")
    ap.add_argument("--no-matching", action="store_true",
                    help="build with -DMATCHING=0: the inline-asm FAKE macros (include/fake.h) expand to nothing "
                         "(compile check for ports; the result does not match the original)")
    ap.add_argument("--version", choices=sorted(VERSIONS), default=None,
                    help="target version (default: build/version.txt, else 1.0.1); 1.0.0 builds with -DTTYD_VERSION=100")
    a = ap.parse_args()
    version_file = os.path.join(ROOT, "build", "version.txt")
    if a.version is None:
        a.version = open(version_file).read().strip() if os.path.exists(version_file) else "1.0.1"
    os.makedirs(os.path.dirname(version_file), exist_ok=True)
    with open(version_file, "w") as f:
        print(a.version, file=f)
    version_flags = [] if a.version == "1.0.1" else ["-DTTYD_VERSION=" + a.version.replace(".", "")]
    if a.mllvm is None:
        a.mllvm = os.environ.get("TTYD_MLLVM", "").split()
    if a.mllvm_cc is None:
        a.mllvm_cc = os.environ.get("TTYD_MLLVM_CC", "").split()
    if a.compiler is None:
        sys.exit("patched clang 13 not found: compilers/llvm-13-patched/bin/clang.exe (this checkout or the main one).\n"
                 "Build it once with tools/llvm13/build.bat (docs/TOOLCHAIN.md, \"Patched clang 13\").\n"
                 "Zig's clang is not used by default: it lacks -aarch64-trap-a32-udf and loses the abstract-class D0Ev rows.\n"
                 "To build with another compiler anyway, pass --compiler or set $TTYD_COMPILER.")
    is_zig = os.path.basename(a.compiler).lower().startswith("zig")
    # The fork options exist only in the patched clang; Zig (an explicit override) would reject them.
    all_mllvm = ([] if is_zig else [o for o in DEFAULT_MLLVM if o not in a.mllvm]) + a.mllvm
    mllvm = [x for o in all_mllvm for x in ("-mllvm", o)]
    mllvm_cc = mllvm + [x for o in a.mllvm_cc for x in ("-mllvm", o)]
    cc_cache_file = os.path.join(ROOT, "build", "cc_cache.txt")
    if a.cc_cache is None:
        a.cc_cache = open(cc_cache_file).read().strip() if os.path.exists(cc_cache_file) else ""
    else:
        os.makedirs(os.path.dirname(cc_cache_file), exist_ok=True)
        with open(cc_cache_file, "w") as f:
            print(posix(a.cc_cache), file=f)

    if not os.path.exists(a.compiler):
        sys.exit(f"compiler not found: {a.compiler}\nSee docs/TOOLCHAIN.md for how to get clang 13.0.1.")
    cc = posix(a.compiler) + (" clang" if is_zig else "")
    ld = posix(a.compiler) + " ld.lld" if is_zig else posix(os.path.join(os.path.dirname(a.compiler), "ld.lld"))
    clang_inc = posix(a.clang_headers)
    libc = posix(os.path.join(a.zig_lib, "libc", "include"))
    headers = {
        "stubs": ["-isystem", "tools/stubsys/include", "-isystem", clang_inc],
        # Same order as the clang driver: libc++, then the compiler's own headers, then libc.
        "libcxx": (["-isystem", posix(a.libcxx_include)] if a.libcxx_include else
                   ["-isystem", "tools/libcxx", "-isystem", posix(os.path.join(a.zig_lib, "libcxx", "include"))]) + [
                   "-isystem", clang_inc,
                   "-isystem", f"{libc}/aarch64-linux-musl", "-isystem", f"{libc}/generic-musl",
                   "-isystem", f"{libc}/any-linux-any"],
    }
    for d in headers["libcxx"][1::2]:
        if not os.path.isdir(d):
            sys.exit(f"header directory not found: {d}\nSee docs/TOOLCHAIN.md.")

    disabled = {posix(p) for pat in DISABLED for p in glob.glob(pat, recursive=True)}
    units = []
    for pat, hdrs, extra, lto in AREAS:
        for src in sorted(glob.glob(pat, recursive=True)):
            src = posix(src)
            if src in disabled or any(u[0] == src for u in units):
                continue
            hdr = headers[hdrs]
            ver = version_flags if src.startswith("src/") else []
            units.append((src, hdr + extra + ver + debug_flags(src) + OPT_LEVEL.get(src, []), lto))

    with open(os.path.join(ROOT, "build.ninja"), "w", newline="\n") as f:
        n = ninja_syntax.Writer(f, width=120)
        n.comment("Generated by configure.py. Do not edit.")
        n.variable("ninja_required_version", "1.10")
        n.variable("cc", cc)
        cflags = CODEGEN + ["-nostdinc++", "-nostdlibinc"]
        n.variable("cflags", " ".join(cflags + mllvm_cc))
        n.newline()
        cache = f"{posix(sys.executable)} -I tools/cccache.py {posix(a.cc_cache)} " if a.cc_cache else ""
        n.rule("cc", cache + "$cc $cflags $extra -MMD -MF $out.d -c $in -o $out",
               depfile="$out.d", deps="gcc", description="CC $in")
        n.rule("as", "$cc --target=aarch64-linux-gnu -c $in -o $out", description="AS $in")
        py = posix(sys.executable)
        n.rule("lto_exports", f"{py} -I tools/lto.py exports $out", description="LTO exports")
        n.rule("lto_stubs", f"{py} -I tools/lto.py stubs $out", description="LTO stubs")
        cache_dir = None if is_zig else lto_cache(ld, mllvm)
        lto_cache_opts = [f"--thinlto-cache-dir={cache_dir}",
                          f"--thinlto-cache-policy={LTO_CACHE_POLICY}"] if cache_dir else []
        # Worktrees that link the same version at the same time would each optimise every module: queue them, so the
        # first fills the cache and the others reuse it.
        queue = f"flock {cache_dir}/link.lock " if cache_dir and shutil.which("flock") else ""
        n.rule("lto_link", f"{queue}{ld} {' '.join(LTO_LINK + mllvm + lto_cache_opts + lto_jobs())} --version-script $map -o $out @$out.rsp",
               rspfile="$out.rsp", rspfile_content="$in", description="LTO $out")
        n.rule("configure", f"{posix(sys.executable)} configure.py --compiler {posix(a.compiler)} "
                            f"--clang-headers {posix(a.clang_headers)} --zig-lib {posix(a.zig_lib)}"
                            + (f" --libcxx-include {posix(a.libcxx_include)}" if a.libcxx_include else "")
                            + "".join(f" --mllvm={o}" for o in a.mllvm)
                            + "".join(f" --mllvm-cc={o}" for o in a.mllvm_cc)
                            + f" --version {a.version}",
               generator=True, description="CONFIGURE")
        n.newline()
        link_order = read_link_order([src for src, _, lto in units if lto])
        bitcode, objs, commands = dict(link_order), [], []
        for src, extra, lto in units:
            stem = os.path.splitext(src)[0]
            # -MMD leaves system headers out of the depfiles, so name the libc++ configuration explicitly.
            implicit = ["tools/libcxx/__config_site", "tools/libcxx/__config", "tools/libcxx/__locale",
                        "tools/libcxx/__random/uniform_int_distribution.h"] if "tools/libcxx" in extra else []
            if lto:
                out = bitcode[src]
                n.build(out, "cc", src, implicit=implicit, variables={"extra": " ".join(extra + [LTO_FLAG])})
            else:
                out = "build/obj/" + stem + ".o"
                n.build(out, "cc", src, implicit=implicit, variables={"extra": " ".join(extra)})
                objs.append(out)
            commands.append((src, extra, out))
        n.newline()
        checked = list(objs)
        if bitcode:
            n.build("build/lto/exports.map", "lto_exports", implicit=["tools/lto.py", "data/functions.csv", "data/lto_symbols.txt"])
            n.build("build/lto/stubs.s", "lto_stubs", implicit=["tools/lto.py", "data/lto_symbols.txt"])
            n.build("build/lto/stubs.o", "as", "build/lto/stubs.s")
            # With ThinLTO the first input that defines a linkonce symbol (a vtable, an inline
            # function) keeps it and the others reach it through the GOT, so the order is written down
            # (data/link_order.txt) and doesn't follow from the file names.
            inputs = [out for _, out in link_order]
            # ThinLTO writes one object per bitcode input, numbered from 1.
            unit_objs = [f"{LTO_OUT}{i}.lto.o" for i in range(1, len(inputs) + 1)]
            n.build(LTO_OUT, "lto_link", inputs + ["build/lto/stubs.o"],
                    implicit=["build/lto/exports.map"], implicit_outputs=unit_objs,
                    variables={"map": "build/lto/exports.map"})
            objs.append(LTO_OUT)
            checked += unit_objs
        n.newline()
        n.build("build.ninja", "configure", implicit=["configure.py", "data/link_order.txt"])
        n.build("all", "phony", objs)
        n.default("all")
    write_compile_commands(commands, cflags, clang_inc)
    os.makedirs(os.path.join(ROOT, "build"), exist_ok=True)
    with open(os.path.join(ROOT, "build", "check_objects.txt"), "w", newline="\n") as f:
        f.write("".join(p + "\n" for p in checked))
    print(f"build.ninja: {len(units)} units, {len(bitcode)} of them LTO ({len(disabled)} disabled), version {a.version}")


if __name__ == "__main__":
    main()
