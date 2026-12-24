#!/usr/bin/env python3
"""The build scripts that compile a folder by *.c take what Buck2 builds from it, no more (#1636: a second variant of a
source lay beside the first, Buck2 listed one, the script compiled both and the link broke only in CI). Seconds, no build."""
import glob
import re
import sys
from pathlib import Path

SCRIPTS = ["platform/linux/build.sh", "platform/linux/vulkan/build.sh", "platform/android/vulkan/host.sh"]
def targets(package):
    found = []

    def rule(**kwargs):
        found.append(kwargs)

    class Names(dict):
        def __missing__(self, name):
            def record(*args, **kwargs):
                if name in ("c_library", "c_binary"):
                    rule(**kwargs)
            return record

    names = Names(glob=lambda patterns, **_: sorted(p for pattern in patterns for p in glob.glob(pattern, root_dir=package, recursive=True)),
                  load=lambda *a, **k: None, select=lambda choices: next(iter(choices.values())))
    exec((package / "BUCK").read_text(), {"__builtins__": {}}, names)
    return found


def check(root):
    wrong = []
    for script in SCRIPTS:
        text = (root / script).read_text()
        here = Path(script).parent
        bases = {"root": Path(), "here": here, "vulkan": Path("platform/linux/vulkan")}
        folders = [bases[base] / rest for base, rest in re.findall(r'"\$(root|here|vulkan)/([\w/]+)/"\*\.c', text)]
        libraries = re.search(r"^libraries=\(([^)]*)\)", text, re.M)
        if libraries:
            folders += [Path(name) / "src" for name in libraries[1].split()]
        if not folders:
            wrong.append(f"{script}: no folder found that it compiles by *.c; this check reads it in another form")
        excepted = set(re.findall(r"^# not in the target: (\S+)", text, re.M))
        for folder in dict.fromkeys(folders):
            package = folder.parent if folder.name in ("src", "open") else folder
            key = package.as_posix()
            rules = targets(root / package)
            # a package with no library of its own name (the window program) has sources that the script alone builds
            if not any(r.get("name") == package.name for r in rules):
                continue
            # a library that shares a source with the one named after the package is another variant of it, not a part beside it
            own = {src for r in rules if r.get("name") == package.name for src in r.get("srcs", [])}
            rules = [r for r in rules if r.get("name") == package.name or own.isdisjoint(r.get("srcs", []))]
            listed = {(package / src).as_posix() for r in rules for src in r.get("srcs", []) if src.endswith(".c")}
            there = {path.relative_to(root).as_posix() for path in (root / folder).glob("*.c")}
            for path in sorted(there - listed - excepted):
                wrong.append(f"{script} compiles {path}, which no target of //{key} builds beside "
                             f"//{key}:{package.name}: list it there, or name it in the script (\"# not in the target: {path}\") and leave it out")
    return wrong


if __name__ == "__main__":
    found = check(Path(sys.argv[1] if len(sys.argv) > 1 else Path(__file__).resolve().parents[1]))
    print("\n".join(found) if found else "build_globs: ok")
    sys.exit(1 if found else 0)
