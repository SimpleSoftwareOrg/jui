#!/usr/bin/env bash
# platform/linux/smoke.sh: runs jui-linux (build.sh) for a few frames against a headless Weston, once through Vulkan on lavapipe under
# the validation layer and once through the CPU rasteriser, and checks that both frames agree: no channel more than eight 8-bit steps
# apart and fewer than 0.1% more than two apart (bilinear filtering of MSDF tiles on the device has less subtexel precision).
# Needs weston on PATH and JUI_RENDER_CACHE. Exit 0: both runs drew every frame, zero validation messages, frames agree.
set -euo pipefail
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
out="$cache/linux"
runtime="$out/runtime"
mkdir -p "$runtime" && chmod 700 "$runtime"
export XDG_RUNTIME_DIR="$runtime"
weston --backend=headless --socket=jui-smoke --width=1280 --height=800 --idle-time=0 > "$out/weston.log" 2>&1 &
compositor=$!
trap 'kill "$compositor" 2> /dev/null || true' EXIT
for _ in $(seq 50); do [ -S "$runtime/jui-smoke" ] && break; sleep 0.1; done
[ -S "$runtime/jui-smoke" ] || { echo "smoke: weston did not start" >&2; cat "$out/weston.log" >&2; exit 1; }
export WAYLAND_DISPLAY=jui-smoke
JUI_VALIDATE=1 timeout 120 "$out/jui-linux" 6 "$out/vulkan.ppm"
JUI_RASTER=cpu timeout 120 "$out/jui-linux" 6 "$out/cpu.ppm"
python3 -I - "$out/vulkan.ppm" "$out/cpu.ppm" <<'PY'
import sys
def read(path):
    data = open(path, "rb").read()
    head, rest = data.split(b"\n", 1)
    return head, rest
first, second = read(sys.argv[1]), read(sys.argv[2])
assert first[0] == second[0], f"smoke: sizes differ: {first[0]} {second[0]}"
differences = [abs(a - b) for a, b in zip(first[1], second[1])]
largest = max(differences)
share = sum(1 for value in differences if value > 2) / len(differences)
print(f"smoke: {first[0].decode()} Vulkan against CPU, largest difference {largest}, {share:.5%} of channels more than 2 apart")
sys.exit(0 if largest <= 8 and share < 0.001 else 1)
PY
