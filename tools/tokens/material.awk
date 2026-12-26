# tools/tokens/material.awk: the Material 3 theme algorithm of the theme compiler (tools/tokens/resolve.sh), on top of hct.awk and common.awk.
# The colour roles are a port of the Apache-2.0 sources of material-foundation/material-color-utilities 0.4.0 (dynamiccolor: color_spec_2021,
# dynamic_color, contrast_curve; scheme_tonal_spot, palettes): the tonal-spot scheme of spec 2021, light and dark, at contrast level 0 (normal) or 1
# (high). The roles are then mapped to the slots of theme/slots.txt (docs/theme.md): the same slots as Ant, so no component changes with the theme.
# -v algorithm=material.light|material.dark; -v density=touch|comfortable|compact; -v dump=roles prints the roles as the original computes them.
BEGIN {
  if (algorithm != "material.light" && algorithm != "material.dark") fail("unknown algorithm " algorithm)
  if (density != "comfortable" && density != "compact" && density != "touch") fail("Material has no density " density)
  dark = (algorithm == "material.dark")
  compact = (density == "compact")
  level = HIGH ? 1 : 0
  hct_init()
}

function curveget(spec, amount,    values) {
  split(spec, values, " ")
  if (amount <= -1) return values[1]
  if (amount < 0) return hct_lerp(values[1], values[2], amount + 1)
  if (amount < 0.5) return hct_lerp(values[2], values[3], amount / 0.5)
  if (amount < 1) return hct_lerp(values[3], values[4], (amount - 0.5) / 0.5)
  return values[4]
}

function tonekind(spec) { return spec ~ /^c / }
function tonevalue(spec) { return tonekind(spec) ? curveget(substr(spec, 3), level) : spec + 0 }

function role(name, palette, light, darktone, background, curve, pair, isbackground) {
  ROLE[name] = 1; PALETTE[name] = palette; LIGHT[name] = light; DARK[name] = darktone; BACKGROUND[name] = background
  CURVE[name] = curve; PAIR[name] = pair; ISBG[name] = isbackground
}

function colourfamily(prefix, palette,    container, base) {
  base = prefix; container = prefix "Container"
  role(base, palette, 40, 80, "highest", "3 4.5 7 7", container ":" base, 1)
  role("on" cap(base), palette, 100, 20, base, "4.5 7 11 21", "", 0)
  role(container, palette, 90, 30, "highest", "1 1 3 4.5", container ":" base, 1)
  role("on" cap(container), palette, 30, 90, container, "3 4.5 7 11", "", 0)
}
function cap(word) { return toupper(substr(word, 1, 1)) substr(word, 2) }

function roles() {
  role("background", "neutral", 98, 6, "", "", "", 1)
  role("onBackground", "neutral", 10, 90, "background", "3 3 4.5 7", "", 0)
  role("surface", "neutral", 98, 6, "", "", "", 1)
  role("surfaceDim", "neutral", "c 87 87 80 75", 6, "", "", "", 1)
  role("surfaceBright", "neutral", 98, "c 24 24 29 34", "", "", "", 1)
  role("surfaceContainerLowest", "neutral", 100, "c 4 4 2 0", "", "", "", 1)
  role("surfaceContainerLow", "neutral", "c 96 96 96 95", "c 10 10 11 12", "", "", "", 1)
  role("surfaceContainer", "neutral", "c 94 94 92 90", "c 12 12 16 20", "", "", "", 1)
  role("surfaceContainerHigh", "neutral", "c 92 92 88 85", "c 17 17 21 25", "", "", "", 1)
  role("surfaceContainerHighest", "neutral", "c 90 90 84 80", "c 22 22 26 30", "", "", "", 1)
  role("onSurface", "neutral", 10, 90, "highest", "4.5 7 11 21", "", 0)
  role("surfaceVariant", "neutralVariant", 90, 30, "", "", "", 1)
  role("onSurfaceVariant", "neutralVariant", 30, 80, "highest", "3 4.5 7 11", "", 0)
  role("inverseSurface", "neutral", 20, 90, "", "", "", 1)
  role("inverseOnSurface", "neutral", 95, 20, "inverseSurface", "4.5 7 11 21", "", 0)
  role("outline", "neutralVariant", 50, 60, "highest", "1.5 3 4.5 7", "", 0)
  role("outlineVariant", "neutralVariant", 80, 30, "highest", "1 1 3 4.5", "", 0)
  role("shadow", "neutral", 0, 0, "", "", "", 0)
  role("scrim", "neutral", 0, 0, "", "", "", 0)
  role("surfaceTint", "primary", 40, 80, "", "", "", 1)
  role("inversePrimary", "primary", 80, 40, "inverseSurface", "3 4.5 7 7", "", 0)
  colourfamily("primary", "primary"); colourfamily("secondary", "secondary"); colourfamily("tertiary", "tertiary"); colourfamily("error", "error")
  colourfamily("success", "success"); colourfamily("warning", "warning"); colourfamily("info", "info")
}

