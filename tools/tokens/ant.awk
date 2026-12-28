# tools/tokens/ant.awk: Ant Design 6.7.4 seed -> map -> alias algorithms for the theme compiler (tools/tokens/resolve.sh), on top of common.awk.
# A port of the MIT sources of ant-design/ant-design (components/theme/themes: default, dark, compact, shared; util/alias, getAlphaColor),
# @ant-design/colors 8.0.1 (generate) and @ant-design/fast-color 3.0.0 (FastColor), pinned in tools/tokens/reference/README.md.
# -v algorithm=ant.default|ant.dark; -v density=comfortable|compact|touch (compact is Ant's compact algorithm; touch is the default algorithm
# with the seed tokens of the touch density file); the axes of common.awk. The slots Ant does not know (interaction states, shape and type
# scales) are derived from its tokens as the plan says (docs/theme.md).
BEGIN {
  if (algorithm != "ant.default" && algorithm != "ant.dark") fail("unknown algorithm " algorithm)
  if (density != "comfortable" && density != "compact" && density != "touch") fail("Ant has no density " density)
  dark = (algorithm == "ant.dark")
  compact = (density == "compact")
}

function dumptable(name) { fail("Ant has no table " name) }

function hue(c,    delta, top) {
  delta = maxchannel(c) - minchannel(c)
  if (delta == 0) return 0
  top = maxchannel(c)
  if (red(c) == top) return rnd(60 * ((green(c) - blue(c)) / delta + (green(c) < blue(c) ? 6 : 0)))
  if (green(c) == top) return rnd(60 * ((blue(c) - red(c)) / delta + 2))
  return rnd(60 * ((red(c) - green(c)) / delta + 4))
}
function saturation(c) { return maxchannel(c) == minchannel(c) ? 0 : (maxchannel(c) - minchannel(c)) / maxchannel(c) }
function lightness(c) { return (maxchannel(c) + minchannel(c)) / 510 }
function value(c) { return maxchannel(c) / 255 }

function fromhsv(h, s, v,    gray, sector, fraction, low, mid, high) {
  gray = rnd(v * 255)
  if (s <= 0) return mk(gray, gray, gray, 1)
  sector = floor(h / 60)
  fraction = h / 60 - sector
  low = rnd(v * (1 - s) * 255)
  mid = rnd(v * (1 - s * fraction) * 255)
  high = rnd(v * (1 - s * (1 - fraction)) * 255)
  if (sector == 0) return mk(gray, high, low, 1)
  if (sector == 1) return mk(mid, gray, low, 1)
  if (sector == 2) return mk(low, gray, high, 1)
  if (sector == 3) return mk(low, mid, gray, 1)
  if (sector == 4) return mk(high, low, gray, 1)
  return mk(gray, low, mid, 1)
}

function fromhsl(h, s, l, a,    prime, chroma, second, offset, r, g, b) {
  prime = h / 60
  chroma = (1 - (2 * l - 1 < 0 ? 1 - 2 * l : 2 * l - 1)) * s
  second = chroma * (1 - ((prime % 2 - 1) < 0 ? 1 - prime % 2 : prime % 2 - 1))
  r = 0; g = 0; b = 0
  if (prime >= 0 && prime < 1) { r = chroma; g = second }
  else if (prime >= 1 && prime < 2) { r = second; g = chroma }
  else if (prime >= 2 && prime < 3) { g = chroma; b = second }
  else if (prime >= 3 && prime < 4) { g = second; b = chroma }
  else if (prime >= 4 && prime < 5) { r = second; b = chroma }
  else if (prime >= 5 && prime < 6) { r = chroma; b = second }
  offset = l - chroma / 2
  return mk(rnd((r + offset) * 255), rnd((g + offset) * 255), rnd((b + offset) * 255), a)
}

function darken(c, amount,    l) {
  l = lightness(c) - amount / 100
  return fromhsl(hue(c), saturation(c), l < 0 ? 0 : l, alpha(c))
}
function lighten(c, amount,    l) {
  l = lightness(c) + amount / 100
  return fromhsl(hue(c), saturation(c), l > 1 ? 1 : l, alpha(c))
}
function solidcolor(base, amount) { return dark ? lighten(base, amount) : darken(base, amount) }
function alphacolor(base, amount) { return setalpha(base, amount) }

