#!/usr/bin/env bash
# tools/packages/tests/link_test.sh LLVM: link.sh with the pinned LLVM (LLVM is its tree, toolchains//:llvm) on six small packages:
# one that fits its window, one whose pool must be zero after every instantiation (zeroed.mjs, run by node), one whose static pool is
# larger than its window, one that calls a function the SDK does not export, one that calls an SDK function the web core leaves out, one whose stack frame is deeper than its window's
# stack_bytes. Only the first two may link, and the first holds no number padded to five bytes; then headroom.sh reports the first.
# Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
tools="$here/.."
llvm="$1/bin"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
check() { # check NAME CONDITION...
  local name="$1"
  shift
  if "$@"; then echo "ok   $name"; else echo "FAIL $name"; failed=1; fi
}
fails() { ! "$@"; }
printf 'name\tmemory_bytes\ttable_slots\tstack_bytes\ncore\t61440\t8\t1024\npackage\t4096\t4\t1024\n' > "$work/windows.tsv"
echo sdk_left_out > "$work/unexported.txt"
link() { # link NAME
  "$llvm/clang-19" --target=wasm32 -std=c17 -O2 -ffreestanding -nostdlib -c "$here/fixtures/$1.c" -o "$work/$1.o"
  OBJDUMP="$llvm/llvm-objdump" NM="$llvm/llvm-nm" STACK="$tools/stack.awk" UNEXPORTED="$work/unexported.txt" bash "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" \
    "$work/windows.tsv" package "$work/$1.wasm" \
    "$1_package" "$llvm/lld" -flavor wasm -- "$work/$1.o" 2> "$work/$1.err"
}
check "a package inside its window links" link fits
check "the package's data lies in its window" test "$(od -An -v -tu1 "$work/fits.wasm" | awk -f "$tools/window.awk" -v first=62464 \
  -v end=66560 -v table_first=9 -v table_end=13 -v pages=2 | cut -d ' ' -f 1)" = 62464
"$llvm/llvm-objdump" -d "$work/fits.wasm" > "$work/fits.txt"
check "the package calls and reads addresses" grep -Eq 'call|global.get' "$work/fits.txt"
check "no number in its code is padded to five bytes" fails grep -q ' 80 80 80 00' "$work/fits.txt"
check "a package with a pool links" link zeroed
check "the module does not carry its pool as zero bytes" test "$(wc -c < "$work/zeroed.wasm")" -lt 2048
check "the pool is zero after every instantiation, also in a used memory" node "$here/zeroed.mjs" "$work/zeroed.wasm" 62464 66560 2 13
check "a package larger than its window fails the link" fails link oversized
check "the failure names the overflow" grep -q 'past the window' "$work/oversized.err"
check "no module is left behind by a failed link" test ! -e "$work/oversized.wasm"
check "a call outside the SDK fails the link" fails link foreign
check "a call the web core leaves out fails the link" fails link unexported
check "the failure names the function and the line that brings it back" grep -q 'unexported.txt and add "sdk_left_out", to _exports' "$work/unexported.err"
check "it names no function that the core exports" fails grep -q sdk_token "$work/unexported.err"
check "a stack frame deeper than the window's stack fails the link" fails link deep
check "the failure names the deepest function" grep -q 'deep_package' "$work/deep.err"
cp "$work/fits.wasm" "$work/package.wasm"
check "the headroom report shows the package's window and the free pool" \
  bash -c '"$0" "$1" "$2" "$3" > "$4" && grep -qx "| package | 4096 | 0 | 1024 | 0 | 1024 | 3072 |" "$4" && grep -q "^| free pool | 982016 |" "$4"' \
  "$tools/headroom.sh" "$1" "$work/windows.tsv" "$work/package.wasm" "$work/headroom.md"
exit "$failed"
