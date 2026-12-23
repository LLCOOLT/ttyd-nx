#!/usr/bin/env python3
"""Minimal LLVM 13 bitcode reader for the ThinLTO per-module summary.

  python tools/bcsum.py <file.bc>            # print the summary signature (one line per record)

quick.py uses it to decide whether a unit's new bitcode can reuse the thin-link index of an earlier link
(see quick.py, "link reuse"): signature() maps every summary record to names (value ids -> strtab names)
and splits out the per-function instruction counts, the only field that changes with most edits.
Only what the summary needs is decoded: blocks are skipped by their length.
"""
import sys

# block ids
BLOCKINFO, MODULE, SUMMARY, STRTAB = 0, 8, 20, 23
# module records
M_GLOBALVAR, M_FUNCTION, M_ALIAS, M_IFUNC, M_HASH, M_SOURCE = 7, 8, 14, 15, 17, 16
# summary records
FS_PERMODULE, FS_PERMODULE_PROFILE, FS_GLOBALVAR_INIT_REFS, FS_ALIAS, FS_PERMODULE_RELBF = 1, 2, 3, 6, 19


class Reader:
    __slots__ = ("data", "pos", "nbits")

    def __init__(self, data, pos=0):
        self.data, self.pos = data, pos
        self.nbits = len(data) * 8

    def read(self, n):
        if n == 0:
            return 0
        p = self.pos
        byte = p >> 3
        sh = p & 7
        chunk = int.from_bytes(self.data[byte:byte + ((sh + n + 7) >> 3)], "little")
        self.pos = p + n
        return (chunk >> sh) & ((1 << n) - 1)

    def vbr(self, n):
        hi = 1 << (n - 1)
        mask = hi - 1
        v = self.read(n)
        if not v & hi:
            return v
        res, shift = v & mask, n - 1
        while True:
            v = self.read(n)
            res |= (v & mask) << shift
            shift += n - 1
            if not v & hi:
                return res

    def align32(self):
        self.pos = (self.pos + 31) & ~31


def _read_abbrev(r):
    ops = []
    n = r.vbr(5)
    i = 0
    while i < n:
        if r.read(1):
            ops.append(("lit", r.vbr(8)))
        else:
            e = r.read(3)
            if e in (1, 2):
                ops.append((e, r.vbr(5)))
            else:
                ops.append((e, 0))
        i += 1
    return ops


def _read_scalar(r, op):
    k, v = op
    if k == "lit":
        return v
    if k == 1:
        return r.read(v)
    if k == 2:
        return r.vbr(v)
    if k == 4:
        return r.read(6)
    raise ValueError("bad scalar op")


def _read_abbrev_record(r, ops):
    vals = []
    i = 0
    while i < len(ops):
        k = ops[i][0]
        if k == 3:  # array
            n = r.vbr(6)
            el = ops[i + 1]
            vals.extend(_read_scalar(r, el) for _ in range(n))
            i += 2
            continue
        if k == 5:  # blob
            n = r.vbr(6)
            r.align32()
            byte = r.pos >> 3
            vals.append(bytes(r.data[byte:byte + n]))
            r.pos += n * 8
            r.align32()
            i += 1
            continue
        vals.append(_read_scalar(r, ops[i]))
        i += 1
    return vals[0], vals[1:]


def walk(data, want):
    """{block id: [(code, ops), ...]} for the blocks in `want` (nested anywhere); others are skipped."""
    if data[:4] == b"\xde\xc0\x17\x0b":      # wrapper header
        off = int.from_bytes(data[8:12], "little")
        size = int.from_bytes(data[12:16], "little")
        data = data[off:off + size]
    if data[:4] != b"BC\xc0\xde":
        raise ValueError("not bitcode")
    r = Reader(memoryview(data), 32)
    blockinfo = {}
    out = {b: [] for b in want}
    # stack of (block id, abbrev width, abbrevs)
    stack = [(None, 2, [])]
    while r.pos + 32 <= r.nbits:
        bid, width, abbrevs = stack[-1]
        code = r.read(width)
        if code == 0:      # END_BLOCK
            r.align32()
            stack.pop()
            if not stack:
                break
            continue
        if code == 1:      # ENTER_SUBBLOCK
            nb = r.vbr(8)
            w = r.vbr(4)
            r.align32()
            nwords = r.read(32)
            if nb != BLOCKINFO and nb not in want and nb != MODULE:
                r.pos += nwords * 32
                continue
            stack.append((nb, w, list(blockinfo.get(nb, []))))
            if nb == BLOCKINFO:
                cur = None
                while True:
                    c = r.read(w)
                    if c == 0:
                        r.align32()
                        stack.pop()
                        break
                    if c == 2:
                        blockinfo.setdefault(cur, []).append(_read_abbrev(r))
                    elif c == 3:
                        rc = r.vbr(6)
                        n = r.vbr(6)
                        vals = [r.vbr(6) for _ in range(n)]
                        if rc == 1:
                            cur = vals[0]
                    else:
                        raise ValueError("abbreviated record in BLOCKINFO")
            continue
        if code == 2:
            abbrevs.append(_read_abbrev(r))
            continue
        if code == 3:
            rc = r.vbr(6)
            n = r.vbr(6)
            ops = [r.vbr(6) for _ in range(n)]
        else:
            rc, ops = _read_abbrev_record(r, abbrevs[code - 4])
        if bid in out:
            out[bid].append((rc, ops))
    return out


