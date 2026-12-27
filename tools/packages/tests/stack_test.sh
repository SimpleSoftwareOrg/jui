#!/usr/bin/env bash
# tools/packages/tests/stack_test.sh: stack.awk on short disassemblies, written as llvm-objdump -d writes them: each way a function takes stack is counted,
# all frames of one function are, and a way it does not know is an error, never a frame of 0. Exit 0: every case holds.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
failed=0
listing() { # listing NAME:INSTRUCTION;INSTRUCTION... ...: one function for each argument, a space in an instruction is its tab
  local entry at=1
  for entry in "$@"; do
    printf '\n%08x <%s>:\n' "$at" "${entry%%:*}"
    tr ';' '\n' <<< "${entry#*:}" | sed 's/ /\t/; s/^/      10: 41 00        \t/'
    at=$((at + 16))
  done
}
stack() { # stack NAME WANTED FUNCTION...: WANTED is what it prints, or "error WORDS"
  local name="$1" wanted="$2" got code=0
  shift 2
  got="$(listing "$@" | awk -v imports=2 -f "$here/../stack.awk" 2>&1)" || code=$?
  if [[ "$wanted" == error* ]]; then [ "$code" = 1 ] && [[ "$got" == *"${wanted#error }"* ]] || code=2; else [ "$code" = 0 ] && [ "$got" = "$wanted" ] || code=2; fi
  if [ "$code" != 2 ]; then echo "ok   $name"; else echo "FAIL $name: $got, not $wanted"; failed=1; fi
}
take='global.get 0;i32.const 32;i32.sub;local.tee 1;global.set 0' give='local.get 1;i32.const 32;i32.add;global.set 0'
take_added='global.get 0;i32.const -64;i32.add;local.tee 2;global.set 0' give_added='local.get 2;i32.const -64;i32.sub;global.set 0'
stack "no frame" "0 none 0" "plain:local.get 0;end"
stack "a frame as clang writes it" "32 sub 0" "sub:$take;$give;end"
stack "a frame as wasm-opt writes it" "64 add 0" "add:$take_added;$give_added;end"
stack "two frames in one function" "96 both 0" "both:$take;$take_added;$give_added;$give;end"
stack "a leaf that leaves the pointer alone" "32 leaf 0" "leaf:global.get 0;i32.const 32;i32.sub;local.set 1;end"
stack "a leaf in the other form" "48 leaf 0" "leaf:global.get 0;i32.const -48;i32.add;local.tee 1;i32.const 7;end"
stack "a frame and the deepest callee" "96 top 1" "top:$take;call 0;call 3;call_indirect 0 (type 1);$give;end" "low:$take_added;$give_added;end"
stack "a frame of unknown size" "error odd reads the stack pointer" "odd:global.get 0;local.get 3;i32.sub;local.tee 1;global.set 0;end"
stack "the pointer read alone" "error odd reads the stack pointer" "odd:global.get 0;local.set 3;end"
stack "a frame that points up" "error odd reads the stack pointer" "odd:global.get 0;i32.const 16;i32.add;local.tee 1;global.set 0;end"
stack "a pointer lowered from a local" "error odd writes the stack pointer" "odd:$take;local.get 1;i32.const 64;i32.sub;global.set 0;end"
stack "a pointer set from a local" "error odd writes the stack pointer" "odd:$take;local.get 5;global.set 0;end"
stack "a call cycle" "error a call cycle through" "one:call 3;end" "two:call 2;end"
exit "$failed"
