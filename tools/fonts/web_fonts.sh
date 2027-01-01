#!/usr/bin/env bash
# tools/fonts/web_fonts.sh OUT: copies the committed font chunks into OUT and writes OUT/fonts.json, the web driver's font manifest
# (platform/web/js/render_host.js, handFonts): `files` in the core's file order (faces.tsv rows, then the icon font, core/host/fonts.h), and per family the
# files to hand in, Latin regular and strong and the icons first. The chunk names carry their content hash, so OUT may be cached forever.
# It also writes OUT/signs-HASH.json, which fonts.json names (`signs`): which signs these fonts draw and how wide they are, for a server
# that checks a text before it sends it (docs/web-driver.md). The page never loads it. The widths are chunks/advances.tsv's, which
# tests/signs_test.c holds to the chunks; the signs without a glyph that are drawn as a space or as nothing are text/layout/src/walk.c's.
# The soft hyphen (walk_soft_hyphen) shows only where a line breaks after it.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:?give the output directory}"
mkdir -p "$out"
names=()
while IFS=$'\t' read -r chunk family _; do
  [ "$chunk" = chunk ] || [ "$family" = noto-sans-mono ] || names+=("$chunk")
done < "$here/chunks/faces.tsv"
names+=("$(cd "$here/chunks" && ls icons-material-*.ttf)")
[ "${#names[@]}" = 13 ] || { echo "web_fonts: expected 13 chunks, found ${#names[@]}" >&2; exit 1; }
for name in "${names[@]}"; do cp "$here/chunks/$name" "$out/"; done
walk="$here/../../text/layout/src/walk.c"
# the ranges of a table of walk.c, each written there as first << 8 | count, as JSON pairs of first and last
ranges() {
  local value values pairs=()
  values="$(sed -n "s/^static const uint32_t $1\[\] = {\(.*\)};\$/\1/p" "$walk")"
  [ -n "$values" ] || { echo "web_fonts: no table $1 in $walk" >&2; exit 1; }
  for value in ${values//,/ }; do pairs+=("[$((value >> 8)),$(((value >> 8) + (value & 255) - 1))]"); done
  local IFS=,
  echo "${pairs[*]}"
}
spaces="$(ranges spaces)"
widthless="$(ranges widthless)"
# controls but the tab, U+0085, U+2028 and U+2029 are drawn as nothing before any font is asked (is_invisible)
nothing="[[0,8],[10,31],[133,133],[8232,8233],$widthless]"
jq -R -n -c --argjson spaces "[$spaces]" --argjson nothing "$nothing" '
  def number: ltrimstr("U+") | explode | reduce .[] as $digit (0; . * 16 + (if $digit >= 65 then $digit - 55 else $digit - 48 end));
  [inputs | split("\t") | select(.[0] != "family" and .[0] != "noto-sans-mono")
    | {family: (.[0] | rtrimstr("-sans")), weight: .[1], unitsPerEm: (.[2] | tonumber), first: (.[3] | number), advances: (.[5] | split(",") | map(tonumber)),
      maxKerning: ((.[6] // "") | split(",") | map(split("=") | [(.[0] | number), (.[1] | tonumber)]))}] as $lines
  | {version: 1,
     faces: [$lines | group_by([.family, .weight])[] | {family: .[0].family, weight: .[0].weight, unitsPerEm: .[0].unitsPerEm, ranges: map({first, advances}), maxKerning: (map(.maxKerning) | add)}],
     drawnAsSpace: $spaces, drawnAsNothing: ($nothing | sort), drawnOnlyAtBreaks: [[173, 173]]}' < "$here/chunks/advances.tsv" > "$out/signs.json"
signs="signs-$(sha256sum "$out/signs.json" | cut -c1-12).json"
rm -f "$out"/signs-*.json
mv "$out/signs.json" "$out/$signs"
list="$(printf '"%s",' "${names[@]}")"
cat > "$out/fonts.json" <<JSON
{"default": "noto", "families": {"noto": [0, 3, 12, 1, 4, 2, 5], "roboto": [6, 9, 12, 7, 10, 8, 11]}, "files": [${list%,}], "signs": "$signs"}
JSON
