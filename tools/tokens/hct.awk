# tools/tokens/hct.awk: the HCT colour space for the theme compiler (tools/tokens/resolve.sh). A port of the Apache-2.0 sources of
# material-foundation/material-color-utilities 0.4.0 (typescript: utils/color_utils, utils/math_utils, hct/viewing_conditions, hct/cam16,
# hct/hct_solver, contrast/contrast), pinned in tools/tokens/reference/README.md. Colours here are packed ARGB numbers (0xff000000 + r * 65536 +
# g * 256 + b), as in the original; tones, hues and chromas are plain numbers. Call hct_init() once from a BEGIN rule.
function hct_floor(x) { return x == int(x) ? x : (x < 0 ? int(x) - 1 : int(x)) }
function hct_ceil(x) { return -hct_floor(-x) }
function hct_round(x) { return hct_floor(x + 0.5) }
function hct_clamp(low, high, x) { return x < low ? low : (x > high ? high : x) }
function hct_abs(x) { return x < 0 ? -x : x }
function hct_signum(x) { return x < 0 ? -1 : (x == 0 ? 0 : 1) }
function hct_sanitize_degrees(degrees) { degrees = degrees % 360; return degrees < 0 ? degrees + 360 : degrees }
function hct_lerp(start, stop, amount) { return (1 - amount) * start + amount * stop }

function hct_linearized(component,    normalized) {
  normalized = component / 255
  return normalized <= 0.040449936 ? normalized / 12.92 * 100 : ((normalized + 0.055) / 1.055) ^ 2.4 * 100
}
function hct_delinearized_real(component,    normalized) {
  normalized = component / 100
  return (normalized <= 0.0031308 ? normalized * 12.92 : 1.055 * normalized ^ (1 / 2.4) - 0.055) * 255
}
function hct_delinearized(component) { return hct_clamp(0, 255, hct_round(hct_delinearized_real(component))) }
function hct_pack(red, green, blue) { return 4278190080 + red * 65536 + green * 256 + blue }
function hct_red(argb) { return int(argb % 16777216 / 65536) }
function hct_green(argb) { return int(argb % 65536 / 256) }
function hct_blue(argb) { return argb % 256 }
function hct_from_linrgb(red, green, blue) { return hct_pack(hct_delinearized(red), hct_delinearized(green), hct_delinearized(blue)) }
function hct_lab_f(t) { return t > 216 / 24389 ? t ^ (1 / 3) : (24389 / 27 * t + 16) / 116 }
function hct_lab_inverse(ft,    cubed) { cubed = ft * ft * ft; return cubed > 216 / 24389 ? cubed : (116 * ft - 16) / (24389 / 27) }
function hct_y_from_lstar(lstar) { return 100 * hct_lab_inverse((lstar + 16) / 116) }
function hct_lstar_from_y(y) { return hct_lab_f(y / 100) * 116 - 16 }
function hct_argb_from_lstar(lstar,    component) { component = hct_delinearized(hct_y_from_lstar(lstar)); return hct_pack(component, component, component) }
function hct_lstar_from_argb(argb) {
  return hct_lstar_from_y(0.2126 * hct_linearized(hct_red(argb)) + 0.7152 * hct_linearized(hct_green(argb)) + 0.0722 * hct_linearized(hct_blue(argb)))
}