function palettehue(h, step, light) {
  if (h >= 60 && h <= 240) h = light ? h - 2 * step : h + 2 * step
  else h = light ? h + 2 * step : h - 2 * step
  if (h < 0) h += 360
  else if (h >= 360) h -= 360
  return h
}
function palettesaturation(h, s, step, light,    result) {
  if (h == 0 && s == 0) return s
  if (light) result = s - 0.16 * step
  else if (step == 4) result = s + 0.16
  else result = s + 0.05 * step
  if (result > 1) result = 1
  if (light && step == 5 && result > 0.1) result = 0.1
  if (result < 0.06) result = 0.06
  return rnd(result * 100) / 100
}
function palettevalue(v, step, light,    result) {
  result = light ? v + 0.05 * step : v - 0.15 * step
  result = result < 0 ? 0 : (result > 1 ? 1 : result)
  return rnd(result * 100) / 100
}

function patterns(base, store,    h, s, v, step) {
  h = hue(base); s = saturation(base); v = value(base)
  for (step = 5; step > 0; step--) store[5 - step] = fromhsv(palettehue(h, step, 1), palettesaturation(h, s, step, 1), palettevalue(v, step, 1))
  store[5] = mk(red(base), green(base), blue(base), alpha(base))
  for (step = 1; step <= 4; step++) store[5 + step] = fromhsv(palettehue(h, step, 0), palettesaturation(h, s, step, 0), palettevalue(v, step, 0))
}

function generate(base, store,    raw, step, darkindex, darkamount) {
  patterns(base, raw)
  if (!dark) { for (step = 0; step < 10; step++) store[step] = raw[step]; return }
  split("7 6 5 5 5 5 4 3 2 1", darkindex, " ")
  split("15 25 30 45 65 85 90 95 97 98", darkamount, " ")
  for (step = 0; step < 10; step++) store[step] = mix(mk(20, 20, 20, 1), raw[darkindex[step + 1]], darkamount[step + 1])
}

function palette(base, result,    raw, order, step) {
  generate(base, raw)
  split(dark ? "0 1 2 3 6 5 4 6 5 4" : "0 1 2 3 4 5 6 4 5 6", order, " ")
  for (step = 1; step <= 10; step++) result[step] = raw[order[step]]
}

function family(prefix, base, hoverstep,    steps) {
  palette(base, steps)
  T[prefix "Bg"] = steps[1]
  T[prefix "BgHover"] = steps[2]
  T[prefix "Border"] = steps[3]
  T[prefix "BorderHover"] = steps[4]
  T[prefix "Hover"] = steps[hoverstep]
  T[prefix] = steps[6]
  T[prefix "Active"] = steps[7]
  T[prefix "TextHover"] = steps[8]
  T[prefix "Text"] = steps[9]
  T[prefix "TextActive"] = steps[10]
  T[prefix "Step3"] = steps[3]
  T[prefix "Step1"] = steps[1]
}

function neutral(    bg, text, shadow) {
  bg = S["color.bgBase"] != "" ? S["color.bgBase"] : (dark ? mk(0, 0, 0, 1) : mk(255, 255, 255, 1))
  text = S["color.textBase"] != "" ? S["color.textBase"] : (dark ? mk(255, 255, 255, 1) : mk(0, 0, 0, 1))
  shadow = S["color.shadow"] != "" ? S["color.shadow"] : (dark ? mk(255, 255, 255, 0.2) : mk(0, 0, 0, 1))
  T["colorBgBase"] = bg; T["colorTextBase"] = text; T["colorShadow"] = shadow
  T["colorText"] = alphacolor(text, dark ? 0.85 : 0.88)
  T["colorTextSecondary"] = alphacolor(text, 0.65)
  T["colorTextTertiary"] = alphacolor(text, 0.45)
  T["colorTextQuaternary"] = alphacolor(text, 0.25)
  T["colorFill"] = alphacolor(text, dark ? 0.18 : 0.15)
  T["colorFillSecondary"] = alphacolor(text, dark ? 0.12 : 0.06)
  T["colorFillTertiary"] = alphacolor(text, dark ? 0.08 : 0.04)
  T["colorFillQuaternary"] = alphacolor(text, dark ? 0.04 : 0.02)
  T["colorBgSolid"] = alphacolor(text, dark ? 0.95 : 1)
  T["colorBgSolidHover"] = alphacolor(text, dark ? 1 : 0.75)
  T["colorBgSolidActive"] = alphacolor(text, dark ? 0.9 : 0.95)
  T["colorBgLayout"] = solidcolor(bg, dark ? 0 : 4)
  T["colorBgContainer"] = solidcolor(bg, dark ? 8 : 0)
  T["colorBgElevated"] = solidcolor(bg, dark ? 12 : 0)
  T["colorBgSpotlight"] = dark ? solidcolor(bg, 26) : alphacolor(text, 0.85)
  T["colorBgBlur"] = dark ? alphacolor(text, 0.04) : mk(0, 0, 0, 0)
  T["colorBorder"] = solidcolor(bg, dark ? 26 : 15)
  T["colorBorderDisabled"] = solidcolor(bg, dark ? 26 : 15)
  T["colorBorderSecondary"] = solidcolor(bg, dark ? 19 : 6)
}

