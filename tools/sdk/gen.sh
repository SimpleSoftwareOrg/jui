#!/usr/bin/env bash
# tools/sdk/gen.sh [TABLE]: the component SDK header (core/sdk/sdk.h) from its one table (default core/sdk/sdk.tsv), on stdout.
# Table rows, tab-separated:
#   abi      NAME VERSION                   the ABI's name and version
#   type     NAME C-TYPE                    a typedef
#   enum     GROUP NAME VALUE               an enumerator GROUP_NAME; consecutive rows of one group make one enum
#   callback RETURN NAME PARAMETERS         a function pointer type
#   field    STRUCT C-TYPE NAME             a member; consecutive rows of one struct make one typedef'd struct
#   fn       RETURN NAME PARAMETERS         a function the core exports to packages
# The ABI hash is the POSIX cksum (CRC-32) of the table, cut to 31 bits so it is an enumerator: any change of any row, a signature included, changes it. A package
# carries the hash it was built against and the core refuses a package whose hash differs.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
table="${1:-$here/../../core/sdk/sdk.tsv}"
hash="$(cksum < "$table" | awk '{ print $1 % 2147483648 }')"
awk -F '\t' -v hash="$hash" '
function close_block() {
  if (block == "enum") print "};\n"
  if (block == "struct") print "} " group ";\n"
  block = ""
  group = ""
}
function open_block(kind, name) {
  if (block == kind && group == name) return
  close_block()
  block = kind
  group = name
  if (kind == "enum") print "enum {"
  if (kind == "struct") print "typedef struct {"
}
NF == 0 { next }
$1 == "abi" {
  guard = "JUI_CORE_SDK_SDK_H"
  print "#ifndef " guard "\n#define " guard "\n\n#include <stdint.h>\n"
  print "enum {\n    " $2 "_abi_version = " $3 ",\n    " $2 "_abi_hash = " hash "\n};\n"
  next
}
$1 == "type" { close_block(); print "typedef " $3 " " $2 ";"; next }
$1 == "enum" { open_block("enum", $2); print "    " $2 "_" $3 " = " $4 ","; next }
$1 == "callback" { close_block(); print "typedef " $2 " (*" $3 ")(" $4 ");"; next }
$1 == "field" { open_block("struct", $2); sep = $3 ~ /\*$/ ? "" : " "; print "    " $3 sep $4 ";"; next }
$1 == "fn" { close_block(); print $2 " " $3 "(" $4 ");"; next }
{ printf "gen.sh: %s:%d: unknown row kind %s\n", FILENAME, FNR, $1 > "/dev/stderr"; failed = 1 }
END {
  close_block()
  print ""
  print "static inline SdkSize sdk_size(uint32_t width, uint32_t height) {"
  print "    return width << sdk_pack_shift | (height & sdk_pack_mask);"
  print "}\n"
  print "static inline uint32_t sdk_width(SdkSize size) {"
  print "    return size >> sdk_pack_shift;"
  print "}\n"
  print "static inline uint32_t sdk_height(SdkSize size) {"
  print "    return size & sdk_pack_mask;"
  print "}\n"
  print "static inline SdkPoint sdk_point(uint32_t left, uint32_t top) {"
  print "    return left << sdk_pack_shift | (top & sdk_pack_mask);"
  print "}\n"
  print "static inline uint32_t sdk_left(SdkPoint point) {"
  print "    return point >> sdk_pack_shift;"
  print "}\n"
  print "static inline uint32_t sdk_top(SdkPoint point) {"
  print "    return point & sdk_pack_mask;"
  print "}\n"
  print "#endif"
  exit failed
}
' "$table"
