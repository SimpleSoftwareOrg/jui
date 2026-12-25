"""tools/records/gen_xid.py OUT: writes OUT (protocol/src/xid_table.c), the Unicode identifier classes the formatString parser needs.

Every code point from U+0080 up is in one of three classes, as Python's str.isidentifier sees it (UAX #31 XID_Start and XID_Continue,
the reference parser's rule): 2 starts and continues an identifier, 1 only continues one, 0 neither. The table lists the runs of class 1
and 2 in order as a bit stream, least significant bit of each byte first. Each run stores a class bit (1 for class 2), the gap from the
end of the run before it (the first after U+007F) as order-1 Exp-Golomb, and its length less one as order-2 Exp-Golomb. The Unicode version
is that of the Python that runs this script.
"""
import sys
import unicodedata

PER_LINE = 20
FIRST = 0x80
GAP_ORDER = 1
LEN_ORDER = 2


def code_class(point):
    if 0xD800 <= point <= 0xDFFF:
        return 0
    char = chr(point)
    if char.isidentifier():
        return 2
    return 1 if ("a" + char).isidentifier() else 0


def runs():
    found = []
    previous = 0
    start = 0
    for point in range(FIRST, 0x110000):
        kind = code_class(point)
        if kind != previous:
            if previous:
                found.append((start, point - 1, previous))
            start = point
            previous = kind
    if previous:
        found.append((start, 0x10FFFF, previous))
    return found


def golomb(bits, value, order):
    code = (value >> order) + 1
    width = code.bit_length() - 1
    bits.extend([0] * width)
    bits.append(1)
    remainder = code - (1 << width)
    for shift in range(width - 1, -1, -1):
        bits.append((remainder >> shift) & 1)
    for shift in range(order - 1, -1, -1):
        bits.append((value >> shift) & 1)


def steps(found):
    bits = []
    after = FIRST
    for start, end, kind in found:
        bits.append(1 if kind == 2 else 0)
        golomb(bits, start - after, GAP_ORDER)
        golomb(bits, end - start, LEN_ORDER)
        after = end + 1
    packed = bytearray((len(bits) + 7) // 8)
    for index, bit in enumerate(bits):
        packed[index // 8] |= bit << (index % 8)
    return bytes(packed)


def rows(values):
    for i in range(0, len(values), PER_LINE):
        yield "    " + " ".join(f"0x{value:02x}," for value in values[i:i + PER_LINE])


def main():
    found = runs()
    packed = steps(found)
    lines = ["#include \"protocol/src/internal.h\"", "",
             f"const uint32_t xid_runs = {len(found)};", "",
             "const uint8_t xid_steps[] = {", *rows(packed), "};", ""]
    with open(sys.argv[1], "w", encoding="utf-8") as out:
        out.write("\n".join(lines))
    print(f"gen_xid: {len(found)} runs, {len(packed)} bytes, Unicode {unicodedata.unidata_version}")


main()
