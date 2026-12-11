#!/usr/bin/env python3
"""Keeps in the export table of a Windows DLL only the names of a list, and rewrites the DLL in place.

    hide-pe-exports.py libmonero-c.dll monero_c.symbols

Boost marks templates of Boost.Serialization with __declspec(dllexport) (BOOST_SYMBOL_EXPORT of boost/config/compiler/gcc.hpp, which has no
#ifndef), so the linker exports them from the DLL beside the functions of the C ABI, and a .def file doesn't take them away: it adds to what the
objects export. This shortens the three tables of the export directory, which are where the loader looks for a name, so the code and the names stay
in the file. The import library that the linker made still has the removed names, which only a program that asks for one of them would notice.

It fails when a name of the list is not exported, and when an export has no name, which would be lost.
"""
import array
import struct
import sys


def hide(image, wanted):
    """Rewrites the export directory of image, a bytearray of a PE32+ DLL, and returns how many names it keeps and how many it had."""
    def u16(offset):
        return struct.unpack_from("<H", image, offset)[0]

    def u32(offset):
        return struct.unpack_from("<I", image, offset)[0]

    def put32(offset, value):
        struct.pack_into("<I", image, offset, value)

    pe = u32(0x3C)
    if image[:2] != b"MZ" or image[pe:pe + 4] != b"PE\0\0":
        sys.exit("not a PE file")
    coff = pe + 4
    sections, optional_size = u16(coff + 2), u16(coff + 16)
    optional = coff + 20
    if u16(optional) != 0x20B:
        sys.exit("not a 64 bit image (PE32+)")

    table = optional + optional_size
    layout = []  # (virtual address, size in the file, offset in the file) of each section
    for i in range(sections):
        header = table + 40 * i
        layout.append((u32(header + 12), u32(header + 16), u32(header + 20)))

    def offset_of(rva):
        for address, size, raw in layout:
            if address <= rva < address + size:
                return raw + rva - address
        sys.exit(f"the address {rva:#x} is not in a section")

    export_rva = u32(optional + 112)
    if u32(optional + 108) < 1 or export_rva == 0:
        sys.exit("the image has no export table")
    directory = offset_of(export_rva)
    functions_count, names_count = u32(directory + 20), u32(directory + 24)
    functions = offset_of(u32(directory + 28))
    names = offset_of(u32(directory + 32))
    ordinals = offset_of(u32(directory + 36))
    if functions_count != names_count:
        sys.exit(f"{functions_count} exported functions and {names_count} names: an export without a name would be lost")

    keep = []  # (address of the name, address of the function), in the order of the names, which the loader searches by halves
    found = set()
    for i in range(names_count):
        name_rva = u32(names + 4 * i)
        start = offset_of(name_rva)
        name = bytes(image[start:image.index(b"\0", start)]).decode("ascii")
        if name in wanted:
            found.add(name)
            keep.append((name_rva, u32(functions + 4 * u16(ordinals + 2 * i))))
    missing = sorted(wanted - found)
    if missing:
        sys.exit("not exported by the DLL: " + " ".join(missing))

    for i in range(names_count):
        name_rva, function = keep[i] if i < len(keep) else (0, 0)
        put32(names + 4 * i, name_rva)
        put32(functions + 4 * i, function)
        struct.pack_into("<H", image, ordinals + 2 * i, i if i < len(keep) else 0)
    put32(directory + 20, len(keep))
    put32(directory + 24, len(keep))

    checksum = optional + 64
    if u32(checksum) != 0:
        put32(checksum, pe_checksum(image, checksum))
    return len(keep), names_count


def pe_checksum(image, field):
    """The checksum of a PE file: its 16 bit words added with their carries, with the field of the checksum as zero, plus its length."""
    data = bytearray(image)
    data[field:field + 4] = bytes(4)
    if len(data) % 2:
        data.append(0)
    words = array.array("H", bytes(data))
    if sys.byteorder == "big":
        words.byteswap()
    total = sum(words)
    while total >> 16:
        total = (total & 0xFFFF) + (total >> 16)
    return total + len(image)


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: hide-pe-exports.py library.dll monero_c.symbols")
    path, symbols = sys.argv[1], sys.argv[2]
    with open(symbols, encoding="ascii") as listed:
        wanted = {line.strip() for line in listed if line.strip()}
    with open(path, "rb") as library:
        image = bytearray(library.read())
    kept, total = hide(image, wanted)
    with open(path, "wb") as library:
        library.write(image)
    print(f"{path}: kept {kept} of {total} exports")


if __name__ == "__main__":
    main()
