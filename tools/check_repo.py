#!/usr/bin/env python3
"""Check the documents, tables and writing rules (docs/CONTRIBUTING.md). Needs no build and no game files.

  python tools/check_repo.py              # one line per check: its count and the stored one
  python tools/check_repo.py -v           # also list every finding
  python tools/check_repo.py -v fakes     # only the checks whose name contains the word
  python tools/check_repo.py --update     # store lower counts (and those of new checks)
  python tools/check_repo.py --self-test  # try the patterns on small examples

Each check counts what still breaks a rule. tools/check_repo_baseline.json holds the count that was reached; the
exit status is 1 when a count is higher than that, so old cases are allowed and new ones are not. --update never
raises a stored count: where a rise is right, edit the file and give the reason in the commit message.

Only files that git tracks are read. The patterns work on text, not on parsed C++, so a count can include a few
false hits. It is meant to go down, not to be exact. Only the totals are compared: a new case is not noticed when
the same change removes an old one.
"""
import argparse
import bisect
import collections
import csv
import io
import json
import os
import re
import subprocess
import sys
import unicodedata

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASELINE = "tools/check_repo_baseline.json"
SELF = ("tools/check_repo.py", BASELINE)
FAKES = "docs/FAKES.md"
FAKE_H = "include/fake.h"
CODE = re.compile(r"(?:src|include)/.*\.(?:cpp|h)$")
CHECKS = []  # (name, what it counts, function that yields findings)


def check(name, what):
    def add(f):
        CHECKS.append((name, what, f))
        return f
    return add


# ---------------------------------------------------------------- the files

RAW = {}      # path -> bytes of every tracked file
TEXT = {}     # path -> text with LF line ends
PLAIN = {}    # code file -> text with comments and strings blanked, same length
COMMENTS = {}  # code file -> [(line, comment text)], a run of // lines is one comment

TOKEN = re.compile(r'R"\((?:.*?)\)"|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<![0-9a-zA-Z_])\'(?:\\.|[^\'\\\n])*\'', re.S)


def blank(m):
    return re.sub(r"[^\n]", " ", m.group())


def comments_of(text):
    """The comments of a code file as (first line, text). Lines of // that follow each other are joined."""
    out, starts = [], [0] + [m.end() for m in re.finditer("\n", text)]
    last = None  # (line the comment ends on, its column) of a // comment
    for m in TOKEN.finditer(text):
        s = m.group()
        if not s.startswith(("//", "/*")):
            continue
        row = bisect.bisect_right(starts, m.start())
        first = not text[starts[row - 1]:m.start()].strip()
        if s.startswith("//") and first and last == row - 1:
            out[-1][1] += "\n" + s
        else:
            out.append([row, s])
        last = row if s.startswith("//") else None
    return [(row, s) for row, s in out]


def load():
    names = subprocess.run(["git", "ls-files", "-z"], cwd=ROOT, capture_output=True, check=True).stdout
    for name in names.decode("utf-8").split("\0"):
        path = os.path.join(ROOT, name)
        if name and os.path.isfile(path):
            with open(path, "rb") as f:
                RAW[name] = f.read()
            TEXT[name] = RAW[name].decode("utf-8", "replace").replace("\r\n", "\n")
    for name in TEXT:
        if CODE.match(name):
            PLAIN[name] = TOKEN.sub(blank, TEXT[name])
            COMMENTS[name] = comments_of(TEXT[name])


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


def grep(pattern, texts, skip=()):
    """file:line: text for every line of `texts` that holds the pattern."""
    for name, text in texts.items():
        if name in skip or not pattern.search(text):
            continue
        for i, line in enumerate(text.split("\n"), 1):
            m = pattern.search(line)
            if m:
                yield f"{name}:{i}: {line[max(0, m.start() - 40):m.end() + 60].strip()}"