function palette(name, hue, chroma) { PHUE[name] = hue; PCHROMA[name] = chroma }

function seedargb(name,    colour) { colour = S[name]; return hct_pack(red(colour), green(colour), blue(colour)) }

function custompalette(name, token) { hct_cam_of_argb(seedargb(token)); palette(name, CAM_HUE, CAM_CHROMA) }

function palettes(    hue) {
  hct_cam_of_argb(seedargb("color.seed"))
  hue = CAM_HUE
  palette("primary", hue, 36); palette("secondary", hue, 16); palette("tertiary", hct_sanitize_degrees(hue + 60), 24)
  palette("neutral", hue, 6); palette("neutralVariant", hue, 8); palette("error", 25, 84)
  custompalette("success", "color.success"); custompalette("warning", "color.warning"); custompalette("info", "color.info")
}

function yellow(hue) { return hue >= 105 && hue < 125 }
function averageargb(first, second) {
  return hct_pack(hct_round((hct_red(first) + hct_red(second)) / 2), hct_round((hct_green(first) + hct_green(second)) / 2), hct_round((hct_blue(first) + hct_blue(second)) / 2))
}
function palettetone(name, tone) {
  if (tone == 99 && yellow(PHUE[name])) return averageargb(palettetone(name, 98), palettetone(name, 100))
  return hct_solve(PHUE[name], PCHROMA[name], tone)
}

function rawtone(name) { return tonevalue(dark ? DARK[name] : LIGHT[name]) }
function backgroundrole(name) { return BACKGROUND[name] == "highest" ? (dark ? "surfaceBright" : "surfaceDim") : BACKGROUND[name] }

function foregroundtone(background_tone, ratio,    lighter, darker, lighter_ratio, darker_ratio, negligible) {
  lighter = hct_lighter_unsafe(background_tone, ratio); darker = hct_darker_unsafe(background_tone, ratio)
  lighter_ratio = hct_ratio_of_tones(lighter, background_tone); darker_ratio = hct_ratio_of_tones(darker, background_tone)
  if (hct_round(background_tone) < 60) {
    negligible = hct_abs(lighter_ratio - darker_ratio) < 0.1 && lighter_ratio < ratio && darker_ratio < ratio
    return (lighter_ratio >= ratio || lighter_ratio >= darker_ratio || negligible) ? lighter : darker
  }
  return (darker_ratio >= ratio || darker_ratio >= lighter_ratio) ? darker : lighter
}

function pairtone(name,    split_pair, nearer, farther, near_tone, far_tone, background_tone, near_ratio, far_ratio, direction, delta) {
  split(PAIR[name], split_pair, ":")
  nearer = split_pair[1]; farther = split_pair[2]; delta = 10
  direction = dark ? 1 : -1
  near_tone = rawtone(nearer); far_tone = rawtone(farther)
  if (BACKGROUND[name] != "") {
    background_tone = tonefor(backgroundrole(name))
    near_ratio = curveget(CURVE[nearer], level); far_ratio = curveget(CURVE[farther], level)
    if (hct_ratio_of_tones(background_tone, near_tone) < near_ratio) near_tone = foregroundtone(background_tone, near_ratio)
    if (hct_ratio_of_tones(background_tone, far_tone) < far_ratio) far_tone = foregroundtone(background_tone, far_ratio)
  }
  if ((far_tone - near_tone) * direction < delta) {
    far_tone = hct_clamp(0, 100, near_tone + delta * direction)
    if ((far_tone - near_tone) * direction < delta) near_tone = hct_clamp(0, 100, far_tone - delta * direction)
  }
  if (50 <= near_tone && near_tone < 60) {
    if (direction > 0) { near_tone = 60; far_tone = far_tone > near_tone + delta * direction ? far_tone : near_tone + delta * direction }
    else { near_tone = 49; far_tone = far_tone < near_tone + delta * direction ? far_tone : near_tone + delta * direction }
  } else if (50 <= far_tone && far_tone < 60) far_tone = direction > 0 ? 60 : 49
  return name == nearer ? near_tone : far_tone
}

