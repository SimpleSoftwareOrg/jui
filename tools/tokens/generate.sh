#!/usr/bin/env bash
# tools/tokens/generate.sh MATRIX: writes, next to MATRIX, theme_slots.h (from slots.txt), theme_axes.h (the enums of the axes of MATRIX) and, per theme,
# src/<theme>_palettes.c (colours and shadows, per mode and contrast) and src/<theme>_metrics.c (lengths, type scale, durations, per density, text
# scale and motion), and src/registry.c, from resolve.sh; from ways.tsv, src/ways.c, theme_ways.h and tests/ways_lines.h. Colours do not depend on density, scale or motion and metrics not on mode or contrast;
# the generator checks that on every table it writes. The output is committed; tools/tokens/tests/tokens_test.sh fails when it is stale.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
matrix="$1"
directory="$(dirname "$matrix")"
mkdir -p "$directory/src" "$directory/tests"
rm -f "$directory"/src/*_palettes.c "$directory"/src/*_metrics.c "$directory"/src/registry.c
${AWK:-awk} -f "$here/names.awk" -f "$here/header.awk" "$directory/slots.txt" > "$directory/theme_slots.h"
for part in "table src/ways.c" "names theme_ways.h" "lines tests/ways_lines.h"; do
  ${AWK:-awk} -f "$here/ways.awk" -v out="${part%% *}" "$directory/ways.tsv" > "$directory/${part#* }"
done
axis() { jq -r --arg name "$1" '.axes[$name][] | tostring' "$matrix"; }
mapfile -t themes < <(jq -r '.themes[].theme' "$matrix")
mapfile -t modes < <(axis modes)
mapfile -t densities < <(axis densities)
mapfile -t scales < <(axis scales)
mapfile -t contrasts < <(axis contrasts)
mapfile -t motions < <(axis motions)
default_axes() { echo "scale=100,contrast=normal,motion=full"; }
enum_block() { # enum_block PREFIX VALUES...
  local prefix="$1" first=1 value
  shift
  echo "enum {"
  for value in "$@"; do
    echo "    JUI_THEME_${prefix}_$(tr 'a-z-' 'A-Z_' <<< "$value")$([ "$first" = 1 ] && echo ' = 0'),"
    first=0
  done
  echo "    JUI_THEME_${prefix}_COUNT"
  echo "};"
  echo
}
{
  echo "#ifndef JUI_THEME_THEME_AXES_H"
  echo "#define JUI_THEME_THEME_AXES_H"
  echo
  enum_block ID "${themes[@]}"
  enum_block MODE "${modes[@]}"
  enum_block DENSITY "${densities[@]}"
  enum_block CONTRAST "${contrasts[@]}"
  enum_block MOTION "${motions[@]}"
  echo "enum {"
  echo "    JUI_THEME_SCALE_COUNT = ${#scales[@]},"
  echo "    JUI_THEME_PALETTE_COUNT = $((${#modes[@]} * ${#contrasts[@]})),"
  echo "    JUI_THEME_METRICS_COUNT = $((${#densities[@]} * ${#scales[@]}))"
  echo "};"
  echo
  echo "#endif"
} > "$directory/theme_axes.h"
resolve() { "$here/resolve.sh" "$matrix" "$@"; }
kind_lines() { grep -P "^$1\t"; }
placed_metrics() {
  ${AWK:-awk} -F'\t' 'FNR == NR { count = split($0, slot, " "); if (slot[1] == "metric" && slot[count] == "spare") spare[slot[2]] = 1; next } !($2 in spare)' "$directory/slots.txt" -
}
{
  echo '#include "theme/theme.h"'
  echo
  for theme in "${themes[@]}"; do
    echo "extern const jui_theme_palette jui_theme_${theme}_palettes[JUI_THEME_PALETTE_COUNT];"
    echo "extern const jui_theme_metrics jui_theme_${theme}_metrics[JUI_THEME_METRICS_COUNT];"
  done
  echo
  echo "const jui_theme_palette *const jui_theme_palette_table[JUI_THEME_ID_COUNT] = {"
  for theme in "${themes[@]}"; do echo "    jui_theme_${theme}_palettes,"; done
  echo "};"
  echo
  echo "const jui_theme_metrics *const jui_theme_metrics_table[JUI_THEME_ID_COUNT] = {"
  for theme in "${themes[@]}"; do echo "    jui_theme_${theme}_metrics,"; done
  echo "};"
  echo
  echo "const int16_t jui_theme_ease_table[JUI_THEME_ID_COUNT][JUI_THEME_MOTION_EASE_COUNT] = {"
  for theme in "${themes[@]}"; do
    ease="$(resolve "$theme" "${modes[0]}" "${densities[0]}" "scale=${scales[0]},contrast=${contrasts[0]},motion=${motions[0]}" | grep -P '^metric\tmotionEase' | cut -f3 | paste -sd, - | sed 's/,/, /g')"
    echo "    { ${ease} },"
  done
  echo "};"
  echo
  echo "const uint16_t jui_theme_scale_percent[JUI_THEME_SCALE_COUNT] = { $(IFS=,; echo "${scales[*]}" | sed 's/,/, /g') };"
} > "$directory/src/registry.c"
for theme in "${themes[@]}"; do
  {
    echo '#include "theme/theme.h"'
    echo
    echo "const jui_theme_palette jui_theme_${theme}_palettes[JUI_THEME_PALETTE_COUNT] = {"
    for mode in "${modes[@]}"; do
      for contrast in "${contrasts[@]}"; do
        echo "    {"
        resolve "$theme" "$mode" "${densities[0]}" "scale=${scales[0]},contrast=$contrast,motion=${motions[0]}" | ${AWK:-awk} -f "$here/table.awk" -v kind=palette "$directory/slots.txt" -
        echo "    },"
      done
    done
    echo "};"
  } > "$directory/src/${theme}_palettes.c"
  {
    echo '#include "theme/theme.h"'
    echo
    echo "const jui_theme_metrics jui_theme_${theme}_metrics[JUI_THEME_METRICS_COUNT] = {"
    ease_ref="$(resolve "$theme" "${modes[0]}" "${densities[0]}" "scale=${scales[0]},contrast=${contrasts[0]},motion=${motions[0]}" | grep -P '^metric\tmotionEase')"
    for density in "${densities[@]}"; do
      for scale in "${scales[@]}"; do
        axes="scale=$scale,contrast=${contrasts[0]},motion=${motions[0]}"
        first="$(resolve "$theme" "${modes[0]}" "$density" "$axes" | kind_lines metric)"
        for mode in "${modes[@]:1}"; do
          [ "$first" = "$(resolve "$theme" "$mode" "$density" "$axes" | kind_lines metric)" ] || { echo "generate: $theme metrics differ between modes at $density/$axes" >&2; exit 2; }
        done
        placed_first="$(printf '%s\n' "$first" | placed_metrics)"
        for motion in "${motions[@]:1}"; do
          other="$(resolve "$theme" "${modes[0]}" "$density" "scale=$scale,contrast=${contrasts[0]},motion=$motion" | kind_lines metric | placed_metrics)"
          reduced="$(printf '%s\n' "$placed_first" | ${AWK:-awk} -F'\t' 'BEGIN { OFS = "\t" } $2 == "motionDurationMid" { $3 = 0 } { print }')"
          [ "$reduced" = "$other" ] || { echo "generate: $theme metrics differ across motion at $density/$scale/$motion" >&2; exit 2; }
        done
        [ "$ease_ref" = "$(printf '%s\n' "$first" | grep -P '^metric\tmotionEase')" ] || { echo "generate: $theme ease differs at $density/$scale" >&2; exit 2; }
        rows="$(printf '%s\n' "$first" | grep -vP '^metric\tmotionEase')"
        echo "    { {"
        printf '%s\n' "$rows" | ${AWK:-awk} -f "$here/table.awk" -v kind=metrics "$directory/slots.txt" -
        echo "    } },"
      done
    done
    echo "};"
  } > "$directory/src/${theme}_metrics.c"
done
awk '$NF == "spare" { spare++ } END { print "generate: " NR - spare " of " NR " slots are in the tables; the other " spare + 0 " are marked spare in slots.txt: a token that feeds only those changes nothing on screen yet" }' \
  "$directory/slots.txt"
