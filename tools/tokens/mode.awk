# tools/tokens/mode.awk: the resolved slots of one theme mode (resolve.sh output) -> the C source of its static const table.
# -v theme=ant -v mode=light -v density=comfortable. Colours are 0xRRGGBBAA, straight alpha; lengths are whole pixels.
BEGIN { FS = "\t" }
$1 == "colour" { colours[++colour_count] = "        [JUI_THEME_COLOUR_" slotname("colour", $2) "] = 0x" $3 "u," }
$1 == "metric" { metrics[++metric_count] = "        [JUI_THEME_METRIC_" slotname("metric", $2) "] = " $3 "," }
$1 == "shadow" {
  layers[$2] = layers[$2] "{ " $4 ", " $5 ", " $6 ", " $7 ", 0x" $8 "u }, "
  if (!($2 in shadow_seen)) { shadow_seen[$2] = 1; shadow_names[++shadow_count] = $2 }
}
function emit_list(title, list, count,    position) {
  print "    ." title " = {"
  for (position = 1; position <= count; position++) print list[position]
  print "    },"
}
END {
  print "#include \"theme/theme.h\""
  print ""
  print "const jui_theme_mode jui_theme_" theme "_" mode "_" density " = {"
  print "    .theme = JUI_THEME_ID_" toupper(theme) ","
  print "    .mode = JUI_THEME_MODE_" toupper(mode) ","
  print "    .density = JUI_THEME_DENSITY_" toupper(density) ","
  emit_list("colour", colours, colour_count)
  emit_list("metric", metrics, metric_count)
  print "    .shadow = {"
  for (position = 1; position <= shadow_count; position++) {
    name = shadow_names[position]
    sub(/, $/, "", layers[name])
    print "        [JUI_THEME_SHADOW_" slotname("shadow", name) "] = { { " layers[name] " } },"
  }
  print "    },"
  print "};"
}
