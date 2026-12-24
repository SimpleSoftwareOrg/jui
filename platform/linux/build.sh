#!/usr/bin/env bash
# platform/linux/build.sh: builds jui-linux, the Linux driver (#23): its own Wayland wire client (no libwayland), xdg-shell with
# JUI-drawn decorations, fractional scale through wp_viewporter, pointer, keyboard through xkbcommon (keymap, compose for dead
# keys), IME through text-input-v3. The window opens an A2UI session with an agent through platform/linux/transport and the protocol,
# runs the render core (platform/native/driver) and draws its frames through the Vulkan renderer (lavapipe) or the CPU rasteriser into
# wl_shm buffers. The gate has no Vulkan headers yet (#596), so this builds outside Buck2 with clang (CC; text/msdf uses clang
# builtins) against libvulkan.so.1, from the sources of the libraries the Buck2 targets //platform/linux/client, //platform/linux/input,
# //platform/linux/access and //platform/linux/wayland build and test; libxkbcommon.so.0 is loaded at run time (wayland/open/xkb_open.c).
# The protocol XML that wayland/src/opcodes.h is generated from is in wayland/xml, checked against its SHA-256 sums (wayland:protocol_xml),
# and vulkan/src/quad_spirv.h is checked against render/shaders/quad.spv.
# Needs the gate submodule (gate/rt). Every source compiles to its own object under JUI_RENDER_CACHE/linux/obj (JOBS at a
# time, default 8) and jui-linux links with a link map beside it (OUTPUT.map, read by budget.sh). jui-replay (#26: replays an uploaded
# replay ring against the session's messages, no window) is the Buck2 target //platform/linux:jui-replay. Output: JUI_RENDER_CACHE/linux/
# jui-linux, jui-replay and the font chunks beside them in fonts/.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
profile="${JUI_PROFILE:-default}"
case "$profile" in
  default)
    out="$cache/linux"
    profile_flags=()
    ;;
  desktop)
    out="$cache/linux-desktop"
    profile_flags=(-DJUI_LOG_CAP=4 -DJUI_LOG_TEXT_BYTES=262144 -DJUI_LOG_LINE_CAP=8192 -DJUI_LOG_LINE_BYTES=1024)
    ;;
  *)
    echo "build: unknown JUI_PROFILE '$profile' (expected default or desktop)" >&2
    exit 1
    ;;
esac
mkdir -p "$out/gen"

protocols() { # wayland/src/opcodes.h against the protocol XML of wayland/xml, as //platform/linux/wayland:protocol_xml checked it (SHA-256)
  python3 -I "$here/wayland/tools/opcodes.py" "$(built //platform/linux/wayland:protocol_xml)" "$here/wayland/src/opcodes.h" --check
}

mkdir -p "$out/fonts" && cp "$root/tools/fonts/chunks/"*.ttf "$out/fonts/"
cd "$root"
"${BUCK2:-gate/tools/buck2}" build --config-file .github/ci/local.buckconfig --console simple --show-full-output //platform/linux:jui-replay //platform/linux/wayland:protocol_xml > "$out/buck.listing"
built() { awk -v target="$1" 'index($1, target) > 0 { print $2 }' "$out/buck.listing"; }
cp -f "$(built //platform/linux:jui-replay)" "$out/jui-replay"
protocols
vulkan_include="${VULKAN_INCLUDE:-$(JUI_RENDER_CACHE="$cache" "$here/vulkan/build.sh" headers)}"
"$here/vulkan/build.sh" spirv "$out/gen"
cmp -s "$out/gen/quad_spirv.h" "$here/vulkan/src/quad_spirv.h" || { echo "build: vulkan/src/quad_spirv.h is not render/shaders/quad.spv (platform/linux/vulkan/build.sh spirv platform/linux/vulkan/src)" >&2; exit 1; }
libraries=(records protocol protocol/json core/a11y core/arena core/bytes core/components/basic core/data core/draw core/engine core/eval core/expr core/frame
  core/log core/host core/regex core/replay core/scroll core/snapshot core/tables icons render render/paint render/shade render/raster theme text/atlas
  text/breaks text/edit text/font text/glyph text/layout text/msdf platform/native/driver platform/native/packages platform/native/replay
  platform/linux/transport platform/linux/input platform/linux/access platform/linux/atspi platform/linux/client platform/linux/fallback platform/linux/launch platform/native/save
  packages/nav packages/overlay packages/table packages/form packages/display packages/pos packages/chart packages/edit packages/log packages/dock
  packages/shared packages/work packages/code packages/track packages/mark)
sources=("$root/platform/native/apps/src/desktop.c" "$root/platform/native/apps/src/names.c" "$root/protocol/catalogs/"*.c "$here/wayland/src/"*.c "$here/vulkan/src/device.c"
  "$here/vulkan/src/resources.c" "$here/vulkan/src/pipeline.c" "$here/vulkan/src/frame.c" "$here/vulkan/src/tiles.c"
  "$here/vulkan/src/variant_plain.c")
sources+=("$here/wayland/open/xkb_open.c")
for library in "${libraries[@]}"; do sources+=("$root/$library/src/"*.c); done
# not in the target: platform/native/driver/src/silent.c
# the window records (driver/src/record.c); silent.c is the same driver without a recorder, for //platform/native/driver:plain
for index in "${!sources[@]}"; do case "${sources[$index]}" in */driver/src/silent.c) unset "sources[$index]" ;; esac; done
window=()
for file in "$here/app/src/"*.c; do case "$file" in */replay.c) ;; *) window+=("$file") ;; esac; done
flags=(-std=c17 -O2 -ffp-contract=off -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror -Wno-overlength-strings
  -I "$root" -I "$root/gate" -I "$here/wayland" -I "$here/wayland/src" -I "$here/vulkan" -I "$here/vulkan/src" -I "$out/gen"
  -I "$vulkan_include" "${profile_flags[@]}")
object() { echo "$out/obj/${1#"$root/"}.o"; }
compile() { # compile SOURCE: its object under obj/ by its path in the tree, so the link map names the library each byte comes from
  local target; target="$(object "$1")"
  mkdir -p "$(dirname "$target")" && "${CC:-clang}" "${flags[@]}" -c "$1" -o "$target"
}
link() { # link OUTPUT SOURCES...: OUTPUT and its link map OUTPUT.map (platform/linux/budget.sh reads it)
  local output="$1" objects=() file; shift
  for file in "$@"; do objects+=("$(object "$file")"); done
  "${CC:-clang}" "${objects[@]}" -o "$output" -Wl,--gc-sections -Wl,-Map="$output.map" -l:libvulkan.so.1 -lm
}
rm -rf "$out/obj"
running=0
for file in "${sources[@]}" "$here/app/src/"*.c; do
  compile "$file" &
  running=$((running + 1))
  if [ "$running" -ge "${JOBS:-8}" ]; then wait -n; running=$((running - 1)); fi
done
while [ "$running" -gt 0 ]; do wait -n; running=$((running - 1)); done
link "$out/jui-linux" "${sources[@]}" "${window[@]}"
echo "build: $out/jui-linux $out/jui-replay"
