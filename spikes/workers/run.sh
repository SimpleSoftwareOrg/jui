#!/usr/bin/env bash
set -euo pipefail
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
: "${JUI_CACHE:=${XDG_CACHE_HOME:-$HOME/.cache}/jui-workers}"
RUNS=${RUNS:-3}
ITERATIONS=${ITERATIONS:-300}
LVP_ICD=${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}
WEB=$JUI_CACHE/web
LOGS=$JUI_CACHE/results
mkdir -p "$WEB" "$LOGS" "$JUI_CACHE/bin" "$JUI_CACHE/tmp"
export TMPDIR=$JUI_CACHE/tmp

wasm_flags=(--target=wasm32 -std=c23 -Oz -ffreestanding -nostdlib -fvisibility=hidden -fno-strict-aliasing
  -Wall -Wextra -Werror -pedantic -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections -Wl,-z,stack-size=8192)

build() {
  ln -sf "$(command -v ld.lld)" "$JUI_CACHE/bin/wasm-ld"
  PATH=$JUI_CACHE/bin:$PATH clang "${wasm_flags[@]}" -I "$HERE/records" --embed-dir="$HERE/render" \
    "$HERE/render/render_main.c" "$HERE/records/records.c" -o "$WEB/render.wasm"
  PATH=$JUI_CACHE/bin:$PATH clang "${wasm_flags[@]}" -I "$HERE/records" -I "$HERE/protocol" \
    -I "$HERE/protocol/tokenizer" -I "$HERE/protocol/freestanding" "$HERE/protocol/protocol_main.c" \
    "$HERE/protocol/protocol_sink.c" "$HERE/protocol/protocol_ids.c" "$HERE/protocol/tokenizer/json_tokenizer.c" \
    "$HERE/protocol/freestanding/memory.c" "$HERE/records/records.c" -o "$WEB/protocol.wasm"
  PATH=$JUI_CACHE/bin:$PATH clang "${wasm_flags[@]}" -I "$HERE/records" -Wl,--export=record_check \
    -Wl,--export=record_append "$HERE/records/records.c" -o "$WEB/records.wasm"
  cp "$HERE"/web/*.html "$HERE"/web/*.js "$WEB/"
  node "$HERE/tools/gen_stream.mjs" "$WEB"
}

run_page() {
  local page=$1 log=$2
  : > "$log"
  for run in $(seq "$RUNS"); do
    JUI_CHROME_VK_DRIVER_FILES=$LVP_ICD timeout 180 node "$HERE/tools/chrome_run.mjs" "$WEB" "$page" \
      "$JUI_CACHE/chrome-profile" 150000 >> "$log"
  done
}

build
[ "${1:-}" = build ] && exit 0
echo "load average: $(cut -d' ' -f1-3 /proc/loadavg)" | tee "$LOGS/load.txt"
run_page "coi/index.html?iterations=$ITERATIONS" "$LOGS/isolated.jsonl"
run_page "plain/index.html?iterations=$ITERATIONS" "$LOGS/plain.jsonl"
echo "load average: $(cut -d' ' -f1-3 /proc/loadavg)" | tee -a "$LOGS/load.txt"
node "$HERE/tools/report.mjs" "$LOGS/isolated.jsonl" "$LOGS/plain.jsonl" | tee "$LOGS/report.md"
node "$HERE/tools/sizes.mjs" "$WEB" "${TERSER:-}" | tee "$LOGS/sizes.md"
