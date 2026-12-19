#!/usr/bin/env bash
# platform/linux/vulkan/build.sh MODE: builds the Vulkan renderer with its golden test and runs it on lavapipe only. Modes `headers`
# (print the include directory of the pinned Vulkan-Headers) and `spirv DIR` (write quad_spirv.h) serve platform/linux/build.sh.
#   frames FILE...  draws frames the scenario runner wrote (JUI_FRAMES=1, tools/budget/frames.sh) on lavapipe without validation:
#          per frame a line of path, batches, instances, CPU microseconds, Vulkan microseconds, largest channel difference, messages
#   plain  Vulkan 1.2 through the system loader (libvulkan.so.1), the Khronos validation layer with synchronization validation
#          (VkValidationFeaturesEXT)
#   sc     Vulkan SC 1.0 through the Khronos SC loader, SC validation layer and SC emulation ICD over lavapipe (VKSC_ROOT: a stack
#          built by prototypes/vksc, with its env.sh); the pipeline comes from an offline cache made by pcconvk from sc/quad.json
# The Buck2 toolchain has no Vulkan library or header yet, so this builds outside Buck2 with the machine's C compiler (CC, default cc).
# Headers: Vulkan-Headers at the pinned tag, fetched into JUI_RENDER_CACHE; VULKAN_INCLUDE overrides. Exit 0: zero validation
# messages, zero SC faults, and every scene within two 8-bit steps of the CPU rasteriser.
set -euo pipefail
mode="${1:-plain}"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
headers_tag=v1.3.275
headers_commit=217e93c664ec6704ec2d8c36fa116c1a4a1e2d40
out="$cache/vulkan-$mode"
mkdir -p "$out/gen"

fetch_headers() {
  local tree="$cache/Vulkan-Headers-$headers_tag"
  if [ ! -d "$tree/include" ]; then
    rm -rf "$tree"
    git -c advice.detachedHead=false clone -q --depth 1 --branch "$headers_tag" https://github.com/KhronosGroup/Vulkan-Headers.git "$tree"
  fi
  [ "$(git -C "$tree" rev-parse HEAD)" = "$headers_commit" ] || { echo "build: Vulkan-Headers $headers_tag is not $headers_commit" >&2; exit 2; }
  echo "$tree/include"
}

spirv_header() { # spirv_header DIRECTORY
  od -An -v -tx4 -w16 "$root/render/shaders/quad.spv" | awk 'BEGIN { print "static const uint32_t quad_spirv[] = {" }
    { line = "   "; for (i = 1; i <= NF; i++) line = line " 0x" $i "u,"; print line } END { print "};" }' > "$1/quad_spirv.h"
}

sources=("$root/render/src/"*.c "$root/render/shade/src/"*.c "$root/render/raster/src/raster.c" "$root/render/scenes/tests/atlas.c" "$root/render/scenes/tests/scenes.c"
  "$here/src/device.c" "$here/src/resources.c" "$here/src/pipeline.c" "$here/src/frame.c" "$here/src/tiles.c" "$here/tests/golden.c")
flags=(-std=c17 -O2 -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-parameter -I "$root" -I "$here" -I "$here/src" -I "$out/gen")
lavapipe="$(ls /usr/share/vulkan/icd.d/lvp_icd*.json 2> /dev/null | head -n 1)"
[ -n "$lavapipe" ] || { echo "build: no lavapipe ICD (install mesa-vulkan-drivers)" >&2; exit 2; }

case "$mode" in
  headers) fetch_headers ;;
  spirv) spirv_header "${2:?give the directory for quad_spirv.h}" ;;
  plain)
    include="${VULKAN_INCLUDE:-$(fetch_headers)}"
    spirv_header "$out/gen"
    "${CC:-cc}" "${flags[@]}" -I "$include" "${sources[@]}" "$here/src/variant_plain.c" -o "$out/golden" -l:libvulkan.so.1
    env VK_DRIVER_FILES="$lavapipe" VK_ICD_FILENAMES="$lavapipe" NODEVICE_SELECT=1 DISABLE_LAYER_MESA_ANTI_LAG=1 \
      ${VK_ADD_LAYER_PATH:+VK_ADD_LAYER_PATH="$VK_ADD_LAYER_PATH"} timeout 120 "$out/golden" "${JUI_GOLDEN_IMAGES:-}"
    ;;
  sc)
    vksc="${VKSC_ROOT:?set VKSC_ROOT to a Vulkan SC stack built by prototypes/vksc}"
    rm -rf "$out/pc" && mkdir -p "$out/pc"
    cp "$here/sc/quad.json" "$root/render/shaders/quad.spv" "$out/pc/"
    "$vksc/install/bin/pcconvk" --path "$out/pc" --out "$out/gen/quad_cache.h" --hex-bytes --level warning
    "${CC:-cc}" "${flags[@]}" -DJUI_VULKAN_SC -I "$vksc/src/VulkanSC-Headers/include" "${sources[@]}" "$here/src/variant_sc.c" -o "$out/golden" \
      -L "$vksc/install/lib" -lvulkansc -Wl,-rpath,"$vksc/install/lib"
    (
      VKSC_WORK="$vksc" . "$root/prototypes/vksc/env.sh"
      export NODEVICE_SELECT=1 DISABLE_LAYER_MESA_ANTI_LAG=1
      timeout 300 "$out/golden" "${JUI_GOLDEN_IMAGES:-}"
    )
    ;;
  frames)
    include="${VULKAN_INCLUDE:-$(fetch_headers)}"
    spirv_header "$out/gen"
    "${CC:-cc}" "${flags[@]}" -I "$include" "${sources[@]/#*golden.c/$here/tests/frames.c}" "$here/src/variant_plain.c" -o "$out/frames" -l:libvulkan.so.1
    shift
    env VK_DRIVER_FILES="$lavapipe" VK_ICD_FILENAMES="$lavapipe" NODEVICE_SELECT=1 DISABLE_LAYER_MESA_ANTI_LAG=1 JUI_NO_VALIDATION=1 \
      timeout 600 "$out/frames" "$@"
    ;;
  *) echo "build: unknown mode $mode (plain, sc or frames)" >&2; exit 2 ;;
esac
