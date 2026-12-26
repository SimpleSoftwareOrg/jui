#!/usr/bin/env python3
"""Lists product headers that no BUCK file names, with package and include count."""
import glob
import os
import posixpath
import re
import sys
from collections import defaultdict
from pathlib import Path

OUT_OF_SCOPE = ("prototypes", "spikes")
IGNORED_TOP = {".git", ".buckd", ".buck2-client", "buck-out", "cache", "gate"}
IGNORED_SUB = {".git", "__pycache__"}
LIST_NAMES = ("parts.txt", "engine.txt", "new.txt")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s*"([^"]+)"', re.M)


def collect_files(root):
    headers = []
    sources = []
    bucks = []
    for dirpath, dirnames, filenames in os.walk(root):
        rel_dir = Path(dirpath).relative_to(root)
        if rel_dir == Path("."):
            dirnames[:] = sorted(
                d for d in dirnames if d not in IGNORED_TOP and d not in OUT_OF_SCOPE
            )
        else:
            dirnames[:] = sorted(d for d in dirnames if d not in IGNORED_SUB)
        for filename in sorted(filenames):
            rel = filename if rel_dir == Path(".") else posixpath.join(rel_dir.as_posix(), filename)
            if filename.endswith(".h"):
                headers.append(rel)
                sources.append(rel)
            elif filename.endswith(".c"):
                sources.append(rel)
            elif filename == "BUCK":
                bucks.append(rel)
    return sorted(headers), sorted(sources), sorted(bucks)


def select_values(choices):
    items = []
    for value in choices.values():
        if isinstance(value, list):
            for entry in value:
                if entry not in items:
                    items.append(entry)
        else:
            return value
    return items


def parse_buck(buck_path):
    package = buck_path.parent
    found = []

    def matches(patterns):
        return {p for pat in patterns for p in glob.glob(pat, root_dir=package, recursive=True)}

    class Names(dict):
        def __missing__(self, name):
            def record(*args, **kwargs):
                found.append(kwargs)
            return record

    names = Names(
        glob=lambda patterns, exclude=(), **_: sorted(matches(patterns) - matches(exclude)),
        load=lambda *a, **k: None,
        select=select_values,
    )
    exec(buck_path.read_text(), {"__builtins__": {}}, names)
    return found


def named_headers(root, bucks):
    named = set()
    for buck in bucks:
        pkg = posixpath.dirname(buck)
        for rule in parse_buck(root / buck):
            for entry in rule.get("headers", []):
                if isinstance(entry, str) and entry.endswith(".h"):
                    joined = posixpath.join(pkg, entry) if pkg else entry
                    named.add(posixpath.normpath(joined))
    return named


def owning_package(path, buck_dirs):
    directory = posixpath.dirname(path)
    probe = directory
    while probe:
        if probe in buck_dirs:
            return probe
        probe = posixpath.dirname(probe)
    if "." in buck_dirs:
        return "."
    return directory or "."


def count_includers(root, headers, sources, buck_dirs):
    header_set = set(headers)
    by_basename = defaultdict(list)
    for header in headers:
        by_basename[posixpath.basename(header)].append(header)
    includers = {header: set() for header in headers}
    for source in sources:
        source_dir = posixpath.dirname(source)
        source_pkg = owning_package(source, buck_dirs)
        text = (root / source).read_text(errors="replace")
        for inc in INCLUDE_RE.findall(text):
            candidates = [
                posixpath.normpath(posixpath.join(source_dir, inc)),
                posixpath.normpath(inc),
                posixpath.normpath(posixpath.join(source_pkg, inc)),
                posixpath.normpath(posixpath.join(source_pkg, "src", inc)),
            ]
            hit = next((c for c in candidates if c in header_set), None)
            if hit is not None:
                includers[hit].add(source)
            elif "/" not in inc and len(by_basename.get(inc, [])) == 1:
                includers[by_basename[inc][0]].add(source)
    return {header: len(includers[header]) for header in headers}


def read_lists(lists_dir):
    listed = {}
    duplicates = []
    for name in LIST_NAMES:
        path = lists_dir / name
        if not path.exists():
            continue
        for raw in path.read_text().splitlines():
            entry = raw.strip()
            if not entry or entry.startswith("#"):
                continue
            entry = posixpath.normpath(entry)
            if entry in listed:
                duplicates.append((entry, listed[entry], name))
            else:
                listed[entry] = name
    return listed, duplicates


def check(root, lists_dir=None):
    if lists_dir is None:
        lists_dir = root / "tools" / "headers_named"
    headers, sources, bucks = collect_files(root)
    buck_dirs = {posixpath.dirname(b) or "." for b in bucks}
    named = named_headers(root, bucks)
    unnamed = [h for h in headers if h not in named]
    counts = count_includers(root, headers, sources, buck_dirs)
    listed, duplicates = read_lists(lists_dir)

    lines = [
        f"{header}\t{owning_package(header, buck_dirs)}\t{counts[header]}"
        for header in unnamed
    ]

    unnamed_set = set(unnamed)
    unlisted = [h for h in unnamed if h not in listed]
    repaired = sorted(h for h in listed if h not in unnamed_set)

    problems = []
    for entry, first, second in duplicates:
        problems.append(f"duplicate: {entry} ({first}, {second})")
    for header in unlisted:
        problems.append(f"unlisted: {header}")
    for header in repaired:
        problems.append(f"repaired: {header} ({listed[header]})")

    if problems:
        lines.extend(problems)
        lines.append(
            f"headers_named: fail ({len(unlisted)} unlisted, {len(repaired)} repaired, "
            f"{len(duplicates)} duplicate, {len(unnamed)} unnamed of {len(headers)} headers)"
        )
        return 1, lines
    lines.append(f"headers_named: ok ({len(unnamed)} known gaps, {len(headers)} headers checked)")
    return 0, lines


def main(argv):
    root = Path(argv[1]) if len(argv) > 1 else Path(__file__).resolve().parents[1]
    lists_dir = Path(argv[2]) if len(argv) > 2 else None
    code, lines = check(root, lists_dir)
    print("\n".join(lines))
    return code


if __name__ == "__main__":
    sys.exit(main(sys.argv))
