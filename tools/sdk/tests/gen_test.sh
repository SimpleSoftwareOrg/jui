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
hash_of() { grep -o 'abi_hash = [0-9]*' "$1"; }
printf 'abi\tsdk\t1\ntype\tSdkNode\tuint32_t\nenum\tsdk_role\ttext\t1\nfn\tuint32_t\tsdk_count\tSdkNode node\n' > "$work/base.tsv"
sed 's/uint32_t\tsdk_count\tSdkNode node/uint32_t\tsdk_count\tSdkNode node, uint32_t slot/' "$work/base.tsv" > "$work/param.tsv"
sed 's/^fn\tuint32_t/fn\tint32_t/' "$work/base.tsv" > "$work/return.tsv"
for table in base param return; do "$gen" "$work/$table.tsv" > "$work/$table.h"; done
"$gen" "$work/base.tsv" > "$work/again.h"
check "the same table gives the same header" cmp -s "$work/base.h" "$work/again.h"
check "a new parameter changes the hash" test "$(hash_of "$work/base.h")" != "$(hash_of "$work/param.h")"
check "a new return type changes the hash" test "$(hash_of "$work/base.h")" != "$(hash_of "$work/return.h")"
check "a function is declared" grep -q '^uint32_t sdk_count(SdkNode node);$' "$work/base.h"
check "an enumerator is named group_name" grep -q '^    sdk_role_text = 1,$' "$work/base.h"
printf 'bogus\trow\n' >> "$work/base.tsv"
check "an unknown row fails" bash -c '! "$1" "$2" > /dev/null 2>&1' _ "$gen" "$work/base.tsv"
check "the committed header matches its table" "$here/../check.sh"
exit "$failed"