function hct_init(    index_, f, c, d, k, k4, k4f, white_y, luminance, factor_r, factor_g, factor_b) {
  HCT_PI = 3.14159265358979323846
  split("0.001200833568784504 0.002389694492170889 0.0002795742885861124 0.0005891086651375999 0.0029785502573438758 0.0003270666104008398 " \
        "0.00010146692491640572 0.0005364214359186694 0.0032979401770712076", HCT_SCALED, " ")
  split("1373.2198709594231 -1100.4251190754821 -7.278681089101213 -271.815969077903 559.6580465940733 -32.46047482791194 " \
        "1.9622899599665666 -57.173814538844006 308.7233197812385", HCT_LINRGB, " ")
  for (index_ = 0; index_ < 255; index_++) HCT_PLANE[index_] = hct_linearized(index_ + 0.5)
  white_y = 100
  HCT_WHITE_X = 95.047; HCT_WHITE_Z = 108.883
  luminance = (200 / HCT_PI) * hct_y_from_lstar(50) / 100
  HCT_RW = HCT_WHITE_X * 0.401288 + white_y * 0.650173 + HCT_WHITE_Z * -0.051461
  HCT_GW = HCT_WHITE_X * -0.250268 + white_y * 1.204414 + HCT_WHITE_Z * 0.045854
  HCT_BW = HCT_WHITE_X * -0.002079 + white_y * 0.048952 + HCT_WHITE_Z * 0.953127
  f = 0.8 + 2 / 10
  c = f >= 0.9 ? hct_lerp(0.59, 0.69, (f - 0.9) * 10) : hct_lerp(0.525, 0.59, (f - 0.8) * 10)
  d = hct_clamp(0, 1, f * (1 - (1 / 3.6) * exp((-luminance - 42) / 92)))
  HCT_C = c
  HCT_NC = f
  HCT_DR = d * (100 / HCT_RW) + 1 - d
  HCT_DG = d * (100 / HCT_GW) + 1 - d
  HCT_DB = d * (100 / HCT_BW) + 1 - d
  k = 1 / (5 * luminance + 1)
  k4 = k * k * k * k
  k4f = 1 - k4
  HCT_FL = k4 * luminance + 0.1 * k4f * k4f * (5 * luminance) ^ (1 / 3)
  HCT_N = hct_y_from_lstar(50) / white_y
  HCT_Z = 1.48 + sqrt(HCT_N)
  HCT_NBB = 0.725 / HCT_N ^ 0.2
  HCT_NCB = HCT_NBB
  factor_r = (HCT_FL * HCT_DR * HCT_RW / 100) ^ 0.42
  factor_g = (HCT_FL * HCT_DG * HCT_GW / 100) ^ 0.42
  factor_b = (HCT_FL * HCT_DB * HCT_BW / 100) ^ 0.42
  HCT_AW = (2 * (400 * factor_r / (factor_r + 27.13)) + 400 * factor_g / (factor_g + 27.13) + 0.05 * (400 * factor_b / (factor_b + 27.13))) * HCT_NBB
}

function hct_adapt(component,    factor) {
  factor = hct_abs(component) ^ 0.42
  return hct_signum(component) * 400 * factor / (factor + 27.13)
}
function hct_hue_of(red, green, blue,    adapted_r, adapted_g, adapted_b, first, second) {
  adapted_r = hct_adapt(red * HCT_SCALED[1] + green * HCT_SCALED[2] + blue * HCT_SCALED[3])
  adapted_g = hct_adapt(red * HCT_SCALED[4] + green * HCT_SCALED[5] + blue * HCT_SCALED[6])
  adapted_b = hct_adapt(red * HCT_SCALED[7] + green * HCT_SCALED[8] + blue * HCT_SCALED[9])
  first = (11 * adapted_r + -12 * adapted_g + adapted_b) / 11
  second = (adapted_r + adapted_g - 2 * adapted_b) / 9
  return atan2(second, first)
}
function hct_sanitize_radians(angle) { return (angle + HCT_PI * 8) % (HCT_PI * 2) }
function hct_cyclic(first, second, third) { return hct_sanitize_radians(second - first) < hct_sanitize_radians(third - first) }
function hct_bounded(x) { return x >= 0 && x <= 100 }

