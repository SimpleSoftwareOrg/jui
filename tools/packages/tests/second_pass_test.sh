#!/usr/bin/env bash
# tools/packages/tests/second_pass_test.sh LLVM WASM_OPT: the second pass of link.sh, with the pinned LLVM (its tree, toolchains//:llvm) and the pinned
# wasm-opt (//tools/packages:wasm_opt). First every case of link_test.sh again with the pass, as the build links. Then a package that repeats itself comes
# out smaller, the same twice, with the imports and exports it had. Then programs that stand in for wasm-opt write a module that leaves
# its window or its stack, changes what it gives or asks for, or is larger, or they fail: every check must judge the file of after the pass. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tools="$here/.." llvm="$1/bin"
WASM_OPT="$(realpath "$2")" INTERFACE="$tools/interface.awk" OBJCOPY="$llvm/llvm-objcopy"
export WASM_OPT INTERFACE OBJCOPY
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
"$here/link_test.sh" "$1" || failed=1
check() { # check NAME CONDITION...
  local name="$1"
  shift
  if "$@"; then echo "ok   $name"; else echo "FAIL $name"; failed=1; fi
}
fails() { ! "$@"; }
asked=aa
printf 'sdk_token\t%s\n' "$asked" > "$work/sdk_short.tsv"
export NAMES="$work/sdk_short.tsv"
printf 'name\tmemory_bytes\ttable_slots\tstack_bytes\ncore\t61440\t8\t1024\npackage\t4096\t4\t1024\n' > "$work/windows.tsv"
compiled() { # compiled NAME SOURCE: the object of SOURCE, which may call sdk_token
  printf '#include <stdint.h>\nuint32_t sdk_token(uint32_t token) __asm__("%s");\n%s\n' "$asked" "$2" > "$work/$1.c"
  "$llvm/clang-19" --target=wasm32 -std=c17 -O2 -ffreestanding -nostdlib -c "$work/$1.c" -o "$work/$1.o"
}
link() { # link FOLDER: the package `twins` by link.sh, as FOLDER/twins.wasm (the name section holds the file's name)
  OBJDUMP="$llvm/llvm-objdump" NM="$llvm/llvm-nm" STACK="$tools/stack.awk" bash "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" package \
    "$work/$1/twins.wasm" twins_package "$llvm/lld" -flavor wasm -- "$work/twins.o" 2> "$work/err"
}
interface() { od -An -v -tu1 "$1" | awk -f "$tools/interface.awk"; }
size() { wc -c < "$1"; }

body='(uint32_t seed) { volatile uint32_t frame[16]; for (uint32_t at = 0; at < 16; at++) frame[at] = sdk_token(seed + at); return frame[seed % 16] * 3 + frame[(seed + 1) % 16]; }'
compiled twins "__attribute__((noinline)) static uint32_t one$body
__attribute__((noinline)) static uint32_t two$body
uint32_t twins_package(void) { return one(1) + two(2) + one(3) + two(4); }"
mkdir "$work/linked" "$work/passed" "$work/again"
WASM_OPT="" link linked
check "a package that repeats itself links" link passed
check "the pass makes it smaller" test "$(size "$work/passed/twins.wasm")" -lt "$(size "$work/linked/twins.wasm")"
check "its frame of 64 bytes is written as -64" grep -q 'i32.const.-64' <("$llvm/llvm-objdump" -d "$work/passed/twins.wasm")
check "and is still counted" test "$("$llvm/llvm-objdump" -d "$work/passed/twins.wasm" | awk -v imports=1 -f "$tools/stack.awk" | cut -d ' ' -f 1,3)" = "64 0"
link again
check "a second link writes the same bytes" cmp "$work/passed/twins.wasm" "$work/again/twins.wasm"
check "imports, exports and their types stay" test "$(interface "$work/passed/twins.wasm")" = "$(interface "$work/linked/twins.wasm")"
check "and are those of the source" test "$(interface "$work/passed/twins.wasm" | awk '$NF ~ /^\(/' | paste -sd ' ')" = "import env $asked 0 (127)(127) export twins_package 0 ()(127)"

written() { # written NAME EXPORT SOURCE: the module of SOURCE, linked without a check: what the program below writes
  local placement
  read -r -a placement <<< "$(bash "$tools/windows.sh" flags "$work/windows.tsv" package)"
  compiled "$1" "$3"
  "$llvm/lld" -flavor wasm --no-entry "${placement[@]}" --allow-undefined "--export=$2" --extra-features=bulk-memory --strip-debug -o "$work/$1.written" "$work/$1.o"
}
stands_in() { # stands_in COMMAND: links with a program in the place of wasm-opt that runs COMMAND; its last argument is the file to write
  printf '#!/usr/bin/env bash\nset -e\nwork="%s" out="${*: -1}"\n%s\n' "$work" "$1" > "$work/stand_in"
  chmod 755 "$work/stand_in"
  rm -f "$work/passed/twins.wasm"
  WASM_OPT="$work/stand_in" link passed
}
refused() { # refused WHAT WORDS COMMAND: the link fails, says WORDS and leaves no file
  check "refused after the pass: $1" fails stands_in "$3"
  check "  the failure says: $2" grep -qF -- "$2" "$work/err"
  check "  nothing is left behind" test -z "$(ls "$work/passed")"
}
written wide twins_package "static uint32_t pool[4096]; uint32_t twins_package(void) { uint32_t at = sdk_token(1) % 4096; pool[at]++; return pool[at]; }"
written low twins_package "uint32_t twins_package(void) { volatile uint8_t frame[2048]; frame[sdk_token(1) % 2048] = 1; return frame[3]; }"
written odd twins_package "uint32_t twins_package(void) { uint32_t size = sdk_token(1); volatile uint8_t frame[size]; frame[size / 2] = 1; return frame[size / 2] + sdk_token((uint32_t)&frame[0]); }"
written renamed other_package "uint32_t other_package(void) { return sdk_token(1); }"
written retyped twins_package "uint32_t twins_package(uint32_t value) { return sdk_token(value); }"
written asking twins_package "uint32_t sdk_other(void); uint32_t twins_package(void) { return sdk_token(sdk_other()); }"
refused "a module past its window" "past the window's end" 'cp "$work/wide.written" "$out"'
refused "a stack deeper than its window's" "passes its stack_bytes" 'cp "$work/low.written" "$out"'
refused "a stack that cannot be read" "its stack cannot be read" 'cp "$work/odd.written" "$out"'
refused "an export that is gone" "export twins_package" 'cp "$work/renamed.written" "$out"'
refused "an export of another type" "export twins_package 0 (127)(127)" 'cp "$work/retyped.written" "$out"'
refused "one more function asked for" "import env sdk_other" 'cp "$work/asking.written" "$out"'
refused "a wasm-opt that fails" "wasm-opt failed" 'exit 1'
check "a module that the pass makes larger links" stands_in "\"$WASM_OPT\" -g --flatten \"\$work/linked/twins.wasm\" -o \"\$out\""
check "  and stays as it was linked" cmp "$work/passed/twins.wasm" "$work/linked/twins.wasm"
exit "$failed"
