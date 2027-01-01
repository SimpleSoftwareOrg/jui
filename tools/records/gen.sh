#!/usr/bin/env bash
# tools/records/gen.sh [ROOT]: generates records/records.h (from records/records.h.in and records/records.tsv) and records/src/layouts.c
# under ROOT (default: the repository root). The layout hash is the first 16 hex digits of the sha256 of the canonical text that gen.awk
# derives from the table (kinds, fields with their types and offsets, caps, enums, codes and ops) followed by the template. Any change to
# either changes it, but the mark of a result that must be used, which changes no layout. Exit 0: both files written; 1: the table or the template is bad (gen.awk says why).
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
root="${1:-$(git -C "$here" rev-parse --show-toplevel)}"
table="$root/records/records.tsv"
template="$root/records/records.h.in"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
awk -v body_file="$work/body" -v layouts_file="$work/layouts" -v canon_file="$work/canon" -v js_file="$work/js" -f "$here/gen.awk" "$table"
hash="$(sed 's/^__attribute__((warn_unused_result)) //' "$template" | cat "$work/canon" - | sha256sum | cut -c1-16)"
[ "$(grep -c '^@GENERATED@$' "$template")" = 1 ] || { echo "gen: records.h.in needs exactly one @GENERATED@ line" >&2; exit 1; }
{
  sed -n '1,/^@GENERATED@$/p' "$template" | sed '$d'
  cat "$work/body"
  sed -n '/^@GENERATED@$/,$p' "$template" | sed '1d'
} > "$work/records.h"
mkdir -p "$root/records/src"
mv "$work/records.h" "$root/records/records.h"
sed "s/@HASH@/0x${hash}ULL/" "$work/layouts" > "$root/records/src/layouts.c"
mkdir -p "$root/platform/web/js"
sed "s/@HASH@/0x${hash}/" "$work/js" > "$root/platform/web/js/records_layout.js"
