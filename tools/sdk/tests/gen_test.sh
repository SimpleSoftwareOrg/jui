#!/usr/bin/env bash
# tools/sdk/tests/gen_test.sh: the SDK generator on small tables. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
gen="$here/../gen.sh"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
check() { # check NAME CONDITION...
  local name="$1"
  shift
  if "$@"; then echo "ok   $name"; else echo "FAIL $name"; failed=1; fi
}
abi="$here/../abi.sh"
short="$here/../short.sh"
hash_of() { "$abi" "$1" first "${2:-}"; "$abi" "$1" rest "${2:-}"; }
printf 'abi\tsdk\t1\ntype\tSdkNode\tuint32_t\nenum\tsdk_role\ttext\t1\nfn\tuint32_t\tsdk_count\tSdkNode node\n' > "$work/base.tsv"
sed 's/uint32_t\tsdk_count\tSdkNode node/uint32_t\tsdk_count\tSdkNode node, uint32_t slot/' "$work/base.tsv" > "$work/param.tsv"
sed 's/^fn\tuint32_t/fn\tint32_t/' "$work/base.tsv" > "$work/return.tsv"
for table in base param return; do "$gen" "$work/$table.tsv" > "$work/$table.h"; done
"$gen" "$work/base.tsv" > "$work/again.h"
"$gen" "$work/base.tsv" calls > "$work/calls.h"
"$gen" "$work/base.tsv" types > "$work/types.h"
check "the same table gives the same header" cmp -s "$work/base.h" "$work/again.h"
check "the default part is calls" cmp -s "$work/base.h" "$work/calls.h"
check "the calls part includes the types header" grep -q '^#include "core/sdk/sdk_types.h"$' "$work/calls.h"
check "the calls part has no enumerator" bash -c '! grep -q sdk_role "$1"' _ "$work/calls.h"
check "the types part has no function" bash -c '! grep -q sdk_count "$1"' _ "$work/types.h"
check "the types part includes the ABI hash" grep -q '^#include "core/sdk/sdk_abi.h"$' "$work/types.h"
check "an unknown part fails" bash -c '! "$1" "$2" bogus > /dev/null 2>&1' _ "$gen" "$work/base.tsv"
check "a new parameter changes the hash" test "$(hash_of "$work/base.tsv")" != "$(hash_of "$work/param.tsv")"
check "a new return type changes the hash" test "$(hash_of "$work/base.tsv")" != "$(hash_of "$work/return.tsv")"
printf 'abi\tsdk\t1\ntype\tSdkNode\tuint32_t\nfn\tuint32_t\tsdk_count\tSdkNode node\nenum\tsdk_role\ttext\t1\n' > "$work/order.tsv"
check "another order changes the hash" test "$(hash_of "$work/base.tsv")" != "$(hash_of "$work/order.tsv")"
sed 's/^enum\tsdk_role\ttext\t1$/enum\tsdk_role\ttext\t1\nenum\tsdk_role\tbutton\t2/' "$work/base.tsv" > "$work/added.tsv"
hash_of "$work/base.tsv" > "$work/base_abi.h"
hash_of "$work/added.tsv" > "$work/added_abi.h"
check "a row added changes its own line and the next only" test "$(diff "$work/base_abi.h" "$work/added_abi.h" | grep -c '^[<>]')" -le 4
printf 'fn\tvoid\tsdk_last\tvoid\n' | cat "$work/base.tsv" - > "$work/base_two_fn.tsv"
sed 's/^fn\tuint32_t\tsdk_count/fn\tvoid\tsdk_other\tvoid\nfn\tuint32_t\tsdk_count/' "$work/base_two_fn.tsv" > "$work/added_fn.tsv"
hash_of "$work/base_two_fn.tsv" > "$work/base_two_fn_abi.h"
hash_of "$work/added_fn.tsv" > "$work/added_fn_abi.h"
check "an fn row added changes its own line and the next only" test "$(diff "$work/base_two_fn_abi.h" "$work/added_fn_abi.h" | grep -c '^[<>]')" -le 4
printf 'callback\tvoid\tSdkPaint\tSdkNode node\nenum\tsdk_late\tone\t1\n' | cat "$work/base.tsv" - > "$work/cut.tsv"
printf 'callback\tvoid\tSdkPaint\tSdkNode node\nenum\tsdk_late\tone\t1\n' | cat "$work/added.tsv" - > "$work/cut_added.tsv"
rows_of() { "$abi" "$1" "$2" | grep -c '^    sdk_abi_.* = .*,$'; }
check "the first header ends before the first callback" test "$(rows_of "$work/cut.tsv" first)" = 4
check "the rest holds the other rows, however many stand before them" test "$(rows_of "$work/cut.tsv" rest) $(rows_of "$work/cut_added.tsv" rest)" = "2 2"
check "the rest goes on with the chain" bash -c '"$1" "$2" rest | grep -q "sdk_abi_callback_SdkPaint = (sdk_abi_fn_sdk_count \* 31ULL"' _ "$abi" "$work/cut.tsv"
check "the rest includes the first" bash -c '"$1" "$2" | grep -q "^#include \"core/sdk/sdk_abi_first.h\"$"' _ "$abi" "$work/cut.tsv"
check "an unknown part of the hash fails" bash -c '! "$1" "$2" bogus > /dev/null 2>&1' _ "$abi" "$work/base.tsv"
check "short names guard wasm32 release builds only" grep -q '^#if defined(__wasm32__) && defined(__OPTIMIZE__)$' "$work/base.h"
check "a function gets its short asm label on wasm32 release" grep -q '^__attribute__((warn_unused_result)) uint32_t sdk_count(SdkNode node) __asm__("yc");$' "$work/base.h"
check "a function keeps its long declaration otherwise" grep -q '^__attribute__((warn_unused_result)) uint32_t sdk_count(SdkNode node);$' "$work/base.h"
check "an enumerator is named group_name" grep -q '^    sdk_role_text = 1,$' "$work/types.h"
printf 'fn\tvoid\tsdk_other\tvoid\n' | cat "$work/base.tsv" - > "$work/two.tsv"
check "short.sh assigns distinct two-letter names from long-name hashes" test "$("$short" "$work/two.tsv")" = "$(printf 'sdk_count\tyc\nsdk_other\tbn')"
printf 'fn\tvoid\tsdk_zzz_far\tvoid\nfn\tvoid\tsdk_option_cdb\tvoid\n' > "$work/same_pair.tsv"
check "of two functions whose hashes give the same pair the second takes the next free one" test "$("$short" "$work/same_pair.tsv")" = "$(printf 'sdk_zzz_far\ttl\nsdk_option_cdb\ttm')"
printf 'sdk_count\taa\nsdk_other\taa\n' > "$work/dup_short.tsv"
check "gen.sh fails when two functions get the same short name" bash -c '! "$1" "$2" calls "$3" > /dev/null 2>&1' _ "$gen" "$work/two.tsv" "$work/dup_short.tsv"
check "abi.sh fails when two functions get the same short name" bash -c '! "$1" "$2" rest "$3" > /dev/null 2>&1' _ "$abi" "$work/two.tsv" "$work/dup_short.tsv"
printf 'sdk_count\taa\nsdk_other\tab\n' > "$work/map_a.tsv"
printf 'sdk_count\tab\nsdk_other\taa\n' > "$work/map_b.tsv"
check "swapping short names changes the ABI hash" test "$(hash_of "$work/two.tsv" "$work/map_a.tsv")" != "$(hash_of "$work/two.tsv" "$work/map_b.tsv")"
printf 'fn\tvoid\tsdk_count\tvoid\n' | cat "$work/base.tsv" - > "$work/dup_fn.tsv"
check "short.sh fails on a duplicate function name" bash -c '! "$1" "$2" > /dev/null 2>&1' _ "$short" "$work/dup_fn.tsv"
printf 'bogus\trow\n' >> "$work/base.tsv"
check "an unknown row fails" bash -c '! "$1" "$2" > /dev/null 2>&1' _ "$gen" "$work/base.tsv"
check "the committed header matches its table" "$here/../check.sh"
exit "$failed"