function hct_vertex(y, n,    coord_a, coord_b, red, green, blue) {
  coord_a = n % 4 <= 1 ? 0 : 100
  coord_b = n % 2 == 0 ? 0 : 100
  if (n < 4) { green = coord_a; blue = coord_b; red = (y - green * 0.7152 - blue * 0.0722) / 0.2126 }
  else if (n < 8) { blue = coord_a; red = coord_b; green = (y - red * 0.2126 - blue * 0.0722) / 0.7152 }
  else { red = coord_a; green = coord_b; blue = (y - red * 0.2126 - green * 0.7152) / 0.0722 }
  VERTEX[1] = red; VERTEX[2] = green; VERTEX[3] = blue
  return hct_bounded(n < 4 ? red : (n < 8 ? green : blue))
}

function hct_copy(from, to,    axis) { for (axis = 1; axis <= 3; axis++) to[axis] = from[axis] }
function hct_hue_array(point) { return hct_hue_of(point[1], point[2], point[3]) }

function hct_segment(y, target_hue,    n, initialized, uncut, mid_hue, left_hue, right_hue) {
  initialized = 0; uncut = 1
  SEG_L[1] = -1; SEG_L[2] = -1; SEG_L[3] = -1; SEG_R[1] = -1; SEG_R[2] = -1; SEG_R[3] = -1
  for (n = 0; n < 12; n++) {
    if (!hct_vertex(y, n)) continue
    mid_hue = hct_hue_array(VERTEX)
    if (!initialized) { hct_copy(VERTEX, SEG_L); hct_copy(VERTEX, SEG_R); left_hue = mid_hue; right_hue = mid_hue; initialized = 1; continue }
    if (uncut || hct_cyclic(left_hue, mid_hue, right_hue)) {
      uncut = 0
      if (hct_cyclic(left_hue, target_hue, mid_hue)) { hct_copy(VERTEX, SEG_R); right_hue = mid_hue }
      else { hct_copy(VERTEX, SEG_L); left_hue = mid_hue }
    }
  }
}

function hct_plane_below(x) { return hct_floor(x - 0.5) }
function hct_plane_above(x) { return hct_ceil(x - 0.5) }

function hct_set_coordinate(coordinate, axis,    amount, point) {
  amount = (coordinate - LIM_L[axis]) / (LIM_R[axis] - LIM_L[axis])
  for (point = 1; point <= 3; point++) MIDPT[point] = LIM_L[point] + (LIM_R[point] - LIM_L[point]) * amount
}

function hct_refine_axis(axis, target_hue,    l_plane, r_plane, step, m_plane, mid_hue, left_hue) {
  l_plane = -1; r_plane = 255
  if (LIM_L[axis] < LIM_R[axis]) { l_plane = hct_plane_below(hct_delinearized_real(LIM_L[axis])); r_plane = hct_plane_above(hct_delinearized_real(LIM_R[axis])) }
  else { l_plane = hct_plane_above(hct_delinearized_real(LIM_L[axis])); r_plane = hct_plane_below(hct_delinearized_real(LIM_R[axis])) }
  left_hue = hct_hue_array(LIM_L)
  for (step = 0; step < 8; step++) {
    if (hct_abs(r_plane - l_plane) <= 1) break
    m_plane = hct_floor((l_plane + r_plane) / 2)
    hct_set_coordinate(HCT_PLANE[m_plane], axis)
    mid_hue = hct_hue_array(MIDPT)
    if (hct_cyclic(left_hue, target_hue, mid_hue)) { hct_copy(MIDPT, LIM_R); r_plane = m_plane }
    else { hct_copy(MIDPT, LIM_L); left_hue = mid_hue; l_plane = m_plane }
  }
}

function hct_limit(y, target_hue,    axis) {
  hct_segment(y, target_hue)
  hct_copy(SEG_L, LIM_L); hct_copy(SEG_R, LIM_R)
  for (axis = 1; axis <= 3; axis++) if (LIM_L[axis] != LIM_R[axis]) hct_refine_axis(axis, target_hue)
  LIM_M[1] = (LIM_L[1] + LIM_R[1]) / 2; LIM_M[2] = (LIM_L[2] + LIM_R[2]) / 2; LIM_M[3] = (LIM_L[3] + LIM_R[3]) / 2
}

