#!/usr/bin/env bash
# render/tests/frames.sh OUT.json: frame time and draw batches per scenario (#79), as a budget fragment of target scenario_frames
# (tools/budget/record.sh). The scenario runner (JUI_FRAMES=1) writes each golden frame of the scenarios below: its draw batches,
# the CPU raster's time (paint and raster, fastest of five) and the frame itself; platform/linux/vulkan/build.sh frames draws each
# one on lavapipe (fastest of five) and fails when a pixel is more than three 8-bit steps from the CPU raster. Per scenario, the
# largest of its frames over every theme: <scenario>_batches, <scenario>_cpu_us, <scenario>_lavapipe_us. The runner also times each A2UI
# message (applying its records) and each input (from its first record to the end of the frame that shows it); per scenario, the
# largest over every theme: <scenario>_message_ns, <scenario>_input_ns. The scenarios run one by one (JOBS=1): side by side they would
# time each other.
#   RUNNER            the runner binary (default: built here with Buck2 for linux_release)
#   JUI_RENDER_CACHE  scratch directory (frames, the Vulkan build)
set -euo pipefail
target="${1:?give the fragment path}"
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
scenarios=(demo/gallery demo/till demo/rows basic/states basic/states_material packages/form_states_material packages/nav_states
  packages/table_states)
runner="${RUNNER:-}"
if [ -z "$runner" ]; then
  runner="$("${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig --show-full-output \
    --target-platforms toolchains//:linux_release //tools/scenario:runner 2> /dev/null | awk '{print $2}')"
fi
frames="$cache/frames"
rm -rf "$frames"
mkdir -p "$frames"
paths=()
for scenario in "${scenarios[@]}"; do paths+=("scenarios/$scenario.jsonl"); done
JOBS=1 JUI_FRAMES=1 RUNNER="$runner" OUT="$frames" tools/scenario/run.sh "${paths[@]}" > "$cache/frames.log" 2>&1 \
  || { tail -n 20 "$cache/frames.log" >&2; exit 1; }
mapfile -t files < <(cd "$frames" && find . -name '*.frame' | sort)
(cd "$frames" && "$root/platform/linux/vulkan/build.sh" frames "${files[@]}") > "$cache/frames.tsv"
(cd "$frames" && find . -name timing.tsv | sort | while read -r file; do sed "s|^|$file\t|" "$file"; done) > "$cache/timing.tsv"
awk -F '\t' 'BEGIN { OFS = "" }
  FILENAME ~ /timing/ { split($1, parts, "/"); name = parts[3]; if ($5 > spans[name "_" $2 "_ns"]) spans[name "_" $2 "_ns"] = $5; next }
  { split($1, parts, "/"); name = parts[3]; names[name] = 1
    if ($2 > batches[name]) batches[name] = $2; if ($4 > cpu[name]) cpu[name] = $4; if ($5 > gpu[name]) gpu[name] = $5 }
  END { line = "{\"target\": \"scenario_frames\""
    for (name in names) line = line ", \"" name "_batches\": " batches[name] ", \"" name "_cpu_us\": " cpu[name] ", \"" name "_lavapipe_us\": " gpu[name]
    for (key in spans) line = line ", \"" key "\": " spans[key]
    print line, "}" }' "$cache/frames.tsv" "$cache/timing.tsv" | jq -S . > "$target"