function colourmap(    link, linkpalette) {
  neutral()
  family("colorPrimary", S["color.primary"], 5)
  family("colorSuccess", S["color.success"], 4)
  family("colorWarning", S["color.warning"], 4)
  family("colorError", S["color.error"], 5)
  family("colorInfo", S["color.info"], 4)
  link = S["color.link"] != "" ? S["color.link"] : S["color.info"]
  palette(link, linkpalette)
  T["colorLinkHover"] = linkpalette[4]; T["colorLink"] = linkpalette[6]; T["colorLinkActive"] = linkpalette[7]
  T["colorErrorBgFilledHover"] = mix(T["colorErrorStep1"], T["colorErrorStep3"], 50)
  T["colorErrorBgActive"] = T["colorErrorStep3"]
  T["colorBgMask"] = mk(0, 0, 0, 0.45)
  T["colorWhite"] = mk(255, 255, 255, 1)
  if (dark) { T["colorPrimaryBg"] = T["colorPrimaryBorder"]; T["colorPrimaryBgHover"] = T["colorPrimaryBorderHover"] }
}

function aliases(    shadowbase) {
  T["colorFillContent"] = T["colorFillSecondary"]
  T["colorFillContentHover"] = T["colorFill"]
  T["colorFillAlter"] = T["colorFillQuaternary"]
  T["colorBgContainerDisabled"] = T["colorFillTertiary"]
  T["colorBorderBg"] = T["colorBgContainer"]
  T["colorSplit"] = onbackground(T["colorBorderSecondary"], T["colorBgContainer"])
  T["colorTextPlaceholder"] = T["colorTextQuaternary"]
  T["colorTextDisabled"] = T["colorTextQuaternary"]
  T["colorTextHeading"] = T["colorText"]
  T["colorTextLabel"] = T["colorTextSecondary"]
  T["colorTextDescription"] = T["colorTextTertiary"]
  T["colorTextLightSolid"] = T["colorWhite"]
  T["colorHighlight"] = T["colorError"]
  T["colorBgTextHover"] = T["colorFillSecondary"]
  T["colorBgTextActive"] = T["colorFill"]
  T["colorIcon"] = T["colorTextTertiary"]
  T["colorIconHover"] = T["colorText"]
  T["colorErrorOutline"] = onbackground(T["colorErrorBg"], T["colorBgContainer"])
  T["colorWarningOutline"] = onbackground(T["colorWarningBg"], T["colorBgContainer"])
  T["controlItemBgHover"] = T["colorFillTertiary"]
  T["controlItemBgActive"] = T["colorPrimaryBg"]
  T["controlItemBgActiveHover"] = T["colorPrimaryBgHover"]
  T["controlItemBgActiveDisabled"] = T["colorFill"]
  T["controlTmpOutline"] = T["colorFillQuaternary"]
  T["controlOutline"] = onbackground(T["colorPrimaryBg"], T["colorBgContainer"])
}

