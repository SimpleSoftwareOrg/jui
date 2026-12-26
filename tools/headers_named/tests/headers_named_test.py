#!/usr/bin/env python3
"""Tests for tools/headers_named.py."""
import subprocess
import sys
import tempfile
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / "headers_named.py"


def write(path, content):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content)


def run_check(root):
    return subprocess.run(
        [sys.executable, "-I", str(SCRIPT), str(root)],
        capture_output=True,
        text=True,
    )


def a_header_nobody_names_is_found():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        write(
            root / "pkg" / "BUCK",
            'c_library(name = "pkg", srcs = ["src/a.c", "src/b.c"], headers = ["named.h"])\n',
        )
        write(root / "pkg" / "named.h", "#ifndef NAMED_H\n#define NAMED_H\n#endif\n")
        write(root / "pkg" / "orphan.h", "#ifndef ORPHAN_H\n#define ORPHAN_H\n#endif\n")
        write(
            root / "pkg" / "src" / "a.c",
            '#include "named.h"\n#include "orphan.h"\n#include "orphan.h"\n',
        )
        write(root / "pkg" / "src" / "b.c", '#include "orphan.h"\n')
        write(root / "tools" / "headers_named" / "parts.txt", "")
        result = run_check(root)
        assert result.returncode == 1, f"expected exit 1, got {result.returncode}: {result.stdout}"
        lines = result.stdout.splitlines()
        assert "pkg/orphan.h\tpkg\t2" in lines, f"missing orphan entry in: {lines}"
        assert "unlisted: pkg/orphan.h" in lines, f"missing unlisted line in: {lines}"
        assert not any(line.startswith("pkg/named.h\t") for line in lines), f"named header reported: {lines}"
        assert "unlisted: pkg/named.h" not in lines, f"named header unlisted: {lines}"


def a_folder_nobody_listed_is_looked_at():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        write(root / "brandnew" / "widget.h", "")
        write(root / "prototypes" / "ignored.h", "")
        write(root / "spikes" / "ignored.h", "")
        write(root / "tools" / "headers_named" / "parts.txt", "")
        result = run_check(root)
        assert result.returncode == 1, f"expected exit 1, got {result.returncode}: {result.stdout}"
        lines = result.stdout.splitlines()
        assert "brandnew/widget.h\tbrandnew\t0" in lines, f"missing new folder header: {lines}"
        assert "unlisted: brandnew/widget.h" in lines, f"missing unlisted line: {lines}"
        assert "prototypes/ignored.h" not in result.stdout, f"prototypes not skipped: {result.stdout}"
        assert "spikes/ignored.h" not in result.stdout, f"spikes not skipped: {result.stdout}"


def a_repaired_gap_must_leave_the_list():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        write(root / "pkg" / "BUCK", 'c_library(name = "pkg", headers = ["fixed.h"])\n')
        write(root / "pkg" / "fixed.h", "")
        write(root / "tools" / "headers_named" / "parts.txt", "pkg/fixed.h\n")
        result = run_check(root)
        assert result.returncode == 1, f"expected exit 1, got {result.returncode}: {result.stdout}"
        lines = result.stdout.splitlines()
        assert "repaired: pkg/fixed.h (parts.txt)" in lines, f"missing repaired line: {lines}"
        write(root / "tools" / "headers_named" / "parts.txt", "")
        clean = run_check(root)
        assert clean.returncode == 0, f"expected exit 0 after removing repaired gap: {clean.stdout}"


def a_header_a_glob_excludes_is_found():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        write(root / "pkg" / "BUCK", 'c_library(name = "pkg", headers = glob(["*.h"], exclude = ["left_out.h"]))\n')
        write(root / "pkg" / "named.h", "")
        write(root / "pkg" / "left_out.h", "")
        write(root / "tools" / "headers_named" / "parts.txt", "")
        result = run_check(root)
        assert result.returncode == 1, f"expected exit 1, got {result.returncode}: {result.stdout}"
        unlisted = [line for line in result.stdout.splitlines() if line.startswith("unlisted: ")]
        assert unlisted == ["unlisted: pkg/left_out.h"], f"wrong gaps: {unlisted}"


def a_header_in_two_lists_fails():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        write(root / "pkg" / "gap.h", "")
        write(root / "tools" / "headers_named" / "parts.txt", "pkg/gap.h\n")
        write(root / "tools" / "headers_named" / "engine.txt", "pkg/gap.h\n")
        result = run_check(root)
        assert result.returncode == 1, f"expected exit 1, got {result.returncode}: {result.stdout}"
        assert "duplicate: pkg/gap.h (parts.txt, engine.txt)" in result.stdout.splitlines(), result.stdout


def main():
    tests = [
        a_header_nobody_names_is_found,
        a_folder_nobody_listed_is_looked_at,
        a_repaired_gap_must_leave_the_list,
        a_header_a_glob_excludes_is_found,
        a_header_in_two_lists_fails,
    ]
    for test in tests:
        test()
        print(f"ok {test.__name__}")
    print(f"headers_named_test: {len(tests)} passed")


if __name__ == "__main__":
    main()
