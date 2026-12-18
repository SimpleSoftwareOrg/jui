# Shared setup for ram.sh, wgsl.sh and wasm.sh. Source it; do not run it.
#   JUI_CACHE   build and result directory (deps.sh fills $JUI_CACHE/install)
#   VKSC_ROOT   a built Khronos Vulkan SC stack with env.sh (only ram.sh and wgsl.sh need it)
#   NAGA        naga CLI (default: naga on PATH)
#   EMSDK       an activated emsdk checkout (only wasm.sh needs it)
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
: "${JUI_CACHE:=${XDG_CACHE_HOME:-$HOME/.cache}/jui-render}"
NAGA=${NAGA:-naga}
OUT=$JUI_CACHE/out
LOGS=$JUI_CACHE/results
LVP_ICD=${LVP_ICD:-/usr/share/vulkan/icd.d/lvp_icd.json}
RADV_ICD=${RADV_ICD:-/usr/share/vulkan/icd.d/radeon_icd.json}
mkdir -p "$OUT/pc" "$LOGS" "$JUI_CACHE/tmp" "$JUI_CACHE/bin"
export TMPDIR=$JUI_CACHE/tmp

build_spirv() {
  "$NAGA" "$HERE/shaders/quad.wgsl" "$OUT/quad.spv" > /dev/null
}

build_pipeline_cache() {
  : "${VKSC_ROOT:?set VKSC_ROOT to a built Vulkan SC stack}"
  cp "$HERE/vulkan/sc/quad.json" "$OUT/quad.spv" "$OUT/pc/"
  "$VKSC_ROOT/install/bin/pcconvk" --path "$OUT/pc" --out "$OUT/quad_cache.bin" --level warning
  "$VKSC_ROOT/install/bin/pcconvk" --path "$OUT/pc" --out "$OUT/quad_cache.h" --hex-bytes --level warning
}

build_vulkan() {
  : "${VKSC_ROOT:?set VKSC_ROOT to a built Vulkan SC stack}"
  build_spirv
  build_pipeline_cache
  local flags=(-std=c11 -O2 -Wall -Wextra -Werror -pedantic -I "$HERE/scene" -I "$HERE/vulkan")
  local common=("$HERE/vulkan/memory_probe.c" "$HERE/scene/quad_scene.c")
  clang "${flags[@]}" -I "$JUI_CACHE/install/include" "$HERE/vulkan/quad_vk.c" "${common[@]}" \
    -o "$OUT/quad_vk" -l:libvulkan.so.1
  clang "${flags[@]}" -I "$VKSC_ROOT/src/VulkanSC-Headers/include" -I "$OUT" "$HERE/vulkan/quad_sc.c" "${common[@]}" \
    -o "$OUT/quad_sc" -L "$VKSC_ROOT/install/lib" -lvulkansc -Wl,-rpath,"$VKSC_ROOT/install/lib"
  clang -std=c11 -O2 -Wall -Wextra -Werror -pedantic -I "$HERE/scene" "$HERE/tools/crop_check.c" \
    "$HERE/scene/quad_scene.c" -o "$OUT/crop_check"
}

run_plain() {
  local icd=$1; shift
  env DISABLE_LAYER_MESA_ANTI_LAG=1 NODEVICE_SELECT=1 VK_DRIVER_FILES="$icd" VK_ICD_FILENAMES="$icd" \
    LD_LIBRARY_PATH="$JUI_CACHE/install/lib" VK_ADD_LAYER_PATH="$JUI_CACHE/install/share/vulkan/explicit_layer.d" \
    timeout 10 "$OUT/quad_vk" --spirv "$OUT/quad.spv" "$@"
}

run_safety_critical() {
  (
    . "$VKSC_ROOT/env.sh"
    export TMPDIR=$JUI_CACHE/tmp DISABLE_LAYER_MESA_ANTI_LAG=1 NODEVICE_SELECT=1
    export VKSC_EMU_VK_LOADER_LAYERS_DISABLE=VK_LAYER_JUI_none
    timeout 10 "$OUT/quad_sc" "$@"
  )
}

build_wasm() {
  ln -sf "$(command -v ld.lld)" "$JUI_CACHE/bin/wasm-ld"
  mkdir -p "$JUI_CACHE/web"
  PATH=$JUI_CACHE/bin:$PATH clang --target=wasm32 -std=c23 -Oz -ffreestanding -nostdlib -fvisibility=hidden \
    -Wall -Wextra -Werror -pedantic -I "$HERE/scene" --embed-dir="$HERE/shaders" \
    -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections -Wl,-z,stack-size=8192 \
    "$HERE/web/jui_main.c" "$HERE/scene/quad_scene.c" -o "$JUI_CACHE/web/jui.wasm"
  cp "$HERE/web/index.html" "$HERE/web/harness.js" "$HERE/web/jui_driver.js" "$JUI_CACHE/web/"
}

run_chrome() {
  local root=$1 page=$2
  JUI_CHROME_VK_DRIVER_FILES=$LVP_ICD timeout 90 node "$HERE/tools/chrome_run.mjs" "$root" "$page" \
    "$JUI_CACHE/chrome-profile" 30000
}

save_chrome_crop() {
  node -e "const r=JSON.parse(require('fs').readFileSync(process.argv[1],'utf8'));
    if(!r.crop) { console.error(JSON.stringify(r)); process.exit(1); }
    require('fs').writeFileSync(process.argv[2], Buffer.from(r.crop,'base64'));
    delete r.crop; console.log(JSON.stringify(r));" "$1" "$2"
}