function radii(base,    large, small, extra, outer) {
  large = base; small = base; extra = base; outer = base
  if (base < 6 && base >= 5) large = base + 1
  else if (base < 16 && base >= 6) large = base + 2
  else if (base >= 16) large = 16
  if (base < 7 && base >= 5) small = 4
  else if (base < 8 && base >= 7) small = 5
  else if (base < 14 && base >= 8) small = 6
  else if (base < 16 && base >= 14) small = 7
  else if (base >= 16) small = 8
  if (base < 6 && base >= 2) extra = 1
  else if (base >= 6) extra = 2
  if (base > 4 && base < 8) outer = 4
  else if (base >= 8) outer = 6
  T["borderRadius"] = base; T["borderRadiusXS"] = extra; T["borderRadiusSM"] = small; T["borderRadiusLG"] = large; T["borderRadiusOuter"] = outer
}


function fontsizes(base, result,    position, raw, scaled) {
  for (position = 0; position < 10; position++) {
    raw = base * exp((position - 1) / 5)
    scaled = position > 1 ? floor(raw) : ceil(raw)
    result[position] = floor(scaled / 2) * 2
  }
  result[1] = base
}
function lineheight(size) { return (size + 8) / size }

function fontbase(    scaled, sizes) {
  scaled = rnd(S["font.size"] * SCALE)
  if (!compact) return scaled
  fontsizes(scaled, sizes)
  return sizes[0]
}

function fonts(    base, sizes) {
  base = fontbase()
  fontsizes(base, sizes)
  T["fontSizeSM"] = sizes[0]; T["fontSize"] = sizes[1]; T["fontSizeLG"] = sizes[2]; T["fontSizeXL"] = sizes[3]
  T["fontSizeHeading1"] = sizes[6]; T["fontSizeHeading2"] = sizes[5]; T["fontSizeHeading3"] = sizes[4]
  T["fontSizeHeading4"] = sizes[3]; T["fontSizeHeading5"] = sizes[2]
  T["lineHeightSM"] = lineheight(sizes[0]); T["lineHeight"] = lineheight(sizes[1]); T["lineHeightLG"] = lineheight(sizes[2])
  T["lineHeightHeading1"] = lineheight(sizes[6]); T["lineHeightHeading2"] = lineheight(sizes[5]); T["lineHeightHeading3"] = lineheight(sizes[4])
  T["lineHeightHeading4"] = lineheight(sizes[3]); T["lineHeightHeading5"] = lineheight(sizes[2])
  T["fontHeight"] = rnd(sizes[1] * lineheight(sizes[1]))
  T["fontHeightSM"] = rnd(sizes[0] * lineheight(sizes[0]))
  T["fontHeightLG"] = rnd(sizes[2] * lineheight(sizes[2]))
  T["fontSizeIcon"] = sizes[0]
  T["fontWeightStrong"] = 600
}

function typemap(role, size_name, height_name) { T["type" role "Size"] = T[size_name]; T["type" role "Height"] = rnd(T[size_name] * T[height_name]) }

function typescales() {
  typemap("DisplayLarge", "fontSizeHeading1", "lineHeightHeading1"); typemap("DisplayMedium", "fontSizeHeading1", "lineHeightHeading1")
  typemap("DisplaySmall", "fontSizeHeading2", "lineHeightHeading2"); typemap("HeadlineLarge", "fontSizeHeading2", "lineHeightHeading2")
  typemap("HeadlineMedium", "fontSizeHeading3", "lineHeightHeading3"); typemap("HeadlineSmall", "fontSizeHeading3", "lineHeightHeading3")
  typemap("TitleLarge", "fontSizeHeading4", "lineHeightHeading4"); typemap("TitleMedium", "fontSizeLG", "lineHeightLG")
  typemap("TitleSmall", "fontSize", "lineHeight"); typemap("BodyLarge", "fontSizeLG", "lineHeightLG")
  typemap("BodyMedium", "fontSize", "lineHeight"); typemap("BodySmall", "fontSizeSM", "lineHeightSM")
  typemap("LabelLarge", "fontSize", "lineHeight"); typemap("LabelMedium", "fontSizeSM", "lineHeightSM"); typemap("LabelSmall", "fontSizeSM", "lineHeightSM")
}

function shapes() {
  T["shapeExtraSmall"] = T["borderRadiusXS"]; T["shapeSmall"] = T["borderRadiusSM"]; T["shapeMedium"] = T["borderRadius"]
  T["shapeLarge"] = T["borderRadiusLG"]; T["shapeExtraLarge"] = 2 * T["borderRadiusLG"]; T["shapeFull"] = 9999
}

