"""tools/records/gen_xid.py OUT: writes OUT (protocol/src/xid_table.c), the Unicode identifier classes the formatString parser needs.

Every code point from U+0080 up is in one of three classes, as Python's str.isidentifier sees it (UAX #31 XID_Start and XID_Continue,
the reference parser's rule): 2 starts and continues an identifier, 1 only continues one, 0 neither. The table lists the runs of class 1
and 2 as two arrays: xid_starts holds each run's first code point shifted left by one with the class bit (1 for class 2), xid_lengths
the run's length less one. The Unicode version is that of the Python that runs this script.
"""
import sys
import unicodedata

PER_LINE = 10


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
    for point in range(0x80, 0x110000):
        kind = code_class(point)
        if kind != previous:
            if previous:
                found.append((start, point - 1, previous))
            start = point
            previous = kind
    if previous:
        found.append((start, 0x10FFFF, previous))
    return found


def rows(values, width):
    for i in range(0, len(values), PER_LINE):
        yield "    " + " ".join(f"0x{value:0{width}x}," for value in values[i:i + PER_LINE])


def main():
    found = runs()
    starts = [(start << 1) | (1 if kind == 2 else 0) for start, _, kind in found]
    lengths = [end - start for start, end, _ in found]
    lines = [f"#include \"protocol/src/internal.h\"", "",
             f"const uint32_t xid_count = {len(found)};", "",
             "const uint32_t xid_starts[] = {", *rows(starts, 6), "};", "",
             "const uint16_t xid_lengths[] = {", *rows(lengths, 4), "};", ""]
    with open(sys.argv[1], "w", encoding="utf-8") as out:
        out.write("\n".join(lines))
    print(f"gen_xid: {len(found)} runs, Unicode {unicodedata.unidata_version}")


main()