function plaintone(name,    answer, background_tone, desired) {
  answer = rawtone(name)
  if (BACKGROUND[name] == "" || CURVE[name] == "") return answer
  background_tone = tonefor(backgroundrole(name))
  desired = curveget(CURVE[name], level)
  if (hct_ratio_of_tones(background_tone, answer) < desired) answer = foregroundtone(background_tone, desired)
  if (ISBG[name] && 50 <= answer && answer < 60) answer = hct_ratio_of_tones(49, background_tone) >= desired ? 49 : 60
  return answer
}

function tonefor(name) {
  if (!(name in TONE)) TONE[name] = PAIR[name] != "" ? pairtone(name) : plaintone(name)
  return TONE[name]
}

function roleargb(name) { return palettetone(PALETTE[name], tonefor(name)) }

function dumptable(which,    names, count, position) {
  if (which != "roles") fail("Material has no table " which)
  count = split("background onBackground surface surfaceDim surfaceBright surfaceContainerLowest surfaceContainerLow surfaceContainer surfaceContainerHigh " \
                "surfaceContainerHighest onSurface surfaceVariant onSurfaceVariant inverseSurface inverseOnSurface outline outlineVariant shadow scrim surfaceTint " \
                "inversePrimary primary onPrimary primaryContainer onPrimaryContainer secondary onSecondary secondaryContainer onSecondaryContainer " \
                "tertiary onTertiary tertiaryContainer onTertiaryContainer error onError errorContainer onErrorContainer", names, " ")
  for (position = 1; position <= count; position++) print names[position] "\t" substr(rgba8(fromargb(roleargb(names[position]))), 1, 6)
}

function rolecolour(name) { return fromargb(roleargb(name)) }
function layer(base, over, percent) { return mix(base, over, percent) }
function overlay(over, opacity) { return setalpha(over, opacity) }

function family(prefix, name,    base, onbase, container, oncontainer) {
  base = rolecolour(name); onbase = rolecolour("on" cap(name)); container = rolecolour(name "Container"); oncontainer = rolecolour("on" cap(name) "Container")
  T[prefix] = base; T[prefix "Hover"] = layer(base, onbase, 8); T[prefix "Active"] = layer(base, onbase, 10)
  T[prefix "Bg"] = container; T[prefix "BgHover"] = layer(container, oncontainer, 8)
  T[prefix "Border"] = layer(container, base, 50); T[prefix "BorderHover"] = layer(container, base, 75)
  T[prefix "TextHover"] = base; T[prefix "Text"] = base; T[prefix "TextActive"] = base
  T[prefix "OnSolid"] = onbase
}

function neutrals(    surface, ink, variant, outline, container) {
  surface = rolecolour("surface"); ink = rolecolour("onSurface"); variant = rolecolour("onSurfaceVariant")
  T["colorBgBase"] = surface; T["colorTextBase"] = ink; T["colorShadow"] = rolecolour("shadow")
  T["colorText"] = ink; T["colorTextSecondary"] = variant; T["colorTextTertiary"] = rolecolour("outline"); T["colorTextQuaternary"] = overlay(ink, 0.38)
  T["colorFill"] = overlay(ink, 0.12); T["colorFillSecondary"] = overlay(ink, 0.08); T["colorFillTertiary"] = overlay(ink, 0.05); T["colorFillQuaternary"] = overlay(ink, 0.03)
  T["colorBgSolid"] = rolecolour("inverseSurface"); T["colorBgSolidHover"] = layer(T["colorBgSolid"], rolecolour("inverseOnSurface"), 8)
  T["colorBgSolidActive"] = layer(T["colorBgSolid"], rolecolour("inverseOnSurface"), 10)
  T["colorBgLayout"] = rolecolour("background"); T["colorBgContainer"] = rolecolour("surfaceContainerLowest"); T["colorBgElevated"] = rolecolour("surfaceContainerHigh")
  T["colorBgSpotlight"] = rolecolour("inverseSurface"); T["colorBgBlur"] = mk(0, 0, 0, 0); T["colorBgMask"] = overlay(rolecolour("scrim"), 0.32)
  T["colorBorder"] = rolecolour("outline"); T["colorBorderSecondary"] = rolecolour("outlineVariant"); T["colorBorderDisabled"] = overlay(ink, 0.12)
  T["colorWhite"] = mk(255, 255, 255, 1)
}

