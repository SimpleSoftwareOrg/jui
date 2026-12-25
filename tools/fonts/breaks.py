"""Writes text/breaks/src/table.c: UAX #14 line break and UAX #29 grapheme classes for the codepoints the font chunks ship
(tools/fonts/chunks/faces.tsv), and the pair table of the line break rules that those classes reach. Arguments: UCD ROOT [--check]."""

import pathlib
import sys

LINE = ["AL", "BK", "CR", "LF", "NL", "SP", "ZW", "ZWJ", "CM", "WJ", "GL", "OP", "CL", "CP", "QU", "EX", "IS", "SY", "NU", "PR",
        "PO", "BA", "BB", "HY", "IN", "B2", "NS"]
AS_LETTER = {"AI", "XX", "SA", "ID", "EB", "EM", "CJ", "H2", "H3", "JL", "JV", "JT", "RI", "CB", "HL", "AK", "AP", "AS", "VF", "VI"}
CLUSTER = ["Other", "CR", "LF", "Control", "Extend"]
AS_EXTEND = {"ZWJ", "SpacingMark", "Prepend"}
CONTROLS = ["U+0009-000D", "U+0085", "U+00AD", "U+2028-2029", "U+0300-036F", "U+200B-200D", "U+2060", "U+20D0-20F0", "U+FE00-FE0F", "U+FEFF",
            "U+1F3FB-1F3FF", "U+E0020-E007F", "U+E0100-E01EF"]
PROHIBITED, INDIRECT, DIRECT = 0, 1, 2
HARD = {"BK", "CR", "LF", "NL"}
CLOSING = {"CL", "CP", "EX", "IS", "SY", "WJ"}
LETTERS = {"AL"}
NUMERIC_AFTER = {"NU", "SY", "IS", "CL", "CP", "PO", "PR"}


def parse(path):
    found = {}
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#")[0].strip()
        if line:
            span, value = (part.strip() for part in line.split(";"))
            first, _, last = span.partition("..")
            for point in range(int(first, 16), int(last or first, 16) + 1):
                found[point] = value
    return found


def shipped(faces):
    points = set()
    rows = faces.read_text(encoding="utf-8").splitlines()[1:]
    for item in [span for row in rows for span in row.split("\t")[4].split(",")] + CONTROLS:
        first, _, last = item[2:].partition("-")
        points.update(range(int(first, 16), int(last or first, 16) + 1))
    return sorted(points)


def line_class(value):
    resolved = "AL" if value in AS_LETTER else value
    if resolved not in LINE:
        raise SystemExit(f"breaks: line break class {value} has no rule here")
    return resolved


def cluster_class(value):
    resolved = "Extend" if value in AS_EXTEND else value
    return resolved if resolved in CLUSTER else "Other"


def action(before, after):
    if before in HARD or before == "ZW":
        return DIRECT
    if after in HARD or after == "ZW" or after in CLOSING or before == "OP" or (before, after) in {("QU", "OP"), ("B2", "B2")}:
        return PROHIBITED
    if before == "SP":
        return DIRECT
    if after == "GL":
        return DIRECT if before in {"BA", "HY"} else INDIRECT
    if before in {"GL", "WJ", "BB", "QU", "ZWJ"} or after in {"BA", "HY", "IN", "NS", "QU"}:
        return INDIRECT
    return INDIRECT if alphanumeric(before, after) else DIRECT


def alphanumeric(before, after):
    pairs = {("AL", "NU"), ("NU", "AL"), ("PR", "AL"), ("PO", "AL"), ("AL", "PR"), ("AL", "PO"), ("IS", "AL"), ("AL", "OP"),
             ("NU", "OP"), ("CP", "AL"), ("CP", "NU"), ("PR", "NU"), ("PO", "NU"), ("OP", "NU"), ("HY", "NU"), ("PR", "OP"),
             ("PO", "OP"), ("IS", "NU"), ("SY", "NU")}
    return (before, after) in pairs or (before in LETTERS and after in LETTERS) or (before == "NU" and after in NUMERIC_AFTER)


def ranges(points, line, cluster):
    rows, previous = [], None
    for point in points:
        key = (line_class(line.get(point, "XX")), cluster_class(cluster.get(point, "Other")))
        gap = previous is not None and point != previous[0] + 1
        if gap and previous[1] != ("AL", "Other"):
            rows.append((previous[0] + 1, ("AL", "Other")))
        if not rows or rows[-1][1] != key:
            rows.append((point, key))
        previous = (point, key)
    rows.append((points[-1] + 1, ("AL", "Other")))
    return rows


def source(rows):
    lines = [
        '#include "internal.h"',
        "",
        "#define BREAKS_RANGE(code, line, cluster) ((uint32_t)(code) | ((uint32_t)(line) << breaks_line_shift) | ((uint32_t)(cluster) << breaks_cluster_shift))",
        "",
        "const uint32_t breaks_ranges[] = {",
    ]
    for first, (line, cluster) in rows:
        lines.append(f"    BREAKS_RANGE(0x{first:04X}, breaks_line_{line.lower()}, breaks_cluster_{cluster.lower()}),")
    lines += ["};", "", f"const uint32_t breaks_range_count = {len(rows)};", "",
              "const uint64_t breaks_pairs[breaks_line_count] = {"]
    for before in LINE:
        packed = 0
        for index, after in enumerate(LINE):
            packed |= action(before, after) << (index * 2)
        lines.append(f"    0x{packed:014x}ULL,")
    lines += ["};", ""]
    return "\n".join(lines)


def main():
    ucd, root = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    line, cluster = parse(ucd / "LineBreak.txt"), parse(ucd / "GraphemeBreakProperty.txt")
    text = source(ranges(shipped(root / "tools" / "fonts" / "chunks" / "faces.tsv"), line, cluster))
    target = root / "text" / "breaks" / "src" / "table.c"
    if "--check" in sys.argv[3:]:
        same = target.is_file() and target.read_text(encoding="utf-8") == text
        print("breaks: up to date" if same else "breaks: text/breaks/src/table.c differs from tools/fonts/breaks.py")
        return 0 if same else 1
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(text, encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
