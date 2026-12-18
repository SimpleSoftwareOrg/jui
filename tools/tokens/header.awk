# tools/tokens/header.awk: theme/slots.txt -> theme/theme_slots.h (one enum per slot kind, in the order of the file).
BEGIN {
  print "#ifndef JUI_THEME_THEME_SLOTS_H"
  print "#define JUI_THEME_THEME_SLOTS_H"
  print ""
  kinds["colour"] = "COLOUR"; kinds["metric"] = "METRIC"; kinds["shadow"] = "SHADOW"
  order[1] = "colour"; order[2] = "metric"; order[3] = "shadow"
}
{ names[$1, ++count[$1]] = slotname($1, $2) }
END {
  for (position = 1; position <= 3; position++) {
    kind = order[position]
    print "enum {"
    for (index_ = 1; index_ <= count[kind]; index_++) {
      key = kind SUBSEP names[kind, index_]
      if (key in seen) { print "header.awk: duplicate " names[kind, index_] > "/dev/stderr"; exit 2 }
      seen[key] = 1
      print "    JUI_THEME_" kinds[kind] "_" names[kind, index_] (index_ == 1 ? " = 0" : "") ","
    }
    print "    JUI_THEME_" kinds[kind] "_COUNT"
    print "};"
    print ""
  }
  print "#endif"
}
