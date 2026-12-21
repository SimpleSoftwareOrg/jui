#!/usr/bin/env bash
# tools/sdk/gen.sh [TABLE [PART]]: one part of the component SDK header from its one table (default core/sdk/sdk.tsv), on stdout.
# PART calls (the default) is core/sdk/sdk.h, the functions the core exports; PART types is core/sdk/sdk_types.h, every other row,
# which sdk.h includes. Two files keep each under the 500-line file limit (#657); the table stays the one source.
# Table rows, tab-separated:
#   abi      NAME VERSION                   the ABI's name and version
#   type     NAME C-TYPE                    a typedef
#   enum     GROUP NAME VALUE               an enumerator GROUP_NAME; consecutive enum rows make one enum
#   callback RETURN NAME PARAMETERS         a function pointer type
#   field    STRUCT C-TYPE NAME             a member; consecutive rows of one struct make one typedef'd struct
#   fn       RETURN NAME PARAMETERS         a function the core exports to packages (part calls)
# The ABI hash (`sdk_abi_hash`) is in core/sdk/sdk_abi.h, made by tools/sdk/abi.sh from the same table, which sdk_types.h includes. A
# package carries the hash it was built against and the core refuses a package whose hash differs.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
table="${1:-$here/../../core/sdk/sdk.tsv}"
part="${2:-calls}"
case "$part" in
  calls | types) ;;
  *)
    echo "gen.sh: unknown part $part (calls or types)" >&2
    exit 2
    ;;
esac
awk -F '\t' -v part="$part" '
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
$1 == "abi" && part == "calls" {
  print "#ifndef JUI_CORE_SDK_SDK_H\n#define JUI_CORE_SDK_SDK_H\n\n#include <stdint.h>\n\n#include \"core/sdk/sdk_types.h\"\n"
  next
}
$1 == "abi" {
  guard = "JUI_CORE_SDK_SDK_TYPES_H"
  print "#ifndef " guard "\n#define " guard "\n\n#include <stdint.h>\n\n#include \"core/sdk/sdk_abi.h\"\n"
  print "enum {\n    " $2 "_abi_version = " $3 "\n};\n"
  next
}
$1 == "fn" && part == "calls" { print $2 " " $3 "(" $4 ");"; next }
$1 == "fn" { close_block(); next }
part == "calls" && $1 ~ /^(type|enum|callback|field)$/ { next }
$1 == "type" { close_block(); print "typedef " $3 " " $2 ";"; next }
$1 == "enum" { open_block("enum", ""); print "    " $2 "_" $3 " = " $4 ","; next }
$1 == "callback" { close_block(); print "typedef " $2 " (*" $3 ")(" $4 ");"; next }
$1 == "field" { open_block("struct", $2); sep = $3 ~ /\*$/ ? "" : " "; print "    " $3 sep $4 ";"; next }
{ printf "gen.sh: %s:%d: unknown row kind %s\n", FILENAME, FNR, $1 > "/dev/stderr"; failed = 1 }
END {
  if (part == "calls") {
    print "\n#endif"
    exit failed
  }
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
