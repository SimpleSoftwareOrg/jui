#!/usr/bin/env bash
# tools/sdk/abi.sh [TABLE]: the SDK's ABI hash header (core/sdk/sdk_abi.h) from its table (default core/sdk/sdk.tsv), on stdout.
# One enumerator per row: the row's hash (a polynomial of its bytes, base 257, modulo 2^31 - 1) chained onto the row before it,
# so any change of any row, or of their order, changes `sdk_abi_hash`, the last enumerator. The compiler does the chaining: a
# row added or changed touches its own line and the next one only, so two changes in different places of the table merge.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
table="${1:-$here/../../core/sdk/sdk.tsv}"
awk -F '\t' '
BEGIN {
  for (i = 1; i < 256; i++) code[sprintf("%c", i)] = i
  print "#ifndef JUI_CORE_SDK_SDK_ABI_H\n#define JUI_CORE_SDK_SDK_ABI_H\n\nenum {"
}
function row_hash(text,    hash, i) {
  hash = 0
  for (i = 1; i <= length(text); i++) hash = (hash * 257 + code[substr(text, i, 1)]) % 2147483647
  return hash
}
function key() {
  if ($1 == "abi") return "head"
  if ($1 == "type") return "type_" $2
  if ($1 == "enum") return "enum_" $2 "_" $3
  if ($1 == "callback") return "callback_" $3
  if ($1 == "field") return "field_" $2 "_" $4
  if ($1 == "fn") return "fn_" $3
  printf "abi.sh: %s:%d: unknown row kind %s\n", FILENAME, FNR, $1 > "/dev/stderr"
  failed = 1
  return ""
}
NF == 0 { next }
{
  name = "sdk_abi_" key()
  if (previous == "") print "    " name " = " row_hash($0) ","
  else print "    " name " = (" previous " * 31ULL + " row_hash($0) "ULL) % 2147483647ULL,"
  previous = name
}
END {
  print "    sdk_abi_hash = " previous "\n};\n\n#endif"
  exit failed
}
' "$table"
