#!/usr/bin/env python3
"""Check the offsets and sizes that comments in include/ give against the compiler's layout.

  python tools/check_offsets.py [TREE]   # TREE: another copy of the repository (default: this one)

A static_assert after a class guards its size and a few members. This compares every comment: the
offset a member's comment starts with (`// 0x40` or `// 0x40: text`, on its line or right above it),
and a size in the comment above a class (`0x40 bytes`), where the class's text gives only one size.
Offsets count from the start of the class. A class whose comment says `starts at 0x20` counts from
that much earlier, and members of an unnamed struct or union count from the class that holds it.
Prints one line per wrong comment and ends with status 1 when there is one.

Needs libclang 13.0.0, like tools/typelayouts.py.
"""
import argparse
import collections
import glob
import os
import re
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import typelayouts  # noqa: E402
from paths import COMPILERS, ROOT  # noqa: E402

OFFSETS = re.compile(r"\s*(0x[0-9a-fA-F]+(?:\s*,\s*0x[0-9a-fA-F]+)*)(?!\w)")
OFFSET_ABOVE = re.compile(r"\s*(0x[0-9a-fA-F]+):")
SIZE = re.compile(r"[(;] ?(0x[0-9a-fA-F]+) bytes\b(?! (?:and more|there|each|in\b))")
STARTS = re.compile(r"\bstarts at (0x[0-9a-fA-F]+)\)")


def unnamed(cursor):
    return not cursor.spelling or "(" in cursor.spelling


def comment_above(lines, row):
    """The text of the comment that ends right above line `row` (1-based): // lines or one /* */ block."""
    out = []
    row -= 2
    if row >= 0 and lines[row].strip().endswith("*/") and not lines[row].strip().startswith("//"):
        while row >= 0:
            text = lines[row].strip()
            opened = re.match(r"/\*+", text)
            text = re.sub(r"\*+/$", "", text[opened.end():] if opened else text)
            out.insert(0, text if opened else re.sub(r"^\*", "", text))
            if opened:
                return [t for t in out if t.strip()]
            if "/*" in text:  # a comment after code, which belongs to that line
                return []
            row -= 1
        return []
    while row >= 0 and lines[row].strip().startswith("//"):
        out.insert(0, lines[row].strip()[2:])
        row -= 1
    return out


def commented_offsets(lines, fields):
    """(field, offset its comment gives) for the fields that end on one line."""
    line = lines[fields[0].extent.end.line - 1]
    at = line.find("//", max(f.extent.end.column for f in fields) - 1)
    if at >= 0:
        m = OFFSETS.match(line, at + 2)
    else:
        above = comment_above(lines, min(f.extent.start.line for f in fields))
        m = OFFSET_ABOVE.match(above[0]) if above else None
    return zip(fields, [int(v, 16) for v in re.findall(r"0x[0-9a-fA-F]+", m.group(1))]) if m else ()


class Checker:
    def __init__(self, ci, tree):
        self.K = ci.CursorKind
        self.tree = tree
        self.files = {}
        self.offsets = self.sizes = 0
        self.wrong = []

    def lines(self, cursor):
        path = os.path.abspath(cursor.location.file.name)
        if path not in self.files:
            inside = os.path.normcase(path).startswith(os.path.normcase(os.path.join(self.tree, "include") + os.sep))
            with open(path, encoding="utf-8", errors="replace") as f:
                self.files[path] = f.read().split("\n") if inside else None
        return self.files[path]

    def report(self, cursor, name, text, said, real):
        path = os.path.relpath(cursor.location.file.name, self.tree).replace("\\", "/")
        self.wrong.append("%s:%d: %s: the comment says %s %#x, it is %#x"
                          % (path, cursor.location.line, name, text, said, real))

    def walk(self, cursor, name=""):
        K = self.K
        for c in cursor.get_children():
            if c.kind in (K.NAMESPACE, K.LINKAGE_SPEC, K.UNEXPOSED_DECL):
                self.walk(c, name + c.spelling + "::" if c.kind == K.NAMESPACE else name)
            elif c.kind in (K.STRUCT_DECL, K.CLASS_DECL, K.UNION_DECL) and c.is_definition() and not unnamed(c):
                lines = self.lines(c)
                if lines is not None and c.type.get_size() >= 0:
                    above = " ".join(comment_above(lines, c.extent.start.line))
                    sizes = SIZE.findall(above)
                    if len(sizes) == 1:
                        self.sizes += 1
                        if int(sizes[0], 16) != c.type.get_size():
                            self.report(c, name + c.spelling, "size", int(sizes[0], 16), c.type.get_size())
                    m = STARTS.search(above)
                    self.record(c, name + c.spelling + "::", lines, int(m.group(1), 16) if m else 0)

    def record(self, cursor, name, lines, base):
        """Checks the members of `cursor`, which begins `base` bytes into the class that counts."""
        K = self.K
        rows = collections.defaultdict(list)
        holders = {}  # where an unnamed struct or union is written -> (its offset, whether the member has a name)
        for f in cursor.type.get_fields():
            t = f.type.get_canonical()
            while t.kind.name == "CONSTANTARRAY":
                t = t.get_array_element_type().get_canonical()
            d = t.get_declaration()
            holders[d.location.line, d.location.column] = (f.get_field_offsetof() // 8, bool(f.spelling))
        for c in cursor.get_children():
            if c.kind == K.FIELD_DECL:
                rows[c.extent.end.line].append(c)
            elif c.kind in (K.STRUCT_DECL, K.UNION_DECL) and c.is_definition() and unnamed(c):
                offset, named = holders.get((c.location.line, c.location.column), (0, True))
                if not named:
                    self.record(c, name, lines, base + offset)
        for fields in rows.values():
            for f, said in commented_offsets(lines, fields):
                self.offsets += 1
                real = base + f.get_field_offsetof() // 8
                if said != real:
                    self.report(f, name + f.spelling, "offset", said, real)
        self.walk(cursor, name)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("tree", nargs="?", default=ROOT)
    tree = typelayouts.ROOT = os.path.abspath(ap.parse_args().tree)
    sys.path.insert(0, os.path.join(COMPILERS, "libclang-13.0.0"))
    try:
        import clang.cindex as ci
    except ImportError:
        sys.exit("check_offsets: libclang 13.0.0 missing: pip install --target %s libclang==13.0.0"
                 % os.path.join(COMPILERS, "libclang-13.0.0"))
    include = os.path.join(tree, "include")
    headers = sorted(glob.glob(os.path.join(include, "**", "*.h"), recursive=True))
    text = "".join('#include "%s"\n' % os.path.relpath(h, include).replace("\\", "/") for h in headers)
    with tempfile.TemporaryDirectory(prefix="check-offsets-") as work:
        path = os.path.join(work, "all.cpp")
        with open(path, "w") as f:
            f.write(text)
        tu = ci.Index.create().parse(path, args=typelayouts.clang_args(),
                                     options=ci.TranslationUnit.PARSE_SKIP_FUNCTION_BODIES)
    errors = [d for d in tu.diagnostics if d.severity >= 3]
    for d in errors[:20]:
        print(d)
    checker = Checker(ci, tree)
    checker.walk(tu.cursor)
    for line in checker.wrong:
        print(line)
    print("check_offsets: %d offsets and %d sizes, %d wrong%s"
          % (checker.offsets, checker.sizes, len(checker.wrong), ", %d compile errors" % len(errors) if errors else ""))
    sys.exit(1 if checker.wrong or errors else 0)


if __name__ == "__main__":
    main()
