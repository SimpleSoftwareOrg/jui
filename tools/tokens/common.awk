# tools/tokens/common.awk: what every theme algorithm of the theme compiler shares (tools/tokens/resolve.sh): number and colour helpers, the
# axes, the control size and spacing ladders, shadows, and the reading of the seed tokens and the writing of the slots.
# Input (stdin): one line per token, "path<TAB>color<TAB>r g b a" or "path<TAB>number<TAB>value". -v algorithm, -v density, -v axes
# ("scale=100,contrast=normal,motion=full"), -v slots=theme/slots.txt (the slots to print; -v dump=NAME prints the algorithm's own table NAME
# instead). A theme file defines resolve() and, from its BEGIN, may refuse what it cannot resolve through fail(). Output: "colour<TAB>name<TAB>RRGGBBAA",
# "metric<TAB>name<TAB>integer", "shadow<TAB>name<TAB>layer<TAB>x<TAB>y<TAB>blur<TAB>spread<TAB>RRGGBBAA".
BEGIN {
  FS = "\t"
  CONVFMT = "%.17g"
  OFMT = "%.17g"
  hexdigits = "0123456789abcdef"
  parse_axes()
}

function fail(message) {
  print "resolve: " message > "/dev/stderr"
  failed = 1
  exit 2
}

function parse_axes(    count, pairs, position, pair) {
  count = split(axes, pairs, ",")
  for (position = 1; position <= count; position++) {
    split(pairs[position], pair, "=")
    AXIS[pair[1]] = pair[2]
  }
  if (AXIS["scale"] !~ /^[0-9]+$/ || AXIS["scale"] < 50 || AXIS["scale"] > 400) fail("text scale " AXIS["scale"] " is not 50 to 400 percent")
  if (AXIS["contrast"] != "normal" && AXIS["contrast"] != "high") fail("contrast " AXIS["contrast"] " is not normal or high")
  if (AXIS["motion"] != "full" && AXIS["motion"] != "reduced") fail("motion " AXIS["motion"] " is not full or reduced")
  SCALE = AXIS["scale"] / 100
  HIGH = AXIS["contrast"] == "high"
  REDUCED = AXIS["motion"] == "reduced"
}

function floor(x) { return x == int(x) ? x : (x < 0 ? int(x) - 1 : int(x)) }
function ceil(x) { return -floor(-x) }
function rnd(x) { return floor(x + 0.5) }
function mk(r, g, b, a) { return r " " g " " b " " a }
function part(c, index_,    fields) { split(c, fields, " "); return fields[index_] + 0 }
function red(c) { return part(c, 1) }
function green(c) { return part(c, 2) }
function blue(c) { return part(c, 3) }
function alpha(c) { return part(c, 4) }
function maxchannel(c) { return red(c) > green(c) ? (red(c) > blue(c) ? red(c) : blue(c)) : (green(c) > blue(c) ? green(c) : blue(c)) }
function minchannel(c) { return red(c) < green(c) ? (red(c) < blue(c) ? red(c) : blue(c)) : (green(c) < blue(c) ? green(c) : blue(c)) }
function setalpha(c, value) { return mk(red(c), green(c), blue(c), value < 0 ? 0 : (value > 1 ? 1 : value)) }
function hex2(number) { return substr(hexdigits, int(number / 16) + 1, 1) substr(hexdigits, number % 16 + 1, 1) }
function rgba8(c) { return hex2(red(c)) hex2(green(c)) hex2(blue(c)) hex2(rnd(alpha(c) * 255)) }
function fromargb(argb) { return mk(int(argb % 16777216 / 65536), int(argb % 65536 / 256), argb % 256, 1) }
function mixchannel(first, second, share) { return (second - first) * share + first }
function mix(first, second, amount,    share) {
  share = amount / 100
  return mk(rnd(mixchannel(red(first), red(second), share)), rnd(mixchannel(green(first), green(second), share)),
            rnd(mixchannel(blue(first), blue(second), share)), rnd(mixchannel(alpha(first), alpha(second), share) * 100) / 100)
}
function stable(x) { return x >= 0 && x <= 255 }
function onbackground(front, back,    fa, r, g, b) {
  if (alpha(front) < 1) return front
  for (fa = 0.01; fa <= 1; fa += 0.01) {
    r = rnd((red(front) - red(back) * (1 - fa)) / fa)
    g = rnd((green(front) - green(back) * (1 - fa)) / fa)
    b = rnd((blue(front) - blue(back) * (1 - fa)) / fa)
    if (stable(r) && stable(g) && stable(b)) return mk(r, g, b, rnd(fa * 100) / 100)
  }
  return mk(red(front), green(front), blue(front), 1)
}
function luminance(c,    r, g, b) {
  r = red(c) / 255; g = green(c) / 255; b = blue(c) / 255
  r = r <= 0.04045 ? r / 12.92 : ((r + 0.055) / 1.055) ^ 2.4
  g = g <= 0.04045 ? g / 12.92 : ((g + 0.055) / 1.055) ^ 2.4
  b = b <= 0.04045 ? b / 12.92 : ((b + 0.055) / 1.055) ^ 2.4
  return 0.2126 * r + 0.7152 * g + 0.0722 * b
}

