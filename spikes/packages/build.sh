#!/usr/bin/env bash
# Builds every variant of the packages spike into $OUT. Sourced by run.sh, which sets HERE, OUT and PATH (wasm-ld).
set -euo pipefail

GEN=$OUT/gen
WEB=$OUT/web
NATIVE=$OUT/native
ANDROID=$OUT/android
mkdir -p "$GEN" "$WEB" "$NATIVE" "$ANDROID" "$OUT/bin"

node "$HERE/tools/generate.mjs" "$HERE" "$GEN"
node "$HERE/tools/generate.mjs" "$HERE" "$GEN/bad" "a changed SDK header"
. "$GEN/windows.env"

core_sources=("$HERE/core/core.c" "$HERE/core/sdk.c")
core_api=(core_scene core_frame core_frames core_digest core_placeholders core_package_calls core_quad_count)
sdk_api=(sdk_child_count sdk_child sdk_child_size sdk_place sdk_number sdk_data_count sdk_data_value sdk_text_size
  sdk_text_draw sdk_rect sdk_token sdk_focus sdk_a11y)
includes=(-I "$HERE/sdk" -I "$HERE/core" -I "$HERE/packages" -I "$HERE/records" -I "$GEN")
wasm_flags=(--target=wasm32 -std=c23 -Oz -ffreestanding -nostdlib -fvisibility=hidden -Wall -Wextra -Werror -pedantic
  -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections)

exports() {
  local name
  for name in "$@"; do printf -- '-Wl,--export=%s\n' "$name"; done
}

wasm() {
  local output=$1; shift
  clang "${wasm_flags[@]}" "${includes[@]}" "$@" -o "$WEB/$output"
}

build_reference() {
  mapfile -t api < <(exports "${core_api[@]}" core_register core_load_static)
  wasm monolith.wasm "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    "$HERE/core/load_static.c" "$HERE/packages/basic.c" "$HERE/packages/chart.c" "${api[@]}" \
    -Wl,-z,stack-size=16384 -Wl,--no-growable-memory
  mapfile -t api < <(exports "${core_api[@]}" core_register)
  wasm core_only.wasm "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" "${api[@]}" \
    -Wl,-z,stack-size=16384 -Wl,--no-growable-memory
  wasm basic_selfcontained.wasm "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    "$HERE/packages/basic.c" -Wl,--export=basic_package -Wl,--export-table -Wl,-z,stack-size=1024 -Wl,--no-growable-memory
  mapfile -t api < <(exports "${sdk_api[@]}")
  wasm sdk_only.wasm "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" "${api[@]}" \
    -Wl,-z,stack-size=16384 -Wl,--no-growable-memory
}

build_window() {
  local flags
  mapfile -t api < <(exports "${core_api[@]}" core_register "${sdk_api[@]}")
  read -r -a flags <<< "$core_window_flags"
  wasm core_window.wasm "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_window.c" "${api[@]}" \
    -Wl,--import-memory -Wl,--import-table "${flags[@]}"
  read -r -a flags <<< "$basic_window_flags"
  wasm basic_window.wasm "$HERE/packages/basic.c" -Wl,--import-memory -Wl,--import-table -Wl,--allow-undefined \
    -Wl,--export=basic_package "${flags[@]}"
  read -r -a flags <<< "$chart_window_flags"
  wasm chart_window.wasm "$HERE/packages/chart.c" -Wl,--import-memory -Wl,--import-table -Wl,--allow-undefined \
    -Wl,--export=chart_package "${flags[@]}"
  clang "${wasm_flags[@]}" -I "$HERE/sdk" -I "$HERE/packages" -I "$GEN/bad" "$HERE/packages/chart.c" \
    -Wl,--import-memory -Wl,--import-table -Wl,--allow-undefined -Wl,--export=chart_package "${flags[@]}" \
    -o "$WEB/chart_window_bad_abi.wasm"
  node "$HERE/tools/check_windows.mjs" "$GEN/layout.json" "$WEB" > "$GEN/windows.txt"
}

build_records() {
  mapfile -t api < <(exports "${core_api[@]}" core_connect core_request core_answer core_answer_bytes)
  wasm core_records.wasm "${core_sources[@]}" "$HERE/core/dispatch_records.c" "${api[@]}" \
    -Wl,-z,stack-size=16384 -Wl,--no-growable-memory
  mapfile -t api < <(exports pkg_run pkg_inbox pkg_outbox pkg_inbox_bytes)
  local name
  for name in basic chart; do
    wasm "${name}_records.wasm" "$HERE/packages/$name.c" "$HERE/records/shim_records.c" "-DSHIM_PACKAGE=${name}_package" \
      "${api[@]}" -Wl,-z,stack-size=4096 -Wl,--no-growable-memory
  done
}

