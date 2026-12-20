#!/usr/bin/env bash
# platform/linux/build.sh: builds jui-linux, the Linux driver (#23): its own Wayland wire client (no libwayland), xdg-shell with
# JUI-drawn decorations, fractional scale through wp_viewporter, pointer, keyboard through xkbcommon (keymap, compose for dead
# keys), IME through text-input-v3. The window opens an A2UI session with an agent through platform/linux/transport and the protocol,
# runs the render core (platform/native/driver) and draws its frames through the Vulkan renderer (lavapipe) or the CPU rasteriser into
# wl_shm buffers. The Buck2 toolchain has no xkbcommon and no Vulkan, so this builds outside Buck2 with clang (CC; text/msdf uses clang
# builtins) against libxkbcommon.so.0 and libvulkan.so.1, from the sources of the libraries the Buck2 targets //platform/linux/client,
# //platform/linux/input and //platform/linux/access build and test. The xkbcommon headers and the protocol XML that
# wayland/src/opcodes.h is generated from come from pinned upstream tags into JUI_RENDER_CACHE (XKBCOMMON_INCLUDE overrides), checked
# by SHA-256. Needs the gate submodule (gate/rt). Every source compiles to its own object under JUI_RENDER_CACHE/linux/obj (JOBS at a
# time, default 8) and each binary links with a link map beside it (OUTPUT.map, read by budget.sh). Output: JUI_RENDER_CACHE/linux/
# jui-linux, jui-replay (#26: replays an uploaded replay ring against the session's messages, no window) and the font chunks beside them
# in fonts/.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_RENDER_CACHE:?set JUI_RENDER_CACHE to a cache directory}"
out="$cache/linux"
mkdir -p "$out/gen/xkbcommon" "$out/xml"
xkb_tag=xkbcommon-1.7.0
wayland_tag=1.24.0
protocols_tag=1.45

fetch() { # fetch PATH URL SHA256
  echo "$3  $1" | sha256sum -c --quiet - > /dev/null 2>&1 || curl -fsSL -o "$1" "$2"
  echo "$3  $1" | sha256sum -c --quiet - || { echo "build: $1 does not match its pinned SHA-256" >&2; exit 1; }
}

headers() {
  local xkb=https://raw.githubusercontent.com/xkbcommon/libxkbcommon/$xkb_tag/include/xkbcommon
  fetch "$out/gen/xkbcommon/xkbcommon.h" "$xkb/xkbcommon.h" 8804f594820e0df2758e696bda6391e80494dece3c3eacc6c46a4be13cdd4df1
  fetch "$out/gen/xkbcommon/xkbcommon-compose.h" "$xkb/xkbcommon-compose.h" 96c4417ea8b0d45e3c32b887255edeb34e307c119235769d9898ad93ba4405e7
  fetch "$out/gen/xkbcommon/xkbcommon-keysyms.h" "$xkb/xkbcommon-keysyms.h" b8f0d3db67fdf3058700a7013fb404b2b0d43f89862a2cf3bcbb047960191231
  fetch "$out/gen/xkbcommon/xkbcommon-names.h" "$xkb/xkbcommon-names.h" 7de3669465312b5b00d0b70490aabfb3557726b8ed152fd21db06df64516a578
  fetch "$out/gen/xkbcommon/xkbcommon-compat.h" "$xkb/xkbcommon-compat.h" 0b4daef35b0fdc6713d6f4645b7182c08176c6d9a436b0e11eecdaceb4e83ea2
}

