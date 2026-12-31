#!/usr/bin/env bash
# tools/fonts/tests/breaks_test.sh: tools/fonts/breaks.sh writes text/breaks/src/table.c from the Unicode line break and grapheme
# property files, and with --check is green while it matches and red on a difference or on a class it has no rule for.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
program="$here/../breaks.sh"
root="$(cd "$here/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failures=0
fault() { echo "breaks_test: $1" >&2; failures=$((failures + 1)); }

ucd="$work/ucd"
mkdir -p "$ucd"
awk '
  function hex_dec(text,    ch_index, char, place, value) {
    value = 0
    for (ch_index = 1; ch_index <= length(text); ch_index++) {
      char = toupper(substr(text, ch_index, 1))
      place = index("0123456789ABCDEF", char)
      if (place == 0) return -1
      value = value * 16 + place - 1
    }
    return value
  }
  BEGIN {
    line_name[0] = "AL"; line_name[1] = "BK"; line_name[2] = "CR"; line_name[3] = "LF"; line_name[4] = "NL"
    line_name[5] = "SP"; line_name[6] = "ZW"; line_name[7] = "ZWJ"; line_name[8] = "CM"; line_name[9] = "WJ"
    line_name[10] = "GL"; line_name[11] = "OP"; line_name[12] = "CL"; line_name[13] = "CP"; line_name[14] = "QU"
    line_name[15] = "EX"; line_name[16] = "IS"; line_name[17] = "SY"; line_name[18] = "NU"; line_name[19] = "PR"
    line_name[20] = "PO"; line_name[21] = "BA"; line_name[22] = "BB"; line_name[23] = "HY"; line_name[24] = "IN"
    line_name[25] = "B2"; line_name[26] = "NS"
    cluster_name[0] = "Other"; cluster_name[1] = "CR"; cluster_name[2] = "LF"; cluster_name[3] = "Control"; cluster_name[4] = "Extend"
    n = 0
  }
  /breaks_ranges\[\] = / { in_ranges = 1; next }
  in_ranges && /^};$/ { in_ranges = 0; next }
  in_ranges && /0x[0-9A-F]+u,/ {
    match($0, /0x[0-9A-F]+/)
    packed = hex_dec(substr($0, RSTART + 2, RLENGTH - 2))
    first[n] = packed % 2097152
    line_of[n] = int(packed / 2097152) % 32
    cluster_of[n] = int(packed / 67108864)
    n++
  }
  END {
    for (place = 0; place < n - 1; place++) {
      low = first[place]
      high = first[place + 1] - 1
      if (line_of[place] != 0) printf "%04X..%04X;%s\n", low, high, line_name[line_of[place]] > "'"$ucd"'/LineBreak.txt"
      if (cluster_of[place] != 0) printf "%04X..%04X;%s\n", low, high, cluster_name[cluster_of[place]] > "'"$ucd"'/GraphemeBreakProperty.txt"
    }
  }
' "$root/text/breaks/src/table.c"
# The real file of the grapheme classes is grouped by class, not sorted by codepoint, and has comments.
sort -t ';' -k 2,2 -s "$ucd/GraphemeBreakProperty.txt" | sed 's/;/    ; /; s/$/ # a comment/' > "$work/grouped"
mv "$work/grouped" "$ucd/GraphemeBreakProperty.txt"

mkdir -p "$work/root/tools/fonts/chunks"
cp "$root/tools/fonts/chunks/faces.tsv" "$work/root/tools/fonts/chunks/faces.tsv"
"$program" "$ucd" "$work/root"
cmp -s "$work/root/text/breaks/src/table.c" "$root/text/breaks/src/table.c" || fault "breaks.sh does not reproduce the committed table.c"

if "$program" "$ucd" "$work/root" --check > "$work/out" 2>&1; then
  grep -q "^breaks: up to date$" "$work/out" || fault "--check does not say up to date"
else
  fault "--check on the fresh table is red"
fi
printf 'x\n' >> "$work/root/text/breaks/src/table.c"
if "$program" "$ucd" "$work/root" --check > "$work/out" 2>&1; then
  fault "--check missed a difference"
elif ! grep -q "differs" "$work/out"; then
  fault "--check on a difference does not say it differs"
fi

printf '0041;FOO\n' > "$ucd/LineBreak.txt"
printf '000D;CR\n' > "$ucd/GraphemeBreakProperty.txt"
mkdir -p "$work/bad/tools/fonts/chunks"
printf 'chunk\tfamily\tweight\tscript\tcodepoints\tglyphs\tbytes\tbrotli_bytes\tsha256\tlicence\none.ttf\tone\tregular\tlatin\tU+0041\t1\t1\t1\t0\t-\n' \
  > "$work/bad/tools/fonts/chunks/faces.tsv"
if "$program" "$ucd" "$work/bad" > "$work/out" 2>&1; then
  fault "a line break class with no rule wrote a table"
elif ! grep -q "line break class FOO has no rule here" "$work/out"; then
  fault "a line break class with no rule has no clear word"
fi

rm "$ucd/GraphemeBreakProperty.txt"
printf '0041;AL\n' > "$ucd/LineBreak.txt"
for broken in missing empty no_class; do
  [ "$broken" = missing ] || : > "$ucd/GraphemeBreakProperty.txt"
  [ "$broken" != no_class ] || printf '0041\n' > "$ucd/GraphemeBreakProperty.txt"
  if "$program" "$ucd" "$work/bad" > "$work/out" 2>&1; then
    fault "$broken grapheme data wrote a table"
  elif ! grep -q "GraphemeBreakProperty.txt" "$work/out"; then
    fault "$broken grapheme data has no clear word"
  fi
done

[ "$failures" = 0 ] && echo "breaks_test: all hold"
exit "$failures"