build_side() {
  mapfile -t api < <(exports "${core_api[@]}" core_register core_side_base core_side_bytes "${sdk_api[@]}" __stack_pointer)
  wasm core_side.wasm "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_side.c" "${api[@]}" \
    -Wl,-z,stack-size=16384 -Wl,--no-growable-memory -Wl,--export-table -Wl,--growable-table
  local name
  for name in basic chart; do
    wasm "${name}_side.wasm" -fPIC "$HERE/packages/$name.c" -Wl,--experimental-pic -Wl,--shared -Wl,--allow-undefined \
      "-Wl,--export=${name}_package"
  done
}

native_flags=(-std=c23 -D_GNU_SOURCE -O2 -Wall -Wextra -Werror -pedantic "${includes[@]}" -I "$HERE/native")

build_native() {
  local compiler=$1 directory=$2 heap=$3; shift 3
  local flags=("${native_flags[@]}" "$@")
  "$compiler" "${flags[@]}" "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    "$HERE/core/load_static.c" "$HERE/packages/basic.c" "$HERE/packages/chart.c" "$HERE/native/loader_static.c" \
    "$HERE/native/bench_main.c" -o "$directory/bench_static"
  "$compiler" "${flags[@]}" "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    "$HERE/native/loader_dlopen.c" "$HERE/native/$heap" "$HERE/native/bench_main.c" \
    -Wl,--export-dynamic-symbol='sdk_*' -o "$directory/bench_dlopen" -ldl
  local name
  for name in basic chart; do
    printf '{ global: %s_package; local: *; };\n' "$name" > "$directory/$name.map"
    "$compiler" "${flags[@]}" -fPIC -shared "$HERE/packages/$name.c" -Wl,--version-script="$directory/$name.map" \
      -o "$directory/libjui_$name.so"
  done
}

build_libraries() {
  local compiler=$1 ANDROID=$2; shift 2
  local flags=("${native_flags[@]}" -Os -fPIC -shared -Wl,-s "$@")
  printf '{ global: core_*; local: *; };\n' > "$ANDROID/static.map"
  "$compiler" "${flags[@]}" "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    "$HERE/core/load_static.c" "$HERE/packages/basic.c" "$HERE/packages/chart.c" \
    -Wl,--version-script="$ANDROID/static.map" -o "$ANDROID/libjui_static.so"
  printf '{ global: core_*; sdk_*; local: *; };\n' > "$ANDROID/core.map"
  "$compiler" "${flags[@]}" "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    -Wl,--version-script="$ANDROID/core.map" -o "$ANDROID/libjui_core.so"
  printf '{ global: core_*; local: *; };\n' > "$ANDROID/core_only.map"
  "$compiler" "${flags[@]}" "${core_sources[@]}" "$HERE/core/dispatch_direct.c" "$HERE/core/bounds_open.c" \
    -Wl,--version-script="$ANDROID/core_only.map" -o "$ANDROID/libjui_core_only.so"
  local name
  for name in basic chart; do
    printf '{ global: %s_package; local: *; };\n' "$name" > "$ANDROID/$name.map"
    "$compiler" "${flags[@]}" "$HERE/packages/$name.c" -Wl,--version-script="$ANDROID/$name.map" \
      -L "$ANDROID" -l:libjui_core.so -o "$ANDROID/libjui_$name.so"
  done
}

build_android() {
  local ndk_bin=$JUI_NDK/toolchains/llvm/prebuilt/linux-x86_64
  local driver
  driver=$(ls "$ndk_bin"/bin/clang "$ndk_bin"/bin/clang-[0-9]* 2> /dev/null | head -n 1 || true)
  local compiler=("$driver" --target=aarch64-linux-android28 --sysroot="$ndk_bin/sysroot")
  "${compiler[0]}" --version | head -1 > "$ANDROID/compiler.txt"
  local wrapper=$OUT/bin/ndk-clang
  printf '#!/bin/sh\nLD_LIBRARY_PATH=%q exec %q %q %q "$@"\n' "${JUI_NDK_HOST_LIBS:-}" "${compiler[@]}" > "$wrapper"
  chmod +x "$wrapper"
  mkdir -p "$ANDROID/bench"
  build_native "$wrapper" "$ANDROID/bench" heap_bionic.c -Wl,-z,max-page-size=16384
  build_libraries "$wrapper" "$ANDROID" -Wl,-z,max-page-size=16384
}

build_reference
build_window
build_records
build_side
build_native clang "$NATIVE" heap_glibc.c
mkdir -p "$NATIVE/lib"
build_libraries clang "$NATIVE/lib"
if [ -n "${JUI_NDK:-}" ]; then build_android; fi