function aliases() {
  T["colorFillContent"] = T["colorFillSecondary"]; T["colorFillContentHover"] = T["colorFill"]; T["colorFillAlter"] = rolecolour("surfaceContainerLow")
  T["colorBgContainerDisabled"] = overlay(T["colorTextBase"], 0.12); T["colorBorderBg"] = T["colorBgContainer"]; T["colorSplit"] = rolecolour("outlineVariant")
  T["colorTextPlaceholder"] = T["colorTextSecondary"]; T["colorTextDisabled"] = T["colorTextQuaternary"]; T["colorTextHeading"] = T["colorText"]
  T["colorTextLabel"] = T["colorTextSecondary"]; T["colorTextDescription"] = T["colorTextSecondary"]; T["colorTextLightSolid"] = T["colorPrimaryOnSolid"]
  T["colorHighlight"] = T["colorError"]; T["colorBgTextHover"] = overlay(T["colorTextBase"], 0.08); T["colorBgTextActive"] = overlay(T["colorTextBase"], 0.12)
  T["colorIcon"] = T["colorTextSecondary"]; T["colorIconHover"] = T["colorText"]
  T["colorErrorOutline"] = layer(T["colorBgContainer"], T["colorError"], 24); T["colorWarningOutline"] = layer(T["colorBgContainer"], T["colorWarning"], 24)
  T["controlItemBgHover"] = T["colorBgTextHover"]; T["controlItemBgActive"] = rolecolour("secondaryContainer")
  T["controlItemBgActiveHover"] = layer(T["controlItemBgActive"], rolecolour("onSecondaryContainer"), 8)
  T["controlItemBgActiveDisabled"] = T["colorFill"]; T["controlTmpOutline"] = T["colorFillQuaternary"]; T["controlOutline"] = rolecolour("secondaryContainer")
}

function colourmap(    link) {
  neutrals()
  family("colorPrimary", "primary"); family("colorSuccess", "success"); family("colorWarning", "warning"); family("colorError", "error"); family("colorInfo", "info")
  T["colorLink"] = T["colorPrimary"]; T["colorLinkHover"] = T["colorPrimaryHover"]; T["colorLinkActive"] = T["colorPrimaryActive"]
  T["colorErrorBgFilledHover"] = layer(T["colorErrorBg"], rolecolour("onErrorContainer"), 8)
  T["colorErrorBgActive"] = layer(T["colorErrorBg"], rolecolour("onErrorContainer"), 10)
  aliases()
}

function chartshade(name, back, ratio,    tone) {
  tone = dark ? 80 : 40
  if (hct_ratio_of_tones(tone, back) < ratio) tone = foregroundtone(back, ratio)
  return fromargb(palettetone(name, tone))
}

function chartseries(token, back, ratio) {
  if (hct_ratio_of_tones(hct_lstar_from_argb(seedargb(token)), back) >= ratio) return S[token]
  custompalette(token, token)
  return fromargb(palettetone(token, foregroundtone(back, ratio)))
}

function charts(    names, count, i, ratio, back) {
  ratio = HIGH ? 4.5 : 3
  back = tonefor("surfaceContainerLowest")
  count = split("blue orange cyan gold magenta green purple red", names, " ")
  for (i = 1; i <= count; i++) T["chartCategory" i] = chartseries("color.chart." names[i], back, ratio)
  custompalette("cool", "color.chart.cool"); custompalette("warm", "color.chart.warm")
  T["chartSequentialLow"] = fromargb(palettetone("cool", dark ? 30 : 90))
  T["chartSequentialHigh"] = chartshade("cool", back, ratio)
  T["chartDivergingLow"] = chartshade("warm", back, ratio)
  T["chartDivergingMiddle"] = fromargb(palettetone("neutral", dark ? 30 : 90))
  T["chartDivergingHigh"] = T["chartSequentialHigh"]
  T["scrollbarTrack"] = overlay(T["colorTextBase"], 0.08)
}

