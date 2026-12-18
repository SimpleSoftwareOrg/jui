#!/usr/bin/env bash
# tools/records/tests/gen_test.sh: the checked-in records/records.h and records/src/layouts.c are what tools/records/gen.sh makes of
# records/records.tsv; the layout hash changes with any field; a bad table is refused. Exit 0: all hold; 1: one failed (printed).
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
root="$(git -C "$here" rev-parse --show-toplevel)"
gen="$root/tools/records/gen.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
fail() { echo "gen_test: $1" >&2; failures=$((failures + 1)); }
copy() { # copy NAME: a scratch root with the real table and template
  mkdir -p "$work/$1/records"
  cp "$root/records/records.tsv" "$root/records/records.h.in" "$work/$1/records/"
}
hash_of() { sed -n 's/^const uint64_t records_layout_hash = \(0x[0-9a-f]*\)ULL;$/\1/p' "$work/$1/records/src/layouts.c"; }

copy fresh
"$gen" "$work/fresh" || fail "the real table does not generate"
cmp -s "$work/fresh/records/records.h" "$root/records/records.h" || fail "records/records.h is stale: run tools/records/gen.sh"
cmp -s "$work/fresh/records/src/layouts.c" "$root/records/src/layouts.c" || fail "records/src/layouts.c is stale: run tools/records/gen.sh"
cmp -s "$work/fresh/platform/web/js/records_layout.js" "$root/platform/web/js/records_layout.js" || fail "records_layout.js is stale: run tools/records/gen.sh"

copy renamed
sed -i 's/^field\tframe\tu32\treserved$/field\tframe\tu32\tspare/' "$work/renamed/records/records.tsv"
"$gen" "$work/renamed" && [ "$(hash_of renamed)" != "$(hash_of fresh)" ] || fail "renaming a field keeps the layout hash"

copy retyped
sed -i 's/^field\tframe\tu32\treserved$/field\tframe\ti32\treserved/' "$work/retyped/records/records.tsv"
"$gen" "$work/retyped" && [ "$(hash_of retyped)" != "$(hash_of fresh)" ] || fail "retyping a field keeps the layout hash"

copy capped
sed -i 's/^cap\tsurface\t16$/cap\tsurface\t17/' "$work/capped/records/records.tsv"
"$gen" "$work/capped" && [ "$(hash_of capped)" != "$(hash_of fresh)" ] || fail "changing a cap keeps the layout hash"

copy template
sed -i 's/^    uint32_t cause;$/    uint32_t origin;/' "$work/template/records/records.h.in"
"$gen" "$work/template" && [ "$(hash_of template)" != "$(hash_of fresh)" ] || fail "changing the template keeps the layout hash"

refused() { # refused NAME SED: the table edited by SED must not generate
  copy "$1"
  sed -i "$2" "$work/$1/records/records.tsv"
  if "$gen" "$work/$1" 2> "$work/$1.err"; then fail "$1: a bad table generated"; fi
}
refused misaligned 's/^field\thello\tu64\tlayout_hash$/field\thello\tu32\tfirst_word\nfield\thello\tu64\tlayout_hash/'
refused unknown_type 's/^field\tframe\tu32\treserved$/field\tframe\tu16\treserved/'
refused unknown_cap 's/^field\tsurface_delete\tindex:surface\tsurface$/field\tsurface_delete\tindex:nothing\tsurface/'
refused twice 's/^field\tframe\tu32\treserved$/field\tframe\tu32\tframe/'
refused short_field 's/^field\tframe\tu32\treserved$/field\tframe\tu32\tre/'
refused kind_gap 's/^kind\tframe\t17\tplatform$/kind\tframe\t18\tplatform/'

node "$here/web_records_test.mjs" > /dev/null || fail "platform/web/js/records.js does not write the table's layout"
[ "$failures" = 0 ] || exit 1
echo "gen_test: the generated files are current, the hash follows the layout, 6 bad tables refused"
