#!/usr/bin/env bash
# tools/fonts/tables.sh [--check]: the tables that are made from the font chunks, and the chunks themselves (J17, #105).
# - Each font file in chunks/ is the one that faces.tsv or its own name pins by SHA-256, and no other lies there.
# - tools/fonts/breaks.sh writes text/breaks/src/table.c from the Unicode 16.0.0 line break and grapheme properties of the codepoints the
#   chunks ship. The two files are kept in JUI_FONTS_CACHE/src and held to their SHA-256, kept ones too (fetch.sh).
# - tools/fonts/icons.sh writes icons/src/names.c from chunks/icons.tsv.
# The chunks are cut from Noto Sans, Roboto and Material Symbols by a program that is not part of this repository (docs/theme.md).
# Run from anywhere; exit 0 when all is up to date (with --check: when it already was).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_FONTS_CACHE:?set JUI_FONTS_CACHE to a cache directory outside the repository}"

pins() { # the SHA-256 of each font and its name; of the icon font only the first 12 digits are written down, in its name
  awk -F '\t' 'NR > 1 { print $9, $1 }' "$here/chunks/faces.tsv"
  for icons in "$here"/chunks/icons-material-*.ttf; do echo "${icons##*/}" | sed -E 's/^(icons-material-([0-9a-f]{12})\.ttf)$/\2 \1/'; done
}
there() { (cd "$here/chunks" && sha256sum -- *.ttf) | sed -E 's/^([0-9a-f]{12})([0-9a-f]{52})  (icons-.*)$/\1 \3/; s/  / /'; }
if ! diff <(pins | LC_ALL=C sort) <(there | LC_ALL=C sort) >&2; then
  echo "fonts: the files in tools/fonts/chunks (>) are not those that faces.tsv and the icon font's name pin (<)" >&2
  exit 1
fi
echo "fonts: $(there | wc -l) font files have their SHA-256"

ucd=https://www.unicode.org/Public/16.0.0/ucd
"$here/fetch.sh" "$cache/src" <<PINS
LineBreak.txt $ucd/LineBreak.txt e97e4259d0d20fab150b9c7b4b28abfae5cd78ca97e7f4ac6ed20d685d5f4a7c
GraphemeBreakProperty.txt $ucd/auxiliary/GraphemeBreakProperty.txt c29360bd6f7132811d701d29069541e827eb44bfc4c8fbde8c370d6982689dc1
PINS
"$here/breaks.sh" "$cache/src" "$root" "$@"
"$here/icons.sh" "$root" "$@"
