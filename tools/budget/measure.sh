#!/usr/bin/env bash
# tools/budget/measure.sh TARGET OUT: the numbers of TARGET (a key of .targets in budgets.json), written to OUT as one JSON object.
# Builds, for the target's platform, its artefact (the file that ships) and the libraries its owned RAM is counted from (ram_from), then
# the pinned LLVM of the gate (//tools/llvm:llvm, the tree the build itself used). Measures:
#   owned_ram_bytes      the sizes of the data and bss symbols (llvm-nm types D d B b S s G g V v) of ram_from: the library's static data,
#                        its fixed pools included. On wasm32 every data symbol is D, read-only ones too: wasm has no read-only memory.
#   cpu_fallback_owned_ram_bytes   only for a target with `cpu_fallback_ram_from`: the same sum over those libraries, the CPU-rasteriser
#                        build (its full CPU glyph atlas), which GPU builds do not link
#   file_bytes           the artefact as built
#   stripped_bytes       the artefact after llvm-strip (--strip-all; --strip-unneeded for a static archive, which must still link)
#   gz_bytes, br_bytes   the stripped artefact after gzip -9 and brotli -q 11 (null without a brotli on PATH)
#   linear_memory_bytes  wasm32 only: the module's fixed linear memory (stack included), from its memory section
#   window_bytes, window_used_bytes   only for a target with `window` in budgets.json (a package of the web, linked into one window of
#                        the shared memory by tools/packages): the window's size in catalogs/windows.tsv, and how much of it the module's
#                        data and stack use (tools/packages/window.awk)
#   over_gz_bytes        only for a target with `over` in budgets.json: gz_bytes less those of that artefact, measured the same way
#   apk_bytes            only for a target with `package` in budgets.json: that target's output (the signed APK) as built
#   js_bytes, js_gz_bytes, total_gz_bytes   only for a target with `ships_dir` (and `ships_except`) in budgets.json: the JS files of that
#                        directory that ship with the artefact (every .js file but the ones named in `ships_except`), as they are and each
#                        after gzip -9, summed (minified first by tools/web/minify.sh when the target says `ships_minified`); total_gz_bytes is gz_bytes + js_gz_bytes (the "core + basic + JS" number of the plan)
# Run from the repository root. BUCK2 is the Buck2 command (default gate/tools/buck2); BUCK2_CONFIG a --config-file for it (default
# .github/ci/local.buckconfig, every action on this machine). Exit 0: OUT written; 1: a build or a measurement failed.
set -euo pipefail
target="$1" out="$2"
here="$(cd "$(dirname "$0")" && pwd)"
buck2="${BUCK2:-gate/tools/buck2}"
flags=(--config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" --console simple)
spec="$(jq -e -c --arg target "$target" '.targets[$target]' budgets.json)" || { echo "measure: no target $target in budgets.json" >&2; exit 1; }
platform="$(jq -r '.platform' <<< "$spec")"
artefact="$(jq -r '.artefact' <<< "$spec")"
mapfile -t ram_from < <(jq -r '.ram_from[]' <<< "$spec")
mapfile -t package < <(jq -r '.package // empty' <<< "$spec")
mapfile -t cpu_from < <(jq -r '.cpu_fallback_ram_from[]?' <<< "$spec")
mapfile -t over < <(jq -r '.over // empty' <<< "$spec")
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

"$buck2" build "${flags[@]}" --target-platforms "$platform" --show-full-output "$artefact" "${ram_from[@]}" "${package[@]}" "${cpu_from[@]}" "${over[@]}" > "$work/listing"
"$buck2" build "${flags[@]}" --show-full-output //tools/llvm:llvm > "$work/llvm"
llvm="$(awk '$1 == "jui//tools/llvm:llvm" { print $2 }' "$work/llvm")/bin"

output_of() {
  local path
  path="$(awk -v label="jui$1" '$1 == label { print $2 }' "$work/listing")"
  [ -f "$path" ] || { echo "measure: $1 built no file for $platform" >&2; exit 1; }
  echo "$path"
}

owned_ram() { # owned_ram LABEL...
  local label path
  for label in "$@"; do
    path="$(output_of "$label")"
    "$llvm/llvm-nm" -P -S -t d --defined-only "$path"
  done | awk 'NF == 4 && $2 ~ /^[DdBbSsGgVv]$/ { sum += $4 } END { print sum + 0 }'
}

built="$(output_of "$artefact")"
cp "$built" "$work/artefact"
chmod u+w "$work/artefact"
case "$built" in
  *.a) "$llvm/llvm-strip" --strip-unneeded "$work/artefact" ;;
  *) "$llvm/llvm-strip" --strip-all "$work/artefact" ;;
