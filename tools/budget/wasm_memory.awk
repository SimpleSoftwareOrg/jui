# The bytes of a wasm module's linear memory (its first memory's minimum, in pages of 64 KiB), from the module's bytes as decimal numbers
# (od -An -v -tu1). Prints 0 when the module has no memory section.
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
{ for (field = 1; field <= NF; field++) bytes[count++] = $field }
END {
  at = 8
  while (at < count) {
    id = bytes[at++]
    size = leb()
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
