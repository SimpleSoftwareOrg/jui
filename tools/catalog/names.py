#!/usr/bin/env python3
"""tools/catalog/names.py: the names that a screen document may use, and the check that none of them goes away unseen.

Applications store screens for years, so a component, a property, an enumeration value, a function or an argument that main has once stays,
with its type. catalogs/names.tsv lists them all: catalog, place, type, required or -, values. A place is Text, Text.variant, juiAdd() or
juiAdd(a). The shape inside an object or a list is not listed.

names.py write OUT [BASIC_SCHEMA]    writes the list from catalogs/*/catalog.json and, with the basic catalog of an a2ui checkout, Basic with
                                     tools/catalog/basic_extensions.json and basic_functions.json; without it Basic's lines are kept
names.py check BASE HEAD BREAKS      BASE and HEAD are two such lists. A break: a place is gone, has another type, lost a value, became
                                     required, or is new and required on a component or function that BASE has. Each break needs its line
                                     in BREAKS (catalogs/breaks.tsv): catalog, place, what (gone, type, value, required) and why.
Exit 0: fine; 1: a break that is not listed, or a line of BREAKS without a reason; 2: usage.
"""

import json
import pathlib
import subprocess
import sys

sys.dont_write_bytecode = True
HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
LEDGER = "catalogs/names.tsv"
COLUMNS = 5
REASON_LEAST = 10


def rows_of(tables, basic):
    catalog = "basic" if basic else tables["id"]
    for entry in tables["types"]:
        yield catalog, entry["name"], "component", "-", ""
        yield from property_rows(catalog, entry["properties"], entry["name"] + ".{}")
    for entry in tables["functions"]:
        yield catalog, entry["name"] + "()", entry["returns"], "-", ""
        yield from property_rows(catalog, entry["arguments"], entry["name"] + "({})")


def property_rows(catalog, rows, place):
    for name, kind, values, required in rows:
        yield catalog, place.format(name), kind, "required" if required else "-", ",".join(sorted(values or []))


def read(path):
    lines = [line.split("\t") for line in pathlib.Path(path).read_text().splitlines() if line and not line.startswith("#")]
    bad = next((line for line in lines if len(line) != COLUMNS), None)
    if bad:
        sys.exit(f"names: {path}: not {COLUMNS} columns: {bad}")
    return {(line[0], line[1]): (line[2], line[3], set(line[4].split(",")) - {""}) for line in lines}


def write(out, schema):
    sys.path.insert(0, str(HERE))
    import gen
    lines = []
    if schema:
        document = gen.extend(json.loads(pathlib.Path(schema).read_text()))
        lines += rows_of(gen.catalog_tables(document), True)
    else:
        lines += [line.split("\t") for line in (ROOT / LEDGER).read_text().splitlines() if line.startswith("basic\t")]
    for path in sorted((ROOT / "catalogs").glob("*/catalog.json")):
        layout = subprocess.run([ROOT / "tools/packages/catalog.sh", "json", path], capture_output=True, check=True).stdout
        lines += rows_of(gen.catalog_tables(json.loads(path.read_text()), layout=json.loads(layout)), False)
    head = "# Every name a screen document may use, made by tools/catalog/names.py write. A name stays: see catalogs/breaks.tsv.\n"
    pathlib.Path(out).write_text(head + "".join("\t".join(line) + "\n" for line in lines))


def owner(place):
    return place.split("(")[0] + "()" if "(" in place else place.split(".")[0]


def breaks(base, head):
    for (catalog, place), (kind, required, values) in base.items():
        now = head.get((catalog, place))
        if now is None:
            yield catalog, place, "gone"
            continue
        if now[0] != kind:
            yield catalog, place, "type"
        if values - now[2] and now[0] == kind:
            yield catalog, place, "value"
        if now[1] != "-" and required == "-":
            yield catalog, place, "required"
    for (catalog, place), (_, required, _) in head.items():
        if (catalog, place) not in base and required != "-" and (catalog, owner(place)) in base:
            yield catalog, place, "required"


def intended(path):
    lines = [line.split("\t") for line in pathlib.Path(path).read_text().splitlines() if line and not line.startswith("#")]
    bad = [line for line in lines if len(line) != 4 or len(line[3].strip()) < REASON_LEAST]
    if bad:
        sys.exit(f"names: {path}: a line is catalog, place, what and why (at least {REASON_LEAST} letters): {bad[0]}")
    return {tuple(line[:3]) for line in lines}


def check(base, head, listed):
    known = intended(listed)
    names = read(head)
    found = [row for row in breaks(read(base), names) if row not in known]
    for catalog, place, what in found:
        print(f"names: {catalog} {place}: {what}. Stored screens use it. Keep it, or list the break in catalogs/breaks.tsv with its reason",
              file=sys.stderr)
    if not names or found:
        sys.exit(1)
    print(f"names: {len(names)} names, none lost")


def main():
    arguments = sys.argv[1:]
    if arguments[:1] == ["write"] and len(arguments) in (2, 3):
        write(arguments[1], arguments[2] if len(arguments) == 3 else None)
    elif arguments[:1] == ["check"] and len(arguments) == 4:
        check(*arguments[1:])
    else:
        print(__doc__, file=sys.stderr)
        sys.exit(2)


if __name__ == "__main__":
    main()
