#!/usr/bin/env bash
# Fetches and builds the plain-Vulkan pieces the spikes need and the host does not have:
# Vulkan-Headers and the Khronos validation layer (VVL), pinned to the system loader's SDK tag.
# Everything goes under $JUI_CACHE.
set -euo pipefail
: "${JUI_CACHE:=${XDG_CACHE_HOME:-$HOME/.cache}/jui-render}"
TAG=${VK_SDK_TAG:-vulkan-sdk-1.4.341.0}
JOBS=${JOBS:-8}
SRC=$JUI_CACHE/src
BLD=$JUI_CACHE/build
INS=$JUI_CACHE/install
mkdir -p "$SRC" "$BLD" "$INS" "$JUI_CACHE/tmp"
export TMPDIR=$JUI_CACHE/tmp

clone() {
  local name=$1 ref=$2
  if [ ! -d "$SRC/$name/.git" ]; then
    git init -q "$SRC/$name"
    git -C "$SRC/$name" remote add origin "https://github.com/KhronosGroup/$name.git"
  fi
  git -C "$SRC/$name" fetch -q --depth 1 origin "$ref"
  git -C "$SRC/$name" checkout -q FETCH_HEAD
  echo "$name $(git -C "$SRC/$name" rev-parse --short=12 HEAD)"
}

known_good() {
  python3 -I - "$SRC/Vulkan-ValidationLayers/scripts/known_good.json" "$1" <<'PY'
import json, sys
for repo in json.load(open(sys.argv[1]))["repos"]:
    if repo["name"] == sys.argv[2]:
        print(repo["commit"])
PY
}

build() {
  local name=$1; shift
  cmake -S "$SRC/$name" -B "$BLD/$name" -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX="$INS" -DCMAKE_PREFIX_PATH="$INS" -DCMAKE_INSTALL_LIBDIR=lib "$@" > "$BLD/$name.configure.log"
  cmake --build "$BLD/$name" -j "$JOBS" > "$BLD/$name.build.log"
  cmake --install "$BLD/$name" > "$BLD/$name.install.log"
}

clone Vulkan-ValidationLayers "$TAG"
clone Vulkan-Headers "$TAG"
clone Vulkan-Utility-Libraries "$TAG"
clone SPIRV-Headers "$(known_good SPIRV-Headers)"
clone SPIRV-Tools "$(known_good SPIRV-Tools)"

build Vulkan-Headers -DVULKAN_HEADERS_ENABLE_TESTS=OFF
build SPIRV-Headers -DSPIRV_HEADERS_ENABLE_TESTS=OFF
build SPIRV-Tools -DSPIRV-Headers_SOURCE_DIR="$SRC/SPIRV-Headers" -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF
build Vulkan-Utility-Libraries -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF
build Vulkan-ValidationLayers -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF -DBUILD_WERROR=OFF \
  -DUSE_MIMALLOC=OFF -DUSE_CUSTOM_HASH_MAP=OFF -DBUILD_WSI_XCB_SUPPORT=OFF -DBUILD_WSI_XLIB_SUPPORT=OFF \
  -DBUILD_WSI_WAYLAND_SUPPORT=OFF
ls "$INS/share/vulkan/explicit_layer.d"
