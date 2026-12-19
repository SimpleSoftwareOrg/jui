#!/usr/bin/env bash
# platform/android/vulkan/host.sh: the Android surface sequence on the host, under the Khronos validation layer.
# host_cycles.c drives platform/android/lifecycle through 1,000 rounds of leave, come back and rotate, and does what the Android present
# path does with the render lane's Vulkan renderer: restart it when the window size changes, draw when the lifecycle says so, and upload
# one glyph tile per frame through tiles.c (every other start skips the whole-atlas upload, as the GPU-form text atlas does). It runs on
# lavapipe only, with validation on (synchronisation validation included), and exits 0 only with zero validation messages, no failed
# start or frame and a balanced lifecycle. The emulator cannot run the layer: the arm64 layer aborts under the x86_64 image's ARM
# translation, so validation of this path happens here. Builds outside Buck2 like platform/linux/vulkan/build.sh (the toolchain has no
# Vulkan); Vulkan-Headers come pinned into JUI_ANDROID_CACHE (VULKAN_INCLUDE overrides); VK_ADD_LAYER_PATH names the layer's
# directory if it is not installed.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_ANDROID_CACHE:?set JUI_ANDROID_CACHE to a cache directory}"
headers_tag=v1.3.275
headers_commit=217e93c664ec6704ec2d8c36fa116c1a4a1e2d40
out="$cache/host"
mkdir -p "$out"

headers() {
  local tree="$cache/Vulkan-Headers-$headers_tag"
  if [ ! -d "$tree/include" ]; then
    rm -rf "$tree"
    git -c advice.detachedHead=false clone -q --depth 1 --branch "$headers_tag" https://github.com/KhronosGroup/Vulkan-Headers.git "$tree"
  fi
  [ "$(git -C "$tree" rev-parse HEAD)" = "$headers_commit" ] || { echo "host: Vulkan-Headers $headers_tag is not $headers_commit" >&2; exit 2; }
  echo "$tree/include"
}
include="${VULKAN_INCLUDE:-$(headers)}"
od -An -v -tx4 -w16 "$root/render/shaders/quad.spv" | awk 'BEGIN { print "static const uint32_t quad_spirv[] = {" }
  { line = "   "; for (i = 1; i <= NF; i++) line = line " 0x" $i "u,"; print line } END { print "};" }' > "$out/quad_spirv.h"

vulkan="$root/platform/linux/vulkan"
sources=("$root/platform/android/lifecycle/src/"*.c "$root/render/src/"*.c "$root/render/shade/src/"*.c "$root/render/scenes/tests/atlas.c"
  "$root/render/scenes/tests/scenes.c" "$vulkan/src/device.c" "$vulkan/src/resources.c" "$vulkan/src/pipeline.c" "$vulkan/src/frame.c"
  "$vulkan/src/variant_plain.c" "$vulkan/src/tiles.c" "$here/host_cycles.c")
"${CC:-cc}" -std=c17 -O2 -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-parameter -I "$root" -I "$vulkan" -I "$vulkan/src" -I "$here" -I "$out" \
  -I "$include" "${sources[@]}" -o "$out/host_cycles" -l:libvulkan.so.1 -lm
lavapipe="$(ls /usr/share/vulkan/icd.d/lvp_icd*.json 2> /dev/null | head -n 1)"
[ -n "$lavapipe" ] || { echo "host: no lavapipe ICD (install mesa-vulkan-drivers)" >&2; exit 2; }
env VK_DRIVER_FILES="$lavapipe" VK_ICD_FILENAMES="$lavapipe" NODEVICE_SELECT=1 DISABLE_LAYER_MESA_ANTI_LAG=1 timeout 1800 "$out/host_cycles"
