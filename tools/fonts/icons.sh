#!/usr/bin/env sh
# tools/fonts/icons.sh ROOT [--check]: writes icons/src/names.c from tools/fonts/chunks/icons.tsv and checks icons/icons.h against it.
set -eu
export LC_ALL=C

[ $# -ge 1 ] && [ $# -le 2 ] || { echo "usage: icons.sh ROOT [--check]" >&2; exit 2; }
root="$1"
check=0
if [ $# -eq 2 ]; then
  [ "$2" = "--check" ] || { echo "usage: icons.sh ROOT [--check]" >&2; exit 2; }
  check=1
fi

tsv="$root/tools/fonts/chunks/icons.tsv"
header="$root/icons/icons.h"
target="$root/icons/src/names.c"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

awk -F '\t' -v header_file="$header" '
function hex_val(text,    idx, ch, pos, val) {
  val = 0
  for (idx = 1; idx <= length(text); idx++) {
    ch = toupper(substr(text, idx, 1))
    pos = index("0123456789ABCDEF", ch)
    if (pos == 0) return -1
    val = val * 16 + pos - 1
  }
  return val
}
function utf8_bytes(cp,    b1, b2, b3, b4) {
  if (cp < 128) return sprintf("0x%02X", cp)
  if (cp < 2048) {
    b1 = 192 + int(cp / 64)
    b2 = 128 + (cp % 64)
    return sprintf("0x%02X, 0x%02X", b1, b2)
  }
  if (cp < 65536) {
    b1 = 224 + int(cp / 4096)
    b2 = 128 + (int(cp / 64) % 64)
    b3 = 128 + (cp % 64)
    return sprintf("0x%02X, 0x%02X, 0x%02X", b1, b2, b3)
  }
  b1 = 240 + int(cp / 262144)
  b2 = 128 + (int(cp / 4096) % 64)
  b3 = 128 + (int(cp / 64) % 64)
  b4 = 128 + (cp % 64)
  return sprintf("0x%02X, 0x%02X, 0x%02X, 0x%02X", b1, b2, b3, b4)
}
BEGIN {
  count = -1; first = -1; fallback = -1
  while ((getline line < header_file) > 0) {
    if (match(line, /icons_count = [0-9]+/)) {
      count = substr(line, RSTART + 14, RLENGTH - 14) + 0
    }
    if (match(line, /icons_first_codepoint = 0x[0-9A-F]+/)) {
      first = hex_val(substr(line, RSTART + 26, RLENGTH - 26))
    }
    if (match(line, /icons_fallback = [0-9]+/)) {
      fallback = substr(line, RSTART + 17, RLENGTH - 17) + 0
    }
  }
  close(header_file)
  rows = 0
}
NR > 1 {
  sub(/\r$/, "")
  if (NF != 4 || $4 == "" || hex_val($4) < 0) { print "icons: row " NR " of icons.tsv has not four columns with a codepoint in hex"; broken = 1; exit 1 }
  names[rows] = $2
  codes[rows] = hex_val($4)
  rows++
}
END {
  if (broken) exit 1
  if (rows == 0 || count != rows || first != codes[0] || fallback < 0 || fallback >= rows || names[fallback] != "help") {
    print "icons: icons/icons.h does not match tools/fonts/chunks/icons.tsv (count, first codepoint or the help fallback)"
    exit 1
  }
  print "#include \"icons/src/internal.h\""
  print ""
  print "const struct icons_name icons_names[icons_count] = {"
  for (idx = 0; idx < rows; idx++) {
    printf "    {\"%s\", %d, {%s}},\n", names[idx], length(names[idx]), utf8_bytes(codes[idx])
  }
  print "};"
}
' "$tsv" > "$work/names.c" || { cat "$work/names.c"; exit 1; }

if [ "$check" -eq 1 ]; then
  if [ -f "$target" ] && cmp -s "$target" "$work/names.c"; then
    echo "icons: up to date"
    exit 0
  fi
  echo "icons: icons/src/names.c differs from tools/fonts/icons.sh"
  exit 1
fi

cat "$work/names.c" > "$target"
count="$(awk 'END { print NR - 1 }' "$tsv")"
echo "icons: $count names"