function hct_inverse_adapt(adapted,    magnitude, base) {
  magnitude = hct_abs(adapted)
  base = 27.13 * magnitude / (400 - magnitude)
  if (base < 0) base = 0
  return hct_signum(adapted) * base ^ (1 / 0.42)
}

function hct_exact(hue_radians, chroma, y,    j, inner, e_hue, p1, h_sin, h_cos, round_, j_norm, alpha, t, ac, p2, gamma, a, b, r_a, g_a, b_a, r_c, g_c, b_c, red, green, blue, fnj) {
  j = sqrt(y) * 11
  inner = 1 / (1.64 - 0.29 ^ HCT_N) ^ 0.73
  e_hue = 0.25 * (cos(hue_radians + 2) + 3.8)
  p1 = e_hue * (50000 / 13) * HCT_NC * HCT_NCB
  h_sin = sin(hue_radians); h_cos = cos(hue_radians)
  for (round_ = 0; round_ < 5; round_++) {
    j_norm = j / 100
    alpha = (chroma == 0 || j == 0) ? 0 : chroma / sqrt(j_norm)
    t = (alpha * inner) ^ (1 / 0.9)
    ac = HCT_AW * j_norm ^ (1 / HCT_C / HCT_Z)
    p2 = ac / HCT_NBB
    gamma = 23 * (p2 + 0.305) * t / (23 * p1 + 11 * t * h_cos + 108 * t * h_sin)
    a = gamma * h_cos; b = gamma * h_sin
    r_a = (460 * p2 + 451 * a + 288 * b) / 1403
    g_a = (460 * p2 - 891 * a - 261 * b) / 1403
    b_a = (460 * p2 - 220 * a - 6300 * b) / 1403
    r_c = hct_inverse_adapt(r_a); g_c = hct_inverse_adapt(g_a); b_c = hct_inverse_adapt(b_a)
    red = r_c * HCT_LINRGB[1] + g_c * HCT_LINRGB[2] + b_c * HCT_LINRGB[3]
    green = r_c * HCT_LINRGB[4] + g_c * HCT_LINRGB[5] + b_c * HCT_LINRGB[6]
    blue = r_c * HCT_LINRGB[7] + g_c * HCT_LINRGB[8] + b_c * HCT_LINRGB[9]
    if (red < 0 || green < 0 || blue < 0) return 0
    fnj = 0.2126 * red + 0.7152 * green + 0.0722 * blue
    if (fnj <= 0) return 0
    if (round_ == 4 || hct_abs(fnj - y) < 0.002) {
      if (red > 100.01 || green > 100.01 || blue > 100.01) return 0
      return hct_from_linrgb(red, green, blue)
    }
    j = j - (fnj - y) * j / (2 * fnj)
  }
  return 0
}

function hct_solve(hue, chroma, lstar,    y, hue_radians, answer) {
  if (chroma < 0.0001 || lstar < 0.0001 || lstar > 99.9999) return hct_argb_from_lstar(lstar)
  hue = hct_sanitize_degrees(hue)
  hue_radians = hue / 180 * HCT_PI
  y = hct_y_from_lstar(lstar)
  answer = hct_exact(hue_radians, chroma, y)
  if (answer != 0) return answer
  hct_limit(y, hue_radians)
  return hct_from_linrgb(LIM_M[1], LIM_M[2], LIM_M[3])
}

