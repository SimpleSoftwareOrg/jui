# contrast_probe.awk -v text=RATIO -v weak=RATIO -v border=RATIO: resolver output on stdin; every text and accent colour, composited over colorBgContainer,
# must reach `text` (the placeholder text colorTextPlaceholder `weak`, the border colorBorder `border`) as a WCAG contrast ratio.
# With -v chart=RATIO, the eight categorical chart colours chartCategory1..8 must reach `chart` (graphics, WCAG 1.4.11).
BEGIN { FS = "\t"; digits = "0123456789abcdef" }
function hexvalue(text,    result, position) {
  result = 0
  for (position = 1; position <= length(text); position++) result = result * 16 + index(digits, substr(text, position, 1)) - 1
  return result
}
function channel(value) { value = value / 255; return value <= 0.04045 ? value / 12.92 : ((value + 0.055) / 1.055) ^ 2.4 }
function luminance(red, green, blue) { return 0.2126 * channel(red) + 0.7152 * channel(green) + 0.0722 * channel(blue) }
function composite(name,    colour, alpha, position, part) {
  colour = value[name]; alpha = hexvalue(substr(colour, 7, 2)) / 255
  for (position = 1; position <= 3; position++) {
    part[position] = hexvalue(substr(colour, position * 2 - 1, 2)) * alpha + back[position] * (1 - alpha)
  }
  return luminance(part[1], part[2], part[3])
}
function ratio(name,    first, second) {
  first = composite(name); second = luminance(back[1], back[2], back[3])
  return (first > second ? first + 0.05 : second + 0.05) / (first > second ? second + 0.05 : first + 0.05)
}
function check(name, wanted,    got) {
  got = ratio(name)
  if (got < wanted) { printf "%s %.2f < %s\n", name, got, wanted; bad = 1 }
}
$1 == "colour" { value[$2] = $3 }
END {
  for (position = 1; position <= 3; position++) back[position] = hexvalue(substr(value["colorBgContainer"], position * 2 - 1, 2))
  n = split("colorText colorTextSecondary colorPrimary colorSuccess colorWarning colorError colorInfo colorLink colorTextButton", names, " ")
  for (i = 1; i <= n; i++) check(names[i], text)
  check("colorTextPlaceholder", weak)
  check("colorBorder", border)
  for (i = 1; chart > 0 && i <= 8; i++) check("chartCategory" i, chart)
  exit bad
}
