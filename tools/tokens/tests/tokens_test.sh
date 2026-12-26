#!/usr/bin/env bash
# tools/tokens/tests/tokens_test.sh: the theme compiler on fixed inputs. Exit 0: every case holds.
#   - HCT solves the colours of material-color-utilities 0.4.0 (reference/hct-grid.tsv), and the Material roles of seven source colours, light and
#     dark, normal and high contrast, are its roles (reference/material-roles.tsv);
#   - the Ant resolver reproduces Ant Design's own values (reference/ant-*.tsv): default, dark, compact, the touch seed, 200% text, for the default seed
#     and four other seeds; the slots Ant does not define (states, shapes, type scale) are derived and checked by the properties below;
#   - high contrast reaches WCAG AAA for text and accents 3:1 for borders and 4.5:1 for chart colours in every theme and mode (3:1 in normal contrast), reduced motion zeroes the durations, and colours
#     do not depend on density, scale or motion nor metrics on mode or contrast;
#   - neighbours_stay_apart: chart colours that stand beside each other differ by 8 (CIEDE2000) for people without red, green or blue cones, in every
#     theme, mode and contrast, in a row and in a pie of 3 to 8 slices, which closes (the rings that packages/chart/tests/chart_test.c holds the
#     pie to), and stand out from the container and the page by 3:1 (apart_probe.awk; the formula gives reference/ciede2000.tsv);
#   - aliases of DTCG files resolve, unknown densities, axes, algorithms and aliases are refused;
#   - every look has a way of each kind (ways.tsv);
#   - the committed theme_slots.h, theme_axes.h, theme_ways.h, tests/ways_lines.h and src/*.c are what generate.sh writes now.
# AWK=mawk (or gawk) picks the awk; CI uses the machine's.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tools="$here/.."
root="$(cd "$tools/../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
defaults="scale=100,contrast=normal,motion=full"
rings="$(sed -n '/ rings\[\] = {/,/};/p' "$root/packages/chart/tests/chart_test.c" | grep -o '"[1-8]*"' | tr -d '"' | tr '\n' ' ' || true)"

expect() { # expect NAME WANTED-EXIT COMMAND...
  local name="$1" wanted="$2" got=0
  shift 2
  "$@" > "$work/out" 2>&1 || got=$?
  if [ "$got" = "$wanted" ]; then echo "ok   $name"; else echo "FAIL $name: exit $got, wanted $wanted"; sed 's/^/     /' "$work/out" | head -20 || true; failed=1; fi
}

same() { # same NAME EXPECTED-FILE COMMAND...: the command's output is the file
  local name="$1" wanted="$2"
  shift 2
  "$@" > "$work/got" 2> "$work/err" || true
  if diff -q "$wanted" "$work/got" > /dev/null; then echo "ok   $name"; else echo "FAIL $name"; { diff "$wanted" "$work/got" || true; } | head -10 | sed 's/^/     /'; failed=1; fi
}

covers() { # covers NAME REFERENCE COMMAND...: every line of the reference is a line of the command's output
  local name="$1" wanted="$2"
  shift 2
  "$@" > "$work/got" 2> "$work/err" || true
  if [ -z "$(grep -vxFf "$work/got" "$wanted" || true)" ]; then echo "ok   $name"; else echo "FAIL $name"; { grep -vxFf "$work/got" "$wanted" || true; } | head -10 | sed 's/^/     /'; failed=1; fi
}

at_least() { # at_least RESOLVED SLOT LEAST: the slot is there and not smaller
  [ "$(cut -f2,3 "$1" | grep -P "^$2\t" | cut -f2)" -ge "$3" ]
}

