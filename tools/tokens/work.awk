# tools/tokens/work.awk: the work theme (docs/theme.md), loaded on top of common.awk and ant.awk by tools/tokens/resolve.sh.
# Reuses Ant's derivation functions, lays every given.<slot> value from the token files over the result (refusing names that are not in
# theme/slots.txt), runs Ant's highcontrast() and accessible() from those colours, and in normal contrast restores the given values at the end.
# In high contrast the main button is as dark or light as the text, so its hover and pressed
# steps go toward the container, and a link keeps its own colour, made strong enough (work_ink_parts).
BEGIN {
  defer_emit = 1
}

function load_slots(    line, fields) {
  while ((getline line < slots) > 0) {
    split(line, fields, " ")
    if (fields[2] != "") SLOT_KIND[fields[2]] = fields[1]
  }
  close(slots)
}

function overlay_given_colours(    key, name) {
  for (key in S) {
    if (substr(key, 1, 6) != "given.") continue
    name = substr(key, 7)
    if (!(name in SLOT_KIND)) fail("unknown given slot " name)
    if (SLOT_KIND[name] == "colour") T[name] = S[key]
  }
}

function scale_pair(size_name, height_name) {
  T[size_name] = rnd(S["given." size_name] * SCALE)
  T[height_name] = T[size_name] + (S["given." height_name] - S["given." size_name])
}

function overlay_given_metrics(    key, name) {
  for (key in S) {
    if (substr(key, 1, 6) != "given.") continue
    name = substr(key, 7)
    if (!(name in SLOT_KIND)) fail("unknown given slot " name)
    if (SLOT_KIND[name] == "metric") T[name] = S[key]
  }
  scale_pair("fontSize", "fontHeight")
  scale_pair("fontSizeSM", "fontHeightSM")
  scale_pair("typeTitleLargeSize", "typeTitleLargeHeight")
  scale_pair("typeHeadlineSmallSize", "typeHeadlineSmallHeight")
  scale_pair("typeHeadlineLargeSize", "typeHeadlineLargeHeight")
  T["fontSizeIcon"] = T["fontSizeSM"]
  T["typeTitleSmallSize"] = T["fontSize"]; T["typeTitleSmallHeight"] = T["fontHeight"]
  T["typeBodyMediumSize"] = T["fontSize"]; T["typeBodyMediumHeight"] = T["fontHeight"]
  T["typeBodySmallSize"] = T["fontSizeSM"]; T["typeBodySmallHeight"] = T["fontHeightSM"]
  T["typeLabelLargeSize"] = T["fontSize"]; T["typeLabelLargeHeight"] = T["fontHeight"]
  T["typeLabelMediumSize"] = T["fontSizeSM"]; T["typeLabelMediumHeight"] = T["fontHeightSM"]
  T["typeLabelSmallSize"] = T["fontSizeSM"]; T["typeLabelSmallHeight"] = T["fontHeightSM"]
  controlheights(S["given.controlHeight"] + T["fontHeight"] - S["given.fontHeight"])
  T["radioSize"] = T["controlInteractiveSize"]
  T["controlHitSize"] = T["controlHeight"] < 24 ? 24 : T["controlHeight"]
  T["motionDurationMid"] = REDUCED ? 0 : S["given.motionDurationMid"]
}

function work_shadows() {
  SHADOW["boxShadow", 1] = "0 8 24 0 " rgba8(S["color.shadow"])
  SHADOW["boxShadow", 2] = "0 0 0 0 00000000"
  SHADOW["boxShadow", 3] = "0 0 0 0 00000000"
}

function work_error_solid(    away) {
  T["colorErrorOnSolid"] = solidtext(T["colorError"])
  away = HIGH || luminance(T["colorErrorOnSolid"]) > 0.5 ? mk(0, 0, 0, 1) : mk(255, 255, 255, 1)
  T["colorErrorHover"] = mix(T["colorError"], away, 15)
  T["colorErrorActive"] = mix(T["colorError"], away, 30)
}

function work_ink_parts(link,    ground) {
  ground = overlaid(T["colorFillTertiary"], T["colorBgContainer"])
  T["colorLink"] = legible(legible(link, setalpha(T["colorTextBase"], 1), T["colorBgLayout"], 7), setalpha(T["colorTextBase"], 1), ground, 7)
  T["colorPrimaryHover"] = mix(T["colorPrimary"], T["colorBgContainer"], 15)
  T["colorPrimaryActive"] = mix(T["colorPrimary"], T["colorBgContainer"], 30)
}

function work_resolve(    saved_success, saved_warning, saved_error, saved_link) {
  load_slots()
  commons()
  fonts()
  sizes()
  spacing()
  colourmap()
  aliases()
  states()
  overlay_given_colours()
  charts()
  typescales()
  shapes()
  shadows()
  controlparts()
  surfaceparts()
  overlay_given_metrics()
  work_shadows()
  if (HIGH) {
    saved_link = T["colorLink"]
    saved_success = T["colorSuccessText"]
    saved_warning = T["colorWarningText"]
    saved_error = T["colorErrorText"]
    highcontrast()
    T["colorSuccessText"] = saved_success
    T["colorWarningText"] = saved_warning
    T["colorErrorText"] = saved_error
    T["colorTextButton"] = T["colorText"]
  }
  accessible()
  if (HIGH) work_ink_parts(saved_link)
  else overlay_given_colours()
  work_error_solid()
}

END {
  if (failed) exit 2
  work_resolve()
  if (dump != "") dumptable(dump)
  else emit()
}
