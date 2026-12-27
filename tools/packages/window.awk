# tools/packages/window.awk: whether a linked wasm module stays inside its window (tools/packages/windows.sh layout), from the module's
# bytes as decimal numbers (od -An -v -tu1). Variables: first, end (its memory window), table_first, table_end (its table window), pages
# (the memory every module imports), names (optional LONG\tSHORT map, default catalogs/sdk_short.tsv). Reads the imports (memory and table
# must be imported, the memory with `pages` as its minimum and maximum; every imported function must be an SDK function whose short name
# is listed in `names`), the first global (__stack_pointer: wasm-ld places the stack after the data, so its initial value is the top of the module),
# the data segments and the element segments. Prints `data_first data_end stack_top table_low table_high`, then exits 1 with a line per
# problem on stderr when anything lies outside the window.
function load_names(file,   line, count_fields, pair, found) {
  if (file == "") file = "catalogs/sdk_short.tsv"
  found = 0
  while ((getline line < file) > 0) {
    sub(/\r$/, "", line)
    if (line == "") continue
    count_fields = split(line, pair, "\t")
    if (count_fields != 2 || pair[2] !~ /^[a-z][a-z]$/) {
      problem("bad SDK short name row in " file ": " line)
      continue
    }
    if (pair[2] in allowed) {
      problem("duplicate SDK short name " pair[2] " in " file)
      continue
    }
    allowed[pair[2]] = pair[1]
    found++
  }
  close(file)
  if (found == 0) problem("cannot read SDK short names from " file)
}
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
function constant(   value) {
  if (bytes[at++] != 65) return -1
  value = leb()
  at++
  return value
}
function limits(   flags, low, high) {
  flags = bytes[at++]
  low = leb()
  high = flags % 2 == 1 ? leb() : -1
  return low " " high
}
function imports(   count, i, kind, pair, module, field) {
  count = leb()
  for (i = 0; i < count; i++) {
    module = read_name()
    field = read_name()
    kind = bytes[at++]
    if (kind == 0) leb()
    if (kind == 0 && (module != "env" || !(field in allowed))) problem("imports " module "." field ", which is not an SDK function")
    if (kind == 1) { at++; split(limits(), pair, " "); table_import = pair[1] }
    if (kind == 2) { split(limits(), pair, " "); memory_low = pair[1]; memory_high = pair[2] }
    if (kind == 3) at += 2
  }
}
function globals(   count) {
  count = leb()
  if (count > 0) {
    at += 2
    stack_top = constant()
  }
}
function segments(   count, i, flags, offset, size) {
  count = leb()
  for (i = 0; i < count; i++) {
    flags = leb()
    if (flags == 2) leb()
    offset = flags == 1 ? -1 : constant()
    size = leb()
    at += size
    if (offset < 0 || size == 0) continue
    if (data_first < 0 || offset < data_first) data_first = offset
    if (offset + size > data_end) data_end = offset + size
  }
}
function elements(   count, i, flags, offset, size, j) {
  count = leb()
  for (i = 0; i < count; i++) {
    flags = leb()
    offset = flags == 0 ? constant() : -1
    if (flags != 0) { problem("element segment kind " flags " is not an active function list"); return }
    size = leb()
    for (j = 0; j < size; j++) leb()
    if (size == 0) continue
    if (table_low < 0 || offset < table_low) table_low = offset
    if (offset + size > table_high) table_high = offset + size
  }
}
function problem(text) {
  print "window: " text > "/dev/stderr"
  failed = 1
}
{ for (field = 1; field <= NF; field++) bytes[count++] = $field }
END {
  load_names(names)
  data_first = -1
  data_end = 0
  stack_top = -1
  table_low = -1
  table_high = 0
  memory_low = -1
  table_import = -1
  at = 8
  while (at < count) {
    id = bytes[at++]
    size = leb()
    next_section = at + size
    if (id == 2) imports()
    if (id == 4) problem("the module defines its own table; it must import the shared one")
    if (id == 5) problem("the module defines its own memory; it must import the shared one")
    if (id == 6) globals()
    if (id == 9) elements()
    if (id == 11) segments()
    at = next_section
  }
  if (memory_low != pages || memory_high != pages) problem("the imported memory is " memory_low ".." memory_high " pages, not " pages)
  if (table_high > 0 && table_import < 0) problem("the module places functions in a table it does not import")
  if (stack_top < 0) problem("no __stack_pointer global")
  if (data_first >= 0 && data_first < first) problem("data starts at " data_first ", before the window's first byte " first)
  if (data_end > end) problem("data ends at " data_end ", past the window's end " end " by " data_end - end " bytes")
  if (stack_top > end) problem("the stack ends at " stack_top ", past the window's end " end " by " stack_top - end " bytes")
  if (stack_top >= 0 && stack_top < first) problem("the stack lies at " stack_top ", before the window's first byte " first)
  if (table_low >= 0 && table_low < table_first) problem("functions start at table slot " table_low ", before the window's " table_first)
  if (table_high > table_end) problem("functions end at table slot " table_high ", past the window's end " table_end)
  print (data_first < 0 ? first : data_first), data_end, stack_top, (table_low < 0 ? table_first : table_low), table_high
  exit failed
}