make_matrix() { # make_matrix DIRECTORY THEME SEEDFILE: a matrix of THEME alone, over its own token files with the given seed file
  mkdir -p "$1/tokens/case"
  cp "$root/theme/slots.txt" "$1/slots.txt"
  jq --arg theme "$2" '.themes |= map(select(.theme == $theme)) | walk(if type == "string" and startswith($theme + "/") then "case/" + ltrimstr($theme + "/") else . end)' \
    "$root/theme/matrix.json" > "$1/matrix.json"
  cp "$root/theme/tokens/$2"/*.tokens.json "$1/tokens/case/"
  cp "$3" "$1/tokens/case/seed.tokens.json"
}

expect "hct solves the colours of material-color-utilities" 0 ${AWK:-awk} -f "$tools/hct.awk" -f "$here/hct_probe.awk" "$tools/reference/hct-grid.tsv"

expect "the colour difference is the published CIEDE2000" 0 ${AWK:-awk} -f "$here/apart_probe.awk" "$tools/reference/ciede2000.tsv"

for mode in light dark; do
  covers "ant $mode equals Ant Design 6.7.4" "$tools/reference/ant-6.7.4-$mode.tsv" env PORTED=1 "$tools/resolve.sh" "$root/theme/matrix.json" ant "$mode" comfortable
  covers "ant $mode compact equals Ant Design's compact algorithm" "$tools/reference/ant-6.7.4-$mode-compact.tsv" env PORTED=1 "$tools/resolve.sh" "$root/theme/matrix.json" ant "$mode" compact
  covers "ant $mode touch equals Ant Design over the touch seed" "$tools/reference/ant-6.7.4-$mode-touch.tsv" env PORTED=1 "$tools/resolve.sh" "$root/theme/matrix.json" ant "$mode" touch
  covers "ant $mode at 200% text equals Ant Design" "$tools/reference/ant-6.7.4-$mode-scale200.tsv" env PORTED=1 "$tools/resolve.sh" "$root/theme/matrix.json" ant "$mode" comfortable "scale=200,contrast=normal,motion=full"
  covers "ant $mode compact at 150% text equals Ant Design" "$tools/reference/ant-6.7.4-$mode-compact-scale150.tsv" env PORTED=1 "$tools/resolve.sh" "$root/theme/matrix.json" ant "$mode" compact "scale=150,contrast=normal,motion=full"
done

for directory in "$here"/cases/*/; do
  name="$(basename "$directory")"
  make_matrix "$work/$name" ant "$directory/seed.tokens.json"
  cp "$directory/light.tokens.json" "$directory/dark.tokens.json" "$work/$name/tokens/case/"
  for mode in light dark; do
    covers "seed $name $mode equals Ant Design" "$directory/$mode.tsv" env PORTED=1 "$tools/resolve.sh" "$work/$name/matrix.json" ant "$mode" comfortable
  done
done

mkdir -p "$work/roles"
seeds="$(cut -f1 "$tools/reference/material-roles.tsv" | sort -u)"
for seed in $seeds; do
  jq --arg hex "#$seed" '.color.seed["$value"] |= (.hex = $hex | .components = ([$hex[1:3], $hex[3:5], $hex[5:7]] | map(. as $pair
      | ([$pair | explode[] | if . >= 97 then . - 87 else . - 48 end] | .[0] * 16 + .[1]) / 255)))' "$root/theme/tokens/material/seed.tokens.json" > "$work/roles/seed-$seed.json"
  make_matrix "$work/roles/$seed" material "$work/roles/seed-$seed.json"
  for mode in light dark; do
    for contrast in normal high; do
      awk -F'\t' -v seed="$seed" -v mode="$mode" -v contrast="$contrast" '$1 == seed && $2 == mode && $3 == contrast { print $4 "\t" $5 }' "$tools/reference/material-roles.tsv" > "$work/roles/want"
      DUMP=roles "$tools/resolve.sh" "$work/roles/$seed/matrix.json" material "$mode" comfortable "scale=100,contrast=$contrast,motion=full" > "$work/roles/got" 2> "$work/err" || true
      if diff -q "$work/roles/want" "$work/roles/got" > /dev/null; then echo "ok   material roles of #$seed $mode $contrast equal material-color-utilities"
      else echo "FAIL material roles of #$seed $mode $contrast"; { diff "$work/roles/want" "$work/roles/got" || true; } | head -6 | sed 's/^/     /'; failed=1; fi
    done
  done
done

