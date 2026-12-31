#!/usr/bin/env bash
# tools/fonts/breaks.sh UCD ROOT [--check]: writes or checks text/breaks/src/table.c, the UAX #14 line break and UAX #29
# grapheme classes of the codepoints the font chunks ship (tools/fonts/chunks/faces.tsv), and the pair table of the line break
# rules those classes reach, read from UCD/LineBreak.txt and UCD/GraphemeBreakProperty.txt. Exit 0: written or up to date;
# 1: a class without a rule here, or a difference; 2: usage.
set -euo pipefail
export LC_ALL=C

[ $# -ge 2 ] && [ $# -le 3 ] || { echo "usage: breaks.sh UCD ROOT [--check]" >&2; exit 2; }
ucd="$1"
root="$2"
check=""
[ "${3:-}" = "" ] || [ "${3:-}" = "--check" ] || { echo "usage: breaks.sh UCD ROOT [--check]" >&2; exit 2; }
[ "${3:-}" = "--check" ] && check=yes

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT

hex_dec='  function hex_dec(text,    ch_index, char, place, value) {
    value = 0
    for (ch_index = 1; ch_index <= length(text); ch_index++) {
      char = toupper(substr(text, ch_index, 1))
      place = index("0123456789ABCDEF", char)
      if (place == 0) return -1
      value = value * 16 + place - 1
    }
    return value
  }'

