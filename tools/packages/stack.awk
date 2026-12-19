# tools/packages/stack.awk: the deepest stack a wasm module's own code can use, from its disassembly (llvm-objdump -d). Variable:
# imports, the number of function imports (they come first in the function index space; an SDK call runs on the core's stack, not the
# module's). A function's frame is the constant of its `global.get 0; i32.const N; i32.sub` prologue (global 0 is __stack_pointer); its
# depth is its frame plus the deepest of its direct callees. Prints `peak_bytes deepest_function indirect_calls`: a call_indirect has no
# known callee, so with indirect_calls above 0 the peak is that of the direct calls only. Exit 1 on a call cycle (the gate forbids
# recursion, so a cycle means the disassembly was misread).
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
/^[0-9a-f]+ <[^>]+>:$/ {
  if ($2 == "<CODE>:") next
  current = imports + defined++
  name[current] = substr($2, 2, length($2) - 3)
  frame[current] = 0
  calls[current] = 0
  step = 0
  next
}
defined == 0 { next }
/\tglobal\.get\t0$/ { step = 1; next }
step == 1 && /\ti32\.const\t/ { size = $NF; step = 2; next }
step == 2 && /\ti32\.sub/ { if (frame[current] == 0) frame[current] = size; step = 0; next }
/\tcall_indirect/ { indirect++; step = 0; next }
/\tcall\t[0-9]+/ {
  step = 0
  for (i = 1; i <= NF; i++) if ($i == "call") target = $(i + 1)
  if (target + 0 >= imports) callee[current, ++calls[current]] = target + 0
  next
}
{ step = 0 }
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