def names_in_code(pattern, skip=lambda name: False):
    """Every different name in a file that fits the pattern as a whole."""
    for name, text in PLAIN.items():
        if skip(name):
            continue
        seen = set()
        for m in re.finditer(r"\b[A-Za-z_]\w*", text):
            word = m.group()
            if word not in seen and pattern.fullmatch(word):
                seen.add(word)
                yield f"{name}:{line_of(text, m.start())}: {word}"


# ---------------------------------------------------------------- text files

@check("text: control bytes", "control bytes typed into a file")
def control_bytes():
    for name, data in RAW.items():
        for m in re.finditer(rb"[\x00-\x08\x0b\x0c\x0e-\x1f\x7f]", data):
            yield f"{name}:{data.count(bytes([10]), 0, m.start()) + 1}: byte 0x{m.group()[0]:02x}"


@check("text: line endings", "files with CR line endings")
def line_endings():
    for name, data in RAW.items():
        if b"\r" in data and not name.endswith(".bat"):
            yield name


@check("text: encoding", "files outside lib/ that are not plain UTF-8, and lines read in the wrong encoding")
def encoding():
    for name, data in RAW.items():
        if name.startswith("lib/"):  # AngelScript's own files
            continue
        if data.startswith(b"\xef\xbb\xbf"):
            yield f"{name}: starts with a byte order mark"
        try:
            data.decode("utf-8")
        except UnicodeDecodeError as e:
            yield f"{name}: not UTF-8 at byte {e.start}"
    yield from grep(BROKEN, {n: t for n, t in TEXT.items() if not n.startswith("lib/")}, SELF)


# UTF-8 punctuation or kana read as Windows-1252, and the replacement character
BROKEN = re.compile("\u00e2\u20ac|\u00e3[\u0080-\u00bf\u0152\u0153\u0160\u0161\u0178\u017d\u017e\u0192\u02c6\u02dc"
                    "\u2013-\u203a\u20ac\u2122]|\u00c3[\u0080-\u00bf]|\ufeff|\ufffd")


@check("text: conflict markers", "lines left over from a merge")
def conflict_markers():
    yield from grep(re.compile(r"^(?:<{7}|>{7}) ", re.M), {n: t for n, t in TEXT.items() if not n.endswith(".patch")}, SELF)


# ---------------------------------------------------------------- names

PLACEHOLDER = re.compile(
    r"(?:[a-z]{1,2}_)?[uU]nk(?!nown)\w*|[gs]_\w*Unk[0-9]\w*"  # unk_d8, m_Unk10, g_RollUnk510
    r"|m_(?:0x)?[0-9A-Fa-f]*\d[0-9A-Fa-f]*"                  # m_00c
    r"|(?:m_)?[fF]ield_?(?:0x)?[0-9A-Fa-f]*\d[0-9A-Fa-f]*|(?:m_)?field_[0-9a-f]{2}|\w*_0x[0-9A-Fa-f]+"  # field_0x10
    r"|var_[xwsdqv]\d+|local_[0-9a-f]+|[iuflpcbsd]Var\d+|temp_[rfxws]\d+|extraout\w*"  # names of decompilers
    r"|(?:sub|FUN|DAT|LAB|lbl|loc|func|fn|ptr)_(?:0x)?[0-9A-Fa-f]{6,}"
    r"|\w*71[0-9a-f]{8}")  # any name that ends in an address
NUMBERED = re.compile(r"arg_?\d+|param_?\d+|flag_?\d+|tmp\d+")
CONSTANT = re.compile(r"k[A-Z][a-z]\w*")


def is_sdk(name):
    return name.startswith(("include/nn/", "src/nn/"))


@check("names: placeholders", "different placeholder names per file, such as unk_d8 or m_00c")
def placeholders():
    yield from names_in_code(PLACEHOLDER)


@check("names: numbered", "different names per file like arg1 or flag5")
def numbered():
    yield from names_in_code(NUMBERED, is_sdk)


@check("names: constants", "different constants per file named kName, not NAME")
def constants():
    yield from names_in_code(CONSTANT, is_sdk)


