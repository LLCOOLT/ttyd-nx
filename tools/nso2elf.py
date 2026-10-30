#!/usr/bin/env python3
"""Turn an unpacked ExeFS `main` (NSO) into an ELF file that the other tools can read.

  nso2elf.py <main> <main.elf>
"""
import struct
import sys


def lz4_block_decompress(src, out_size):
    dst = bytearray()
    i, n = 0, len(src)
    while i < n:
        token = src[i]
        i += 1
        lit = token >> 4
        if lit == 15:
            while True:
                b = src[i]
                i += 1
                lit += b
                if b != 255:
                    break
        dst += src[i:i + lit]
        i += lit
        if i >= n:
            break
        off = src[i] | (src[i + 1] << 8)
        i += 2
        ml = token & 15
        if ml == 15:
            while True:
                b = src[i]
                i += 1
                ml += b
                if b != 255:
                    break
        ml += 4
        start = len(dst) - off
        if off >= ml:
            dst += dst[start:start + ml]
        else:
            pat = bytes(dst[start:start + off])
            dst += (pat * (ml // off + 1))[:ml]
    if len(dst) != out_size:
        raise ValueError(f"LZ4 size mismatch {len(dst)} != {out_size}")
    return bytes(dst)


def nso_load(data):
    if data[:4] != b"NSO0":
        raise ValueError("not an NSO")
    flags = struct.unpack_from("<I", data, 0xC)[0]
    segs = []
    for i, base in enumerate((0x10, 0x20, 0x30)):
        foff, moff, size = struct.unpack_from("<III", data, base)
        fsize = struct.unpack_from("<I", data, 0x60 + i * 4)[0]
        raw = data[foff:foff + fsize]
        if flags & (1 << i):
            raw = lz4_block_decompress(raw, size)
        segs.append((moff, size, raw))
    bss = struct.unpack_from("<I", data, 0x3C)[0]
    module_id = data[0x40:0x60]
    image = bytearray(segs[2][0] + segs[2][1])
    for moff, size, raw in segs:
        image[moff:moff + size] = raw
    return {"segs": [(m, s) for m, s, _ in segs], "bss": bss, "image": bytes(image), "module_id": module_id}


DT = {"NULL": 0, "STRTAB": 5, "SYMTAB": 6, "RELA": 7, "RELASZ": 8, "STRSZ": 10, "SYMENT": 11,
      "JMPREL": 23, "PLTRELSZ": 2, "GNU_HASH": 0x6ffffef5, "HASH": 4, "INIT_ARRAY": 25,
      "INIT_ARRAYSZ": 27, "FINI_ARRAY": 26, "FINI_ARRAYSZ": 28}


def mod0_info(image):
    mod_off = struct.unpack_from("<I", image, 4)[0]
    if image[mod_off:mod_off + 4] != b"MOD0":
        return None
    dyn, bss_s, bss_e, eh_s, eh_e, modobj = struct.unpack_from("<iiiiii", image, mod_off + 4)
    info = {"mod0": mod_off, "dynamic": mod_off + dyn, "bss_start": mod_off + bss_s, "bss_end": mod_off + bss_e,
            "eh_frame_hdr": mod_off + eh_s, "eh_frame_hdr_end": mod_off + eh_e, "dt": {}}
    p = info["dynamic"]
    while p + 16 <= len(image):
        tag, val = struct.unpack_from("<qQ", image, p)
        if tag == 0:
            break
        info["dt"].setdefault(tag, val)
        p += 16
    info["dynamic_end"] = p + 16
    return info


def nso_to_elf(nso_bytes):
    """Build an ELF64 with PT_LOADs, PT_DYNAMIC and basic section headers (base 0)."""
    nso = nso_load(nso_bytes)
    image = nso["image"]
    (tm, ts), (rm, rs), (dm, ds) = nso["segs"]
    mod = mod0_info(image)
    bss_end = dm + ds + nso["bss"]
    if mod:
        bss_end = max(bss_end, mod["bss_end"])

    shstr = bytearray(b"\0")

    def sname(s):
        o = len(shstr)
        shstr.extend(s.encode() + b"\0")
        return o

    PHOFF = 0x40
    phdrs = []
    page = 0x1000
    data_off = (PHOFF + 56 * 5 + page - 1) & ~(page - 1)
    # file layout: image placed at data_off (vaddr 0 -> file data_off)
    for (m, s, fl) in ((tm, ts, 5), (rm, rs, 4), (dm, ds, 6)):
        memsz = s if fl != 6 else bss_end - dm
        phdrs.append((1, fl, data_off + m, m, m, s, memsz, page))
    if mod:
        dsz = mod["dynamic_end"] - mod["dynamic"]
        phdrs.append((2, 6, data_off + mod["dynamic"], mod["dynamic"], mod["dynamic"], dsz, dsz, 8))
        eh = mod["eh_frame_hdr"]
        ehs = mod["eh_frame_hdr_end"] - eh
        if ehs > 0:
            phdrs.append((0x6474E550, 4, data_off + eh, eh, eh, ehs, ehs, 4))

    shdrs = [(0, 0, 0, 0, 0, 0, 0, 0, 0, 0)]  # name,type,flags,addr,off,size,link,info,align,entsize

    def add_sec(name, typ, flags, addr, size, link=0, info=0, align=1, entsize=0, nobits=False):
        shdrs.append((sname(name), typ, flags, addr, 0 if nobits else data_off + addr, size, link, info, align, entsize))
        return len(shdrs) - 1

    add_sec(".text", 1, 6, tm, ts, align=0x1000)
    add_sec(".rodata", 1, 2, rm, rs, align=0x1000)
    add_sec(".data", 1, 3, dm, ds, align=0x1000)
    if bss_end > dm + ds:
        add_sec(".bss", 8, 3, dm + ds, bss_end - (dm + ds), align=0x10, nobits=True)
    if mod:
        dt = mod["dt"]
        dynstr = None
        if DT["STRTAB"] in dt:
            dynstr = add_sec(".dynstr", 3, 2, dt[DT["STRTAB"]], dt.get(DT["STRSZ"], 0))
        if DT["SYMTAB"] in dt and dynstr:
            # symtab size: from hash nchain if present, else up to strtab
            symtab = dt[DT["SYMTAB"]]
            size = None
            if DT["HASH"] in dt:
                nchain = struct.unpack_from("<I", image, dt[DT["HASH"]] + 4)[0]
                size = nchain * 24
            if size is None:
                size = dt[DT["STRTAB"]] - symtab if dt[DT["STRTAB"]] > symtab else 0
            add_sec(".dynsym", 11, 2, symtab, size, link=dynstr, info=1, align=8, entsize=24)
        if DT["RELA"] in dt:
            add_sec(".rela.dyn", 4, 2, dt[DT["RELA"]], dt.get(DT["RELASZ"], 0), align=8, entsize=24)
        if DT["JMPREL"] in dt:
            add_sec(".rela.plt", 4, 2, dt[DT["JMPREL"]], dt.get(DT["PLTRELSZ"], 0), align=8, entsize=24)
        add_sec(".dynamic", 6, 3, mod["dynamic"], mod["dynamic_end"] - mod["dynamic"], link=dynstr or 0, align=8, entsize=16)
        if mod["eh_frame_hdr_end"] > mod["eh_frame_hdr"]:
            add_sec(".eh_frame_hdr", 1, 2, mod["eh_frame_hdr"], mod["eh_frame_hdr_end"] - mod["eh_frame_hdr"], align=4)
    shstrndx = add_sec(".shstrtab", 3, 0, 0, 0)

    body = bytearray(data_off) + image
    shstr_off = len(body)
    body += shstr
    while len(body) % 8:
        body += b"\0"
    shoff = len(body)
    out_sh = bytearray()
    for i, (nm, typ, flg, addr, off, size, link, info, align, ent) in enumerate(shdrs):
        if i == shstrndx:
            off, size = shstr_off, len(shstr)
        out_sh += struct.pack("<IIQQQQIIQQ", nm, typ, flg, addr, off, size, link, info, align, ent)
    body += out_sh

    ident = b"\x7fELF" + bytes([2, 1, 1, 0]) + bytes(8)
    ehdr = ident + struct.pack("<HHIQQQIHHHHHH", 3, 183, 1, 0, PHOFF, shoff, 0, 64, 56, len(phdrs), 64,
                               len(shdrs), shstrndx)
    body[0:64] = ehdr
    p = PHOFF
    for (typ, fl, off, va, pa, fs, ms, al) in phdrs:
        body[p:p + 56] = struct.pack("<IIQQQQQQ", typ, fl, off, va, pa, fs, ms, al)
        p += 56
    return bytes(body), nso


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__.strip())
    with open(sys.argv[1], "rb") as f:
        elf, _ = nso_to_elf(f.read())
    with open(sys.argv[2], "wb") as f:
        f.write(elf)
