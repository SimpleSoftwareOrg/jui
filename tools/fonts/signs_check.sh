#!/usr/bin/env bash
# tools/fonts/signs_check.sh: signs.json as web_fonts.sh writes it holds exactly the signs and widths of chunks/advances.tsv (without the
# monospaced face, which the web page does not load) and fonts.json names it. tests/signs_test.c holds advances.tsv to the fonts.
# What draws nothing is the core's own table (widthless, text/layout/src/walk.c), with the controls that no font is asked for, and no
# sign of it has a width in any face.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
"$here/web_fonts.sh" "$out"
signs="$out/$(jq -r .signs "$out/fonts.json")"
said="$(jq -r 'def hex: . as $number | [recurse(. / 16 | floor; . > 0) % 16] | reverse | map("0123456789ABCDEF"[.:. + 1]) | join("");
  def code: hex | "U+" + ("0000" + .)[-4:];
  .faces[] | . as $face | .ranges[] | [$face.family, $face.weight, $face.unitsPerEm, (.first | code), (.first + (.advances | length) - 1 | code), (.advances | map(tostring) | join(",")),
    (.first as $first | ($first + (.advances | length) - 1) as $last | [$face.maxKerning[] | select(.[0] >= $first and .[0] <= $last) | "\(.[0] | code)=\(.[1])"] | join(","))] | @tsv' "$signs" | sort)"
table="$(awk -F'\t' 'NR > 1 && $1 != "noto-sans-mono"' "$here/chunks/advances.tsv" | sed 's/^noto-sans\t/noto\t/' | sort)"
[ -n "$table" ] && [ "$said" = "$table" ] || { diff <(echo "$table") <(echo "$said") | head -5 | cut -c1-200; echo "signs_check: signs.json and chunks/advances.tsv disagree" >&2; exit 1; }
# the core's table, first << 8 | count, against the list in the file
core="$(sed -n 's/^static const uint32_t widthless\[\] = {\(.*\)};$/\1/p' "$here/../../text/layout/src/walk.c" | tr -d ' ' | tr ',' '\n' |
  while read -r value; do echo "$((value >> 8)) $(((value >> 8) + (value & 255) - 1))"; done)"
listed="$(jq -r '.drawnAsNothing[] | select(. != [0,8] and . != [10,31] and . != [133,133] and . != [8232,8233]) | "\(.[0]) \(.[1])"' "$signs")"
[ -n "$core" ] && [ "$(sort <<< "$listed")" = "$(sort <<< "$core")" ] || { echo "signs_check: drawnAsNothing and widthless of walk.c disagree" >&2; exit 1; }
overlap="$(jq -r '.drawnAsNothing as $none | .faces[].ranges[] | .first as $first | ($first + (.advances | length) - 1) as $last
  | $none[] | select(.[0] <= $last and .[1] >= $first) | "\(.)"' "$signs")"
[ -z "$overlap" ] || { echo "signs_check: a face has a width for a sign that is listed as drawn as nothing: $overlap" >&2; exit 1; }
echo "signs_check: $(wc -l <<< "$table") ranges of signs.json match advances.tsv"