esac
gz="$(gzip -9 -n -c "$work/artefact" | wc -c)"
over_gz=null
if [ "${#over[@]}" -gt 0 ]; then
  cp "$(output_of "${over[0]}")" "$work/other"
  chmod u+w "$work/other"
  "$llvm/llvm-strip" --strip-all "$work/other"
  over_gz=$((gz - $(gzip -9 -n -c "$work/other" | wc -c)))
fi
br=null
if command -v brotli > /dev/null; then br="$(brotli -q 11 -c "$work/artefact" | wc -c)"; fi
memory=null
window="$(jq -r '.window // empty' <<< "$spec")"
case "$built" in *.wasm) [ -n "$window" ] || memory="$(od -An -v -tu1 "$built" | awk -f "$here/wasm_memory.awk")" ;; esac
window_bytes=null window_used=null
if [ -n "$window" ]; then
  packages="$here/../packages"
  IFS=$'\t' read -r _ _ first end table_first table_end _ <<< "$("$packages/windows.sh" layout | awk -F '\t' -v name="$window" '$1 == name')"
  pages="$("$packages/windows.sh" layout | awk -F '\t' '$1 == "total" { print $3 }')"
  read -r _ data_end stack_top _ _ < <(od -An -v -tu1 "$built" | awk -f "$packages/window.awk" -v first="$first" -v end="$end" \
    -v table_first="$table_first" -v table_end="$table_end" -v pages="$pages")
  window_bytes=$((end - first))
  window_used=$(( (stack_top > data_end ? stack_top : data_end) - first ))
fi

ram="$(owned_ram "${ram_from[@]}")"
cpu=null
if [ "${#cpu_from[@]}" -gt 0 ]; then cpu="$(owned_ram "${cpu_from[@]}")"; fi
apk=null
if [ "${#package[@]}" -gt 0 ]; then apk="$(wc -c < "$(output_of "${package[0]}")")"; fi
js_bytes=null js_gz=null
ships_dir="$(jq -r '.ships_dir // empty' <<< "$spec")"
if [ -n "$ships_dir" ] && [ "$(jq -r '.ships_minified // false' <<< "$spec")" = true ]; then
  "$here/../web/minify.sh" "$ships_dir" "$work/minified"
  ships_dir="$work/minified"
fi
if [ -n "$ships_dir" ]; then
  mapfile -t except < <(jq -r '.ships_except[]?' <<< "$spec")
  js_bytes=0 js_gz=0
  for file in "$ships_dir"/*.js; do
    skip=0
    for name in "${except[@]}"; do [ "$(basename "$file")" = "$name" ] && skip=1; done
    [ "$skip" = 1 ] && continue
    js_bytes=$((js_bytes + $(wc -c < "$file")))
    js_gz=$((js_gz + $(gzip -9 -n -c "$file" | wc -c)))
  done
fi
jq -n --arg target "$target" --arg platform "$platform" --arg artefact "$artefact" \
  --argjson ram "$ram" --argjson file "$(wc -c < "$built")" --argjson stripped "$(wc -c < "$work/artefact")" \
  --argjson gz "$gz" --argjson br "$br" --argjson memory "$memory" --argjson js "$js_bytes" --argjson jsgz "$js_gz" --argjson apk "$apk" --argjson cpu "$cpu" \
  --argjson over "$over_gz" --argjson window "$window_bytes" --argjson used "$window_used" \
  '{target: $target, platform: $platform, artefact: $artefact, owned_ram_bytes: $ram, file_bytes: $file, stripped_bytes: $stripped,
    gz_bytes: $gz, br_bytes: $br} + (if $memory == null then {} else {linear_memory_bytes: $memory} end)
    + (if $js == null then {} else {js_bytes: $js, js_gz_bytes: $jsgz, total_gz_bytes: ($gz + $jsgz)} end)
    + (if $apk == null then {} else {apk_bytes: $apk} end)
    + (if $over == null then {} else {over_gz_bytes: $over} end)
    + (if $cpu == null then {} else {cpu_fallback_owned_ram_bytes: $cpu} end)
    + (if $window == null then {} else {window_bytes: $window, window_used_bytes: $used} end)' > "$out"
cat "$out"