function scaledheight(    base) {
  base = S["control.height"] + rnd(S["font.size"] * SCALE) - S["font.size"]
  return compact ? base - 4 : base
}

function sizes() {
  if (compact) { compactsizes(); controlheights(scaledheight()) }
  else { controlsizes(); controlheights(scaledheight()) }
}

function commons(    unit, base, line) {
  unit = S["motion.unit"]; base = S["motion.base"]; line = S["line.width"]
  motion(base + unit, base + unit * 2, base + unit * 3, "motion.easeInOut")
  T["lineWidth"] = line; T["lineWidthBold"] = line + 1; T["lineWidthFocus"] = line * 3; T["controlOutlineWidth"] = line * 2
  T["zIndexBase"] = S["zIndex.base"]; T["zIndexPopupBase"] = S["zIndex.popupBase"]; T["opacityLoading"] = S["opacity.loading"]
  T["screenXS"] = 480; T["screenSM"] = 576; T["screenMD"] = 768; T["screenLG"] = 992; T["screenXL"] = 1200; T["screenXXL"] = 1600; T["screenXXXL"] = 1920
  radii(S["radius.base"])
}

function states() {
  T["colorStateHover"] = T["colorBgTextHover"]; T["colorStateFocus"] = T["colorFillTertiary"]; T["colorStatePressed"] = T["colorBgTextActive"]
  T["colorFocusRing"] = T["colorPrimaryBorder"]; T["colorErrorFocusRing"] = T["colorError"]
  T["colorReadOnlyFill"] = T["colorFillQuaternary"]; T["colorReadOnlyBorder"] = T["colorBorderSecondary"]
  T["colorLoadingOverlay"] = setalpha(T["colorBgContainer"], T["opacityLoading"]); T["colorLoadingSkeleton"] = T["colorFillSecondary"]
  T["focusRingWidth"] = T["lineWidthFocus"]; T["focusRingOffset"] = T["lineWidth"]
  T["stateOpacityHover"] = alpha(T["colorStateHover"]); T["stateOpacityFocus"] = alpha(T["colorStateFocus"])
  T["stateOpacityPressed"] = alpha(T["colorStatePressed"]); T["stateOpacityDragged"] = alpha(T["colorStatePressed"])
  T["stateOpacityDisabledContent"] = alpha(T["colorTextDisabled"]); T["stateOpacityDisabledContainer"] = alpha(T["colorBgContainerDisabled"])
  T["controlHitSize"] = T["controlHeight"] < 24 ? 24 : T["controlHeight"]
  T["scrollbarSize"] = 6; T["scrollbarHoverSize"] = 10
  T["colorBgPopup"] = T["colorBgElevated"]; T["colorTextButton"] = T["colorText"]
  T["colorFillAlterSolid"] = mix(T["colorBgContainer"], setalpha(T["colorFillAlter"], 1), alpha(T["colorFillAlter"]) * 100)
}

function atleast(value, floor_value) { return value < floor_value ? floor_value : value }

function controlparts() {
  T["buttonRadius"] = T["borderRadius"]; T["buttonPaddingInline"] = T["paddingContentHorizontal"] - T["lineWidth"]; T["buttonFontWeight"] = 400
  T["fieldHeight"] = T["controlHeight"]; T["fieldRadius"] = T["borderRadius"]; T["fieldPaddingInline"] = T["paddingSM"] - T["lineWidth"]
  T["fieldFontSize"] = T["fontSize"]; T["fieldLineHeight"] = T["fontHeight"]
  T["checkboxRadius"] = T["borderRadiusSM"]; T["checkboxStroke"] = T["lineWidth"]; T["radioSize"] = T["controlInteractiveSize"]
  T["switchTrackHeight"] = T["fontHeight"]; T["switchHandleSize"] = T["fontHeight"] - 4; T["switchHandleSizeChecked"] = T["switchHandleSize"]
  T["switchTrackWidth"] = T["switchHandleSize"] * 2 + 8
  T["tabBarHeight"] = atleast(T["paddingSM"] * 2 + T["fontHeight"], T["controlHeight"]); T["tabIndicatorHeight"] = T["lineWidthBold"]
  T["listItemHeight"] = atleast(T["paddingContentVertical"] * 2 + T["fontHeight"], T["controlHeight"])
}

