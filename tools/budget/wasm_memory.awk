# The bytes of a wasm module's linear memory (its first memory's minimum, in pages of 64 KiB), from the module's bytes as decimal numbers
# (od -An -v -tu1), whether the module defines it (memory section) or imports it (a window module of tools/packages). Prints 0 when the
# module has neither.
function leb(   value, shift, byte) {
  value = 0
  shift = 1
  do {
    byte = bytes[at++]
    value += (byte % 128) * shift
    shift *= 128
  } while (byte >= 128)
  return value
}
function limits(   flags, low) {
  flags = bytes[at++]
  low = leb()
  if (flags % 2 == 1) leb()
  return low
}
function imported(   entries, kind) {
  entries = leb()
  while (entries-- > 0) {
    at += leb()
    at += leb()
    kind = bytes[at++]
    if (kind == 2) return limits() * 65536
    if (kind == 0) leb()
    if (kind == 1) { at++; limits() }
    if (kind == 3) at += 2
    if (kind == 4) { at++; leb() }
  }
  return -1
}
{ for (field = 1; field <= NF; field++) bytes[count++] = $field }
END {
  at = 8
  while (at < count) {
    id = bytes[at++]
    size = leb()
    if (id == 2) {
      end = at + size
      found = imported()
      if (found >= 0) { print found; exit }
      at = end
      continue
    }
    if (id == 5) {
      memories = leb()
      at++
      print (memories > 0 ? leb() * 65536 : 0)
      exit
    }
    at += size
  }
  print 0
}
