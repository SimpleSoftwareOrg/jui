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
printf 'sdk_token\taa\nsdk_left_out\tab\n' > "$work/sdk_short.tsv"
printf 'sdk_token\taa\nsdk_left_out\taa\n' > "$work/dup_short.tsv"
cat > "$work/short.h" <<'EOF'
#include <stdint.h>
uint32_t sdk_token(uint32_t token) __asm__("aa");
uint32_t sdk_left_out(uint32_t value) __asm__("ab");
EOF
link() { # link NAME [USE_SHORT]
  local extra=()
  [ "${2:-yes}" = yes ] && extra=(-include "$work/short.h")
  "$llvm/clang-19" --target=wasm32 -std=c17 -O2 -ffreestanding -nostdlib "${extra[@]}" -c "$here/fixtures/$1.c" -o "$work/$1.o"
  NAMES="$work/sdk_short.tsv" OBJDUMP="$llvm/llvm-objdump" NM="$llvm/llvm-nm" STACK="$tools/stack.awk" UNEXPORTED="$work/unexported.txt" \
    bash "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" \
    "$work/windows.tsv" package "$work/$1.wasm" \
    "$1_package" "$llvm/lld" -flavor wasm -- "$work/$1.o" 2> "$work/$1.err"
}
check "a package importing the long SDK name fails the link" fails link fits no
check "a package inside its window links" link fits
check "the package's data lies in its window" test "$(od -An -v -tu1 "$work/fits.wasm" | awk -f "$tools/window.awk" -v names="$work/sdk_short.tsv" -v first=62464 \
  -v end=66560 -v table_first=9 -v table_end=13 -v pages=2 | cut -d ' ' -f 1)" = 62464
check "a duplicate short name fails window.awk" fails bash -c 'od -An -v -tu1 "$1" | awk -f "$2" -v names="$3" -v first=62464 -v end=66560 -v table_first=9 -v table_end=13 -v pages=2 > /dev/null 2>&1' _ "$work/fits.wasm" "$tools/window.awk" "$work/dup_short.tsv"
cat > "$work/unknown_short.c" <<'EOF'
#include <stdint.h>
uint32_t other_fn(uint32_t value) __asm__("zz");
uint32_t unknown_short_package(void) { return other_fn(1); }
EOF
"$llvm/clang-19" --target=wasm32 -std=c17 -O2 -ffreestanding -nostdlib -c "$work/unknown_short.c" -o "$work/unknown_short.o"
check "a package importing an unknown two-letter name fails the link" fails env NAMES="$work/sdk_short.tsv" \
  bash "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" package "$work/unknown_short.wasm" \
  unknown_short_package "$llvm/lld" -flavor wasm -- "$work/unknown_short.o"
cat > "$work/core_exp.c" <<'EOF'
#include <stdint.h>
uint32_t sdk_token(uint32_t token) __asm__("aa");
uint32_t sdk_token(uint32_t token) { return token + 7; }
uint32_t jui_web_start(void) { return sdk_token(1); }
EOF
"$llvm/clang-19" --target=wasm32 -std=c17 -O2 -ffreestanding -nostdlib -c "$work/core_exp.c" -o "$work/core_exp.o"
check "the core link translates SDK export names to short names" env NAMES="$work/sdk_short.tsv" \
  bash "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" core "$work/core_exp.wasm" \
  "sdk_token,jui_web_start" "$llvm/lld" -flavor wasm -- "$work/core_exp.o"