function surfaceparts() {
  T["cardRadius"] = ("given.cardRadius" in S) ? S["given.cardRadius"] : T["borderRadiusLG"]; T["cardPadding"] = T["paddingLG"]
  T["dialogRadius"] = T["borderRadiusLG"]; T["dialogPaddingInline"] = T["paddingContentHorizontalLG"]; T["dialogPaddingBlock"] = T["paddingMD"]
  T["dialogTitleSize"] = T["fontSizeLG"]; T["dialogTitleHeight"] = T["fontHeightLG"]; T["dialogTitleWeight"] = T["fontWeightStrong"]
  T["menuRadius"] = T["borderRadiusLG"]; T["menuPadding"] = T["paddingXXS"]; T["menuItemHeight"] = T["controlHeight"]
  T["menuItemRadius"] = T["borderRadiusSM"]; T["markRadius"] = T["borderRadiusLG"]; T["menuItemPaddingInline"] = T["controlPaddingHorizontal"]
  T["tableRowHeight"] = atleast(T["padding"] * 2 + T["fontHeight"] + T["lineWidth"], T["controlHeight"]); T["tableHeaderHeight"] = T["tableRowHeight"]
  T["tableCellPaddingInline"] = T["padding"]
}

function highfamily(prefix,    strong) {
  strong = legible(T[prefix], T["colorTextBase"], T["colorBgContainer"], 7)
  T[prefix] = strong; T[prefix "Hover"] = strong; T[prefix "Active"] = strong
  T[prefix "TextHover"] = strong; T[prefix "Text"] = strong; T[prefix "TextActive"] = strong
}

function highcontrast(    text, back) {
  if (!HIGH) return
  text = T["colorTextBase"]; back = T["colorBgContainer"]
  T["colorText"] = setalpha(text, 1); T["colorTextSecondary"] = setalpha(text, 0.85); T["colorTextTertiary"] = setalpha(text, 0.7)
  T["colorTextQuaternary"] = setalpha(text, 0.6)
  T["colorBorder"] = mix(back, text, 65); T["colorBorderSecondary"] = mix(back, text, 45); T["colorBorderDisabled"] = mix(back, text, 30)
  highfamily("colorPrimary"); highfamily("colorSuccess"); highfamily("colorWarning"); highfamily("colorError"); highfamily("colorInfo")
  T["colorLink"] = T["colorPrimary"]; T["colorLinkHover"] = T["colorPrimary"]; T["colorLinkActive"] = T["colorPrimary"]
}

function chartshade(base, ratio,    steps) {
  palette(base, steps)
  return legible(steps[6], T["colorTextBase"], T["colorBgContainer"], ratio)
}

function charts(    names, count, i, ratio, cool, warm) {
  ratio = HIGH ? 4.5 : 3
  count = split("blue orange cyan gold magenta green purple red", names, " ")
  for (i = 1; i <= count; i++) T["chartCategory" i] = legible(S["color.chart." names[i]], T["colorTextBase"], T["colorBgContainer"], ratio)
  cool = chartshade(S["color.chart.cool"], ratio); warm = chartshade(S["color.chart.warm"], ratio)
  T["chartSequentialLow"] = mix(T["colorBgContainer"], cool, 12)
  T["chartSequentialHigh"] = cool
  T["chartDivergingLow"] = warm
  T["chartDivergingMiddle"] = mix(T["colorBgContainer"], T["colorTextBase"], 8)
  T["chartDivergingHigh"] = cool
  T["scrollbarTrack"] = setalpha(T["colorTextBase"], 0)
}

function shadows() {
  shadowlayers("boxShadow", "0 6 16 0 0 3 6 -4 0 9 28 8", "0.08 0.12 0.05")
  shadowlayers("boxShadowTertiary", "0 1 2 0 0 1 6 -1 0 2 4 0", "0.05 0.03 0.03")
  shadowlayers("boxShadowCard", "0 1 2 -2 0 3 6 0 0 5 12 4", "0.16 0.12 0.09")
}

function onpage(base, ratio,    ink) {
  ink = setalpha(T["colorTextBase"], 1)
  return legible(legible(base, ink, T["colorBgLayout"], ratio), ink, T["colorBgContainer"], ratio)
}