for theme in ant material work; do
  for mode in light dark; do
    "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" "$mode" comfortable "scale=100,contrast=normal,motion=full" > "$work/normal"
    expect "$theme $mode text reaches 4.5:1 and chart colours 3:1 in normal contrast" 0 bash -c "${AWK:-awk} -f '$here/contrast_probe.awk' -v text=4.5 -v weak=1.5 -v border=1.2 -v chart=3 < '$work/normal' | grep -v 'colorPrimary\|colorSuccess\|colorWarning\|colorError\|colorInfo\|colorLink' | { ! grep .; }"
    for contrast in normal high; do
      "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" "$mode" comfortable "scale=100,contrast=$contrast,motion=full" > "$work/chart"
      expect "neighbours_stay_apart: chart colours of $theme $mode in $contrast contrast" 0 ${AWK:-awk} -f "$here/apart_probe.awk" -v apart=8 -v panel=3 -v rings="$rings" "$work/chart"
    done
    for density in touch comfortable compact; do
      "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" "$mode" "$density" "scale=100,contrast=high,motion=full" > "$work/high"
      expect "$theme $mode $density high contrast reaches AAA text, 3:1 borders and 4.5:1 chart colours" 0 ${AWK:-awk} -f "$here/contrast_probe.awk" -v text=7 -v weak=4.5 -v border=3 -v chart=4.5 "$work/high"
      grep -P '^(colour|shadow)\t' "$work/high" > "$work/high-colours"
      "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" "$mode" comfortable "scale=200,contrast=high,motion=reduced" | grep -P '^(colour|shadow)\t' > "$work/other-colours"
      expect "$theme $mode colours are the same at $density and at 200% text with reduced motion" 0 diff "$work/high-colours" "$work/other-colours"
    done
    "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" "$mode" comfortable "scale=100,contrast=normal,motion=reduced" | grep -P 'metric\tmotionDuration' | cut -f3 | sort -u > "$work/durations"
    expect "$theme $mode reduced motion zeroes every duration" 0 test "$(cat "$work/durations")" = "0"
  done
  "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" light touch | grep -P '^metric\t(controlHeight|controlHitSize)\t' | cut -f3 | sort -u > "$work/touch"
  expect "$theme touch controls are 48 px" 0 test "$(cat "$work/touch")" = "48"
  "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" dark compact > "$work/compact"
  expect "$theme compact controls take a finger or a pointer in at least 24 px (WCAG 2.5.8)" 0 at_least "$work/compact" controlHitSize 24
  "$tools/resolve.sh" "$root/theme/matrix.json" "$theme" light comfortable > "$work/states"
  expect "$theme says how strong a hovered part is" 0 at_least "$work/states" stateOpacityHover 1
  expect "$theme has a focus ring of 2 px or more" 0 at_least "$work/states" focusRingWidth 2
  expect "$theme has a hover colour that is seen" 1 grep -qP '^colour\tcolorStateHover\t[0-9a-f]{6}00$' "$work/states"
done

