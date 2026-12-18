#!/usr/bin/env bash
# Builds the Khronos Vulkan SC developer stack from $VKSC_WORK/src (fetch_sources.sh) into $VKSC_WORK/install.
# Usage: build_stack.sh [component...]. VKSC_WORK defaults to work/ beside this script (ignored by git); J is the build's parallelism.
set -euo pipefail
R="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
W=${VKSC_WORK:-$R/work}
S=$W/src
B=$W/build
I=$W/install
export TMPDIR=$W/tmp
J=${J:-6}
PYTHON3=${PYTHON3:-/usr/bin/python3}
mkdir -p "$B/logs" "$I" "$TMPDIR"

common=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$I"
        -DCMAKE_PREFIX_PATH="$I" -DCMAKE_INSTALL_LIBDIR=lib -DPython3_EXECUTABLE="$PYTHON3"
        -Dvalijson_DIR="$R/shims/valijson" -Dhashlib_DIR="$R/shims/hashlib" -Dcxxopts_DIR="$R/shims/cxxopts" -DVKSC_SOURCES="$S")

step() {
  local name=$1 src=$2; shift 2
  echo "=== $name ($(date +%T))"
  local t0=$SECONDS
  cmake -S "$src" -B "$B/$name" "${common[@]}" "$@" > "$B/logs/$name.configure.log" 2>&1 \
    || { tail -30 "$B/logs/$name.configure.log"; exit 1; }
  cmake --build "$B/$name" -j "$J" > "$B/logs/$name.build.log" 2>&1 \
    || { grep -E 'error|Error' "$B/logs/$name.build.log" | head -30; tail -15 "$B/logs/$name.build.log"; exit 1; }
  cmake --install "$B/$name" > "$B/logs/$name.install.log" 2>&1
  echo "    ok in $((SECONDS - t0)) s"
}

headers()   { step headers   "$S/VulkanSC-Headers" -DGEN_VULKANSC_COMBINED=ON -DVULKAN_HEADERS_ENABLE_TESTS=OFF; }
spvheaders(){ step spvheaders "$S/SPIRV-Headers" -DSPIRV_HEADERS_ENABLE_TESTS=OFF -DSPIRV_HEADERS_ENABLE_INSTALL=ON; }
spvtools()  { step spvtools  "$S/SPIRV-Tools" -DSPIRV-Headers_SOURCE_DIR="$S/SPIRV-Headers" \
                -DSPIRV_SKIP_TESTS=ON -DSPIRV_WERROR=OFF -DSPIRV_TOOLS_BUILD_STATIC=ON; }
glslang()   { step glslang   "$S/glslang" -DENABLE_OPT=OFF -DGLSLANG_TESTS=OFF -DGLSLANG_ENABLE_INSTALL=ON \
                -DENABLE_HLSL=OFF; }
jsoncpp()   { step jsoncpp   "$S/OpenXR-SDK/src/external/jsoncpp" -DJSONCPP_WITH_TESTS=OFF \
                -DJSONCPP_WITH_POST_BUILD_UNITTEST=OFF -DJSONCPP_WITH_EXAMPLE=OFF -DBUILD_SHARED_LIBS=OFF \
                -DBUILD_STATIC_LIBS=ON -DBUILD_OBJECT_LIBS=OFF -DCMAKE_POSITION_INDEPENDENT_CODE=ON; }
cxxopts()   { step cxxopts   "$S/KTX-Software/external/cxxopts" -DCXXOPTS_BUILD_EXAMPLES=OFF -DCXXOPTS_BUILD_TESTS=OFF \
                -DCXXOPTS_ENABLE_INSTALL=ON; }
utils()     { step utils     "$S/VulkanSC-Utility-Libraries" -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF; }
loader()    { step loader    "$S/VulkanSC-Loader" -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF \
                -DBUILD_WSI_XCB_SUPPORT=OFF -DBUILD_WSI_XLIB_SUPPORT=OFF -DBUILD_WSI_XLIB_XRANDR_SUPPORT=OFF \
                -DBUILD_WSI_WAYLAND_SUPPORT=OFF; }
pcutil()    { step pcutil    "$S/VulkanSC-pcutil" -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF -DBUILD_WERROR=OFF \
                -DBUILD_JSON_GEN_LAYER=OFF -DPCU_ENABLE_INSTALL=ON -DPCJSON_ENABLE_INSTALL=ON; }
emulation() { step emulation "$S/VulkanSC-Emulation" -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF -DBUILD_WERROR=OFF \
                -DBUILD_WSI_XCB_SUPPORT=OFF; }
tools()     { step tools     "$S/VulkanSC-Tools" -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF -DBUILD_CUBE=OFF -DBUILD_ICD=OFF -DBUILD_VKSC_DEVSIM=OFF -DVULKAN_UTILITY_LIBRARIES_INSTALL_DIR="$I" \
                -DBUILD_WSI_XCB_SUPPORT=OFF -DBUILD_WSI_XLIB_SUPPORT=OFF -DBUILD_WSI_WAYLAND_SUPPORT=OFF; }
vvl()       { J=${VVL_J:-4} step vvl "$S/VulkanSC-ValidationLayers" -DBUILD_TESTS=OFF -DUPDATE_DEPS=OFF \
                -DBUILD_WERROR=OFF -DUSE_MIMALLOC=OFF -DBUILD_WSI_XCB_SUPPORT=OFF -DBUILD_WSI_XLIB_SUPPORT=OFF \
                -DBUILD_WSI_WAYLAND_SUPPORT=OFF -DUSE_CUSTOM_HASH_MAP=OFF; }

all=(headers spvheaders spvtools glslang jsoncpp utils loader pcutil emulation tools vvl)
for c in "${@:-${all[@]}}"; do "$c"; done
