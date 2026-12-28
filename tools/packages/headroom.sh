#!/usr/bin/env bash
# tools/packages/headroom.sh LLVM TABLE MODULE...: how much of its window each linked module uses, and the free pool (docs/packages.md).
# LLVM is the pinned LLVM tree (toolchains//:llvm), TABLE the window table (catalogs/windows.tsv), each MODULE a window module named
# <window>.wasm. Per window: its bytes, the module's data, the stack it reserves (stack_bytes) and the deepest its own code can reach
# (tools/packages/stack.awk; the core's calls through the table to the components are not followed), used = the module's top (its data
# and then its stack, as wasm-ld places them; tools/packages/window.awk) less the window's first byte, and headroom = bytes - used. Then the free pool: LIMIT (default 1048576, J19) less the end of the last window. Prints a Markdown table.
# Exit 0: every module fits its window with its deepest stack inside its reserve; 1: one does not, or a module has no window.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
llvm="$1/bin" table="$2"
shift 2
limit="${LIMIT:-1048576}"
layout="$(bash "$here/windows.sh" layout "$table")"
pages="$(awk -F '\t' '$1 == "total" { print $3 }' <<< "$layout")"
failed=0
echo "| window | bytes | data | stack reserved | stack deepest | used | headroom |"
echo "|---|---:|---:|---:|---:|---:|---:|"
declare -A modules=()
for module in "$@"; do
  window="$(basename "$module" .wasm)"
  awk -F '\t' -v name="$window" '$1 == name && name != "total" { found = 1 } END { exit !found }' <<< "$layout" \
    || { echo "headroom: no window $window in $table" >&2; failed=1; continue; }
  modules[$window]="$module"
done
while IFS=$'\t' read -r window _ first end table_first table_end stack; do
  [ "$window" != total ] && [ -n "${modules[$window]:-}" ] || continue
  module="${modules[$window]}"
  read -r _ data_end stack_top _ _ < <(od -An -v -tu1 "$module" | awk -f "$here/window.awk" -v names="${NAMES:-$here/../../catalogs/sdk_short.tsv}" -v first="$first" -v end="$end" \
    -v table_first="$table_first" -v table_end="$table_end" -v pages="$pages" 2> /dev/null || true)
  imports="$("$llvm/llvm-nm" "$module" | awk '$1 == "U" { count++ } END { print count + 0 }')"
  read -r peak _ indirect < <("$llvm/llvm-objdump" -d "$module" | awk -v imports="$imports" -f "$here/stack.awk")
  top=$((stack_top > data_end ? stack_top : data_end))
  used=$((top - first)) data=$((top - first - stack))
  deepest="$peak"
  [ "$indirect" = 0 ] || deepest="$peak+"
  echo "| $window | $((end - first)) | $data | $stack | $deepest | $used | $((end - first - used)) |"
  if [ "$used" -gt "$((end - first))" ] || [ "$peak" -gt "$stack" ]; then
    echo "headroom: $window does not fit: $used of $((end - first)) bytes, deepest stack $peak of $stack" >&2
    failed=1
  fi
done <<< "$layout"
total="$(awk -F '\t' '$1 == "total" { print $2 }' <<< "$layout")"
echo "| free pool | $((limit - total)) | | | | | |"
exit "$failed"
