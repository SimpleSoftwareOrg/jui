# tools/packages/interface.awk: what a wasm module asks of the others and gives them, from its bytes as decimal numbers (od -An -v -tu1): a line
# `import MODULE NAME KIND TYPE` for each import and `export NAME KIND TYPE` for each export, in the module's order. TYPE is the signature of
# a function as the bytes of its parameters and results, and nothing for other kinds. link.sh holds the second pass to it: a module may be
# loaded beside others that had no such pass, or another version of it.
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
function read_name(   length_of, text, i) {
  length_of = leb()
  text = ""
  for (i = 0; i < length_of; i++) text = text sprintf("%c", bytes[at + i])
  at += length_of
  return text
}
function values(   length_of, text, i) {
  length_of = leb()
  text = ""
  for (i = 0; i < length_of; i++) text = text "," bytes[at++]
  return substr(text, 2)
}
function types(   count, i, parameters) {
  count = leb()
  for (i = 0; i < count; i++) {
    at++
    parameters = values()
    type[i] = "(" parameters ")(" values() ")"
  }
}
function limits() { if (bytes[at++] % 2 == 1) leb(); leb() }
function imports(   count, i, name, kind, signature) {
  count = leb()
  for (i = 0; i < count; i++) {
    name = read_name() " " read_name()
    kind = bytes[at++]
    signature = ""
    if (kind == 0) { signature = type[leb()]; signature_of[functions++] = signature }
    if (kind == 1) { at++; limits() }
    if (kind == 2) limits()
    if (kind == 3) at += 2
    print "import", name, kind, signature
  }
}
function defined(   count, i) {
  count = leb()
  for (i = 0; i < count; i++) signature_of[functions++] = type[leb()]
}
function exports(   count, i, name, kind, index_of) {
  count = leb()
  for (i = 0; i < count; i++) {
    name = read_name()
    kind = bytes[at++]
    index_of = leb()
    print "export", name, kind, (kind == 0 ? signature_of[index_of] : "")
  }
}
{ for (field = 1; field <= NF; field++) bytes[count++] = $field }
END {
  functions = 0
  at = 8
  while (at < count) {
    id = bytes[at++]
    size = leb()
    next_section = at + size
    if (id == 1) types()
    if (id == 2) imports()
    if (id == 3) defined()
    if (id == 7) exports()
    at = next_section
  }
}
