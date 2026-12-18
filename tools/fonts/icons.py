"""Writes icons/src/names.c from tools/fonts/chunks/icons.tsv (tools/fonts/cut.sh) and checks icons/icons.h against it. Arguments: ROOT [--check]."""

import pathlib
import re
import sys

HEAD = """#include "icons/src/internal.h"

const struct icons_name icons_names[icons_count] = {
"""


def rows(root):
    lines = (root / "tools" / "fonts" / "chunks" / "icons.tsv").read_text().splitlines()[1:]
    return [line.split("\t") for line in lines]


def source(found):
    body = "".join(f'    {{"{name}", {len(name)}, {{{", ".join(f"0x{byte:02X}" for byte in chr(int(code, 16)).encode())}}}}},\n'
                   for _, name, _, code in found)
    return HEAD + body + "};\n"


def header_matches(root, found):
    text = (root / "icons" / "icons.h").read_text()
    count = re.search(r"icons_count = (\d+)", text)
    first = re.search(r"icons_first_codepoint = 0x([0-9A-F]+)", text)
    fallback = re.search(r"icons_fallback = (\d+)", text)
    names = [name for _, name, _, _ in found]
    return (count and int(count.group(1)) == len(found) and first and int(first.group(1), 16) == int(found[0][3], 16)
            and fallback and names[int(fallback.group(1))] == "help")


def main():
    root = pathlib.Path(sys.argv[1])
    found = rows(root)
    if not header_matches(root, found):
        print("icons: icons/icons.h does not match tools/fonts/chunks/icons.tsv (count, first codepoint or the help fallback)")
        return 1
    target = root / "icons" / "src" / "names.c"
    wanted = source(found)
    present = target.read_text() if target.exists() else ""
    if "--check" in sys.argv[2:]:
        print("icons: up to date" if present == wanted else "icons: icons/src/names.c differs from tools/fonts/icons.py")
        return 0 if present == wanted else 1
    target.write_text(wanted)
    print(f"icons: {len(found)} names")
    return 0


if __name__ == "__main__":
    sys.exit(main())
