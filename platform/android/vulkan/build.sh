#!/usr/bin/env bash
# platform/android/vulkan/build.sh OUT_DIR: the Vulkan variant of the Android app, for an emulator or a phone.
# The Buck2 toolchain has no Vulkan header and links no libvulkan (gate toolchains/BUCK: the NDK tree keeps no vulkan/ headers, and
# `system_libs` has no vulkan), so, like platform/linux/vulkan/build.sh, this builds outside Buck2:
#   1. Buck2 builds //platform/android:jui_apk (the CPU rasteriser path, the APK that ships and is measured) and the pinned NDK r29,
#      SDK build tools and JDK trees;
#   2. the NDK's clang builds libjuivk.so: the render lane's Vulkan renderer (platform/linux/vulkan/src, unchanged), adapter.c and
#      platform/linux/vulkan/src/tiles.c (glyph tiles of the GPU-form text atlas into the renderer's staging buffer), exporting only juivk_*; libjui.so loads it with dlopen and falls back to the CPU rasteriser without it;
#   3. the APK is repacked with libjuivk.so (and, with JUI_VALIDATION=1, the Khronos validation layer for arm64-v8a), page-aligned
#      with zipalign -P 16 and signed with a throwaway key generated here, used once and deleted. No key is kept or committed.
# Vulkan-Headers come pinned from KhronosGroup into JUI_ANDROID_CACHE (the tag platform/linux/vulkan/build.sh uses); the validation
# layer is the vulkan-sdk-1.4.341.0 release, checked by SHA-256. Writes OUT_DIR/jui-vulkan.apk and OUT_DIR/libjuivk.so.
# JUI_HOST_LIBS: a directory of host libraries the NDK's lld loads (libxml2.so.2) when the machine lacks them.
set -euo pipefail
out="${1:?usage: build.sh OUT_DIR}"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
cache="${JUI_ANDROID_CACHE:?set JUI_ANDROID_CACHE to a cache directory}"
buck2="${BUCK2:-gate/tools/buck2}"
config=(--config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple --show-full-output)
headers_tag=v1.3.275
headers_commit=217e93c664ec6704ec2d8c36fa116c1a4a1e2d40
layer_version=1.4.341.0
layer_sha256=89f1df63e1d84d5a5d7c2be63b894811393c400cc6df409e976f5af3832ded83
mkdir -p "$out" "$cache"
out="$(cd "$out" && pwd)"
work="$(mktemp -d "$cache/build.XXXXXX")"
trap 'rm -rf -- "${work:?}"' EXIT

built() { awk -v label="$1" '$1 == label { print $2 }' "$work/listing"; }

cd "$root"
"$buck2" build "${config[@]}" --target-platforms toolchains//:android_release //platform/android:jui_apk > "$work/listing"
"$buck2" build "${config[@]}" --target-platforms prelude//platforms:default toolchains//:ndk toolchains//:android_build_tools toolchains//:jdk \
  >> "$work/listing"
