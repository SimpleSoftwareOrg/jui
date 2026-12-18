#!/usr/bin/env bash
# platform/web/tests/packages/build.sh OUT: builds the window-linkage toy of the packages spike (spikes/packages: a core, the basic and chart
# packages) for the package loader tests, plus deliberately wrong packages, and a manifest with content-hashed immutable URLs.
# Needs clang with the wasm32 target and lld: CLANG (a path or a name on PATH) and, next to it or on PATH, ld.lld (used as wasm-ld).
# The wrong builds: chart_bad_abi (compiled against another SDK header), chart_bad_catalog (another component list for the catalog),
# chart_outside (linked at the basic window's table base, so its functions lie outside the chart window).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
spike="$(cd "$here/../../../../spikes/packages" && pwd)"
out="$1"
clang="${CLANG:-clang}"
rm -rf "$out"
mkdir -p "$out/bin" "$out/gen" "$out/wasm" "$out/site" "$out/variant"
lld="$(dirname "$(command -v "$clang")")/ld.lld"
[ -x "$lld" ] || lld="$(command -v ld.lld)"
ln -s "$lld" "$out/bin/wasm-ld"
export PATH="$out/bin:$PATH"

node "$spike/tools/generate.mjs" "$spike" "$out/gen"
node "$spike/tools/generate.mjs" "$spike" "$out/gen/bad_abi" "a changed SDK header"
ln -s "$spike/sdk" "$out/variant/sdk"
ln -s "$spike/records" "$out/variant/records"
sed 's/BarChart/BarChart,LineChart/' "$spike/catalogs.tsv" > "$out/variant/catalogs.tsv"
cp "$spike/windows.tsv" "$out/variant/windows.tsv"
node "$spike/tools/generate.mjs" "$out/variant" "$out/gen/bad_catalog"
. "$out/gen/windows.env"
# lld 19 has no --no-stack-first (it places the stack first, at the window's start, which the windows' sizes already include)
for name in core basic chart; do eval "${name}_window_flags=\"\${${name}_window_flags//--no-stack-first/}\""; done

flags=(--target=wasm32 -std=c23 -Oz -ffreestanding -nostdlib -fvisibility=hidden -Wall -Wextra -Wno-c23-extensions
  -Wl,--no-entry -Wl,--strip-all -Wl,--gc-sections)
core_sources=("$spike/core/core.c" "$spike/core/sdk.c" "$spike/core/dispatch_direct.c" "$spike/core/bounds_window.c")
exports=(core_scene core_frame core_frames core_digest core_placeholders core_package_calls core_quad_count core_register
  sdk_child_count sdk_child sdk_child_size sdk_place sdk_number sdk_data_count sdk_data_value sdk_text_size sdk_text_draw sdk_rect sdk_token sdk_focus sdk_a11y)
export_flags=()
for name in "${exports[@]}"; do export_flags+=("-Wl,--export=$name"); done

build() {
  local output="$1" generated="$2"; shift 2
  "$clang" "${flags[@]}" -I "$spike/sdk" -I "$spike/core" -I "$spike/packages" -I "$spike/records" -I "$generated" "$@" -o "$out/wasm/$output.wasm"
}
package() {
  local output="$1" generated="$2" source="$3" name="$4" window_flags="$5"
  read -r -a window <<< "$window_flags"
  build "$output" "$generated" "$spike/packages/$source.c" -Wl,--import-memory -Wl,--import-table -Wl,--allow-undefined "-Wl,--export=${name}_package" "${window[@]}"
}

read -r -a core_flags <<< "$core_window_flags"
build core "$out/gen" "${core_sources[@]}" "${export_flags[@]}" -Wl,--import-memory -Wl,--import-table "${core_flags[@]}"
package basic "$out/gen" basic basic "$basic_window_flags"
package chart "$out/gen" chart chart "$chart_window_flags"
package chart_bad_abi "$out/gen/bad_abi" chart chart "$chart_window_flags"
package chart_bad_catalog "$out/gen/bad_catalog" chart chart "$chart_window_flags"
package chart_outside "$out/gen" chart chart "$basic_window_flags"

node "$here/publish.mjs" "$out/wasm" "$out/gen/layout.json" "$out/site"