def signature(data):
    """(signature tuple without instruction counts, {name: instcount}, {name: is_local}) or None when the
    module has no summary. Value ids are mapped to strtab names; records not understood are kept raw."""
    blocks = walk(data, (MODULE, SUMMARY, STRTAB))
    strtab = b"".join(ops[0] for c, ops in blocks[STRTAB] if c == 1 and ops and isinstance(ops[0], bytes))
    if not blocks[SUMMARY]:
        return None
    names, gv = [], []
    for c, ops in blocks[MODULE]:
        if c in (M_GLOBALVAR, M_FUNCTION, M_ALIAS, M_IFUNC):
            nm = strtab[ops[0]:ops[0] + ops[1]].decode("latin-1")
            names.append(nm)
            if c == M_FUNCTION:   # name, isproto, linkage, visibility, unnamed_addr, dll, comdat, preemption
                f = ops + [0] * 20
                gv.append(("F", nm, f[4], f[5], f[9], f[11], f[13], f[14], f[17]))
            elif c == M_GLOBALVAR:
                f = ops + [0] * 20
                gv.append(("G", nm, f[3] & 1, f[5], f[8], f[9], f[10], f[12], f[13], f[15]))
            else:
                gv.append(("A", nm) + tuple(ops[2:]))
        elif c == M_SOURCE:
            gv.append(("S", tuple(ops)))

    def nm(v):
        return names[v] if v < len(names) else f"#{v}"

    recs, inst, local = [], {}, {}
    for c, ops in blocks[SUMMARY]:
        if c in (FS_PERMODULE, FS_PERMODULE_PROFILE, FS_PERMODULE_RELBF) and len(ops) >= 7:
            vid, flags, ic, fflags, nrefs, ro, wo = ops[:7]
            refs = tuple(nm(v) for v in ops[7:7 + nrefs])
            rest = ops[7 + nrefs:]
            if c == FS_PERMODULE:
                calls = tuple(nm(v) for v in rest)
            else:
                calls = tuple((nm(rest[k]), rest[k + 1]) for k in range(0, len(rest) - 1, 2))
            n = nm(vid)
            inst[n] = ic
            local[n] = (flags & 0xF) in (7, 8)          # internal / private linkage
            recs.append((c, n, flags, fflags, ro, wo, refs, calls))
        elif c == FS_GLOBALVAR_INIT_REFS and len(ops) >= 3:
            recs.append((c, nm(ops[0]), ops[1], ops[2], tuple(nm(v) for v in ops[3:])))
        elif c == FS_ALIAS and len(ops) >= 3:
            recs.append((c, nm(ops[0]), ops[1], nm(ops[2])))
        else:
            recs.append((c, tuple(ops)))
    return (tuple(sorted(gv, key=repr)), tuple(sorted(recs, key=repr))), inst, local


def strtab(data):
    """The module's string table blob (every global name, concatenated)."""
    blocks = walk(data, (STRTAB,))
    return b"".join(ops[0] for c, ops in blocks[STRTAB] if c == 1 and ops and isinstance(ops[0], bytes))


if __name__ == "__main__":
    if len(sys.argv) != 2 or sys.argv[1].startswith("-"):
        sys.exit(__doc__.strip())
    with open(sys.argv[1], "rb") as f:
        sig = signature(f.read())
    if sig is None:
        sys.exit("no summary")
    (gv, recs), inst, local = sig
    for g in gv:
        print("GV", g)
    for r_ in recs:
        n = r_[1] if isinstance(r_[1], str) else ""
        print("FS", r_, "inst", inst.get(n), "local" if local.get(n) else "")