check "the core exports the short name and keeps jui_web names" bash -c '"$1" "$2" | grep -q " T aa$" && "$1" "$2" | grep -q " T jui_web_start$" && ! "$1" "$2" | grep -q "sdk_token"' _ "$llvm/llvm-nm" "$work/core_exp.wasm"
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
check "a missing unexported list fails the link" bash -c '! NAMES="$1" OBJDUMP="$2/llvm-objdump" NM="$2/llvm-nm" STACK="$3" UNEXPORTED="$4/missing.txt" bash "$5" "$6" "$7" "$8" package "$9" fits_package "$2/lld" -flavor wasm -- "$4/fits.o" 2> "$4/missing_unexp.err"' _ "$work/sdk_short.tsv" "$llvm" "$tools/stack.awk" "$work" "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" "$work/missing_unexp.wasm"
check "the missing unexported list failure says it cannot read the file" grep -q 'cannot read' "$work/missing_unexp.err"
check "no module is left behind when the unexported list is missing" test ! -e "$work/missing_unexp.wasm"
printf 'sdk_left_out   \n' > "$work/unexported_blank.txt"
check "a call listed with a blank behind it fails the link" bash -c '! NAMES="$1" OBJDUMP="$2/llvm-objdump" NM="$2/llvm-nm" STACK="$3" UNEXPORTED="$4/unexported_blank.txt" bash "$5" "$6" "$7" "$8" package "$9" unexported_package "$2/lld" -flavor wasm -- "$4/unexported.o" 2> "$4/unexported_blank.err"' _ "$work/sdk_short.tsv" "$llvm" "$tools/stack.awk" "$work" "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" "$work/unexported_blank.wasm"
check "the failure for a blank-suffixed entry names the function" grep -q 'sdk_left_out' "$work/unexported_blank.err"
check "no module is left behind for a blank-suffixed unexported entry" test ! -e "$work/unexported_blank.wasm"
printf 'sdk_left_out note\n' > "$work/unexported_words.txt"
check "a call listed with words behind it fails the link" bash -c '! NAMES="$1" OBJDUMP="$2/llvm-objdump" NM="$2/llvm-nm" STACK="$3" UNEXPORTED="$4/unexported_words.txt" bash "$5" "$6" "$7" "$8" package "$9" unexported_package "$2/lld" -flavor wasm -- "$4/unexported.o" 2> "$4/unexported_words.err"' _ "$work/sdk_short.tsv" "$llvm" "$tools/stack.awk" "$work" "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" "$work/unexported_words.wasm"
check "the failure for a word-suffixed entry names the function" grep -q 'sdk_left_out' "$work/unexported_words.err"
check "no module is left behind for a word-suffixed unexported entry" test ! -e "$work/unexported_words.wasm"
sed 's/$/\r/' "$work/sdk_short.tsv" > "$work/crlf_short.tsv"
check "a call the web core leaves out fails the link, also with CR LF ends in the list of short names" bash -c '! NAMES="$1" OBJDUMP="$2/llvm-objdump" NM="$2/llvm-nm" STACK="$3" UNEXPORTED="$4/unexported.txt" bash "$5" "$6" "$7" "$8" package "$9" unexported_package "$2/lld" -flavor wasm -- "$4/unexported.o" 2> "$4/crlf_short.err"' _ "$work/crlf_short.tsv" "$llvm" "$tools/stack.awk" "$work" "$tools/link.sh" "$tools/windows.sh" "$tools/window.awk" "$work/windows.tsv" "$work/crlf_short.wasm"
check "the failure with CR LF ends names the function by its long name" grep -q 'calls sdk_left_out, which' "$work/crlf_short.err"
check "no module is left behind with CR LF ends in the list of short names" test ! -e "$work/crlf_short.wasm"
check "a stack frame deeper than the window's stack fails the link" fails link deep
check "the failure names the deepest function" grep -q 'deep_package' "$work/deep.err"
check "mismatched core and package builds are refused without hiding the rest of the page" node "$here/mismatch.mjs" "$1" "$work"
cp "$work/fits.wasm" "$work/package.wasm"
check "the headroom report shows the package's window and the free pool" \
  bash -c '"$0" "$1" "$2" "$3" > "$4" && grep -qx "| package | 4096 | 0 | 1024 | 0 | 1024 | 3072 |" "$4" && grep -q "^| free pool | 982016 |" "$4"' \
  "$tools/headroom.sh" "$1" "$work/windows.tsv" "$work/package.wasm" "$work/headroom.md"
exit "$failed"
