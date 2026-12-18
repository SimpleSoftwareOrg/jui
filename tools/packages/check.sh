#!/usr/bin/env bash
# tools/packages/check.sh: the files generated from the window table and the catalogs are current, and the windows fit the render
# binary's linear memory budget (budgets.json, wasm32 linear_memory_bytes; J19):
#   core/src/windows.c                  tools/packages/windows.sh c catalogs/windows.tsv
#   packages/<name>/src/catalog.h       tools/packages/catalog.sh header catalogs/<name>/catalog.json <name>, for every catalog with a package
# Prints the window report. Exit 0: all current; 1: something differs (the diff follows) or the windows pass the budget.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$here/../.."
failed=0
compare() { # compare FILE COMMAND...
  local file="$1"
  shift
  if ! "$@" | diff -u "$root/$file" -; then
    echo "packages: $file differs from $*; regenerate it" >&2
    failed=1
  fi
}
limit="$(jq -e '.targets.wasm32.budgets.linear_memory_bytes' "$root/budgets.json")"
LIMIT="$limit" "$here/windows.sh" report "$root/catalogs/windows.tsv" || failed=1
compare core/src/windows.c "$here/windows.sh" c "$root/catalogs/windows.tsv"
for catalog in "$root"/catalogs/*/catalog.json; do
  name="$(basename "$(dirname "$catalog")")"
  [ -d "$root/packages/$name" ] || continue
  compare "packages/$name/src/catalog.h" "$here/catalog.sh" header "$catalog" "$name"
done
[ "$failed" = 0 ] && echo "packages: generated files are current"
exit "$failed"