mkdir -p "$work/alias/tokens/case"
cp "$root/theme/slots.txt" "$work/alias/slots.txt"
cp "$root"/theme/tokens/ant/*.tokens.json "$work/alias/tokens/case/"
jq '.themes |= map(select(.theme == "ant") | .modes = {"light": ["case/seed", "case/light"]} | .densities = {"comfortable": [], "touch": [], "compact": []})' "$root/theme/matrix.json" > "$work/alias/matrix.json"
jq '.color.info["$value"] = "{color.primary}"' "$root/theme/tokens/ant/seed.tokens.json" > "$work/alias/tokens/case/seed.tokens.json"
covers "an alias resolves to its target" "$tools/reference/ant-6.7.4-light.tsv" env PORTED=1 "$tools/resolve.sh" "$work/alias/matrix.json" ant light comfortable
jq '.color.info["$value"] = "{color.missing}"' "$root/theme/tokens/ant/seed.tokens.json" > "$work/alias/tokens/case/seed.tokens.json"
expect "an unresolved alias is refused" 2 "$tools/resolve.sh" "$work/alias/matrix.json" ant light comfortable
expect "a density the matrix lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light spacious
expect "a mode the matrix lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant sepia comfortable
expect "a text scale the matrix lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light comfortable "scale=175,contrast=normal,motion=full"
expect "a contrast the matrix lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light comfortable "scale=100,contrast=medium,motion=full"
expect "an unknown axis is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" ant light comfortable "$defaults,tint=red"
expect "a theme the matrix lacks is refused" 2 "$tools/resolve.sh" "$root/theme/matrix.json" carbon light comfortable
expect "a look without a line for each kind of way is refused" 2 awk -f "$tools/ways.awk" <(sed '$d' "$root/theme/ways.tsv")
expect "a table the algorithm lacks is refused" 2 env DUMP=roles "$tools/resolve.sh" "$root/theme/matrix.json" ant light comfortable
mkdir -p "$work/badgiven/tokens/case"
cp "$root/theme/slots.txt" "$work/badgiven/slots.txt"
cp "$root"/theme/tokens/work/*.tokens.json "$work/badgiven/tokens/case/"
jq '.themes |= map(select(.theme == "work")) | walk(if type == "string" and startswith("work/") then "case/" + ltrimstr("work/") else . end)' \
  "$root/theme/matrix.json" > "$work/badgiven/matrix.json"
jq '.given.noSuchSlot = {"$type": "dimension", "$value": {"value": 1, "unit": "px"}}' "$root/theme/tokens/work/comfortable.tokens.json" > "$work/badgiven/tokens/case/comfortable.tokens.json"
expect "a given name that is no slot is refused" 2 "$tools/resolve.sh" "$work/badgiven/matrix.json" work dark comfortable
cp "$work/out" "$work/badgiven-out"
expect "the refusal names the unknown given slot" 0 grep -q 'unknown given slot noSuchSlot' "$work/badgiven-out"
for density in touch comfortable compact; do
  "$tools/resolve.sh" "$root/theme/matrix.json" work dark "$density" > "$work/work-$density"
  expect "no_letter_under_13_px: work $density has no font size below 13 px" 0 ${AWK:-awk} -F'\t' '$1 == "metric" && ($2 ~ /^fontSize/ || $2 ~ /^type.*Size$/) && $3 < 13 { print $2, $3; bad = 1 } END { exit bad }' "$work/work-$density"
done

mkdir -p "$work/generated"
cp -r "$root/theme/matrix.json" "$root/theme/ways.tsv" "$root/theme/slots.txt" "$root/theme/tokens" "$work/generated/"
mkdir -p "$work/generated/src"
cp "$root/theme/src/theme.c" "$work/generated/src/theme.c"
"$tools/generate.sh" "$work/generated/matrix.json"
for file in theme_slots.h theme_axes.h theme_ways.h src/ways.c tests/ways_lines.h; do
  expect "$file is current" 0 diff "$root/theme/$file" "$work/generated/$file"
done
for file in "$work"/generated/src/*_*.c "$work"/generated/src/registry.c; do
  expect "src/$(basename "$file") is current" 0 diff "$root/theme/src/$(basename "$file")" "$file"
done
for slot in motionDurationFast motionDurationSlow; do
  awk -v target="$slot" '$1 == "metric" && $2 == target && $NF == "spare" { sub(/ spare$/, "") } { print }' "$root/theme/slots.txt" > "$work/generated/slots.txt"
  expect "un-sparing $slot is refused because theme.c only zeroes motionDurationMid" 2 "$tools/generate.sh" "$work/generated/matrix.json"
  cp "$work/out" "$work/gen-out"
  expect "un-sparing $slot fails the motion invariant check" 0 grep -q 'metrics differ across motion' "$work/gen-out"
done

# A slot that no program reads costs its bytes in every mode, so it is marked `spare` in slots.txt and has no place in the tables.
grep -oP '^    \KJUI_THEME_(COLOUR|RATIO|METRIC|SHADOW)_\w+' "$root/theme/theme_slots.h" | grep -v '_COUNT$' | sort > "$work/placed"
find "$root/core" "$root/render" "$root/platform" "$root/packages" -name '*.[ch]' -not -path '*/tests/*' -exec grep -ohP 'JUI_THEME_(COLOUR|RATIO|METRIC|SHADOW)_\w+' {} + \
  | sort -u > "$work/read"
expect "every slot in the tables is read by a program; mark the others spare in theme/slots.txt" 0 diff <(comm -23 "$work/placed" "$work/read") /dev/null

colours="$(grep -c '^    JUI_THEME_COLOUR_' "$root/theme/theme_slots.h" | awk '{ print $1 - 1 }')"
metrics="$(grep -c '^    JUI_THEME_METRIC_' "$root/theme/theme_slots.h" | awk '{ print $1 - 5 }')"
shadows="$(grep -c '^    JUI_THEME_SHADOW_' "$root/theme/theme_slots.h" | awk '{ print $1 - 1 }')"
layers="$(grep -oP 'JUI_THEME_SHADOW_LAYER_COUNT = \K[0-9]+' "$root/theme/theme.h")"
palettes="$(grep -oP 'JUI_THEME_PALETTE_COUNT = \K[0-9]+' "$root/theme/theme_axes.h")"
metric_rows="$(grep -oP 'JUI_THEME_METRICS_COUNT = \K[0-9]+' "$root/theme/theme_axes.h")"
palette_bytes="$((colours * 4 + shadows * layers * 12))"
metric_width=1
grep -q 'uint8_t metric\[JUI_THEME_METRIC_ROW_COUNT\];' "$root/theme/theme.h" || metric_width=0
metrics_bytes="$((metrics * metric_width))"
printf '%s\n' \
  "| \`jui_theme_palette\` | mode x contrast | $colours colours (0xRRGGBBAA), $shadows shadow of $layers layers | $palette_bytes B, $palettes per theme |" \
  "| \`jui_theme_metrics\` | density x text scale | $metrics bytes (pixels, milliseconds) | $metrics_bytes B, $metric_rows per theme |" \
  > "$work/docs-want"
grep -E '^\| `(jui_theme_palette|jui_theme_metrics)` \|' "$root/docs/theme.md" > "$work/docs-got" || true
expect "docs/theme.md table sizes match theme headers" 0 diff "$work/docs-want" "$work/docs-got"

exit "$failed"
