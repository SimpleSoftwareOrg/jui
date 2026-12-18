#!/usr/bin/env bash
# Ticket #6: freestanding wasm32 C (no libc, no Emscripten) with a hand-written JS WebGPU driver, against the
# same scene built with Emscripten's emdawnwebgpu. Sizes (raw, gzip -9, brotli 11) and startup to first frame
# in headless Chrome on the SwiftShader WebGPU adapter.
#   EMSDK=<activated emsdk>   enables the Emscripten builds (skipped without it)
#   STARTUP_RUNS=5            Chrome runs per page
set -euo pipefail
. "$(dirname "$0")/lib.sh"
RUNS=${STARTUP_RUNS:-5}

build_wasm

minify() {
  "$EMSDK/upstream/emscripten/node_modules/.bin/terser" --module --compress --mangle -o "$2" "$1"
}

build_emscripten() {
  local name=$1; shift
  mkdir -p "$JUI_CACHE/em/$name"
  emcc -std=c23 -Oz --use-port=emdawnwebgpu -I "$HERE/scene" --embed-dir="$HERE/shaders" -Wall -Wextra \
    -c "$HERE/emscripten/jui_em.c" -o "$JUI_CACHE/em/jui_em.o"
  emcc -std=c11 -Oz -I "$HERE/scene" -c "$HERE/scene/quad_scene.c" -o "$JUI_CACHE/em/quad_scene.o"
  em++ -Oz --use-port=emdawnwebgpu -sENVIRONMENT=web "$@" "$JUI_CACHE/em/jui_em.o" "$JUI_CACHE/em/quad_scene.o" \
    -o "$JUI_CACHE/em/$name/jui_em.js"
  cp "$HERE/emscripten/em.html" "$JUI_CACHE/em/$name/index.html"
}

startup() {
  local label=$1 root=$2 page=$3
  : > "$LOGS/startup-$label.jsonl"
  for run in $(seq "$RUNS"); do run_chrome "$root" "$page" >> "$LOGS/startup-$label.jsonl"; done
}

size_rows=("hand-written=$JUI_CACHE/web/jui.wasm,$HERE/web/jui_driver.js")
startup_rows=("hand-written=$LOGS/startup-hand.jsonl")
wasm_files=("$JUI_CACHE/web/jui.wasm")
startup hand "$JUI_CACHE/web" index.html

if [ -n "${EMSDK:-}" ]; then
  . "$EMSDK/emsdk_env.sh" > /dev/null 2>&1
  export EM_CACHE=${EM_CACHE:-$EMSDK/upstream/emscripten/cache}
  echo "emcc: $(emcc --version | head -1)"
  minify "$HERE/web/jui_driver.js" "$JUI_CACHE/web/jui_driver.min.js"
  build_emscripten plain
  build_emscripten closure --closure=1
  build_emscripten tuned --closure=1 -sMALLOC=emmalloc -sINITIAL_MEMORY=1MB -sSTACK_SIZE=16384
  size_rows+=("hand-written, terser=$JUI_CACHE/web/jui.wasm,$JUI_CACHE/web/jui_driver.min.js")
  for name in plain closure tuned; do
    size_rows+=("emdawnwebgpu $name=$JUI_CACHE/em/$name/jui_em.wasm,$JUI_CACHE/em/$name/jui_em.js")
    wasm_files+=("$JUI_CACHE/em/$name/jui_em.wasm")
  done
  startup emscripten "$JUI_CACHE/em/closure" index.html
  startup_rows+=("emdawnwebgpu closure=$LOGS/startup-emscripten.jsonl")
fi

node "$HERE/tools/wasm_info.mjs" "${wasm_files[@]}" | tee "$LOGS/wasm-info.txt"
node "$HERE/tools/sizes.mjs" "${size_rows[@]}" | tee "$LOGS/wasm-sizes.md"
node "$HERE/tools/startup_table.mjs" "${startup_rows[@]}" | tee "$LOGS/wasm-startup.md"
grep -h -o '"shaderMessages":\[[^]]*\]' "$LOGS/startup-hand.jsonl" | sort | uniq -c
