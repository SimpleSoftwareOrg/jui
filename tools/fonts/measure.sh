#!/usr/bin/env sh
# tools/fonts/measure.sh CHUNKS OUTPUT: budget numbers of the shipped fonts, measured on the files in CHUNKS: brotli bytes (quality 11,
# window of 22 bits) of Latin + Cyrillic per family and weight, and of the icon font. Family and weight come from CHUNKS/faces.tsv.
set -eu
export LC_ALL=C

[ $# -eq 2 ] || { echo "usage: measure.sh CHUNKS OUTPUT" >&2; exit 2; }
chunks="$1"
output="$2"

command -v brotli > /dev/null 2>&1 || { echo "measure: brotli is required on PATH" >&2; exit 1; }
command -v jq > /dev/null 2>&1 || { echo "measure: jq is required on PATH" >&2; exit 1; }

faces="$chunks/faces.tsv"
[ -f "$faces" ] || { echo "measure: missing $faces" >&2; exit 1; }

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

printf '{"target":"fonts"}\n' > "$work/numbers.json"

awk -F '\t' 'NR > 1 { sub(/\r$/, ""); if ($4 == "latin" || $4 == "cyrillic") printf "%s\t%s\t%s\n", $1, $2, $3 }' "$faces" \
  | while IFS="$(printf '\t')" read -r chunk family weight; do
      key="$(printf '%s_%s_latin_cyrillic_br_bytes' "$family" "$weight" | tr '-' '_')"
      size="$(brotli -q 11 --lgwin=22 -c "$chunks/$chunk" | wc -c | tr -d ' ')"
      jq --arg key "$key" --argjson size "$size" '.[$key] = ((.[$key] // 0) + $size)' "$work/numbers.json" > "$work/next.json"
      mv "$work/next.json" "$work/numbers.json"
    done

icon_count=0
icon_file=""
for candidate in "$chunks"/icons-material-*.ttf; do
  [ -e "$candidate" ] || continue
  icon_count=$((icon_count + 1))
  icon_file="$candidate"
done
if [ "$icon_count" -ne 1 ]; then
  echo "measure: expected one icons-material-*.ttf" >&2
  exit 1
fi

icon_size="$(brotli -q 11 --lgwin=22 -c "$icon_file" | wc -c | tr -d ' ')"
jq -S --argjson size "$icon_size" '.icons_br_bytes = $size' "$work/numbers.json" > "$output"
jq -rS 'to_entries | map("\(.key | tojson): \(.value | tojson)") | "{" + join(", ") + "}"' "$output"
