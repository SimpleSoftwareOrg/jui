#!/usr/bin/env bash
# tools/packages/windows.sh MODE [TABLE] [NAME]: the window layout of the render worker's one linear memory and function table, from the
# one window table (default catalogs/windows.tsv; docs/packages.md). Rows, tab-separated, after a header line:
#   NAME MEMORY_BYTES TABLE_SLOTS STACK_BYTES    a window: `core` first, then one row per package in package-slot order
# Memory starts after a 1 KiB null guard, the table after its null entry; each window follows the one before it. MODE:
#   layout   one line per window: name, slot (-1 for the core), memory_first, memory_end, table_first, table_end, stack_bytes; then
#            `total`, memory_bytes (the end of the last window), memory_pages, table_slots
#   flags    the wasm-ld flags that place NAME's data and stack in its window and size the imported memory
#   c        core/src/windows.c: the package windows the core checks a descriptor against (jui_core_windows)
#   json     the layout as JSON (the release manifest's `layout` and `windows`)
#   report   a table of the windows and their total against LIMIT (default 1048576, J19)
# Exit 0: done; 1: the table is wrong (a size not a multiple of 16, a stack as large as its window, no core first, more than
# MAX_SLOTS packages, a name twice) or the total passes LIMIT.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
mode="$1"
table="${2:-$here/../../catalogs/windows.tsv}"
name="${3:-}"
limit="${LIMIT:-1048576}"
max_slots="${MAX_SLOTS:-16}"
layout="$(awk -F '\t' -v limit="$limit" -v max_slots="$max_slots" '
function fail(message) { printf "windows: %s:%d: %s\n", FILENAME, FNR, message > "/dev/stderr"; failed = 1 }
FNR == 1 { memory = 1024; slots = 1; next }
NF == 0 { next }
NF != 4 { fail("a row needs 4 fields"); next }
$2 !~ /^[0-9]+$/ || $2 % 16 != 0 || $2 == 0 { fail($1 ": memory_bytes must be a positive multiple of 16") }
$3 !~ /^[0-9]+$/ || $3 == 0 { fail($1 ": table_slots must be positive") }
$4 !~ /^[0-9]+$/ || $4 % 16 != 0 || $4 + 0 >= $2 + 0 { fail($1 ": stack_bytes must be a multiple of 16 below memory_bytes") }
$1 in seen { fail($1 ": named twice") }
rows == 0 && $1 != "core" { fail("the first window must be core") }
{
  seen[$1] = 1
  slot = rows - 1
  if (slot >= max_slots) fail($1 ": more than " max_slots " packages")
  print $1 "\t" slot "\t" memory "\t" memory + $2 "\t" slots "\t" slots + $3 "\t" $4
  memory += $2
  slots += $3
  rows++
}
END {
  if (rows == 0) fail("no window")
  if (memory > limit) { printf "windows: the windows end at %d, past the limit %d\n", memory, limit > "/dev/stderr"; failed = 1 }
  print "total\t" memory "\t" int((memory + 65535) / 65536) "\t" slots
  exit failed
}' "$table")"
row() { awk -F '\t' -v name="$1" '$1 == name' <<< "$layout"; }
total() { row total | cut -f "$1"; }
case "$mode" in
  layout) echo "$layout" ;;
  flags)
    line="$(row "$name")"
    [ -n "$line" ] && [ "$name" != total ] || { echo "windows: no window $name in $table" >&2; exit 1; }
    IFS=$'\t' read -r _ _ first _ table_first _ stack <<< "$line"
    pages="$(total 3)"
    echo "--import-memory --import-table --initial-memory=$((pages * 65536)) --max-memory=$((pages * 65536)) --global-base=$first --table-base=$table_first -z stack-size=$stack"
    ;;
  c)
    echo '#include "core/core.h"'
    echo
    echo 'const JuiWindow jui_core_windows[jui_core_package_slots] = {'
    awk -F '\t' '$1 != "total" && $2 >= 0 { print "    {" $3 ", " $4 "}," }' <<< "$layout"
    echo '};'
    ;;
  json)
    jq -R -s 'split("\n") | map(select(length > 0) | split("\t")) as $rows
      | ($rows | map(select(.[0] == "total"))[0]) as $total
      | {memoryBytes: ($total[1] | tonumber), memoryPages: ($total[2] | tonumber), tableSlots: ($total[3] | tonumber),
         windows: ($rows | map(select(.[0] != "total") | {name: .[0], slot: (.[1] | tonumber), memoryFirst: (.[2] | tonumber),
           memoryEnd: (.[3] | tonumber), tableFirst: (.[4] | tonumber), tableEnd: (.[5] | tonumber), stackBytes: (.[6] | tonumber)}))}' <<< "$layout"
    ;;
  report)
    echo "| window | slot | memory | bytes | table | stack |"
    echo "|---|---|---|---|---|---|"
    awk -F '\t' -v limit="$limit" '
      $1 == "total" { printf "| total | | 0..%d | %d of %d (%d free) | %d slots | |\n", $2, $2, limit, limit - $2, $4; next }
      { printf "| %s | %s | %d..%d | %d | %d..%d | %d |\n", $1, ($2 < 0 ? "-" : $2), $3, $4, $4 - $3, $5, $6, $7 }' <<< "$layout"
    ;;
  *) echo "windows: unknown mode $mode (layout, flags, c, json, report)" >&2; exit 2 ;;
esac
