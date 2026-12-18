# tools/tokens/table.awk: the resolved slots of one theme mode (resolve.sh output) -> the initializer of one static const table, positional in the
# order of theme/slots.txt (the order of theme_slots.h). -v kind=palette: the colours, then the ratios, then the shadows; -v kind=metrics: the metrics.
# Colours are 0xRRGGBBAA, straight alpha; lengths and durations are whole pixels and milliseconds, ratios and opacities thousandths.
BEGIN { FS = "\t" }
$1 == "colour" { colours[++colour_count] = "0x" $3 "u" }
$1 == "ratio" { ratios[++ratio_count] = $3 }
$1 == "metric" { metrics[++metric_count] = $3 }
$1 == "shadow" {
  layers[$2] = layers[$2] "{ " $4 ", " $5 ", " $6 ", " $7 ", 0x" $8 "u }, "
  if (!($2 in shadow_seen)) { shadow_seen[$2] = 1; shadow_names[++shadow_count] = $2 }
}
function emit_list(list, count, per_line, indent,    position, line) {
  line = ""
  for (position = 1; position <= count; position++) {
    line = line (line == "" ? "" : " ") list[position] ","
    if (position % per_line == 0 || position == count) { print indent line; line = "" }
  }
}
END {
  if (kind == "palette") {
    print "        {"
    emit_list(colours, colour_count, 10, "            ")
    print "        },"
    print "        {"
    emit_list(ratios, ratio_count, 20, "            ")
    print "        },"
    print "        {"
    for (position = 1; position <= shadow_count; position++) {
      name = shadow_names[position]
      sub(/, $/, "", layers[name])
      print "            { { " layers[name] " } },"
    }
    print "        },"
  } else {
    emit_list(metrics, metric_count, 20, "        ")
  }
}