protocols() {
  local wayland=https://gitlab.freedesktop.org/wayland/wayland/-/raw/$wayland_tag/protocol
  local extra=https://gitlab.freedesktop.org/wayland/wayland-protocols/-/raw/$protocols_tag
  fetch "$out/xml/wayland.xml" "$wayland/wayland.xml" 60abb5864546288a660f3d8af0c838fc87c85bb386582da23e52cb8476e9adbf
  fetch "$out/xml/xdg-shell.xml" "$extra/stable/xdg-shell/xdg-shell.xml" 9d9e27038ca722f159a361293f8c6cd270dab907ab52de5b8ecfbb8d6b9651c2
  fetch "$out/xml/viewporter.xml" "$extra/stable/viewporter/viewporter.xml" dcb12279a03746301fe490aaed4b38a403485a925abfce2ccfceb644e104fe71
  fetch "$out/xml/fractional-scale-v1.xml" "$extra/staging/fractional-scale/fractional-scale-v1.xml" 5941de5d28f427ecdadddc8623a6f6af0a30b0ab4726847236ba7a7652b81316
  fetch "$out/xml/text-input-unstable-v3.xml" "$extra/unstable/text-input/text-input-unstable-v3.xml" 2d08f2cddb463e169c23f1c34769de12ae255540e51ee8f515b54667d60b90ba
  fetch "$out/xml/cursor-shape-v1.xml" "$extra/staging/cursor-shape/cursor-shape-v1.xml" bb57d91e53a79dadab7c612dab87c233393cee73673feefa7442cfbfdd9aed2f
  python3 -I "$here/wayland/tools/opcodes.py" "$out/xml" "$here/wayland/src/opcodes.h" --check
}

headers
protocols
mkdir -p "$out/fonts" && cp "$root/tools/fonts/chunks/"*.ttf "$out/fonts/"
vulkan_include="${VULKAN_INCLUDE:-$(JUI_RENDER_CACHE="$cache" "$here/vulkan/build.sh" headers)}"
"$here/vulkan/build.sh" spirv "$out/gen"
libraries=(records protocol protocol/json core/a11y core/arena core/components/basic core/data core/draw core/engine core/eval core/expr core/frame
  core/host core/regex core/replay core/scroll core/snapshot core/tables icons render render/paint render/shade render/raster render/images theme text/atlas
  text/breaks text/edit text/font text/glyph text/layout text/msdf platform/native/driver platform/native/packages platform/native/replay
  platform/linux/transport platform/linux/input platform/linux/access platform/linux/atspi platform/linux/client platform/linux/fallback platform/linux/launch platform/native/save
  packages/nav packages/overlay packages/table packages/form packages/display packages/pos packages/chart packages/edit)
sources=("$root/platform/native/apps/src/desktop.c" "$root/platform/native/apps/src/names.c" "$root/protocol/catalogs/"*.c "$here/wayland/src/"*.c "$here/vulkan/src/device.c"
  "$here/vulkan/src/resources.c" "$here/vulkan/src/pipeline.c" "$here/vulkan/src/frame.c" "$here/vulkan/src/tiles.c"
  "$here/vulkan/src/variant_plain.c")
for library in "${libraries[@]}"; do sources+=("$root/$library/src/"*.c); done
window=() replay=()
for file in "$here/app/src/"*.c; do case "$file" in */replay.c) replay+=("$file") ;; */fonts.c) window+=("$file"); replay+=("$file") ;; *) window+=("$file") ;; esac; done
flags=(-std=c17 -O2 -ffp-contract=off -ffunction-sections -fdata-sections -Wall -Wextra -Wpedantic -Werror -Wno-overlength-strings
  -I "$root" -I "$root/gate" -I "$here/wayland" -I "$here/wayland/src" -I "$here/vulkan" -I "$here/vulkan/src" -I "$out/gen"
  -I "$vulkan_include")
object() { echo "$out/obj/${1#"$root/"}.o"; }
compile() { # compile SOURCE: its object under obj/ by its path in the tree, so the link map names the library each byte comes from
  local target; target="$(object "$1")"
  mkdir -p "$(dirname "$target")" && "${CC:-clang}" "${flags[@]}" -c "$1" -o "$target"
}
link() { # link OUTPUT SOURCES...: OUTPUT and its link map OUTPUT.map (platform/linux/budget.sh reads it)
  local output="$1" objects=() file; shift
  for file in "$@"; do objects+=("$(object "$file")"); done
  "${CC:-clang}" "${objects[@]}" -o "$output" -Wl,--gc-sections -Wl,-Map="$output.map" -l:libxkbcommon.so.0 -l:libvulkan.so.1 -lm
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
link "$out/jui-replay" "${sources[@]}" "${replay[@]}"
echo "build: $out/jui-linux $out/jui-replay"
