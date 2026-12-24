# tools/tokens/ways.awk -v out=table|names|lines: theme/ways.tsv -> how far a way is after each picture. The table has one row per look and kind:
# the cubic Bezier of the line, read every 16.384 ms, as 1 to 255 of 256; what comes after the last number is the end. A look with springs gives its
# own samples the same way. `names`: theme/theme_ways.h; `lines`: the numbers of the lines themselves, for the C test that reckons them again.
BEGIN { FS = "\t"; step = 16.384; full = 256 }
function bezier(first, second, part) { return 3 * (1 - part) ^ 2 * part * first + 3 * (1 - part) * part ^ 2 * second + part ^ 3 }
function share(across,    low, high, middle, round) {
  low = 0; high = 1
  for (round = 0; round < 40; round++) {
    middle = (low + high) / 2
    if (bezier($4, $6, middle) < across) low = middle; else high = middle
  }
  return int(bezier($5, $7, low) * full + 0.5)
}
function samples(    text, count, value, before) {
  text = "1"; before = 1
  for (count = 1; count * step < $3; count++) {
    value = share(count * step / $3)
    if (value >= full) break
    if (value < before) value = before
    text = text ", " value; before = value
  }
  if (count > most) most = count
  return text
}
FNR == 1 { next }
{
  if (NF != 10) { print "ways.awk: line " FNR " has " NF " fields, 10 are needed" > "/dev/stderr"; failed = 1; exit 2 }
  if (!($2 in kinds)) { kinds[$2]; kind[++kind_count] = $2 }
  if (!($1 in looks)) { looks[$1]; look[++look_count] = $1 }
  if (($1, $2) in row) { print "ways.awk: " $1 " " $2 " stands twice" > "/dev/stderr"; failed = 1; exit 2 }
  row[$1, $2] = samples()
  line[++line_count] = sprintf("    { JUI_THEME_ID_%s, JUI_THEME_WAY_%s, %d, { %d, %d, %d, %d } },", toupper($1), toupper($2), $3, $4 * 1000, $5 * 1000, $6 * 1000, $7 * 1000)
}
END {
  if (failed) exit 2
  for (i = 1; i <= look_count; i++) for (k = 1; k <= kind_count; k++)
    if (!((look[i], kind[k]) in row)) { print "ways.awk: " look[i] " has no line for " kind[k] > "/dev/stderr"; exit 2 }
  if (out == "names") {
    print "#ifndef JUI_THEME_THEME_WAYS_H\n#define JUI_THEME_THEME_WAYS_H\n\n#include <stdint.h>\n\n#include \"theme/theme_axes.h\"\n\nenum {"
    for (k = 1; k <= kind_count; k++) print "    JUI_THEME_WAY_" toupper(kind[k]) (k == 1 ? " = 0" : "") ","
    print "    JUI_THEME_WAY_COUNT\n};\n\nenum { JUI_THEME_WAY_STEPS = " most " };\n"
    print "extern const uint8_t jui_theme_ways[JUI_THEME_ID_COUNT][JUI_THEME_WAY_COUNT][JUI_THEME_WAY_STEPS];\n\n#endif"
  } else if (out == "lines") {
    print "#ifndef JUI_THEME_TESTS_WAYS_LINES_H\n#define JUI_THEME_TESTS_WAYS_LINES_H\n\n#include \"theme/theme_ways.h\"\n"
    print "typedef struct {\n    uint32_t theme;\n    uint32_t kind;\n    uint32_t length;\n    uint32_t curve[4];\n} JuiThemeWayLine;\n"
    print "static const JuiThemeWayLine jui_theme_way_lines[] = {"
    for (i = 1; i <= line_count; i++) print line[i]
    print "};\n\n#endif"
  } else {
    print "#include \"theme/theme_ways.h\"\n\nconst uint8_t jui_theme_ways[JUI_THEME_ID_COUNT][JUI_THEME_WAY_COUNT][JUI_THEME_WAY_STEPS] = {"
    for (i = 1; i <= look_count; i++) {
      print "    [JUI_THEME_ID_" toupper(look[i]) "] = {"
      for (k = 1; k <= kind_count; k++) print "        [JUI_THEME_WAY_" toupper(kind[k]) "] = { " row[look[i], kind[k]] " },"
      print "    },"
    }
    print "};"
  }
}