@check("names: used pads", "lines that use a pad_ member")
def used_pads():
    # behind . or ->, or (in a member function) where a declaration can't stand
    yield from grep(re.compile(r"(?:\.|->|\breturn\b|[=(!&|+\-/<?])\s*pad_[0-9a-fA-F]+\b"), PLAIN)


@check("names: files", "source files named after an address or a serial number")
def file_names():
    for name in PLAIN:
        stem, ext = os.path.splitext(name)
        base = re.sub(r"_\d+$", "", stem)
        if re.search(r"(?:^|/|_)71[0-9a-f]{8}$", stem):
            yield name
        # chr_2.cpp beside chr.cpp. Files named after a map are fine: gor_00.cpp, and mri_02.cpp beside mri.cpp.
        elif base != stem and base + ext in PLAIN and not base.endswith("/mri"):
            yield name


# ---------------------------------------------------------------- wording

TODO = re.compile(r"\b(?:TODO|FIXME|XXX|HACK|todo|fixme)\b")
STATUS = re.compile(r"still `?U`?(?!\w)|not (?:yet )?(?:decompiled|matched|written)(?: yet)?\b(?! by)"
                    r"|\bwould inline this draft\b|\bundecompiled\b|\bdoes ?n[o']t match yet\b|\bDRAFT \(", re.I)
PRIVATE = re.compile(r"[A-Za-z]:[\\/]+Users[\\/]|/c/Users/|(?<![\w.])/home/\w|claude\.ai/code|\bsession_0\w+")


@check("wording: TODO", "comments with TODO or FIXME")
def todo():
    for name, notes in COMMENTS.items():
        for row, s in notes:
            for m in TODO.finditer(s):
                yield f"{name}:{row + s.count(chr(10), 0, m.start())}: {s[m.start():m.start() + 80].splitlines()[0]}"


@check("wording: old status", "comments that say something is not decompiled or matched yet")
def old_status():
    for name, notes in COMMENTS.items():
        for row, s in notes:
            s = re.sub(r"\s*\n\s*(?://|\*)?\s*", " ", s)
            m = STATUS.search(s)
            if m:
                yield f"{name}:{row}: {s[max(0, m.start() - 50):m.end() + 40]}"


@check("wording: private paths", "lines with a home folder or a private link")
def private_paths():
    yield from grep(PRIVATE, TEXT, SELF)


# ---------------------------------------------------------------- fakes

FAKE_WORD = re.compile(r"(?<![\w`])FAKEs?\b(?!_)")
FAKE_FORM = re.compile(r"^(?://+|/\*+)\s*FAKE: \S")


def fake_notes():
    for name, notes in COMMENTS.items():
        if name == FAKE_H:
            continue
        for row, s in notes:
            for m in FAKE_WORD.finditer(s):
                start = s.rfind("\n", 0, m.start()) + 1
                yield name, row + s.count("\n", 0, m.start()), s[start:].split("\n")[0].strip()


def fake_rows():
    """(line number, cells) of every row in the table of FAKES.md."""
    inside = False
    for i, line in enumerate(TEXT[FAKES].split("\n"), 1):
        if line.startswith("| File | Function |"):
            inside = True
        elif inside and line.startswith("|") and not re.match(r"\|[-| :]+\|$", line):
            # a | inside `code` splits a cell on GitHub too, unless it is written \|
            yield i, [c.strip() for c in re.split(r"(?<!\\)\|", line)[1:-1]]


@check("fakes: form", "marks that are not written `// FAKE: <what it does>`")
def fake_form():
    for name, row, s in fake_notes():
        at = s.find("FAKE")
        head = s[max(0, max(s.rfind("//", 0, at), s.rfind("/*", 0, at))):]
        if not FAKE_FORM.match(head):
            yield f"{name}:{row}: {s[:100]}"


@check("fakes: unlisted files", "files with a mark that FAKES.md does not name")
def fake_unlisted():
    listed = TEXT[FAKES]
    for name in sorted({name for name, _, _ in fake_notes()}):
        if name not in listed:
            yield name


