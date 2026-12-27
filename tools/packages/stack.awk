# tools/packages/stack.awk: the deepest stack a wasm module's own code can use, from its disassembly (llvm-objdump -d). Variable:
# imports, the number of function imports (they come first in the function index space; an SDK call runs on the core's stack, not the
# module's). A function takes stack with `global.get 0; i32.const N; i32.sub` (global 0 is __stack_pointer), or the same said as
# `i32.const -N; i32.add`, as wasm-opt writes it where that is shorter. Its frame is the sum of all it takes: a function into which wasm-opt has
# put another one has the frames of both. Its depth is its frame plus the deepest of its direct callees. Prints `peak_bytes deepest_function indirect_calls`: a call_indirect has no
# known callee, so with indirect_calls above 0 the peak is that of the direct calls only. Exit 1 when a function reads or writes the stack
# pointer in a way that is not listed here (its frame would be unknown), and on a call cycle (the gate forbids recursion, so a cycle means the
# disassembly was misread).
function deepest(fn,   i, below, best) {
  if (fn in memo) return memo[fn]
  if (fn in visiting) { print "stack: a call cycle through " name[fn] > "/dev/stderr"; failed = 1; return 0 }
  visiting[fn] = 1
  best = 0
  for (i = 1; i <= calls[fn]; i++) {
    below = deepest(callee[fn, i])
    if (below > best) best = below
  }
  delete visiting[fn]
  memo[fn] = frame[fn] + best
  return memo[fn]
}
function unknown(what) {
  print "stack: " name[current] " " what " the stack pointer in a way that tools/packages/stack.awk does not know" > "/dev/stderr"
  failed = 1
}
/^[0-9a-f]+ <[^>]+>:$/ {
  if ($2 == "<CODE>:") next
  current = imports + defined++
  name[current] = substr($2, 2, length($2) - 3)
  frame[current] = 0
  calls[current] = 0
  step = ""
  next
}
defined == 0 { next }
{ before = step; step = "" }
/\tglobal\.get\t0$/ { step = "read"; next }
before == "read" && /\ti32\.const\t/ { size = $NF + 0; step = "take"; next }
before == "take" && (/\ti32\.sub/ && size >= 0 || /\ti32\.add/ && size < 0) { frame[current] += size < 0 ? -size : size; step = "taken"; next }
before == "read" || before == "take" { unknown("reads") }
before == "taken" && /\tlocal\.tee\t/ { step = "write"; next }
/\tlocal\.get\t/ { step = "own"; next }
before == "own" && /\ti32\.const\t/ { size = $NF + 0; step = "give"; next }
before == "give" && (/\ti32\.add/ && size >= 0 || /\ti32\.sub/ && size < 0) { step = "write"; next }
/\tglobal\.set\t0$/ { if (before != "write") unknown("writes"); next }
/\tcall_indirect/ { indirect++; next }
/\tcall\t[0-9]+/ {
  for (i = 1; i <= NF; i++) if ($i == "call") target = $(i + 1)
  if (target + 0 >= imports) callee[current, ++calls[current]] = target + 0
}
END {
  peak = 0
  top = "none"
  for (fn = imports; fn < imports + defined; fn++) {
    value = deepest(fn)
    if (value > peak) { peak = value; top = name[fn] }
  }
  print peak, top, indirect + 0
  exit failed
}
