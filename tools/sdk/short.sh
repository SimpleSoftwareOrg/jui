#!/usr/bin/env bash
# tools/sdk/short.sh [TABLE]: the short two-letter wasm32 names of the SDK's functions from its table (default core/sdk/sdk.tsv),
# on stdout as tab-separated `LONG\tSHORT` rows in table order. Each `fn` row starts at the hash of its long name (polynomial of its
# bytes, base 257, modulo 2^31 - 1) modulo 676 and takes the next free pair from aa..zz (wrapping at 676), so adding a function leaves
# other short names unchanged unless their pairs collide.
# Exit 1 when the table has a duplicate function name or more than 676 functions.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
table="${1:-$here/../../core/sdk/sdk.tsv}"
awk -F '\t' '
BEGIN {
  letters = "abcdefghijklmnopqrstuvwxyz"
  for (i = 1; i < 256; i++) code[sprintf("%c", i)] = i
  count = 0
}
function name_hash(text,    hash, i) {
  hash = 0
  for (i = 1; i <= length(text); i++) hash = (hash * 257 + code[substr(text, i, 1)]) % 2147483647
  return hash
}
function pair(num,    first, second) {
  first = int(num / 26)
  second = num % 26
  return substr(letters, first + 1, 1) substr(letters, second + 1, 1)
}
NF == 0 { next }
$1 == "fn" {
  if ($3 in seen_long) {
    printf "short.sh: %s:%d: duplicate function %s\n", FILENAME, FNR, $3 > "/dev/stderr"
    failed = 1
    next
  }
  if (count >= 676) {
    printf "short.sh: %s:%d: more than 676 functions\n", FILENAME, FNR > "/dev/stderr"
    failed = 1
    next
  }
  seen_long[$3] = 1
  count++
  slot = name_hash($3) % 676
  name = pair(slot)
  while (name in seen_short) {
    slot = (slot + 1) % 676
    name = pair(slot)
  }
  seen_short[name] = $3
  print $3 "\t" name
}
END { exit failed }
' "$table"
