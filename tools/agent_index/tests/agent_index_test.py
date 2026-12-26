#!/usr/bin/env python3
"""Tests for tools/agent_index."""
import csv
import json
import os
import re
import runpy
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
TOOL = ROOT / "tools" / "agent_index"
LIMIT_BYTES = 5 * 1024
OMITTED_RE = re.compile(
    r"^\.\.\.  (?:(\d+) components?)?(?: and )?(?:(\d+) packages?)? left out\.$"
)


def run_tool(target: Path, env: dict[str, str] | None = None) -> bytes:
    proc = subprocess.run(
        [sys.executable, "-I", str(TOOL), str(target)],
        capture_output=True,
        check=True,
        env=env,
    )
    return proc.stdout


def parse_counts(output: str) -> tuple[set[str], set[str], int, int]:
    lines = output.splitlines()
    omitted_components = 0
    omitted_packages = 0
    if lines and lines[-1].startswith("...  "):
        match = OMITTED_RE.match(lines[-1])
        if not match:
            raise AssertionError(f"bad omitted footer: {lines[-1]!r}")
        omitted_components = int(match.group(1) or 0)
        omitted_packages = int(match.group(2) or 0)
        lines = lines[:-1]
    named_components: set[str] = set()
    named_packages: set[str] = set()
    for line in lines:
        key = line.split("  ", 1)[0]
        if key.startswith(("packages/", "catalogs/")):
            named_packages.add(key.split("/", 1)[1])
        else:
            named_components.add(key)
    return named_components, named_packages, omitted_components, omitted_packages


def expected_basic_catalog(root: Path) -> dict[str, list[str]]:
    basic_path = root / "protocol" / "catalogs" / "basic.c"
    if not basic_path.exists():
        return {}
    source = basic_path.read_text(encoding="utf-8")

    def array_body(name: str) -> str:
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
        raise AssertionError(f"basic.c: {name} is not closed")

    def rows(body: str) -> list[list[str]]:
        return [
            [field.strip() for field in match.group(1).split(",")]
            for match in re.finditer(r"\{([^{}]*)\}", body)
        ]

    start = source.index("_strings[] =")
    end = source.index(";", start)
    pieces = re.findall(r'"((?:[^"\\]|\\.)*)"', source[start:end])
    blob = re.sub(r'\\(["\\])', r"\1", "".join(pieces).replace("\\000", "\0")).encode("latin1")

    def text_at(offset: int) -> str:
        nul = blob.find(b"\0", offset)
        return blob[offset : len(blob) if nul < 0 else nul].decode("utf-8")

    prop_names = [text_at(int(row[0])) for row in rows(array_body("protocol_catalog_basic_properties"))]
    components: dict[str, list[str]] = {}
    for row in rows(array_body("protocol_catalog_basic_types")):
        name = text_at(int(row[0]))
        first = int(row[2])
        count = int(row[3])
        props = [
            prop
            for prop in prop_names[first : first + count]
            if prop not in ("component", "weight")
        ]
        components[f"basic.{name}"] = props
    return components


def expected_catalog(root: Path) -> tuple[dict[str, list[str]], list[str]]:
    components: dict[str, list[str]] = expected_basic_catalog(root)
    for catalog_path in sorted((root / "catalogs").glob("*/catalog.json")):
        pkg = catalog_path.parent.name
        data = json.loads(catalog_path.read_text(encoding="utf-8"))
        for name, spec in data.get("components", {}).items():
            props = [
                prop
                for prop in spec.get("properties", {})
                if prop not in ("component", "weight")
            ]
            components[f"{pkg}.{name}"] = props
    packages: list[str] = []
    with (root / "catalogs" / "windows.tsv").open(encoding="utf-8", newline="") as handle:
        for row in csv.DictReader(handle, delimiter="\t"):
            packages.append(row["name"])
    return components, packages


def make_synthetic_repo(base: Path, component_count: int, desc_len: int = 50) -> Path:
    cat_dir = base / "catalogs" / "demo"
    cat_dir.mkdir(parents=True)
    components = {}
    for idx in range(component_count):
        components[f"Widget{idx:03d}"] = {
            "description": f"Widget number {idx} " + ("x" * desc_len),
            "properties": {
                "component": {"const": f"Widget{idx:03d}"},
                "label": {"type": "string"},
                "value": {"type": "number"},
                "weight": {"type": "number"},
            },
        }
    (cat_dir / "catalog.json").write_text(
        json.dumps(
            {
                "catalogId": "io.example.demo.v1",
                "description": "Demo catalog for agent index tests.",
                "components": components,
            }
        ),
        encoding="utf-8",
    )
    extra_dir = base / "catalogs" / "helper"
    extra_dir.mkdir(parents=True)
    (extra_dir / "BUCK").write_text("# Helper module without a catalog.\n", encoding="utf-8")
    (base / "catalogs" / "windows.tsv").write_text(
        "name\tmemory_bytes\ttable_slots\tstack_bytes\n"
        "core\t1024\t4\t256\n"
        "demo\t1024\t4\t256\n"
        "helper\t1024\t4\t256\n",
        encoding="utf-8",
    )
    return base