@check("fakes: rows without a file", "rows whose File cell names no tracked file")
def fake_row_files():
    names = set(TEXT)
    ends = {n.split("/", 1)[1] for n in names if "/" in n} | {n.rsplit("/", 1)[-1] for n in names}
    for i, cells in fake_rows():
        found = re.findall(r"[\w./+-]+\.(?:cpp|h|S|py|txt|csv|patch)\b", cells[0]) if cells else []
        if not any(f in names or f in ends for f in found):
            yield f"{FAKES}:{i}: {cells[0][:100] if cells else ''}"


@check("fakes: broken rows", "rows that do not have four cells")
def fake_row_cells():
    for i, cells in fake_rows():
        if len(cells) != 4:
            yield f"{FAKES}:{i}: {len(cells)} cells"


@check("fakes: repeated rows", "rows that are there twice")
def fake_row_twice():
    seen = {}
    for i, cells in fake_rows():
        if tuple(cells) in seen:
            yield f"{FAKES}:{i}: same as line {seen[tuple(cells)]}"
        seen.setdefault(tuple(cells), i)


@check("fakes: direct asm", "empty asm statements that do not use include/fake.h")
def direct_asm():
    pattern = re.compile(r"\b(?:asm|__asm|__asm__)\s*(?:(?:volatile|__volatile__|goto)\s*)*\(\s*(?:R\"\(\)\"|\"\")")
    for name, text in PLAIN.items():
        if name == FAKE_H:
            continue
        # strings are blanked in PLAIN, so look at the original text at the same place
        for m in re.finditer(r"\b(?:asm|__asm|__asm__)\b", text):
            hit = pattern.match(TEXT[name], m.start())
            if hit:
                yield f"{name}:{line_of(text, m.start())}: {TEXT[name][m.start():m.start() + 60].splitlines()[0]}"


@check("fakes: bound registers", "variables bound to a register")
def bound_registers():
    pattern = re.compile(r"\bregister\b[^;{}()]*?\b(?:asm|__asm|__asm__)\s*\(")
    for name, text in PLAIN.items():
        for m in pattern.finditer(text):
            yield f"{name}:{line_of(text, m.start())}: {TEXT[name][m.start():m.end() + 6].splitlines()[0]}"


@check("fakes: unmarked", "attributes and builtins that are fakes, without a FAKE or Kept comment there or just above")
def unmarked():
    construct = re.compile(r"\b(?:noinline|always_inline|optnone|nodebug|noescape|nomerge)\b"
                           r"|\b__builtin_(?:annotation|assume|constant_p|unpredictable|expect_with_probability)\b")
    for name, text in PLAIN.items():
        if name == FAKE_H or not construct.search(text):
            continue
        lines = TEXT[name].split("\n")
        for i, line in enumerate(text.split("\n")):
            m = construct.search(line)
            if m and not re.search(r"\bFAKE\b|Kept \(possibly original\)", "\n".join(lines[max(0, i - 8):i + 1])):
                yield f"{name}:{i + 1}: {m.group()}"


@check("fakes: macros", "FAKE_ macros defined outside include/fake.h or missing from the table in FAKES.md")
def fake_macros():
    table = TEXT[FAKES].split("| File | Function |")[0]
    for name in PLAIN:
        for m in re.finditer(r"^[ \t]*#[ \t]*define[ \t]+(FAKE_\w+)", PLAIN[name], re.M):
            if name != FAKE_H:
                yield f"{name}:{line_of(PLAIN[name], m.start())}: {m.group(1)}"
    for macro in sorted(set(re.findall(r"^#define (FAKE_\w+)", PLAIN.get(FAKE_H, ""), re.M))):
        if not re.search(rf"`{macro}\b", table):
            yield f"{FAKES}: no row for {macro}"


# ---------------------------------------------------------------- tables, README, links