function controlsizes(    unit, step, height) {
  unit = S["size.unit"]; step = S["size.step"]; height = S["control.height"]
  T["sizeXXL"] = unit * (step + 8); T["sizeXL"] = unit * (step + 4); T["sizeLG"] = unit * (step + 2); T["sizeMD"] = unit * (step + 1)
  T["sizeMS"] = unit * step; T["size"] = unit * step; T["sizeSM"] = unit * (step - 1); T["sizeXS"] = unit * (step - 2)
  T["sizeXXS"] = unit * (step - 3); T["sizePopupArrow"] = S["size.popupArrow"]; T["iconSize"] = unit * S["size.step"]
  controlheights(height)
}
function controlheights(height) {
  T["controlHeight"] = height; T["controlHeightSM"] = height * 0.75; T["controlHeightXS"] = height * 0.5; T["controlHeightLG"] = height * 1.25
  T["controlInteractiveSize"] = height / 2
  T["controlPaddingHorizontal"] = 12; T["controlPaddingHorizontalSM"] = 8
}

function compactsizes(    unit, step) {
  unit = S["size.unit"]; step = S["size.step"] - 2
  T["sizeXXL"] = unit * (step + 10); T["sizeXL"] = unit * (step + 6); T["sizeLG"] = unit * (step + 2); T["sizeMD"] = unit * (step + 2)
  T["sizeMS"] = unit * (step + 1); T["size"] = unit * step; T["sizeSM"] = unit * step; T["sizeXS"] = unit * (step - 1); T["sizeXXS"] = unit * (step - 1)
  T["sizePopupArrow"] = S["size.popupArrow"]; T["iconSize"] = unit * S["size.step"]
}

function spacing() {
  T["paddingXXS"] = T["sizeXXS"]; T["paddingXS"] = T["sizeXS"]; T["paddingSM"] = T["sizeSM"]; T["padding"] = T["size"]
  T["paddingMD"] = T["sizeMD"]; T["paddingLG"] = T["sizeLG"]; T["paddingXL"] = T["sizeXL"]
  T["paddingContentHorizontalLG"] = T["sizeLG"]; T["paddingContentVerticalLG"] = T["sizeMS"]
  T["paddingContentHorizontal"] = T["sizeMS"]; T["paddingContentVertical"] = T["sizeSM"]
  T["paddingContentHorizontalSM"] = T["size"]; T["paddingContentVerticalSM"] = T["sizeXS"]
  T["marginXXS"] = T["sizeXXS"]; T["marginXS"] = T["sizeXS"]; T["marginSM"] = T["sizeSM"]; T["margin"] = T["size"]
  T["marginMD"] = T["sizeMD"]; T["marginLG"] = T["sizeLG"]; T["marginXL"] = T["sizeXL"]; T["marginXXL"] = T["sizeXXL"]
}

function motion(fast, mid, slow, ease) {
  T["motionDurationFast"] = REDUCED ? 0 : fast; T["motionDurationMid"] = REDUCED ? 0 : mid; T["motionDurationSlow"] = REDUCED ? 0 : slow
  T["motionEaseX1"] = part(S[ease], 1); T["motionEaseY1"] = part(S[ease], 2); T["motionEaseX2"] = part(S[ease], 3); T["motionEaseY2"] = part(S[ease], 4)
}

function typescale(role, size, height) { T["type" role "Size"] = rnd(size * SCALE); T["type" role "Height"] = rnd(height * SCALE) }

function shadowlayers(name, geometry, alphas,    count, layer, fields, scale) {
  count = split(alphas, scale, " ")
  for (layer = 1; layer <= count; layer++) {
    split(geometry, fields, " ")
    SHADOW[name, layer] = fields[4 * layer - 3] " " fields[4 * layer - 2] " " fields[4 * layer - 1] " " fields[4 * layer] " " \
      rgba8(mk(red(T["colorShadow"]), green(T["colorShadow"]), blue(T["colorShadow"]), alpha(T["colorShadow"]) * scale[layer]))
  }
}

function emit(    line, fields, count, layer, parts) {
  while ((getline line < slots) > 0) {
    count = split(line, fields, " ")
    if (fields[1] == "colour") printout("colour", fields[2], rgba8(T[fields[2]]), fields[2])
    else if (fields[1] == "ratio") printout("ratio", fields[2], rnd(T[fields[2]] * 1000), fields[2])
    else if (fields[1] == "metric") printout("metric", fields[2], rnd(T[fields[2]] * fields[3]), fields[2])
    else if (fields[1] == "shadow") for (layer = 1; layer <= 3; layer++) {
      split(SHADOW[fields[2], layer], parts, " ")
      print "shadow\t" fields[2] "\t" layer - 1 "\t" parts[1] "\t" parts[2] "\t" parts[3] "\t" parts[4] "\t" parts[5]
    }
  }
}
function printout(kind, name, text, token) {
  if (!(token in T)) fail("no token " token)
  print kind "\t" name "\t" text
}

{
  if ($2 == "color") { split($3, channels, " "); S[$1] = mk(channels[1], channels[2], channels[3], channels[4]) }
  else if ($2 == "bezier") S[$1] = $3
  else S[$1] = $3 + 0
}

END {
  if (failed) exit 2
  if (!defer_emit) {
    resolve()
    if (dump != "") dumptable(dump)
    else emit()
  }
}

function contrastratio(first, second,    bright, dim) {
  bright = luminance(first); dim = luminance(second)
  return (bright > dim ? bright + 0.05 : dim + 0.05) / (bright > dim ? dim + 0.05 : bright + 0.05)
}

function legible(base, text, back, ratio,    share, tried) {
  tried = base
  for (share = 0; share <= 100 && contrastratio(tried, back) < ratio; share += 5) tried = mix(base, text, share)
  return tried
}
