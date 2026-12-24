#!/usr/bin/env bash
# tools/sdk/abi.sh [TABLE] [rest|first]: the SDK's ABI hash headers from its table (default core/sdk/sdk.tsv), on stdout. `rest` (the default) is
# core/sdk/sdk_abi.h, `first` is core/sdk/sdk_abi_first.h, which it includes: two files, so that neither reaches the 500-line limit. The cut
# is before the first `callback` row, not at a number of rows: a row added never moves another one into the other file.
# One enumerator per row: the row's hash (a polynomial of its bytes, base 257, modulo 2^31 - 1) chained onto the row before it,
# so any change of any row, or of their order, changes `sdk_abi_hash`, the last enumerator. The compiler does the chaining: a
# row added or changed touches its own line and the next one only, so two changes in different places of the table merge.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
table="${1:-$here/../../core/sdk/sdk.tsv}"
part="${2:-rest}"
[ "$part" = first ] || [ "$part" = rest ] || { echo "abi.sh: unknown part $part, use first or rest" >&2; exit 2; }
awk -F '\t' -v part="$part" '
BEGIN {
  for (i = 1; i < 256; i++) code[sprintf("%c", i)] = i
  shown = part == "first"
  guard = shown ? "JUI_CORE_SDK_SDK_ABI_FIRST_H" : "JUI_CORE_SDK_SDK_ABI_H"
  print "#ifndef " guard "\n#define " guard "\n" (shown ? "" : "\n#include \"core/sdk/sdk_abi_first.h\"\n") "\nenum {"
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
$1 == "callback" { shown = part == "rest" }
{
  name = "sdk_abi_" key()
  if (!shown) { previous = name; next }
  if (previous == "") print "    " name " = " row_hash($0) ","
  else print "    " name " = (" previous " * 31ULL + " row_hash($0) "ULL) % 2147483647ULL,"
  previous = name
}
END {
  if (part == "rest") print "    sdk_abi_hash = " previous
  print "};\n\n#endif"
  exit failed
}
' "$table"
