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
# A package's undefined symbols become imports, and every one must be an SDK function by its short name (tools/sdk/short.sh; the native
# link of the same library against the core checks they exist). For `core`, SDK export names are translated to their short names through
# NAMES (default catalogs/sdk_short.tsv). With OBJDUMP, NM (the
# pinned llvm-objdump and llvm-nm) and STACK (tools/packages/stack.awk) in the environment it also checks the stack: the deepest chain
# of the module's own frames must fit the window's stack_bytes, and a package may not call through the table (its stack would be
# unknown; the core may: it calls the components). With UNEXPORTED (catalogs/unexported.txt: the SDK functions the web core leaves out,
# because no package calls them) a package that calls one of them fails too, and the message says how the core gets it back using the
# function's long name. Exit 1 when the link fails, anything lies outside the window or the stack does not fit.
set -euo pipefail
windows="$1" checker="$2" table="$3" window="$4" out="$5" exports="$6"
shift 6
linker=()
while [ "$#" -gt 0 ] && [ "$1" != "--" ]; do linker+=("$1"); shift; done
[ "$#" -gt 0 ] || { echo "link: no -- before the inputs" >&2; exit 2; }
shift
names_file="${NAMES:-$(cd "$(dirname "$0")" && pwd)/../../catalogs/sdk_short.tsv}"
read -r -a placement <<< "$(bash "$windows" flags "$table" "$window")"
undefined=()
[ "$window" = core ] || undefined=(--allow-undefined)
export_flags=()
IFS=',' read -r -a names <<< "$exports"
if [ "$window" = core ]; then
  declare -A short_of=()
  while IFS=$'\t' read -r long short; do
    [ -n "$long" ] && short_of["$long"]="$short"
  done < "$names_file"
  for symbol in "${names[@]}"; do
    export_flags+=("--export=${short_of[$symbol]:-$symbol}")
  done
else
  for symbol in "${names[@]}"; do export_flags+=("--export=$symbol"); done
fi
"${linker[@]}" --no-entry "${placement[@]}" "${undefined[@]}" "${export_flags[@]}" --extra-features=bulk-memory --strip-debug \
  --compress-relocations -o "$out" "$@"
# The second pass, with WASM_OPT (binaryen's wasm-opt, tools/packages/wasm_opt.sh), OBJCOPY (the pinned llvm-objcopy) and INTERFACE
# (tools/packages/interface.awk) in the environment: it writes a smaller module that does the same. What it leaves in OUT is what ships, and every
# check below reads OUT. The features are those that the module's own target_features section names, the ones it was compiled for. A module that is no
# smaller afterwards, as tools/budget/measure.sh counts it (without names, after gzip), stays as it was linked. The pass may not change or take away an
# export, and may not add an import. Exit 1, without OUT, when it fails or a check below cannot read the module.
# The options: -Os; a function with one caller is put into it only up to 40 bytes, because with larger ones the frames of functions that never
# run at the same time come together in one (the table's stack went from 256 to 640 bytes, as stack.awk counts it); without remove-unused-brs, which turns
# branches into selects that always compute both sides (up to 3.4 % more work in tools/work; without it, less work than before the pass); without
# local-cse, which makes most files larger; without remove-unused-module-elements, which takes __stack_pointer or the memory out of a package that uses
# none, where window.awk reads them.
second_pass=(-Os --one-caller-inline-max-function-size 40 --skip-pass=remove-unused-brs --skip-pass=local-cse --skip-pass=remove-unused-module-elements)
refuse() { echo "link: $window: $1" >&2; rm -f "$out" "$out".{second,bare,linked,passed}; exit 1; }
packed() { "$OBJCOPY" --strip-all "$1" "$out.bare" && gzip -9 -n -c "$out.bare" | wc -c && rm -f "$out.bare"; }
interface() { od -An -v -tu1 "$1" | awk -f "$INTERFACE"; }
if [ -n "${WASM_OPT:-}" ]; then
  BINARYEN_CORES=1 "$WASM_OPT" -g "${second_pass[@]}" "$out" -o "$out.second" || refuse "wasm-opt failed"
  interface "$out" > "$out.linked" && interface "$out.second" > "$out.passed" || refuse "its imports and exports cannot be read"
  changed="$(awk 'FNR == NR { linked[$0] = 1; next } { second[$0] = 1 } !($0 in linked) { print } END { for (line in linked) if (line ~ /^export/ && !(line in second)) print line }' \
    "$out.linked" "$out.passed")"
  rm -f "$out.linked" "$out.passed"
  [ -z "$changed" ] || refuse "the second pass changed what the module gives or asks for: $changed"
  before="$(packed "$out")" || refuse "its size cannot be read"
  after="$(packed "$out.second")" || refuse "its size after the second pass cannot be read"
  if [ "$after" -lt "$before" ]; then mv "$out.second" "$out"; else rm -f "$out.second"; fi
fi
IFS=$'\t' read -r _ _ first end table_first table_end _ <<< "$(bash "$windows" layout "$table" | awk -F '\t' -v name="$window" '$1 == name')"
pages="$(bash "$windows" layout "$table" | awk -F '\t' '$1 == "total" { print $3 }')"
if ! od -An -v -tu1 "$out" | awk -f "$checker" -v names="$names_file" -v first="$first" -v end="$end" -v table_first="$table_first" -v table_end="$table_end" \
  -v pages="$pages" > /dev/null; then
  echo "link: $window does not fit its window $first..$end (table $table_first..$table_end) of $table" >&2
  rm -f "$out"
  exit 1
fi
if [ "$window" != core ] && [ -n "${NM:-}" ] && [ -n "${UNEXPORTED:-}" ]; then
  if [ ! -r "$UNEXPORTED" ] || [ -d "$UNEXPORTED" ]; then
    echo "link: cannot read $UNEXPORTED" >&2
    rm -f "$out"
    exit 1
  fi
  if ! left_out="$("$NM" "$out" | awk -F '\t' -v unexp="$UNEXPORTED" '
    BEGIN {
      while ((status = (getline line < unexp)) > 0) {
        sub(/\r$/, "", line)
        sub(/^[ \t]+/, "", line)
        if (line != "") {
          split(line, word, /[ \t]+/)
          listed[word[1]] = 1
        }
      }
      if (status < 0) {
        printf "link: cannot read %s\n", unexp > "/dev/stderr"
        exit 1
      }
      close(unexp)
    }
    { sub(/\r$/, "") }
    FNR == NR {
      if (NF == 2) long_of[$2] = $1
      next
    }
    {
      split($0, part, " ")
      if (part[1] == "U") {
        name = (part[2] in long_of) ? long_of[part[2]] : part[2]
        if (name in listed) print name
      }
    }' "$names_file" -)"; then
    rm -f "$out"
    exit 1
  fi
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
depth="$("$OBJDUMP" -d "$out" | awk -v imports="$imports" -f "$STACK")" || refuse "its stack cannot be read"
read -r peak deepest indirect <<< "$depth"
IFS=$'\t' read -r _ _ _ _ _ _ stack <<< "$(bash "$windows" layout "$table" | awk -F '\t' -v name="$window" '$1 == name')"
problem=""
[ "$peak" -le "$stack" ] || problem="its deepest stack, $peak bytes through $deepest, passes its stack_bytes $stack"
[ "$window" = core ] || [ "$indirect" = 0 ] || problem="it makes $indirect calls through the table, so its stack depth is unknown"
[ -z "$problem" ] || refuse "$problem"
