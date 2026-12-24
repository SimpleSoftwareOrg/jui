"""tools/records/gen_xid.py OUT: writes OUT (protocol/src/xid_table.c), the Unicode identifier classes the formatString parser needs.

Every code point from U+0080 up is in one of three classes, as Python's str.isidentifier sees it (UAX #31 XID_Start and XID_Continue,
the reference parser's rule): 2 starts and continues an identifier, 1 only continues one, 0 neither. The table lists the runs of class 1
and 2 in order, each as two numbers: how far it starts after the end of the run before it (the first after U+007F), shifted left by one with
the class bit (1 for class 2), and its length less one. A number is written in groups of seven bits, the lowest first, one group to a byte, the
top bit set in every byte but its last. The Unicode version is that of the Python that runs this script.
"""
import sys
import unicodedata

PER_LINE = 20
FIRST = 0x80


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


def groups(number):
    while number > 0x7F:
        yield number & 0x7F | 0x80
        number >>= 7
    yield number


def steps(found):
    after = FIRST
    for start, end, kind in found:
        yield from groups((start - after) << 1 | (1 if kind == 2 else 0))
        yield from groups(end - start)
        after = end + 1


def rows(values):
    for i in range(0, len(values), PER_LINE):
        yield "    " + " ".join(f"0x{value:02x}," for value in values[i:i + PER_LINE])


def main():
    found = runs()
    packed = list(steps(found))
    lines = ["#include \"protocol/src/internal.h\"", "",
             f"const uint32_t xid_size = {len(packed)};", "",
             "const uint8_t xid_steps[] = {", *rows(packed), "};", ""]
    with open(sys.argv[1], "w", encoding="utf-8") as out:
        out.write("\n".join(lines))
    print(f"gen_xid: {len(found)} runs, {len(packed)} bytes, Unicode {unicodedata.unidata_version}")


main()
