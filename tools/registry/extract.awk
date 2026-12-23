# tools/registry/extract.awk: reads one source file (kind: records, sdk, invariants, icons_h, icons_c, icons_tsv) and writes
# normalized tab-separated registry rows: GROUP  KIND  NAME  VALUE  SOURCE:LINE.
# KIND is item (regular ID/enum), meta (bitfield shift/mask constant), or count (trailing count sentinel candidate).
function fail(what) {
  printf "registry: %s:%d: %s\n", src, FNR, what > "/dev/stderr"
  failed = 1
}
function trim(text) {
  gsub(/^[[:space:]]+|[[:space:]]+$/, "", text)
  return text
}
function parse_int(text,   val, i, ch, pos) {
  text = trim(text)
  if (text ~ /^[0-9]+$/) return text + 0
  if (text ~ /^0[xX][0-9a-fA-F]+$/) {
    val = 0
    text = tolower(substr(text, 3))
    for (i = 1; i <= length(text); i++) {
      ch = substr(text, i, 1)
      pos = index("0123456789abcdef", ch) - 1
      val = val * 16 + pos
    }
    return val
  }
  return -1
}
function kind_of_sdk(name) {
  if (name == "count") return "count"
  if (name == "shift" || name ~ /_(shift|mask)$/) return "meta"
  return "item"
}
function emit(group, kind, name, value) {
  printf "%s\t%s\t%s\t%d\t%s:%d\n", group, kind, name, value, src, FNR
}
function parse_enum_entries(body,   parts, n, i, entry, eq, name, raw, val) {
  n = split(body, parts, ",")
  for (i = 1; i <= n; i++) {
    entry = trim(parts[i])
    if (entry == "") continue
    eq = index(entry, "=")
    if (eq > 0) {
      name = trim(substr(entry, 1, eq - 1))
      raw = trim(substr(entry, eq + 1))
      val = parse_int(raw)
      if (val < 0) {
        fail("non-integer enum value for " name ": " raw)
        continue
      }
      next_val = val
    } else {
      name = entry
      val = next_val
    }
    if (name !~ /^[A-Za-z_][A-Za-z0-9_]*$/) {
      fail("invalid enum name: " name)
      continue
    }
    next_val = val + 1
    if (mode == "invariants") {
      if (name ~ /_(cap|count)$/) continue
      emit("invariants." enum_group, "item", name, val)
    } else if (mode == "icons_h") {
      if (name == "icons_count") {
        printf "meta\ticons_count\t%d\n", val
      } else if (name == "icons_first_codepoint") {
        printf "meta\ticons_first_codepoint\t%d\n", val
        emit("icons.first_codepoint", "item", name, val)
      } else {
        emit("icons.limits", "item", name, val)
      }
    }
  }
}
BEGIN {
  FS = "\t"
  in_enum = 0
  enum_group = "enum"
  next_val = 0
  icon_index = 0
  failed = 0
  if (first_cp == "") first_cp = 57344
}
mode == "records" {
  if ($0 ~ /^[[:space:]]*(#|$)/) next
  if ($1 == "enum" && NF >= 4) {
    val = parse_int($4)
    if (val < 0) { fail("non-integer value for " $2 "." $3 ": " $4); next }
    emit("records.enum." $2, "item", $3, val)
  } else if (($1 == "code" || $1 == "op" || $1 == "kind") && NF >= 3) {
    val = parse_int($3)
    if (val < 0) { fail("non-integer value for " $1 "." $2 ": " $3); next }
    emit("records." $1, "item", $2, val)
  }
  next
}
mode == "sdk" {
  if ($0 ~ /^[[:space:]]*(#|$)/) next
  if ($1 == "enum" && NF >= 4) {
    val = parse_int($4)
    if (val < 0) { fail("non-integer value for " $2 "." $3 ": " $4); next }
    emit("sdk." $2, kind_of_sdk($3), $3, val)
  }
  next
}
mode == "invariants" || mode == "icons_h" {
  line = $0
  if (!in_enum) {
    if (match(line, /^enum([[:space:]]+[A-Za-z_][A-Za-z0-9_]*)?[[:space:]]*\{/)) {
      header = substr(line, RSTART, RLENGTH)
      rest = substr(line, RSTART + RLENGTH)
      sub(/^enum[[:space:]]*/, "", header)
      sub(/[[:space:]]*\{$/, "", header)
      enum_group = (header == "") ? "enum" : header
      next_val = 0
      in_enum = 1
      line = rest
    } else {
      next
    }
  }
  close_pos = index(line, "}")
  if (close_pos > 0) {
    parse_enum_entries(substr(line, 1, close_pos - 1))
    in_enum = 0
  } else {
    parse_enum_entries(line)
  }
  next
}
mode == "icons_c" {
  if ($0 ~ /^[[:space:]]*\{"[^"]+",[[:space:]]*[0-9]+,[[:space:]]*\{0x[0-9a-fA-F]+,[[:space:]]*0x[0-9a-fA-F]+,[[:space:]]*0x[0-9a-fA-F]+\}\}/) {
    line = $0
    sub(/^[[:space:]]*\{"/, "", line)
    q = index(line, "\"")
    name = substr(line, 1, q - 1)
    b = substr(line, q + 1)
    sub(/^[^{]*\{/, "", b)
    sub(/\}.*$/, "", b)
    nbytes = split(b, bytes, ",")
    if (nbytes != 3) {
      fail("expected 3 UTF-8 bytes for icon " name)
      next
    }
    b1 = parse_int(bytes[1])
    b2 = parse_int(bytes[2])
    b3 = parse_int(bytes[3])
    if (b1 < 224 || b1 > 239 || b2 < 128 || b2 > 191 || b3 < 128 || b3 > 191) {
      fail("invalid 3-byte UTF-8 for icon " name)
    } else {
      cp = (b1 % 16) * 4096 + (b2 % 64) * 64 + (b3 % 64)
      if (cp != first_cp + icon_index) {
        fail(sprintf("icon %s at index %d encodes U+%04X, expected U+%04X", name, icon_index, cp, first_cp + icon_index))
      }
    }
    emit("icons", "item", name, icon_index)
    icon_index++
  }
  next
}
mode == "icons_tsv" {
  if (FNR == 1 || $0 ~ /^[[:space:]]*$/) next
  if (NF < 4) { fail("expected 4 columns in icons.tsv"); next }
  idx = parse_int($1)
  cp = parse_int("0x" $4)
  if (idx < 0) { fail("non-integer icon index: " $1); next }
  if (cp != first_cp + idx) {
    fail(sprintf("icon %s at index %d has codepoint %s, expected %04X", $2, idx, $4, first_cp + idx))
  }
  emit("icons.tsv", "item", $2, idx)
  next
}
END {
  if (mode == "icons_c" && expected_count != "" && icon_index != expected_count + 0) {
    printf "registry: %s: found %d icons, but icons_count is %d\n", src, icon_index, expected_count + 0 > "/dev/stderr"
    failed = 1
  }
  exit failed
}
