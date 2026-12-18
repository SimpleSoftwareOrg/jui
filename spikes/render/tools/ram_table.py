import glob
import os
import re
import sys

STEPS = ["start", "instance", "device", "target", "pipeline", "resources", "first_draw"]
FIELDS = ["rss_kib", "anon_kib", "file_kib", "shmem_kib", "private_dirty_kib", "heap_kib",
          "drm_vram_kib", "drm_gtt_kib", "budget_used_kib", "library_gpu_kib"]


def parse(path):
    steps = {}
    for line in open(path):
        if line.startswith("step="):
            pairs = dict(item.split("=", 1) for item in line.split())
            steps[pairs["step"]] = {field: int(pairs.get(field, 0)) for field in FIELDS}
        match = re.match(r"time step=(\S+) ms=(\S+)", line)
        if match and match.group(1) in steps:
            steps[match.group(1)]["ms"] = float(match.group(2))
    return steps


def median(values):
    ordered = sorted(values)
    return ordered[len(ordered) // 2]


def table(label, paths):
    runs = [parse(path) for path in paths]
    runs = [run for run in runs if "first_draw" in run]
    if not runs:
        return
    print(f"\n### {label} (median of {len(runs)} runs, KiB)\n")
    print("| step | RSS | anon | file | shmem | private dirty | malloc heap | VRAM (fdinfo) | GTT (fdinfo) | budget heapUsage | library GPU | ms |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for step in STEPS:
        cells = [str(median([run[step][field] for run in runs])) for field in FIELDS]
        elapsed = median([run[step].get("ms", 0.0) for run in runs])
        print(f"| {step} | " + " | ".join(cells) + f" | {elapsed:.0f} |")


def main():
    directory = sys.argv[1]
    for label, prefix in [("lavapipe, plain Vulkan", "lavapipe"), ("Vulkan SC emulation on lavapipe", "sc"),
                          ("radv, plain Vulkan", "radv")]:
        paths = sorted(glob.glob(os.path.join(directory, prefix + "-[0-9]*.log")))
        table(label, paths)


main()