function states() {
  T["colorStateHover"] = overlay(T["colorTextBase"], 0.08); T["colorStateFocus"] = overlay(T["colorTextBase"], 0.1); T["colorStatePressed"] = overlay(T["colorTextBase"], 0.1)
  T["colorFocusRing"] = rolecolour("secondary"); T["colorErrorFocusRing"] = T["colorError"]
  T["colorReadOnlyFill"] = rolecolour("surfaceContainerLow"); T["colorReadOnlyBorder"] = rolecolour("outlineVariant")
  T["colorLoadingOverlay"] = overlay(rolecolour("surface"), S["opacity.loading"]); T["colorLoadingSkeleton"] = overlay(T["colorTextBase"], 0.08)
  T["focusRingWidth"] = S["focus.width"]; T["focusRingOffset"] = S["focus.offset"]
  T["stateOpacityHover"] = 0.08; T["stateOpacityFocus"] = 0.1; T["stateOpacityPressed"] = 0.1; T["stateOpacityDragged"] = 0.16
  T["stateOpacityDisabledContent"] = 0.38; T["stateOpacityDisabledContainer"] = 0.12
  T["controlHitSize"] = T["controlHeight"] < 24 ? 24 : T["controlHeight"]
  T["scrollbarSize"] = 6; T["scrollbarHoverSize"] = 12
  T["colorBgPopup"] = rolecolour("surfaceContainer"); T["colorFillAlterSolid"] = rolecolour("surfaceContainer"); T["colorTextButton"] = T["colorPrimary"]
  T["controlInteractiveSize"] = S["checkbox.size"]
}

function grown(spec) {
  spec += T["typeBodyMediumHeight"] - S["type.bodyMedium.height"] - (compact ? 8 : 0)
  return spec < T["controlHeight"] ? T["controlHeight"] : spec
}

function controlparts() {
  T["buttonRadius"] = T["shapeFull"]; T["buttonPaddingInline"] = 24; T["buttonFontWeight"] = 500
  T["fieldHeight"] = grown(56); T["fieldRadius"] = T["shapeExtraSmall"]; T["fieldPaddingInline"] = 16
  T["fieldFontSize"] = T["typeBodyLargeSize"]; T["fieldLineHeight"] = T["typeBodyLargeHeight"]
  T["checkboxRadius"] = 2; T["checkboxStroke"] = 2; T["radioSize"] = 20
  T["switchTrackWidth"] = 52; T["switchTrackHeight"] = 32; T["switchHandleSize"] = 16; T["switchHandleSizeChecked"] = 24
  T["tabBarHeight"] = grown(48); T["tabIndicatorHeight"] = 3; T["listItemHeight"] = grown(56)
}

function surfaceparts() {
  T["cardRadius"] = T["shapeMedium"]; T["cardPadding"] = 16
  T["dialogRadius"] = T["shapeExtraLarge"]; T["dialogPaddingInline"] = 24; T["dialogPaddingBlock"] = 24
  T["dialogTitleSize"] = T["typeHeadlineSmallSize"]; T["dialogTitleHeight"] = T["typeHeadlineSmallHeight"]; T["dialogTitleWeight"] = 400
  T["menuRadius"] = T["shapeExtraSmall"]; T["menuPadding"] = 8; T["menuItemHeight"] = grown(48); T["menuItemRadius"] = 0; T["markRadius"] = 255
  T["menuItemPaddingInline"] = 12; T["tableRowHeight"] = grown(52); T["tableHeaderHeight"] = grown(56); T["tableCellPaddingInline"] = 16
}

function typeroles(    names, count, position, name) {
  count = split("DisplayLarge DisplayMedium DisplaySmall HeadlineLarge HeadlineMedium HeadlineSmall TitleLarge TitleMedium TitleSmall " \
                "BodyLarge BodyMedium BodySmall LabelLarge LabelMedium LabelSmall", names, " ")
  for (position = 1; position <= count; position++) {
    name = names[position]
    typescale(name, S["type." tolower(substr(name, 1, 1)) substr(name, 2) ".size"], S["type." tolower(substr(name, 1, 1)) substr(name, 2) ".height"])
  }
}

function ratio(size_name, height_name) { return T[height_name] / T[size_name] }

