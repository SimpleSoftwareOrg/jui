"""Budget numbers of the shipped fonts (tools/budget fragment): brotli bytes of Latin + Cyrillic per family and weight, and of the icon
font, measured on the files in CHUNKS. Arguments: CHUNKS OUTPUT. The family and weight of each chunk come from CHUNKS/faces.tsv."""

import json
import pathlib
import sys

import brotli

PAIR = ("latin", "cyrillic")


def compressed(path):
    return len(brotli.compress(path.read_bytes(), quality=11))


def main():
    chunks, output = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2])
    rows = [line.split("\t") for line in (chunks / "faces.tsv").read_text().splitlines()[1:]]
    numbers = {"target": "fonts"}
    for chunk, family, weight, script, *_ in rows:
        if script in PAIR:
            key = f"{family.replace('-', '_')}_{weight}_latin_cyrillic_br_bytes"
            numbers[key] = numbers.get(key, 0) + compressed(chunks / chunk)
    icons = sorted(chunks.glob("icons-material-*.ttf"))
    if len(icons) != 1:
        print("measure: expected one icons-material-*.ttf", file=sys.stderr)
        return 1
    numbers["icons_br_bytes"] = compressed(icons[0])
    output.write_text(json.dumps(numbers, indent=2, sort_keys=True) + "\n")
    print(json.dumps(numbers, sort_keys=True))
    return 0


if __name__ == "__main__":
    sys.exit(main())