apk="$(built jui//platform/android:jui_apk)"
ndk="$(built toolchains//:ndk)/android-ndk-r29/toolchains/llvm/prebuilt/linux-x86_64"
tools="$(built toolchains//:android_build_tools)/android-15"
jdk="$(ls -d "$(built toolchains//:jdk)"/jdk-*)"

headers() {
  local tree="$cache/Vulkan-Headers-$headers_tag"
  if [ ! -d "$tree/include" ]; then
    rm -rf "$tree"
    git -c advice.detachedHead=false clone -q --depth 1 --branch "$headers_tag" https://github.com/KhronosGroup/Vulkan-Headers.git "$tree"
  fi
  [ "$(git -C "$tree" rev-parse HEAD)" = "$headers_commit" ] || { echo "build: Vulkan-Headers $headers_tag is not $headers_commit" >&2; exit 2; }
  echo "$tree/include"
}

spirv_header() {
  od -An -v -tx4 -w16 "$root/render/shaders/quad.spv" | awk 'BEGIN { print "static const uint32_t quad_spirv[] = {" }
    { line = "   "; for (i = 1; i <= NF; i++) line = line " 0x" $i "u,"; print line } END { print "};" }' > "$work/quad_spirv.h"
}

compile() {
  local vulkan="$root/platform/linux/vulkan"
  export LD_LIBRARY_PATH="${JUI_HOST_LIBS:+$JUI_HOST_LIBS:}${LD_LIBRARY_PATH:-}"
  printf '{\n  global:\n    juivk_start;\n    juivk_atlas;\n    juivk_tile;\n    juivk_draw;\n    juivk_part;\n    juivk_pixels;\n    juivk_messages;\n    juivk_stop;\n  local:\n    *;\n};\n' > "$work/exports.map"
  "$ndk/bin/clang-21" --target=aarch64-linux-android28 --sysroot="$ndk/sysroot" -std=c17 -O2 -fPIC -ffp-contract=off \
    -Wall -Wextra -Werror -Wno-unused-parameter -I "$root" -I "$vulkan" -I "$vulkan/src" -I "$here" -I "$work" -I "$(headers)" \
    "$vulkan/src/device.c" "$vulkan/src/resources.c" "$vulkan/src/pipeline.c" "$vulkan/src/frame.c" "$vulkan/src/variant_plain.c" \
    "$vulkan/src/tiles.c" "$here/adapter.c" -shared -o "$out/libjuivk.so" -fuse-ld=lld -Wl,--no-undefined -Wl,-z,max-page-size=16384 \
    -Wl,-z,common-page-size=16384 -Wl,--version-script="$work/exports.map" -Wl,--gc-sections -lvulkan -llog
  "$ndk/bin/llvm-strip" --strip-unneeded "$out/libjuivk.so"
}

layer() {
  local archive="$cache/vvl-android-$layer_version.tar.gz"
  [ -f "$archive" ] || curl -sSfL --retry 5 --retry-all-errors -o "$archive" \
    "https://github.com/KhronosGroup/Vulkan-ValidationLayers/releases/download/vulkan-sdk-$layer_version/android-binaries-$layer_version.tar.gz"
  echo "$layer_sha256  $archive" | sha256sum -c --quiet - || { echo "build: validation layer archive does not match its SHA-256" >&2; exit 2; }
  tar -xzf "$archive" -C "$work" "android-binaries-$layer_version/arm64-v8a/libVkLayer_khronos_validation.so"
  cp "$work/android-binaries-$layer_version/arm64-v8a/libVkLayer_khronos_validation.so" "$work/tree/lib/arm64-v8a/"
}

repack() {
  mkdir -p "$work/tree"
  (cd "$work/tree" && unzip -q "$apk")
  cp "$out/libjuivk.so" "$work/tree/lib/arm64-v8a/"
  [ "${JUI_VALIDATION:-0}" != 1 ] || layer
  rm -rf "$work/tree/META-INF"
  local names
  names=$(cd "$work/tree" && find . -type f | sed 's|^\./||' | LC_ALL=C sort)
  local entries=()
  while IFS= read -r name; do entries+=(-C "$work/tree" "$name"); done <<< "$names"
  "$jdk/bin/java" -m jdk.jartool/sun.tools.jar.Main --create --file "$work/packed.apk" --no-compress --no-manifest \
    --date=1980-01-01T00:00:02Z "${entries[@]}"
  LD_LIBRARY_PATH="$tools/lib64" "$tools/zipalign" -f -P 16 4 "$work/packed.apk" "$work/aligned.apk"
}

sign() {
  local secret
  secret="$(head -c 24 /dev/urandom | od -An -tx1 | tr -d ' \n')"
  "$jdk/bin/keytool" -genkeypair -keystore "$work/throwaway.p12" -storetype PKCS12 -storepass "$secret" -alias throwaway \
    -keyalg RSA -keysize 2048 -validity 2 -dname "CN=JUI throwaway debug key" > /dev/null 2>&1
  "$jdk/bin/java" -jar "$tools/lib/apksigner.jar" sign --ks "$work/throwaway.p12" --ks-pass "pass:$secret" --ks-key-alias throwaway \
    --min-sdk-version 28 --alignment-preserved true --v1-signing-enabled false --v2-signing-enabled true --v3-signing-enabled true \
    --v4-signing-enabled false --out "$out/jui-vulkan.apk" "$work/aligned.apk"
  "$jdk/bin/java" -jar "$tools/lib/apksigner.jar" verify "$out/jui-vulkan.apk"
}

spirv_header
compile
repack
sign
echo "build: $out/jui-vulkan.apk ($(wc -c < "$out/jui-vulkan.apk") bytes), libjuivk.so $(wc -c < "$out/libjuivk.so") bytes"