@check("tables: functions.csv", "rows that are out of order, repeated, overlapping or malformed")
def functions_csv():
    name = "data/functions.csv"
    rows = list(csv.reader(io.StringIO(TEXT[name])))
    if rows[0] != ["Address", "Quality", "Size", "Name"]:
        yield f"{name}:1: unexpected header"
    end = last = 0
    for i, r in enumerate(rows[1:], 2):
        if len(r) != 4 or not re.fullmatch(r"0x71[0-9a-f]{8}", r[0]) or r[1] not in ("O", "m", "M", "U", "L") \
                or not re.fullmatch(r"[1-9]\d*", r[2]):
            yield f"{name}:{i}: malformed: {','.join(r)[:80]}"
            continue
        addr = int(r[0], 16)
        if addr == last:
            yield f"{name}:{i}: {r[0]} is there twice"
        elif addr < last:
            yield f"{name}:{i}: {r[0]} is out of order"
        elif addr < end:
            yield f"{name}:{i}: {r[0]} starts inside the function before it"
        last, end = addr, addr + int(r[2])


@check("tables: listed files", "files named in data/link_order.txt that do not exist")
def listed_files():
    name = "data/link_order.txt"
    for i, line in enumerate(TEXT[name].split("\n"), 1):
        unit = line.split("#")[0].split()
        if unit and f"src/{unit[0]}.cpp" not in TEXT:
            yield f"{name}:{i}: {unit[0]}"


@check("tables: known reference issues", "wrong references that tools/gate.sh still allows")
def known_reference_issues():
    name = "data/known_reference_issues.csv"
    for i, r in enumerate(csv.reader(io.StringIO(TEXT[name])), 1):
        if i > 1:
            yield f"{name}:{i}: {' '.join(r)[:160]}"


@check("readme: figures", "README figures that differ from data/functions.csv")
def readme_figures():
    import progress_map
    import update_readme
    new, _ = update_readme.render(TEXT["README.md"], progress_map.payload())
    for i, (a, b) in enumerate(zip(TEXT["README.md"].split("\n"), new.split("\n")), 1):
        if a != b:
            yield f"README.md:{i}: should be: {b[:100]}"
    if TEXT["README.md"].count("\n") != new.count("\n"):
        yield "README.md: the progress table has another number of rows"


def without_code(text):
    """Markdown with code blocks and code spans blanked."""
    text = re.sub(r"^```.*?^```[ \t]*$", blank, text, flags=re.S | re.M)
    return re.sub(r"(`+)(?!`)[^\n]*?(?<!`)\1(?!`)", blank, text)


def anchors(text):
    """The link targets GitHub makes from a document's headings."""
    out, seen = set(), collections.Counter()
    for m in re.finditer(r"^#{1,6}[ \t]+(.+?)[ \t#]*$", re.sub(r"^```.*?^```[ \t]*$", blank, text, flags=re.S | re.M), re.M):
        s = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", m.group(1)).lower()
        s = "".join(c for c in s if c in " -_" or unicodedata.category(c)[0] in "LN").replace(" ", "-")
        out.add(s if not seen[s] else f"{s}-{seen[s]}")
        seen[s] += 1
    return out | set(re.findall(r'<a (?:id|name)="([^"]+)"', text))


@check("docs: links", "links in documents to a file or heading that does not exist")
def links():
    folders = {os.path.dirname(n) for n in TEXT}
    folders |= {f[:i] for f in folders for i in range(len(f)) if f[i] == "/"}
    cache = {}
    for name in TEXT:
        if not name.endswith(".md"):
            continue
        text = without_code(TEXT[name])
        for m in re.finditer(r"\]\(<?([^)\s>]+)>?(?:[ \t]+\"[^\"]*\")?\)|^\[[^\]\n]+\]:[ \t]*(\S+)"
                             r"|<(?:a|img)\s[^>]*?(?:href|src)=\"([^\"]+)\"", text, re.M):
            target = m.group(1) or m.group(2) or m.group(3)
            if re.match(r"[a-z][a-z0-9+.-]*:", target, re.I):
                continue
            path, _, heading = target.partition("#")
            full = os.path.normpath(os.path.join(os.path.dirname(name), path)).replace("\\", "/") if path else name
            if full not in TEXT and full.rstrip("/") not in folders:
                yield f"{name}:{line_of(text, m.start())}: {target}"
            elif heading and full.endswith(".md"):
                if full not in cache:
                    cache[full] = anchors(TEXT[full])
                if heading not in cache[full]:
                    yield f"{name}:{line_of(text, m.start())}: {target} (no such heading)"


