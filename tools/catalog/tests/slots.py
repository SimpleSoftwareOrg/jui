"""tools/catalog/tests/slots.py GEN SCHEMA LAYOUT HEADER PREFIX: the property slots tools/catalog/gen.py (GEN) gives the package
catalog SCHEMA with LAYOUT (tools/packages/catalog.sh json SCHEMA) are those of the package's C header HEADER
(packages/<name>/src/catalog.h, names under PREFIX), `weight` is 7 and every other property has none. Prints each difference.
Run with python3 -I. Exit 0: the same; 1: a difference.
"""

import importlib.util
import json
import pathlib
import re
import sys


def snake(name):
    return re.sub(r"([a-z0-9])([A-Z])", r"\1_\2", name).lower()


def main():
    gen_path, schema, layout, header, prefix = sys.argv[1:6]
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("catalog_gen", gen_path)
    gen = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(gen)
    layout = json.loads(pathlib.Path(layout).read_text())
    tables = gen.catalog_tables(json.loads(pathlib.Path(schema).read_bytes()), layout=layout)
    lines = set(line.strip() for line in pathlib.Path(header).read_text().splitlines())
    listed = sum(1 for component in layout["components"] for entry in component["properties"] if entry["name"] != "weight")
    problems, found = [], 0
    for entry in tables["types"]:
        for (name, _, _, _), slot in zip(entry["properties"], entry["slots"]):
            if name == "weight" or slot == gen.SLOT_NONE:
                problems += [] if slot == (gen.WEIGHT_SLOT if name == "weight" else gen.SLOT_NONE) else [f"{entry['name']}.{name} has slot {slot}"]
                continue
            found += 1
            line = f"{prefix}_{snake(entry['name'])}_{snake(name)} = {slot},"
            problems += [] if line in lines else [f"{entry['name']}.{name}: slot {slot} is not in {header}"]
    problems += [] if found == listed else [f"{found} slotted properties, the layout has {listed}"]
    for problem in problems:
        print(f"slots: {problem}", file=sys.stderr)
    sys.exit(1 if problems else 0)


if __name__ == "__main__":
    main()