ranges() { # ranges FILE: a line "first last class" for each range of a Unicode data file, sorted by the first codepoint
  [ -s "$1" ] || { echo "breaks: no data in $1" >&2; return 1; }
  awk "$hex_dec"'
    { sub(/\r$/, ""); sub(/#.*/, ""); gsub(/[ \t]/, "") }
    $0 == "" { next }
    split($0, halves, ";") != 2 || halves[2] == "" { bad = 1 }
    {
      count = split(halves[1], pieces, /\.\./)
      first = hex_dec(pieces[1])
      last = hex_dec(pieces[count])
      if (pieces[1] == "" || count > 2 || first < 0 || last < first) bad = 1
      if (bad) { print "breaks: " FILENAME ":" FNR ": no range and class: " $0 > "/dev/stderr"; exit 1 }
      print first, last, halves[2]
    }
  ' "$1" | sort -n
}

awk -F '\t' "$hex_dec"'
  function emit_span(item,    first, last, low, high, point) {
    sub(/^U\+/, "", item)
    first = item
    last = ""
    if (index(item, "-") > 0) {
      split(item, pieces, "-")
      first = pieces[1]
      last = pieces[2]
    }
    low = hex_dec(first)
    high = (last == "" ? low : hex_dec(last))
    for (point = low; point <= high; point++) print point
  }
  BEGIN {
    control_n = split("U+0009-000D U+0085 U+00AD U+2028-2029 U+0300-036F U+200B-200D U+2060 U+20D0-20F0" \
      " U+FE00-FE0F U+FEFF U+1F3FB-1F3FF U+E0020-E007F U+E0100-E01EF", controls, " ")
    for (place = 1; place <= control_n; place++) emit_span(controls[place])
  }
  NR > 1 {
    split($5, spans, ",")
    for (place = 1; place <= length(spans); place++) emit_span(spans[place])
  }
' "$root/tools/fonts/chunks/faces.tsv" | sort -n -u > "$work/points"

ranges "$ucd/LineBreak.txt" > "$work/lines"
ranges "$ucd/GraphemeBreakProperty.txt" > "$work/clusters"

awk -v lb_file="$work/lines" -v gb_file="$work/clusters" '
  function in_list(word, list) {
    return index(" " list " ", " " word " ") > 0
  }
  function fail(message) {
    print message > "/dev/stderr"
    broken = 1
    exit 1
  }
  function line_class(value) {
    if (in_list(value, as_letter)) return "AL"
    if (!(value in line_place)) fail("breaks: line break class " value " has no rule here")
    return value
  }
  function cluster_class(value) {
    if (in_list(value, as_extend)) return "Extend"
    if (value in cluster_place) return value
    return "Other"
  }
  function read_ranges(file, start, end, kind,    line, parts, count) {
    count = 0
    while ((getline line < file) > 0) {
      split(line, parts, " ")
      start[count] = parts[1] + 0
      end[count] = parts[2] + 0
      kind[count] = parts[3]
      count++
    }
    close(file)
    return count
  }
  function add_row(first, line_of_row, cluster_of_row) {
    row_first[row_n] = first
    row_line[row_n] = line_of_row
    row_cluster[row_n] = cluster_of_row
    row_n++
  }
  function alphanumeric(before, after) {
    if (in_list(before after, alpha_pairs)) return 1
    if (before == "AL" && after == "AL") return 1
    if (before == "NU" && in_list(after, numeric_after)) return 1
    return 0
  }
  function action(before, after) {
    if (in_list(before, hard) || before == "ZW") return 2
    if (in_list(after, hard) || after == "ZW" || in_list(after, closing) || before == "OP" ||
        (before == "QU" && after == "OP") || (before == "B2" && after == "B2")) return 0
    if (before == "SP") return 2
    if (after == "GL") return (in_list(before, "BA HY") ? 2 : 1)
    if (in_list(before, "GL WJ BB QU ZWJ") || in_list(after, "BA HY IN NS QU")) return 1
    return (alphanumeric(before, after) ? 1 : 2)
  }
  function hex_byte(value,    digits, out) {
    digits = "0123456789abcdef"
    out = substr(digits, int(value / 16) + 1, 1) substr(digits, value % 16 + 1, 1)
    return out
  }
  function pair_value(before,    text, byte, after, act_value) {
    text = ""
    byte = 0
    for (after = 0; after < line_count; after++) {
      act_value = action(line_name[before], line_name[after])
      byte += act_value * 4 ^ (after % 4)
      if (after % 4 == 3) {
        text = hex_byte(byte) text
        byte = 0
      }
    }
    if (line_count % 4 != 0) text = hex_byte(byte) text
    return text
  }
  BEGIN {
    as_letter = "AI XX SA ID EB EM CJ H2 H3 JL JV JT RI CB HL AK AP AS VF VI"
    as_extend = "ZWJ SpacingMark Prepend"
    hard = "BK CR LF NL"
    closing = "CL CP EX IS SY WJ"
    numeric_after = "NU SY IS CL CP PO PR"
    alpha_pairs = "ALNU NUAL PRAL POAL ALPR ALPO ISAL ALOP NUOP CPAL CPNU PRNU PONU OPNU HYNU PROP POOP ISNU SYNU"
    line_name[0] = "AL"; line_name[1] = "BK"; line_name[2] = "CR"; line_name[3] = "LF"; line_name[4] = "NL"
    line_name[5] = "SP"; line_name[6] = "ZW"; line_name[7] = "ZWJ"; line_name[8] = "CM"; line_name[9] = "WJ"
    line_name[10] = "GL"; line_name[11] = "OP"; line_name[12] = "CL"; line_name[13] = "CP"; line_name[14] = "QU"
    line_name[15] = "EX"; line_name[16] = "IS"; line_name[17] = "SY"; line_name[18] = "NU"; line_name[19] = "PR"
    line_name[20] = "PO"; line_name[21] = "BA"; line_name[22] = "BB"; line_name[23] = "HY"; line_name[24] = "IN"
    line_name[25] = "B2"; line_name[26] = "NS"
    line_count = 27
    for (place = 0; place < line_count; place++) line_place[line_name[place]] = place
    cluster_name[0] = "Other"; cluster_name[1] = "CR"; cluster_name[2] = "LF"; cluster_name[3] = "Control"; cluster_name[4] = "Extend"
    for (place = 0; place < 5; place++) cluster_place[cluster_name[place]] = place
    lb_n = read_ranges(lb_file, lb_start, lb_end, lb_kind)
    gb_n = read_ranges(gb_file, gb_start, gb_end, gb_kind)
    lb_cursor = 0
    gb_cursor = 0
    previous_point = 0
    previous_line = 0
    previous_cluster = 0
    has_previous = 0
    row_n = 0
    broken = 0
  }
  {
    point = $1 + 0
    while (lb_cursor < lb_n && lb_end[lb_cursor] < point) lb_cursor++
    if (lb_cursor < lb_n && lb_start[lb_cursor] <= point && point <= lb_end[lb_cursor]) lbv = lb_kind[lb_cursor]; else lbv = "XX"
    while (gb_cursor < gb_n && gb_end[gb_cursor] < point) gb_cursor++
    if (gb_cursor < gb_n && gb_start[gb_cursor] <= point && point <= gb_end[gb_cursor]) gbv = gb_kind[gb_cursor]; else gbv = "Other"
    lb = line_class(lbv)
    gb = cluster_class(gbv)
    line_of_point = line_place[lb]
    cluster_of_point = cluster_place[gb]
    if (has_previous && point != previous_point + 1 && !(previous_line == 0 && previous_cluster == 0)) {
      add_row(previous_point + 1, 0, 0)
    }
    if (row_n == 0 || row_line[row_n - 1] != line_of_point || row_cluster[row_n - 1] != cluster_of_point) {
      add_row(point, line_of_point, cluster_of_point)
    }
    previous_point = point
    previous_line = line_of_point
    previous_cluster = cluster_of_point
    has_previous = 1
  }
  END {
    if (broken) exit 1
    add_row(previous_point + 1, 0, 0)
    print "#include \"internal.h\""
    print ""
    print "const uint32_t breaks_ranges[] = {"
    for (place = 0; place < row_n; place++) {
      packed = row_first[place] + row_line[place] * 2097152 + row_cluster[place] * 67108864
      printf "    0x%08Xu,\n", packed
    }
    print "};"
    print ""
    print "const uint32_t breaks_range_count = " row_n ";"
    print ""
    print "const uint64_t breaks_pairs[breaks_line_count] = {"
    for (place = 0; place < line_count; place++) {
      printf "    0x%sULL,\n", pair_value(place)
    }
    print "};"
  }
' < "$work/points" > "$work/table"

if [ "$check" = yes ]; then
  target="$root/text/breaks/src/table.c"
  if [ -f "$target" ] && cmp -s "$work/table" "$target"; then
    echo "breaks: up to date"
    exit 0
  fi
  echo "breaks: text/breaks/src/table.c differs from tools/fonts/breaks.sh"
  exit 1
fi

mkdir -p "$root/text/breaks/src"
cat "$work/table" > "$root/text/breaks/src/table.c"