# ---------------------------------------------------------------- run

def self_test():
    """Small examples of what each pattern must and must not find."""
    cases = [
        (PLACEHOLDER, ["unk_d8", "m_Unk10", "g_RollUnk510", "m_00c", "field_0x10", "var_x19", "local_18"],
         ["m_Unknown", "m_X", "pad_1c", "reserved_44", "chunk", "m_Fade", "position"]),
        (PLACEHOLDER, ["field_dc", "FUN_00401000", "g_Data7100abcdef"], ["field_of", "func_table"]),
        (NUMBERED, ["arg1", "flag5"], ["args", "flags", "a1", "unit1"]),
        (CONSTANT, ["kTwoPi"], ["kind", "K_MAX", "key"]),
    ]
    for pattern, good, bad in cases:
        for w in good:
            assert pattern.fullmatch(w), f"should fit: {w}"
        for w in bad:
            assert not pattern.fullmatch(w), f"should not fit: {w}"
    assert STATUS.search("this is still U") and not STATUS.search("still used here")
    assert BROKEN.search("cof0\u00e2\u20ac\u201c3") and not BROKEN.search("caf\u00e9 \u901a\u5e38")
    for w in ("// FAKE: a spare copy", "/* FAKE: a spare copy */"):
        assert FAKE_FORM.match(w), w
    for w in ("// FAKE (docs/FAKES.md): a copy", "// FAKE:", "// a FAKE: copy"):
        assert not FAKE_FORM.match(w), w
    # `^` has to work on a whole file, not only on its first line
    TEXT.clear()
    TEXT["x.md"] = "text\n<<<<<<< main\n"
    assert len(list(conflict_markers())) == 1
    TEXT.clear()
    src = 'int a;  // one\n// two\n// three\nconst char* s = "// no";\n/* four */\n'
    assert comments_of(src) == [(1, "// one\n// two\n// three"), (5, "/* four */")], comments_of(src)
    assert anchors("# What is `new`?\n## A, B\n## A, B\n") == {"what-is-new", "a-b", "a-b-1"}
    print("self-test OK")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("word", nargs="?", default="", help="only checks whose name contains this")
    ap.add_argument("-v", "--verbose", action="store_true", help="list every finding")
    ap.add_argument("--update", action="store_true", help="store counts that are lower than the stored ones")
    ap.add_argument("--self-test", action="store_true")
    a = ap.parse_args()
    if a.self_test:
        self_test()
        return 0
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(encoding="utf-8", errors="replace")
    load()
    stored = {}
    path = os.path.join(ROOT, BASELINE)
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            stored = json.load(f)
    risen, lower = [], False
    for name, what, find in CHECKS:
        if a.word not in name:
            continue
        found = list(find())
        n, old = len(found), stored.get(name)
        if old is None and a.update:
            old = stored[name] = n
        note = ""
        if n > (old or 0):
            risen.append(name)
            note = "  ROSE" if old is not None else "  no stored count"
        elif old is not None and n < old:
            lower = True
            note = "  lower"
            if a.update:
                stored[name] = n
        print(f"{n:6} (stored {old if old is not None else '-':>5})  {name}: {what}{note}")
        if a.verbose:
            for s in found:
                print(f"        {s}")
    if a.update:
        order = [name for name, _, _ in CHECKS if name in stored]
        with open(path, "w", encoding="utf-8", newline="\n") as f:
            json.dump({name: stored[name] for name in order}, f, indent=2)
            f.write("\n")
    if risen:
        print(f"CHECK FAIL: more than the stored count: {', '.join(risen)}. "
              f"List them with: python tools/check_repo.py -v \"{risen[0]}\"")
        return 1
    if lower and not a.update:
        print("Some counts are lower than stored: run python tools/check_repo.py --update and commit the file.")
    print("CHECK OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
