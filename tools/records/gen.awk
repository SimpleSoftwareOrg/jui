# tools/records/gen.awk: reads records/records.tsv and writes three files (variables): body, the generated part of records.h; layouts,
# records/src/layouts.c without its hash; canon, the canonical layout text whose sha256 is the layout hash. Fails (exit 1) on any row that
# is malformed, a name or value used twice, a field that is not naturally aligned, or a cap that a field names but the table lacks.
function fail(what) { printf "gen: records.tsv:%d: %s\n", FNR, what > "/dev/stderr"; failed = 1; exit 1 }
function word(text) { if (text !~ /^[a-z][a-z0-9_]*$/) fail("not a name of [a-z0-9_]: " text) }
function member(text) { word(text); if (length(text) < 3) fail("a field name needs three characters or more: " text) }
function number(text) { if (text !~ /^[0-9]+$/) fail("not a number: " text) }
function camel(text,   parts, count, i, out) {
  count = split(text, parts, "_")
  out = ""
  for (i = 1; i <= count; i++) out = out toupper(substr(parts[i], 1, 1)) substr(parts[i], 2)
  return out
}
function unique(space, name) { if ((space, name) in seen) fail("used twice: " space " " name); seen[space, name] = 1 }
function width(type) {
  if (type ~ /^(u32|i32)$/ || type ~ /^(index|option):/) return 4
  if (type ~ /^(u64|i64|f64)$/) return 8
  if (type == "span") return 8
  fail("unknown field type: " type)
}
function align(type) { return type == "span" ? 4 : width(type) }
function ctype(type) {
  if (type == "i32") return "int32_t"
  if (type == "u64") return "uint64_t"
  if (type == "i64") return "int64_t"
  if (type == "f64") return "double"
  if (type == "span") return "RecordsSpan"
  return "uint32_t"
}
function cap_of(type,   name) {
  name = substr(type, index(type, ":") + 1)
  if (!(name in caps)) fail("no cap " name)
  return name
}
BEGIN { FS = "\t"; kinds = 0; fields = 0; groups = 0 }
/^#/ || /^[ \t]*$/ { next }
$1 == "format" { if (NF != 2) fail("format VERSION"); number($2); format = $2; next }
$1 == "cap" {
  if (NF != 3) fail("cap NAME VALUE")
  word($2); number($3); unique("cap", $2)
  caps[$2] = $3; cap_order[++cap_count] = $2
  next
}
$1 == "enum" {
  if (NF != 4) fail("enum GROUP NAME VALUE")
  word($2); word($3); number($4); unique("enum " $2, $3)
  if (!($2 in group_seen)) { group_seen[$2] = 1; group_order[++groups] = $2 }
  enum_count[$2]++; enum_name[$2, enum_count[$2]] = $3; enum_value[$2, enum_count[$2]] = $4
  next
}
$1 == "code" {
  if (NF != 3) fail("code NAME VALUE")
  word($2); number($3); unique("code", $2); unique("code value", $3)
  if ($3 != ++code_count) fail("codes must be numbered 1, 2, ...")
  code_name[code_count] = $2
  next
}
$1 == "op" {
  if (NF != 6) fail("op NAME VALUE POPS PUSHES OPERAND")
  if ($2 !~ /^[a-z][a-z0-9_]*$/) fail("not an op name: " $2)
  number($3); number($5); unique("op", $2)
  if ($3 != ++op_count) fail("ops must be numbered 1, 2, ...")
  if ($4 !~ /^([0-9]+|count|pairs)$/) fail("POPS is a number, count or pairs: " $4)
  if ($6 !~ /^(none|text|number|component|function)$/) fail("unknown operand: " $6)
  op_name[op_count] = $2; op_pops[op_count] = $4; op_pushes[op_count] = $5; op_operand[op_count] = $6
  next
}
$1 == "kind" {
  if (NF != 4) fail("kind NAME VALUE DIRECTION")
  word($2); number($3); unique("kind", $2)
  if ($3 != ++kinds) fail("kinds must be numbered 1, 2, ...")
  if ($4 !~ /^(any|protocol|render|platform)$/) fail("unknown direction: " $4)
  kind_name[kinds] = $2; kind_direction[kinds] = $4; kind_of[$2] = kinds; kind_size[kinds] = 16
  next
}
$1 == "field" {
  if (NF != 4) fail("field KIND TYPE NAME")
  if (!($2 in kind_of)) fail("field of an unknown kind: " $2)
  if (kind_of[$2] != kinds) fail("fields of a kind must follow its kind row")
  member($4); unique("field " $2, $4)
  if (kind_size[kinds] % align($3) != 0) fail("field " $4 " of " $2 " at offset " kind_size[kinds] " is not aligned to " align($3))
  if ($3 ~ /^(index|option):/) cap_of($3)
  fields++
  field_kind[fields] = kinds; field_type[fields] = $3; field_name[fields] = $4; field_offset[fields] = kind_size[kinds]
  kind_size[kinds] += width($3)
  next
}
{ fail("unknown row: " $1) }
function canon(   i) {
  print "format " format > canon_file
  for (i = 1; i <= cap_count; i++) print "cap " cap_order[i] " " caps[cap_order[i]] > canon_file
  for (i = 1; i <= op_count; i++) print "op " op_name[i] " " i " " op_pops[i] " " op_pushes[i] " " op_operand[i] > canon_file
  for (i = 1; i <= code_count; i++) print "code " code_name[i] " " i > canon_file
  for (i = 1; i <= groups; i++) canon_group(group_order[i])
  for (i = 1; i <= kinds; i++) print "kind " kind_name[i] " " i " " kind_direction[i] " " padded(i) > canon_file
  for (i = 1; i <= fields; i++) print "field " kind_name[field_kind[i]] " " field_type[i] " " field_name[i] " " field_offset[i] > canon_file
}
function canon_group(group,   i) {
  for (i = 1; i <= enum_count[group]; i++) print "enum " group " " enum_name[group, i] " " enum_value[group, i] > canon_file
}
function padded(kind) { return int((kind_size[kind] + 7) / 8) * 8 }
function body_enums(   i, j, group) {
  printf "enum {\n    records_format = %d,\n    records_header_bytes = 16,\n    records_align = 8,\n", format > body_file
  for (i = 1; i <= cap_count; i++) printf "    records_cap_%s = %d,\n", cap_order[i], caps[cap_order[i]] > body_file
  for (i = 1; i <= groups; i++) {
    group = group_order[i]
    for (j = 1; j <= enum_count[group]; j++) printf "    records_%s_%s = %d,\n", group, enum_name[group, j], enum_value[group, j] > body_file
  }
  for (i = 1; i <= code_count; i++) printf "    records_code_%s = %d,\n", code_name[i], i > body_file
  printf "    records_code_count = %d,\n", code_count + 1 > body_file
  for (i = 1; i <= op_count; i++) printf "    records_op_%s = %d,\n", op_name[i], i > body_file
  printf "    records_op_count = %d,\n", op_count + 1 > body_file
  for (i = 1; i <= kinds; i++) printf "    records_kind_%s = %d,\n", kind_name[i], i > body_file
  printf "    records_kind_count = %d\n};\n", kinds + 1 > body_file
}
function body_structs(   i, j) {
  for (i = 1; i <= kinds; i++) {
    printf "\ntypedef struct {\n    RecordsHeader header;\n" > body_file
    for (j = 1; j <= fields; j++) if (field_kind[j] == i) printf "    %s %s;\n", ctype(field_type[j]), field_name[j] > body_file
    if (kind_size[i] != padded(i)) printf "    uint32_t padding;\n" > body_file
    printf "} Records%s;\n", camel(kind_name[i]) > body_file
  }
}
function layout_row(kind,   j, spans, indexes, caps_text, optional, count_spans, count_indexes, struct) {
  struct = "Records" camel(kind_name[kind])
  spans = ""; indexes = ""; caps_text = ""; optional = 0; count_spans = 0; count_indexes = 0
  for (j = 1; j <= fields; j++) {
    if (field_kind[j] != kind) continue
    if (field_type[j] == "span") { spans = spans sprintf("\n            offsetof(%s, %s),", struct, field_name[j]); count_spans++ }
    if (field_type[j] ~ /^(index|option):/) {
      if (field_type[j] ~ /^option:/) optional += 2 ^ count_indexes
      indexes = indexes sprintf("\n            offsetof(%s, %s),", struct, field_name[j])
      caps_text = caps_text sprintf(" records_cap_%s,", cap_of(field_type[j]))
      count_indexes++
    }
  }
  if (count_spans > caps["field"] || count_indexes > caps["field"]) fail("more than " caps["field"] " spans or indexes in " kind_name[kind])
  printf "    [records_kind_%s] = {\n        sizeof(%s), %d, %d, %d, %d,\n", kind_name[kind], struct, direction(kind), count_spans, count_indexes, optional > layouts_file
  printf "        {%s},\n        {%s},\n        {%s},\n    },\n", list(spans), list(indexes), list(caps_text) > layouts_file
}
function list(text) {
  if (text == "") return "0"
  sub(/,$/, "", text)
  if (text ~ /^\n/) return text "\n        "
  sub(/^ /, "", text)
  return text
}
function direction(kind) {
  if (kind_direction[kind] == "protocol") return 1
  if (kind_direction[kind] == "render") return 2
  if (kind_direction[kind] == "platform") return 3
  return 0
}
function operand(text) {
  if (text == "text") return 1
  if (text == "number") return 2
  if (text == "component") return 3
  if (text == "function") return 4
  return 0
}
function layouts(   i, pops) {
  printf "#include <stddef.h>\n\n#include \"records/records.h\"\n\nconst uint64_t records_layout_hash = @HASH@;\n\n" > layouts_file
  for (i = 1; i <= kinds; i++) printf "_Static_assert(sizeof(Records%s) == %d, \"records.tsv: %s\");\n", camel(kind_name[i]), padded(i), kind_name[i] > layouts_file
  printf "\nconst RecordsLayout records_layouts[records_kind_count] = {\n" > layouts_file
  for (i = 1; i <= kinds; i++) layout_row(i)
  printf "};\n\nconst RecordsOpShape records_op_shapes[records_op_count] = {\n" > layouts_file
  for (i = 1; i <= op_count; i++) {
    pops = op_pops[i] == "count" ? "records_pops_count, 0" : op_pops[i] == "pairs" ? "records_pops_pairs, 0" : "records_pops_fixed, " op_pops[i]
    printf "    [records_op_%s] = {%s, %d, %d},\n", op_name[i], pops, op_pushes[i], operand(op_operand[i]) > layouts_file
  }
  printf "};\n\nconst char *const records_code_names[records_code_count] = {\n" > layouts_file
  for (i = 1; i <= code_count; i++) printf "    [records_code_%s] = \"%s\",\n", code_name[i], toupper(code_name[i]) > layouts_file
  printf "};\n" > layouts_file
}
function js_object(name, text) { sub(/, $/, "", text); printf "export const %s = { %s };\n", name, text > js_file }
function js_fields(kind,   j, text) {
  text = ""
  for (j = 1; j <= fields; j++) if (field_kind[j] == kind) text = text sprintf("%s: [%d, '%s'], ", field_name[j], field_offset[j], js_type(field_type[j]))
  sub(/, $/, "", text)
  return text
}
function js_type(type) { return type ~ /^(index|option):/ ? "u32" : type }
function javascript(   i, j, text, group) {
  printf "export const layoutVersion = %d;\nexport const layoutHash = @HASH@n;\nexport const headerBytes = 16;\nexport const alignment = 8;\n", format > js_file
  printf "export const none = 0xffffffff;\n" > js_file
  text = ""; for (i = 1; i <= cap_count; i++) text = text cap_order[i] ": " caps[cap_order[i]] ", "
  js_object("caps", text)
  for (i = 1; i <= groups; i++) {
    group = group_order[i]; text = ""
    for (j = 1; j <= enum_count[group]; j++) text = text enum_name[group, j] ": " enum_value[group, j] ", "
    js_object("enum_" group, text)
  }
  text = ""; for (i = 1; i <= code_count; i++) text = text code_name[i] ": " i ", "
  js_object("code", text)
  text = ""; for (i = 1; i <= op_count; i++) text = text op_name[i] ": " i ", "
  js_object("op", text)
  text = ""; for (i = 1; i <= kinds; i++) text = text kind_name[i] ": " i ", "
  js_object("kind", text)
  text = ""; for (i = 1; i <= kinds; i++) text = text kind_name[i] ": " padded(i) ", "
  js_object("sizes", text)
  printf "export const fields = {\n" > js_file
  for (i = 1; i <= kinds; i++) printf "  %s: { %s },\n", kind_name[i], js_fields(i) > js_file
  printf "};\n" > js_file
}
END {
  if (failed) exit 1
  if (format == "" || kinds == 0 || !("field" in caps)) { printf "gen: records.tsv needs a format, the cap field and a kind\n" > "/dev/stderr"; exit 1 }
  canon(); body_enums(); body_structs(); layouts(); javascript()
}
