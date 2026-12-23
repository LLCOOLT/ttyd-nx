#!/usr/bin/env python3
"""List function bounds in an NX ELF from its .eh_frame FDEs.

Usage: funcindex.py <main.elf> <out.csv>
Writes Address,Size (addresses relative to the module base).
"""
import struct
import sys

from elftools.elf.elffile import ELFFile


def uleb(b, i):
    r = s = 0
    while True:
        x = b[i]
        i += 1
        r |= (x & 0x7F) << s
        s += 7
        if not x & 0x80:
            return r, i


def read_ptr(b, i, enc, here):
    fmt = enc & 0x0F
    if fmt == 0x0B:      # sdata4
        v, n = struct.unpack_from("<i", b, i)[0], 4
    elif fmt == 0x03:    # udata4
        v, n = struct.unpack_from("<I", b, i)[0], 4
    elif fmt in (0x04, 0x0C, 0x00):  # (s|u)data8 / absptr
        v, n = struct.unpack_from("<q" if fmt == 0x0C else "<Q", b, i)[0], 8
    else:
        raise NotImplementedError(f"pointer encoding {enc:#x}")
    if (enc & 0x70) == 0x10:  # pcrel
        v += here
    return v, i + n


def functions(elf_path):
    f = open(elf_path, "rb")
    e = ELFFile(f)
    seg = next(p for p in e.iter_segments() if p["p_type"] == "PT_GNU_EH_FRAME")
    f.seek(seg["p_offset"])
    hdr = f.read(seg["p_filesz"])
    eh_ptr, _ = read_ptr(hdr, 4, hdr[1], seg["p_vaddr"] + 4)

    def vread(addr, size):
        for p in e.iter_segments():
            if p["p_type"] == "PT_LOAD" and p["p_vaddr"] <= addr < p["p_vaddr"] + p["p_filesz"]:
                f.seek(p["p_offset"] + addr - p["p_vaddr"])
                return f.read(min(size, p["p_vaddr"] + p["p_filesz"] - addr))
        raise ValueError(hex(addr))

    data = vread(eh_ptr, 0x1000000)
    cie_enc = {}
    out = []
    i = 0
    while i + 4 <= len(data):
        length = struct.unpack_from("<I", data, i)[0]
        if length == 0:
            break
        start = i + 4
        cie_id = struct.unpack_from("<I", data, start)[0]
        if cie_id == 0:  # CIE
            j = start + 5
            aug_end = data.index(b"\0", j)
            aug = data[j:aug_end].decode()
            j = aug_end + 1
            _, j = uleb(data, j)          # code align
            _, j = uleb(data, j)          # data align (sleb, value unused)
            j += 1                        # return register
            enc = 0
            if aug.startswith("z"):
                _, j = uleb(data, j)
                for c in aug[1:]:
                    if c == "R":
                        enc = data[j]
                        j += 1
                    elif c == "P":
                        penc = data[j]
                        j += 1
                        _, j = read_ptr(data, j, penc, eh_ptr + j)
                    elif c == "L":
                        j += 1
            cie_enc[i] = enc
        else:
            cie_off = start - cie_id
            enc = cie_enc[cie_off]
            j = start + 4
            pc, j = read_ptr(data, j, enc, eh_ptr + j)
            rng, j = read_ptr(data, j, enc & 0x0F, 0)
            out.append((pc, rng))
        i = start + length
    return sorted(set(out))


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__.strip())
    funcs = functions(sys.argv[1])
    with open(sys.argv[2], "w") as o:
        o.write("Address,Size\n")
        for a, s in funcs:
            o.write(f"0x{a:08x},{s}\n")
    total = sum(s for _, s in funcs)
    print(f"{len(funcs)} functions, {total:#x} bytes covered")


if __name__ == "__main__":
    main()
