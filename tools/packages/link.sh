#!/usr/bin/env bash
# tools/packages/link.sh WINDOWS_SH WINDOW_AWK TABLE WINDOW OUT EXPORTS LINKER... -- INPUT...: links a wasm module into its window
# of the render worker's shared memory and table (docs/packages.md), then checks it stays there.
#   WINDOWS_SH, WINDOW_AWK   tools/packages/windows.sh and window.awk
#   TABLE, WINDOW            the window table (catalogs/windows.tsv) and the row of this module (`core` or a package)
#   OUT, EXPORTS             the module to write and its exports, comma-separated
#   LINKER...                the wasm linker command (lld -flavor wasm); INPUT... the objects and archives
# The module imports the memory and the table, puts its data at the window's first byte and its stack right after the data
# (wasm-ld 19 places the stack after the data unless --stack-first). Because the memory is imported, wasm-ld would write .bss into the
# module as zero bytes; with bulk-memory it writes a start function instead, which zeroes .bss (memory.fill) at every instantiation,
# whatever the memory held before. The linker leaves each call, address and global number as an object file has it, padded to five bytes;
# --compress-relocations writes them short (-3 KB gz in the core, the same instructions).
# A package's undefined symbols become imports, and every one must be an SDK function (env.sdk_*; the native link of the same library
# against the core checks they exist). With OBJDUMP, NM (the
# pinned llvm-objdump and llvm-nm) and STACK (tools/packages/stack.awk) in the environment it also checks the stack: the deepest chain
# of the module's own frames must fit the window's stack_bytes, and a package may not call through the table (its stack would be
# unknown; the core may: it calls the components). With UNEXPORTED (catalogs/unexported.txt: the SDK functions the web core leaves out,
# because no package calls them) a package that calls one of them fails too, and the message says how the core gets it back. Exit 1 when the link fails, anything lies outside the window or the stack does not fit.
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
"${linker[@]}" --no-entry "${placement[@]}" "${undefined[@]}" "${export_flags[@]}" --extra-features=bulk-memory --strip-debug \
  --compress-relocations -o "$out" "$@"
IFS=$'\t' read -r _ _ first end table_first table_end _ <<< "$(bash "$windows" layout "$table" | awk -F '\t' -v name="$window" '$1 == name')"
pages="$(bash "$windows" layout "$table" | awk -F '\t' '$1 == "total" { print $3 }')"
if ! od -An -v -tu1 "$out" | awk -f "$checker" -v first="$first" -v end="$end" -v table_first="$table_first" -v table_end="$table_end" \
  -v pages="$pages" > /dev/null; then
  echo "link: $window does not fit its window $first..$end (table $table_first..$table_end) of $table" >&2
  rm -f "$out"
  exit 1
fi
if [ "$window" != core ] && [ -n "${NM:-}" ] && [ -n "${UNEXPORTED:-}" ]; then
  left_out="$("$NM" "$out" | awk 'FNR == NR { listed[$1] = 1; next } $1 == "U" && $2 in listed { print $2 }' "$UNEXPORTED" -)"
  if [ -n "$left_out" ]; then
    while read -r name; do
      echo "link: $window calls $name, which the web core does not export: take it out of catalogs/unexported.txt and add \"$name\", to _exports in catalogs/core/BUCK" >&2
    done <<< "$left_out"
    rm -f "$out"
    exit 1
  fi
fi
[ -n "${OBJDUMP:-}" ] && [ -n "${NM:-}" ] && [ -n "${STACK:-}" ] || exit 0
imports="$("$NM" "$out" | awk '$1 == "U" { count++ } END { print count + 0 }')"
read -r peak deepest indirect <<< "$("$OBJDUMP" -d "$out" | awk -v imports="$imports" -f "$STACK")"
IFS=$'\t' read -r _ _ _ _ _ _ stack <<< "$(bash "$windows" layout "$table" | awk -F '\t' -v name="$window" '$1 == name')"
problem=""
[ "$peak" -le "$stack" ] || problem="its deepest stack, $peak bytes through $deepest, passes its stack_bytes $stack"
[ "$window" = core ] || [ "$indirect" = 0 ] || problem="it makes $indirect calls through the table, so its stack depth is unknown"
if [ -n "$problem" ]; then
  echo "link: $window: $problem" >&2
  rm -f "$out"
  exit 1
fi
