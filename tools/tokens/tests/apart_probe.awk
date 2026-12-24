# apart_probe.awk -v apart=DIFFERENCE -v panel=RATIO -v rings="123 1234 ...": resolver output on stdin. Two chart colours that stand beside each
# other must differ by `apart` for people without red, green or blue cones: in a row (chartCategory1..8, then the first again) and in each of `rings`,
# the colours of a pie by their numbers, whose last slice touches its first. There must be a ring for every count from 3 to 8. Each colour must reach
# `panel` as a WCAG contrast ratio on what a chart stands on: the container and the page. -v show=1 prints the smallest difference of each kind as well.
# The simulation is Machado, Oliveira and Fernandes 2009, severity 1.0 (matrices on linear sRGB, clamped to it); the difference is CIEDE2000
# (Sharma, Wu and Dalal 2005) in CIELAB under D65. Lines "pair<TAB>L a b<TAB>L a b<TAB>difference" test the formula itself, to 0.0001.
BEGIN {
  FS = "\t"; digits = "0123456789abcdef"; pi = atan2(0, -1)
  count = split("protan deutan tritan", kinds, " ")
  split("0.152286 1.052583 -0.204868 0.114503 0.786281 0.099216 -0.003882 -0.048116 1.051998", protan, " ")
  split("0.367322 0.860646 -0.227968 0.280085 0.672501 0.047413 -0.011820 0.042940 0.968881", deutan, " ")
  split("1.255528 -0.076749 -0.178779 -0.078411 0.930809 0.147602 0.004733 0.691367 0.303900", tritan, " ")
  for (i = 1; i <= 9; i++) { matrix["protan", i] = protan[i]; matrix["deutan", i] = deutan[i]; matrix["tritan", i] = tritan[i] }
}
function hexpair(text) { return (index(digits, substr(text, 1, 1)) - 1) * 16 + index(digits, substr(text, 2, 1)) - 1 }
function channel(value) { value = value / 255; return value <= 0.04045 ? value / 12.92 : ((value + 0.055) / 1.055) ^ 2.4 }
function linear(name, into,    i) { for (i = 1; i <= 3; i++) into[i] = channel(hexpair(substr(colour[name], i * 2 - 1, 2))) }
function unit(value) { return value < 0 ? 0 : (value > 1 ? 1 : value) }
function curve(value) { return value > 216 / 24389 ? value ^ (1 / 3) : (24389 / 27 * value + 16) / 116 }
function seen(name, kind,    from, to, i, along, up, across) { # the CIELAB coordinates of a colour as this kind of eye has it: "L a b"
  linear(name, from)
  for (i = 0; i < 3; i++) to[i + 1] = unit(matrix[kind, i * 3 + 1] * from[1] + matrix[kind, i * 3 + 2] * from[2] + matrix[kind, i * 3 + 3] * from[3])
  along = curve((0.4124564 * to[1] + 0.3575761 * to[2] + 0.1804375 * to[3]) / 0.95047)
  up = curve(0.2126729 * to[1] + 0.7151522 * to[2] + 0.0721750 * to[3])
  across = curve((0.0193339 * to[1] + 0.1191920 * to[2] + 0.9503041 * to[3]) / 1.08883)
  return (116 * up - 16) " " (500 * (along - up)) " " (200 * (up - across))
}
function root7(value) { return sqrt(value ^ 7 / (value ^ 7 + 25 ^ 7)) }
function size(first, second) { return sqrt(first * first + second * second) }
function degrees(up, along,    angle) { angle = up == 0 && along == 0 ? 0 : atan2(up, along) * 180 / pi; return angle < 0 ? angle + 360 : angle }
function cosine(angle) { return cos(angle * pi / 180) }
function sine(angle) { return sin(angle * pi / 180) }
function turned(first, second,    turn) { turn = second - first; return turn > 180 ? turn - 360 : (turn < -180 ? turn + 360 : turn) }
function middle(first, second,    sum) {
  sum = first + second
  if (first - second <= 180 && second - first <= 180) return sum / 2
  return sum < 360 ? (sum + 360) / 2 : (sum - 360) / 2
}
function difference(first, second,    one, two, stretch, a_one, a_two, c_one, c_two, h_one, h_two, gray, light, chroma, hue, wave, by_light, by_chroma, by_hue, bend) {
  split(first, one, " "); split(second, two, " ")
  stretch = 1.5 - 0.5 * root7((size(one[2], one[3]) + size(two[2], two[3])) / 2)
  a_one = one[2] * stretch; a_two = two[2] * stretch
  c_one = size(a_one, one[3]); c_two = size(a_two, two[3]); gray = c_one * c_two == 0
  h_one = degrees(one[3], a_one); h_two = degrees(two[3], a_two)
  light = (one[1] + two[1]) / 2 - 50; chroma = (c_one + c_two) / 2; hue = gray ? h_one + h_two : middle(h_one, h_two)
  wave = 1 - 0.17 * cosine(hue - 30) + 0.24 * cosine(2 * hue) + 0.32 * cosine(3 * hue + 6) - 0.2 * cosine(4 * hue - 63)
  by_light = (two[1] - one[1]) / (1 + 0.015 * light ^ 2 / sqrt(20 + light ^ 2))
  by_chroma = (c_two - c_one) / (1 + 0.045 * chroma)
  by_hue = 2 * sqrt(c_one * c_two) * sine((gray ? 0 : turned(h_one, h_two)) / 2) / (1 + 0.015 * chroma * wave)
  bend = -2 * root7(chroma) * sine(60 * exp(-((hue - 275) / 25) ^ 2))
  return sqrt(by_light ^ 2 + by_chroma ^ 2 + by_hue ^ 2 + bend * by_chroma * by_hue)
}
function luminance(name,    part) { linear(name, part); return 0.2126 * part[1] + 0.7152 * part[2] + 0.0722 * part[3] }
function ratio(first, second,    bright, dim) {
  bright = luminance(first); dim = luminance(second)
  return bright > dim ? (bright + 0.05) / (dim + 0.05) : (dim + 0.05) / (bright + 0.05)
}
function neighbours(kind, ring,    i, one, two, got, least) {
  least = 1000
  for (i = 1; i <= length(ring); i++) {
    one = substr(ring, i, 1); two = substr(ring, i % length(ring) + 1, 1)
    got = difference(seen("chartCategory" one, kind), seen("chartCategory" two, kind))
    if (got < least) least = got
    if (got < apart) { printf "%s: chartCategory%d and %d differ by %.2f < %s in %s\n", kind, one, two, got, apart, ring; bad = 1 }
  }
  if (show) printf "%s: smallest difference %.1f in %s\n", kind, least, ring
}
function every_ring(    i, k, ring, slices, there) {
  slices = split(rings, ring, " ")
  for (i = 1; i <= slices; i++) { there[length(ring[i])] = 1; for (k = 1; k <= count; k++) neighbours(kinds[k], ring[i]) }
  for (i = 3; i <= 8; i++) if (!(i in there)) { printf "no ring for a pie of %d slices\n", i; bad = 1 }
}
function stands(name, back,    got) {
  got = ratio(name, back)
  if (got < panel) { printf "%s on %s %.2f < %s\n", name, back, got, panel; bad = 1 }
}
$1 == "colour" { colour[$2] = $3; colours++ }
$1 == "pair" { pairs++; got = difference($2, $3); if (got - $4 > 0.0001 || $4 - got > 0.0001) { printf "%s and %s: %.4f, published %s\n", $2, $3, got, $4; bad = 1 } }
END {
  if (!colours && !pairs) { print "nothing to judge"; exit 1 }
  for (i = 1; colours && i <= count; i++) neighbours(kinds[i], "12345678")
  if (colours) every_ring()
  for (i = 1; colours && i <= 8; i++) { stands("chartCategory" i, "colorBgContainer"); stands("chartCategory" i, "colorBgLayout") }
  exit bad
}
