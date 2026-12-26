#!/usr/bin/env python3
"""Print a deterministic map of JUI catalogs and packages in at most 5 KiB."""
import csv
import json
import re
import sys
from pathlib import Path

LIMIT_BYTES = 5 * 1024
SKIP_PROPS = frozenset({"component", "weight"})
COMPONENT_DESC_MAX = 56
PACKAGE_DESC_MAX = 64


def one_line(text: str) -> str:
    return " ".join(text.split())


def first_sentence(text: str) -> str:
    cleaned = one_line(text)
    if not cleaned:
        return ""
    match = re.match(r"(.+?[.!?])(?:\s|$)", cleaned)
    return match.group(1) if match else cleaned


def shorten(text: str, max_len: int) -> str:
    sentence = first_sentence(text)
    if len(sentence) <= max_len:
        return sentence
    cut = sentence[: max_len - 3].rsplit(" ", 1)[0].rstrip(",;:")
    return (cut or sentence[: max_len - 3]) + "..."


def component_properties(spec: dict) -> list[str]:
    names: list[str] = []
    sources = [spec.get("properties", {})]
    for block in spec.get("allOf", []):
        if isinstance(block, dict):
            sources.append(block.get("properties", {}))
    for source in sources:
        for prop in source:
            if prop not in SKIP_PROPS and prop not in names:
                names.append(prop)
    return names


def c_array_body(source: str, name: str) -> str:
    start = source.index(f"{name}[] = {{")
    open_idx = source.index("{", start)
    depth = 0
    for at in range(open_idx, len(source)):
        if source[at] == "{":
            depth += 1
        elif source[at] == "}":
            depth -= 1
            if depth == 0:
                return source[open_idx + 1 : at]
    raise ValueError(f"basic.c: {name} is not closed")


def c_rows(body: str) -> list[list[str]]:
    return [
        [field.strip() for field in match.group(1).split(",")]
        for match in re.finditer(r"\{([^{}]*)\}", body)
    ]


def c_strings(source: str) -> bytes:
    start = source.index("_strings[] =")
    end = source.index(";", start)
    pieces = re.findall(r'"((?:[^"\\]|\\.)*)"', source[start:end])
    text = "".join(pieces).replace("\\000", "\0")
    text = re.sub(r'\\(["\\])', r"\1", text)
    return text.encode("latin1")


def c_text_at(blob: bytes, offset: int) -> str:
    end = blob.find(b"\0", offset)
    return blob[offset : len(blob) if end < 0 else end].decode("utf-8")


def read_basic_entries(root: Path) -> list[tuple[str, str]]:
    basic_path = root / "protocol" / "catalogs" / "basic.c"
    if not basic_path.exists():
        return []
    source = basic_path.read_text(encoding="utf-8")
    blob = c_strings(source)
    props = [
        c_text_at(blob, int(row[0]))
        for row in c_rows(c_array_body(source, "protocol_catalog_basic_properties"))
    ]
    entries: list[tuple[str, str]] = []
    for row in c_rows(c_array_body(source, "protocol_catalog_basic_types")):
        name = c_text_at(blob, int(row[0]))
        first = int(row[2])
        count = int(row[3])
        members: list[str] = []
        for prop in props[first : first + count]:
            if prop not in SKIP_PROPS and prop not in members:
                members.append(prop)
        entries.append(("component", f"basic.{name}  {','.join(members)}"))
    return entries


def package_path(root: Path, pkg: str) -> str:
    if (root / "packages" / pkg).exists():
        return f"packages/{pkg}"
    return f"catalogs/{pkg}"


def read_entries(root: Path) -> list[tuple[str, str]]:
    entries: list[tuple[str, str]] = read_basic_entries(root)
    for catalog_path in sorted((root / "catalogs").glob("*/catalog.json")):
        pkg = catalog_path.parent.name
        data = json.loads(catalog_path.read_text(encoding="utf-8"))
        for name, spec in data.get("components", {}).items():
            desc = shorten(spec.get("description", ""), COMPONENT_DESC_MAX)
            prop_text = ",".join(component_properties(spec))
            if desc and prop_text:
                body = f"{desc} ({prop_text})"
            elif desc:
                body = desc
            else:
                body = prop_text
            entries.append(("component", f"{pkg}.{name}  {body}"))
    windows_path = root / "catalogs" / "windows.tsv"
    with windows_path.open(encoding="utf-8", newline="") as handle:
        for row in csv.DictReader(handle, delimiter="\t"):
            pkg = row["name"]
            desc = package_description(root, pkg)
            entries.append(("package", f"{package_path(root, pkg)}  {desc}"))
    return entries


def package_description(root: Path, pkg: str) -> str:
    catalog_path = root / "catalogs" / pkg / "catalog.json"
    if catalog_path.exists():
        data = json.loads(catalog_path.read_text(encoding="utf-8"))
        return shorten(data.get("description", ""), PACKAGE_DESC_MAX)
    buck_path = root / "catalogs" / pkg / "BUCK"
    if buck_path.exists():
        for raw in buck_path.read_text(encoding="utf-8").splitlines():
            stripped = raw.strip()
            if stripped.startswith("#"):
                return shorten(stripped.lstrip("#").strip(), PACKAGE_DESC_MAX)
    return ""


def format_omitted(omitted_components: int, omitted_packages: int) -> str:
    parts: list[str] = []
    if omitted_components:
        word = "component" if omitted_components == 1 else "components"
        parts.append(f"{omitted_components} {word}")
    if omitted_packages:
        word = "package" if omitted_packages == 1 else "packages"
        parts.append(f"{omitted_packages} {word}")
    return f"...  {' and '.join(parts)} left out.\n"


def pack_entries(entries: list[tuple[str, str]], limit: int = LIMIT_BYTES) -> str:
    total_components = sum(1 for kind, _ in entries if kind == "component")
    total_packages = sum(1 for kind, _ in entries if kind == "package")
    chosen: list[str] = []
    used = 0
    shown_components = 0
    shown_packages = 0
    for kind, line in entries:
        line_with_nl = line + "\n"
        line_bytes = len(line_with_nl.encode("utf-8"))
        next_components = shown_components + (1 if kind == "component" else 0)
        next_packages = shown_packages + (1 if kind == "package" else 0)
        rem_components = total_components - next_components
        rem_packages = total_packages - next_packages
        footer_bytes = (
            len(format_omitted(rem_components, rem_packages).encode("utf-8"))
            if (rem_components or rem_packages)
            else 0
        )
        if used + line_bytes + footer_bytes > limit:
            break
        chosen.append(line_with_nl)
        used += line_bytes
        shown_components = next_components
        shown_packages = next_packages
    omitted_components = total_components - shown_components
    omitted_packages = total_packages - shown_packages
    if omitted_components or omitted_packages:
        chosen.append(format_omitted(omitted_components, omitted_packages))
    return "".join(chosen)


def build_index(root: Path, limit: int = LIMIT_BYTES) -> str:
    return pack_entries(read_entries(root), limit=limit)


def main(argv: list[str]) -> int:
    if len(argv) > 2:
        sys.stderr.write("usage: python3 -I tools/agent_index [root]\n")
        return 2
    root = Path(argv[1]) if len(argv) == 2 else Path(__file__).resolve().parents[2]
    output = build_index(root)
    sys.stdout.buffer.write(output.encode("utf-8"))
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv))
