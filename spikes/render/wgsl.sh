#!/usr/bin/env bash
# Ticket #5: one WGSL source (shaders/quad.wgsl) to SPIR-V (naga, offline) and to WebGPU (WGSL as-is).
# Checks: byte-identical SPIR-V and SC pipeline cache across two builds, spirv-val, naga GLSL ES 3.00 output
# compiles, and the same scene renders on lavapipe (plain Vulkan), the SC emulation stack (offline pipeline
# cache) and Chrome WebGPU on SwiftShader (Tint compiles the WGSL there). Pixels are compared across all three.
set -euo pipefail
. "$(dirname "$0")/lib.sh"
: "${VKSC_ROOT:?set VKSC_ROOT to a built Vulkan SC stack}"
SPIRV_VAL=${SPIRV_VAL:-$JUI_CACHE/install/bin/spirv-val}
GLSLANG=${GLSLANG:-$VKSC_ROOT/install/bin/glslangValidator}
SHADER=$HERE/shaders/quad.wgsl

echo "naga: $("$NAGA" --version)"
"$NAGA" "$SHADER" "$OUT/quad-build1.spv" > /dev/null
"$NAGA" "$SHADER" "$OUT/quad-build2.spv" > /dev/null
cmp "$OUT/quad-build1.spv" "$OUT/quad-build2.spv" && echo "SPIR-V byte-identical across two builds"
sha256sum "$OUT/quad-build1.spv" "$OUT/quad-build2.spv"
wc -c "$SHADER" "$OUT/quad-build1.spv"
for env in vulkan1.0 vulkan1.2; do "$SPIRV_VAL" --target-env "$env" "$OUT/quad-build1.spv" && echo "spirv-val $env: ok"; done

"$NAGA" --entry-point quad_vertex --profile es300 "$SHADER" "$OUT/quad.vert" > /dev/null
"$NAGA" --entry-point quad_fragment --profile es300 "$SHADER" "$OUT/quad.frag" > /dev/null
"$GLSLANG" "$OUT/quad.vert" "$OUT/quad.frag" > /dev/null && echo "naga GLSL ES 3.00 output: glslang accepts vertex and fragment"
wc -c "$OUT/quad.vert" "$OUT/quad.frag"

build_vulkan
cp "$OUT/quad_cache.bin" "$OUT/quad_cache-build1.bin"
build_pipeline_cache
cmp "$OUT/quad_cache-build1.bin" "$OUT/quad_cache.bin" && echo "SC pipeline cache byte-identical across two builds"
wc -c "$OUT/quad_cache.bin"

run_plain "$LVP_ICD" --device llvmpipe --validate --crop "$OUT/lavapipe.rgba" 2>&1 | grep -E 'selected|layer|pixels|validation messages|PASS|FAIL'
run_safety_critical --device llvmpipe --validate --crop "$OUT/sc.rgba" 2>&1 | grep -E 'selected|layer|pool entry|pixels|validation messages|PASS|FAIL'

build_wasm
run_chrome "$JUI_CACHE/web" "index.html?readback" > "$LOGS/chrome-readback.json"
save_chrome_crop "$LOGS/chrome-readback.json" "$OUT/chrome.rgba"

"$OUT/crop_check" "$OUT/lavapipe.rgba" "$OUT/sc.rgba" "$OUT/chrome.rgba"
node "$HERE/tools/image_tool.mjs" compare "$OUT/lavapipe.rgba" "$OUT/sc.rgba"
node "$HERE/tools/image_tool.mjs" compare "$OUT/lavapipe.rgba" "$OUT/chrome.rgba"
if [ -f "$OUT/radv.rgba" ]; then node "$HERE/tools/image_tool.mjs" compare "$OUT/lavapipe.rgba" "$OUT/radv.rgba"; fi
node "$HERE/tools/image_tool.mjs" png "$OUT/lavapipe.rgba" "$OUT/lavapipe.png"
node "$HERE/tools/image_tool.mjs" png "$OUT/chrome.rgba" "$OUT/chrome.png"
