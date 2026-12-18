#!/usr/bin/env bash
# tools/packages/link.sh WINDOWS_SH WINDOW_AWK TABLE WINDOW OUT EXPORTS LINKER... -- INPUT...: links a wasm module into its window
# of the render worker's shared memory and table (docs/packages.md), then checks it stays there.
#   WINDOWS_SH, WINDOW_AWK   tools/packages/windows.sh and window.awk
#   TABLE, WINDOW            the window table (catalogs/windows.tsv) and the row of this module (`core` or a package)
#   OUT, EXPORTS             the module to write and its exports, comma-separated
#   LINKER...                the wasm linker command (lld -flavor wasm); INPUT... the objects and archives
# The module imports the memory and the table, puts its data at the window's first byte and its stack right after the data
# (wasm-ld 19 places the stack after the data unless --stack-first). A package's undefined symbols become imports, and every one must
# be an SDK function (env.sdk_*; the native link of the same library against the core checks they exist). Exit 1 when the link fails or anything lies outside the window.
set -euo pipefail
windows="$1" checker="$2" table="$3" window="$4" out="$5" exports="$6"
shift 6
linker=()
while [ "$#" -gt 0 ] && [ "$1" != "--" ]; do linker+=("$1"); shift; done
[ "$#" -gt 0 ] || { echo "link: no -- before the inputs" >&2; exit 2; }
shift
read -r -a placement <<< "$(bash "$windows" flags "$table" "$window")"
undefined=()
[ "$window" = core ] || undefined=(--allow-undefined)
export_flags=()
IFS=',' read -r -a names <<< "$exports"
for symbol in "${names[@]}"; do export_flags+=("--export=$symbol"); done
"${linker[@]}" --no-entry "${placement[@]}" "${undefined[@]}" "${export_flags[@]}" --strip-debug -o "$out" "$@"
IFS=$'\t' read -r _ _ first end table_first table_end _ <<< "$(bash "$windows" layout "$table" | awk -F '\t' -v name="$window" '$1 == name')"
pages="$(bash "$windows" layout "$table" | awk -F '\t' '$1 == "total" { print $3 }')"
if ! od -An -v -tu1 "$out" | awk -f "$checker" -v first="$first" -v end="$end" -v table_first="$table_first" -v table_end="$table_end" \
  -v pages="$pages" > /dev/null; then
  echo "link: $window does not fit its window $first..$end (table $table_first..$table_end) of $table" >&2
  rm -f "$out"
  exit 1
fi
