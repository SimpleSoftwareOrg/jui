#!/usr/bin/env bash
# tools/fonts/tables.sh [--check]: the tables that are made from the font chunks, and the chunks themselves (J17, #105).
# - chunks/ holds the files that chunks.sha256 pins and no other: fonts, licences, widths, lists. A new cut needs new sums there.
# - tools/fonts/breaks.sh writes text/breaks/src/table.c from the Unicode 16.0.0 line break and grapheme properties of the codepoints the
#   chunks ship. The two files are kept in JUI_FONTS_CACHE/src and held to their SHA-256, kept ones too (fetch.sh).
# - tools/fonts/icons.sh writes icons/src/names.c from chunks/icons.tsv.
# The chunks are cut from Noto Sans, Roboto and Material Symbols by a program that is not part of this repository (docs/theme.md).
# Run from anywhere; exit 0 when all is up to date (with --check: when it already was).
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"
cache="${JUI_FONTS_CACHE:?set JUI_FONTS_CACHE to a cache directory outside the repository}"

list() { (cd "$here/chunks" && find . -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum --); }
found="$(list)"
if ! diff "$here/chunks.sha256" <(echo "$found") >&2; then
  echo "fonts: the files in tools/fonts/chunks (>) are not those that tools/fonts/chunks.sha256 pins (<)" >&2
  exit 1
fi
echo "fonts: $(wc -l <<< "$found") files have their SHA-256"

ucd=https://www.unicode.org/Public/16.0.0/ucd
"$here/fetch.sh" "$cache/src" <<PINS
LineBreak.txt $ucd/LineBreak.txt e97e4259d0d20fab150b9c7b4b28abfae5cd78ca97e7f4ac6ed20d685d5f4a7c
GraphemeBreakProperty.txt $ucd/auxiliary/GraphemeBreakProperty.txt c29360bd6f7132811d701d29069541e827eb44bfc4c8fbde8c370d6982689dc1
PINS
"$here/breaks.sh" "$cache/src" "$root" "$@"
"$here/icons.sh" "$root" "$@"