function hct_cam_of_argb(argb,    lin_r, lin_g, lin_b, x, y, z, adapted_r, adapted_g, adapted_b, first, second, plain, hue_radians, ac, j, h_prime, e_hue, p1, t, alpha) {
  lin_r = hct_linearized(hct_red(argb)); lin_g = hct_linearized(hct_green(argb)); lin_b = hct_linearized(hct_blue(argb))
  x = 0.41233895 * lin_r + 0.35762064 * lin_g + 0.18051042 * lin_b
  y = 0.2126 * lin_r + 0.7152 * lin_g + 0.0722 * lin_b
  z = 0.01932141 * lin_r + 0.11916382 * lin_g + 0.95034478 * lin_b
  adapted_r = hct_adapt_viewed(HCT_DR * (0.401288 * x + 0.650173 * y - 0.051461 * z))
  adapted_g = hct_adapt_viewed(HCT_DG * (-0.250268 * x + 1.204414 * y + 0.045854 * z))
  adapted_b = hct_adapt_viewed(HCT_DB * (-0.002079 * x + 0.048952 * y + 0.953127 * z))
  first = (11 * adapted_r - 12 * adapted_g + adapted_b) / 11
  second = (adapted_r + adapted_g - 2 * adapted_b) / 9
  plain = (20 * adapted_r + 20 * adapted_g + 21 * adapted_b) / 20
  CAM_HUE = hct_sanitize_degrees(atan2(second, first) * 180 / HCT_PI)
  hue_radians = CAM_HUE * HCT_PI / 180
  ac = (40 * adapted_r + 20 * adapted_g + adapted_b) / 20 * HCT_NBB
  j = 100 * (ac / HCT_AW) ^ (HCT_C * HCT_Z)
  h_prime = CAM_HUE < 20.14 ? CAM_HUE + 360 : CAM_HUE
  e_hue = 0.25 * (cos(h_prime * HCT_PI / 180 + 2) + 3.8)
  p1 = (50000 / 13) * e_hue * HCT_NC * HCT_NCB
  t = p1 * sqrt(first * first + second * second) / (plain + 0.305)
  alpha = t ^ 0.9 * (1.64 - 0.29 ^ HCT_N) ^ 0.73
  CAM_CHROMA = alpha * sqrt(j / 100)
}
function hct_adapt_viewed(cone,    factor) {
  factor = (HCT_FL * hct_abs(cone) / 100) ^ 0.42
  return hct_signum(cone) * 400 * factor / (factor + 27.13)
}

function hct_ratio_of_ys(first, second,    lighter, darker) {
  lighter = first > second ? first : second
  darker = lighter == second ? first : second
  return (lighter + 5) / (darker + 5)
}
function hct_ratio_of_tones(first, second) { return hct_ratio_of_ys(hct_y_from_lstar(hct_clamp(0, 100, first)), hct_y_from_lstar(hct_clamp(0, 100, second))) }
function hct_lighter(tone, ratio,    dark_y, light_y, real, answer) {
  if (tone < 0 || tone > 100) return -1
  dark_y = hct_y_from_lstar(tone)
  light_y = ratio * (dark_y + 5) - 5
  real = hct_ratio_of_ys(light_y, dark_y)
  if (real < ratio && hct_abs(real - ratio) > 0.04) return -1
  answer = hct_lstar_from_y(light_y) + 0.4
  return (answer < 0 || answer > 100) ? -1 : answer
}
function hct_darker(tone, ratio,    light_y, dark_y, real, answer) {
  if (tone < 0 || tone > 100) return -1
  light_y = hct_y_from_lstar(tone)
  dark_y = ((light_y + 5) / ratio) - 5
  real = hct_ratio_of_ys(light_y, dark_y)
  if (real < ratio && hct_abs(real - ratio) > 0.04) return -1
  answer = hct_lstar_from_y(dark_y) - 0.4
  return (answer < 0 || answer > 100) ? -1 : answer
}
function hct_lighter_unsafe(tone, ratio,    answer) { answer = hct_lighter(tone, ratio); return answer < 0 ? 100 : answer }
function hct_darker_unsafe(tone, ratio,    answer) { answer = hct_darker(tone, ratio); return answer < 0 ? 0 : answer }