class AgentIndexTest(unittest.TestCase):
    def test_never_over_5_KiB(self) -> None:
        raw = run_tool(ROOT)
        self.assertLessEqual(len(raw), LIMIT_BYTES)
        with tempfile.TemporaryDirectory() as tmp:
            big_repo = make_synthetic_repo(Path(tmp), component_count=120)
            big_raw = run_tool(big_repo)
            self.assertLessEqual(len(big_raw), LIMIT_BYTES)
            big_text = big_raw.decode("utf-8")
            self.assertIn("left out.", big_text.splitlines()[-1])

    def test_every_component_of_the_catalog_is_named_or_counted(self) -> None:
        components, packages = expected_catalog(ROOT)
        text = run_tool(ROOT).decode("utf-8")
        named_comp, named_pkg, omitted_comp, omitted_pkg = parse_counts(text)
        self.assertEqual(len(named_comp) + omitted_comp, len(components))
        self.assertEqual(len(named_pkg) + omitted_pkg, len(packages))
        self.assertTrue(named_comp.issubset(components.keys()))
        self.assertTrue(named_pkg.issubset(set(packages)))
        lines_by_key = {
            line.split("  ", 1)[0]: line.split("  ", 1)[1]
            for line in text.splitlines()
            if not line.startswith("...  ")
        }
        for key in named_comp:
            body = lines_by_key[key]
            prop_part = body.split(" (")[-1].rstrip(")") if " (" in body else body
            prop_set = set(prop_part.split(",")) if prop_part else set()
            for prop in components[key]:
                self.assertIn(prop, prop_set, f"property {prop} missing for {key}")
            self.assertNotIn("weight", prop_set, f"weight should be omitted for {key}")

        basic_keys = [key for key in components if key.startswith("basic.")]
        self.assertGreater(len(basic_keys), 0)
        first_keys = [line.split("  ", 1)[0] for line in text.splitlines()[: len(basic_keys)]]
        self.assertEqual(first_keys, basic_keys)

        with tempfile.TemporaryDirectory() as tmp:
            big_repo = make_synthetic_repo(Path(tmp), component_count=120)
            exp_comp, exp_pkg = expected_catalog(big_repo)
            big_text = run_tool(big_repo).decode("utf-8")
            got_comp, got_pkg, omit_comp, omit_pkg = parse_counts(big_text)
            self.assertGreater(len(got_comp), 0)
            self.assertGreater(omit_comp, 0)
            self.assertEqual(len(got_comp) + omit_comp, len(exp_comp))
            self.assertEqual(len(got_pkg) + omit_pkg, len(exp_pkg))
            self.assertTrue(got_comp.issubset(exp_comp.keys()))
            self.assertTrue(got_pkg.issubset(set(exp_pkg)))

    def test_the_same_bytes_twice(self) -> None:
        first = run_tool(ROOT)
        env_c = dict(os.environ, LC_ALL="C", LANG="C")
        second = run_tool(ROOT, env=env_c)
        self.assertEqual(first, second)
        self.assertGreater(len(first), 0)

    def test_line_format_and_package_sources(self) -> None:
        text = run_tool(ROOT).decode("utf-8")
        self.assertTrue(text.endswith("\n"))
        self.assertFalse(text.endswith("\n\n"))
        for line in text.splitlines():
            self.assertIn("  ", line)
            left, right = line.split("  ", 1)
            self.assertTrue(left)
            self.assertTrue(right)
            if "/" in left:
                self.assertTrue((ROOT / left).exists(), f"missing path: {left}")
        self.assertNotIn("packages/core  ", text)
        full_text = runpy.run_path(str(TOOL / "__main__.py"))["build_index"](ROOT, limit=100_000)
        for line in full_text.splitlines():
            left = line.split("  ", 1)[0]
            if "/" in left:
                self.assertTrue((ROOT / left).exists(), f"missing path: {left}")
        self.assertIn("catalogs/core  ", full_text)
        self.assertIn("catalogs/regex  ", full_text)
        self.assertNotIn("packages/core  ", full_text)
        self.assertNotIn("packages/regex  ", full_text)


if __name__ == "__main__":
    unittest.main()