function fonts() {
  typeroles()
  T["fontSize"] = T["typeBodyMediumSize"]; T["fontSizeSM"] = T["typeBodySmallSize"]; T["fontSizeLG"] = T["typeBodyLargeSize"]; T["fontSizeXL"] = T["typeTitleLargeSize"]
  T["fontSizeHeading1"] = T["typeDisplaySmallSize"]; T["fontSizeHeading2"] = T["typeHeadlineLargeSize"]; T["fontSizeHeading3"] = T["typeHeadlineMediumSize"]
  T["fontSizeHeading4"] = T["typeHeadlineSmallSize"]; T["fontSizeHeading5"] = T["typeTitleLargeSize"]
  T["lineHeight"] = ratio("typeBodyMediumSize", "typeBodyMediumHeight"); T["lineHeightSM"] = ratio("typeBodySmallSize", "typeBodySmallHeight")
  T["lineHeightLG"] = ratio("typeBodyLargeSize", "typeBodyLargeHeight"); T["lineHeightHeading1"] = ratio("typeDisplaySmallSize", "typeDisplaySmallHeight")
  T["lineHeightHeading2"] = ratio("typeHeadlineLargeSize", "typeHeadlineLargeHeight"); T["lineHeightHeading3"] = ratio("typeHeadlineMediumSize", "typeHeadlineMediumHeight")
  T["lineHeightHeading4"] = ratio("typeHeadlineSmallSize", "typeHeadlineSmallHeight"); T["lineHeightHeading5"] = ratio("typeTitleLargeSize", "typeTitleLargeHeight")
  T["fontHeight"] = T["typeBodyMediumHeight"]; T["fontHeightSM"] = T["typeBodySmallHeight"]; T["fontHeightLG"] = T["typeBodyLargeHeight"]
  T["fontSizeIcon"] = rnd(S["icon.size"] * SCALE); T["fontWeightStrong"] = S["font.weightStrong"]
}

function shapes() {
  T["shapeExtraSmall"] = S["shape.extraSmall"]; T["shapeSmall"] = S["shape.small"]; T["shapeMedium"] = S["shape.medium"]
  T["shapeLarge"] = S["shape.large"]; T["shapeExtraLarge"] = S["shape.extraLarge"]; T["shapeFull"] = S["shape.full"]
  T["borderRadiusXS"] = T["shapeExtraSmall"]; T["borderRadiusSM"] = T["shapeSmall"]; T["borderRadius"] = T["shapeMedium"]
  T["borderRadiusLG"] = T["shapeLarge"]; T["borderRadiusOuter"] = T["shapeExtraSmall"]
}

function commons(    line) {
  line = S["line.width"]
  motion(S["motion.fast"], S["motion.mid"], S["motion.slow"], "motion.standard")
  T["lineWidth"] = line; T["lineWidthBold"] = line * 2; T["lineWidthFocus"] = S["focus.width"]; T["controlOutlineWidth"] = S["focus.width"]
  T["zIndexBase"] = S["zIndex.base"]; T["zIndexPopupBase"] = S["zIndex.popupBase"]; T["opacityLoading"] = S["opacity.loading"]
  T["screenXS"] = 360; T["screenSM"] = 600; T["screenMD"] = 840; T["screenLG"] = 1200; T["screenXL"] = 1600; T["screenXXL"] = 1920; T["screenXXXL"] = 2560
}

function sizes(    height) {
  height = S["control.height"] + T["typeBodyMediumHeight"] - S["type.bodyMedium.height"]
  if (compact) { compactsizes(); controlheights(height) }
  else { controlsizes(); controlheights(height) }
}

function shadows() {
  shadowlayers("boxShadowTertiary", "0 1 2 0 0 1 3 1 0 0 0 0", "0.3 0.15 0")
  shadowlayers("boxShadowCard", "0 1 2 0 0 2 6 2 0 0 0 0", "0.3 0.15 0")
  shadowlayers("boxShadow", "0 1 3 0 0 4 8 3 0 0 0 0", "0.3 0.15 0")
}

function resolve() {
  roles()
  palettes()
  commons()
  fonts()
  shapes()
  sizes()
  spacing()
  if (dump != "") return
  colourmap()
  charts()
  states()
  shadows()
  controlparts()
  surfaceparts()
  T["colorPrimaryBgHover"] = legible(T["colorPrimaryBgHover"], T["colorBgContainer"], T["colorText"], 4.5)
  T["controlItemBgActive"] = legible(T["controlItemBgActive"], T["colorBgContainer"], T["colorText"], 4.5)
  T["colorMarkSign"] = T["controlItemBgActive"]; T["colorMarkText"] = T["colorText"]
  T["colorPageActive"] = T["controlItemBgActive"]; T["colorPageActiveBorder"] = T["controlItemBgActive"]
}