function overlaid(front, back) {
  return mix(back, setalpha(front, 1), alpha(front) * 100)
}

function solidtext(fill,    white, black) {
  white = mk(255, 255, 255, 1); black = mk(0, 0, 0, 1)
  if (contrastratio(white, fill) >= 4.5) return white
  return contrastratio(black, fill) > contrastratio(white, fill) ? black : white
}

function onrow(base,    ink, grounds, count, i) {
  ink = setalpha(T["colorTextBase"], 1)
  count = split("colorBgLayout colorBgContainer colorBgElevated", grounds, " ")
  for (i = 1; i <= count; i++) base = legible(base, ink, overlaid(T["colorFillTertiary"], T[grounds[i]]), 4.5)
  return base
}

function accessible(    ratio, primary, link, onsolid, away, back) {
  if (ported != "") return
  ratio = HIGH ? 7 : 4.5
  link = onpage(T["colorPrimary"], ratio)
  T["colorFocusRing"] = link
  if (HIGH) {
    primary = link; onsolid = solidtext(primary)
    away = luminance(onsolid) > 0.5 ? mk(0, 0, 0, 1) : mk(255, 255, 255, 1)
    T["colorPrimary"] = primary; T["colorPrimaryHover"] = mix(primary, away, 15); T["colorPrimaryActive"] = mix(primary, away, 30)
    T["colorTextLightSolid"] = onsolid
    T["colorLink"] = legible(link, setalpha(T["colorTextBase"], 1), overlaid(T["colorFillTertiary"], T["colorBgContainer"]), ratio)
  }
  T["colorError"] = onpage(T["colorError"], ratio)
  T["colorError"] = legible(T["colorError"], setalpha(T["colorTextBase"], 1), overlaid(T["colorStateHover"], T["colorBgElevated"]), ratio)
  T["colorError"] = legible(T["colorError"], setalpha(T["colorTextBase"], 1), overlaid(T["colorStateFocus"], T["colorBgElevated"]), ratio)
  T["colorErrorOnSolid"] = solidtext(T["colorError"])
  away = luminance(T["colorErrorOnSolid"]) > 0.5 ? mk(0, 0, 0, 1) : mk(255, 255, 255, 1)
  T["colorErrorHover"] = mix(T["colorError"], away, 15); T["colorErrorActive"] = mix(T["colorError"], away, 30)
  back = T["colorBgContainer"]
  T["colorSuccessText"] = legible(legible(T["colorSuccessText"], setalpha(T["colorTextBase"], 1), T["colorBgLayout"], ratio), setalpha(T["colorTextBase"], 1), back, ratio)
  T["colorWarningText"] = legible(legible(T["colorWarningText"], setalpha(T["colorTextBase"], 1), T["colorBgLayout"], ratio), setalpha(T["colorTextBase"], 1), back, ratio)
  T["colorSuccessText"] = onrow(T["colorSuccessText"])
  T["colorMarkSign"] = mk(0, 0, 0, 0)
  T["colorPageActive"] = back; T["colorPageActiveBorder"] = T["colorPrimary"]
  T["colorMarkText"] = legible(T["colorLink"], setalpha(T["colorTextBase"], 1), T["controlItemBgActive"], ratio)
  T["colorMarkText"] = legible(T["colorMarkText"], setalpha(T["colorTextBase"], 1), overlaid(T["colorFillTertiary"], T["colorBgLayout"]), ratio)
  T["colorErrorText"] = legible(legible(T["colorErrorText"], setalpha(T["colorTextBase"], 1), T["colorBgLayout"], ratio), setalpha(T["colorTextBase"], 1), back, ratio)
  T["colorErrorText"] = onrow(T["colorErrorText"])
  T["colorTextPlaceholder"] = legible(mix(back, setalpha(T["colorTextPlaceholder"], 1), alpha(T["colorTextPlaceholder"]) * 100), setalpha(T["colorTextBase"], 1), back, 4.5)
}

function resolve() {
  commons()
  fonts()
  sizes()
  spacing()
  colourmap()
  highcontrast()
  charts()
  aliases()
  states()
  typescales()
  shapes()
  shadows()
  controlparts()
  surfaceparts()
  accessible()
}
