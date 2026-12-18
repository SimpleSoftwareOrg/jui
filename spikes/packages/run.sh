#!/usr/bin/env bash
# Ticket #101: component packages as separately loaded wasm modules. Builds core + two toy packages in three linkages
# (window, records, side) plus the monolith reference, natively (static, dlopen) and for Android arm64, then measures
# sizes, load and frame cost in node and headless Chrome (SwiftShader flags, no WebGPU use) and writes results/report.md.
#   JUI_PACKAGES_CACHE  build and result directory (default: ~/.cache/jui-packages)
#   JUI_NDK             Android NDK r29 root; without it the Android builds are skipped
#   JUI_NDK_HOST_LIBS   directory holding libxml2.so.2 when the host lacks it (the NDK's ld.lld links against it)
#   TERSER              terser binary; without it the minified loader sizes are skipped
#   RUNS                runs per measurement (default 5)
#   LVP_ICD             lavapipe ICD the Chrome process is pinned to
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
: "${JUI_PACKAGES_CACHE:=${XDG_CACHE_HOME:-$HOME/.cache}/jui-packages}"
RUNS=${RUNS:-5}
LVP_ICD=${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}
OUT=$JUI_PACKAGES_CACHE/out
RESULTS=$JUI_PACKAGES_CACHE/results
SITE=$OUT/site
mkdir -p "$OUT/bin" "$RESULTS" "$JUI_PACKAGES_CACHE/tmp"
export TMPDIR=$JUI_PACKAGES_CACHE/tmp
ln -sf "$(command -v ld.lld)" "$OUT/bin/wasm-ld"
export PATH=$OUT/bin:$PATH

. "$HERE/build.sh"
rm -rf "$SITE"
node "$HERE/tools/site.mjs" "$OUT/web" "$OUT/gen/layout.json" "$HERE/web" "$SITE"
rm -rf "$OUT/minified"
if [ -n "${TERSER:-}" ]; then
  mkdir -p "$OUT/minified"
  for script in "$HERE"/web/loader_*.js; do
    "$TERSER" --module --compress --mangle -o "$OUT/minified/$(basename "$script")" "$script"
  done
fi
android_libraries=""
if [ -n "${JUI_NDK:-}" ]; then android_libraries=$OUT/android; fi
node "$HERE/tools/sizes.mjs" "$OUT/web" "$HERE/web" "$OUT/minified" "$OUT/native/lib" "$android_libraries" "$RESULTS/sizes.json"
[ "${1:-}" = build ] && exit 0

echo "load average: $(cut -d' ' -f1-3 /proc/loadavg)" | tee "$RESULTS/load.txt"
node "$HERE/tools/node_bench.mjs" "$SITE" checks > "$RESULTS/checks.json"
node "$HERE/tools/node_bench.mjs" "$SITE" parent "$RUNS" > "$RESULTS/node.jsonl"
: > "$RESULTS/native.jsonl"
for run in $(seq "$RUNS"); do
  "$OUT/native/bench_static" | sed 's/^{/{"variant":"static",/' >> "$RESULTS/native.jsonl"
  "$OUT/native/bench_dlopen" "$OUT/native" | sed 's/^{/{"variant":"dlopen",/' >> "$RESULTS/native.jsonl"
done
: > "$RESULTS/chrome.jsonl"
for run in $(seq "$RUNS"); do
  JUI_CHROME_VK_DRIVER_FILES=$LVP_ICD timeout 300 node "$HERE/tools/chrome_run.mjs" "$SITE" \
    "$JUI_PACKAGES_CACHE/chrome-profile" monolith,window,records,side 30000 >> "$RESULTS/chrome.jsonl"
done
echo "load average: $(cut -d' ' -f1-3 /proc/loadavg)" | tee -a "$RESULTS/load.txt"
node "$HERE/tools/report.mjs" "$RESULTS" "$OUT/gen/layout.json" | tee "$RESULTS/report.md"
