# Themes

A theme is a set of `static const` tables built from DTCG 2025.10 token files by the build-time resolver (`tools/tokens`). Components read
semantic **slots** by index (`theme/theme_slots.h`); Ant Design and Material 3 fill the same slots, so switching the theme at run time changes
values and no component code.

## Pipeline

```
theme/tokens/<theme>/*.tokens.json   seed, light, dark and density files (DTCG 2025.10)
theme/matrix.json                    themes, their files, and the axes (modes, densities, text scales, contrasts, motions)
theme/slots.txt                      the slots: colour, ratio, metric, shadow (order = enum order of theme_slots.h)
  tools/tokens/resolve.sh            one theme x mode x density x axes -> slot values   (hct.awk, common.awk, ant.awk | material.awk)
  tools/tokens/generate.sh           -> theme_slots.h, theme_axes.h, src/<theme>_palettes.c, src/<theme>_metrics.c, src/registry.c (committed)
```

`tools/tokens/tests/tokens_test.sh` fails when the committed files are stale. The resolver is POSIX awk (mawk and gawk give the same output), jq
and bash. Run `tools/tokens/generate.sh theme/matrix.json` after changing tokens, slots or the matrix.

## Tables

Colours depend on theme, mode and contrast; lengths, durations and the type scale on theme, density, text scale and motion. The generator
checks that on every table. So there are two table families, not one per combination:

| Family | Index | Content | Size now |
|---|---|---|---|
| `jui_theme_palette` | mode x contrast | 113 colours (0xRRGGBBAA), 6 ratios (thousandths), 3 shadows of 3 layers | 572 B, 8 per theme |
| `jui_theme_metrics` | density x text scale x motion | 125 integers (pixels, milliseconds, thousandths) | 250 B, 18 per theme |

Both themes together: about 13 KB of read-only data. `jui_theme_select(request, &mode)` fills a caller-owned `jui_theme_mode` (two pointers and
the chosen axes; no allocation); `jui_theme_colour`, `jui_theme_ratio`, `jui_theme_metric` and `jui_theme_shadow_of` read it. The request carries
theme, mode, density and the user's preferences: `high_contrast`, `reduced_motion` and `text_scale_percent` (the nearest declared step, 100, 150 or
200, is used).

## Axes

| Axis | Values | What changes |
|---|---|---|
| mode | light, dark | palette |
| density | touch, comfortable, compact | control heights, spacing ladder, hit size, (Ant touch: 16 px text) |
| text scale | 100, 150, 200 | font sizes, line heights, type scale and icon size scale; control heights grow by the extra line height so text still fits; spacing stays |
| contrast | normal, high | palette: text and accents reach WCAG AAA (7:1) on the container colour, borders 3:1, placeholder 4.5:1 |
| motion | full, reduced | the three `motionDuration` metrics are 0; the easing `motionEaseX1`, `Y1`, `X2`, `Y2` (thousandths of a cubic Bézier, from the seed's DTCG `cubicBezier`: Ant `motion.easeInOut` 0.645, 0.045, 0.355, 1; Material `motion.standard` 0.2, 0, 0, 1) stays |

Material 3 high contrast is material-color-utilities' contrast level 1.0 (the same roles with the library's contrast curves); Ant has no high
contrast, so its text alphas go to 0.6 to 1.0, borders to 65 % and 45 % of the text colour, and every accent colour is mixed toward the text colour
until it reaches 7:1.

## What was ported, and how it is checked

| Part | Source (pinned in `tools/tokens/reference/README.md`) | Check |
|---|---|---|
| HCT solver, CAM16 hue and chroma, contrast ratio of tones | material-color-utilities 0.4.0 (Apache-2.0) `hct`, `utils`, `contrast` | 1176 (hue, chroma, tone) triples equal the library's ARGB (`reference/hct-grid.tsv`) |
| Material roles (tonal spot, spec 2021, light and dark, contrast 0 and 1) | `dynamiccolor` (`color_spec_2021`, `dynamic_color`, `contrast_curve`), `scheme_tonal_spot` | 37 roles x 7 source colours x 4 = 1036 values equal the library's (`reference/material-roles.tsv`) |
| Ant default, dark, compact algorithms, seed to alias | antd 6.7.4 (MIT) | every Ant slot equals antd's, for 5 seeds, plus compact, 200 % text, compact at 150 % (`reference/ant-*.tsv`) |

Not from the libraries (JUI's own derivations, checked by properties in `tokens_test.sh` and `theme/tests`): the success, warning and info roles of
Material (custom colours: palettes from the source colour's hue and chroma, tones of the secondary family; no harmonization), the Ant touch
density, the Ant high-contrast rules, interaction states, shape scale and type scale of Ant.

## Slots for interaction states (#128)

The core lane's components read these; both themes fill them.

| Need | Slot |
|---|---|
| hover, keyboard focus, pressed overlay on a neutral surface | `COLOUR_STATE_HOVER`, `COLOUR_STATE_FOCUS`, `COLOUR_STATE_PRESSED` (alpha colours: draw over the control) and the opacities `RATIO_STATE_OPACITY_HOVER`, `_FOCUS`, `_PRESSED`, `_DRAGGED` |
| hover, pressed on a filled accent control | `COLOUR_PRIMARY` -> `COLOUR_PRIMARY_HOVER` -> `COLOUR_PRIMARY_ACTIVE` (same for success, warning, error, info) |
| focus ring, only for `focus-visible` (keyboard) focus | `COLOUR_FOCUS_RING` (`COLOUR_ERROR_FOCUS_RING` on an invalid control), `METRIC_FOCUS_RING_WIDTH`, `METRIC_FOCUS_RING_OFFSET` |
| disabled | `COLOUR_TEXT_DISABLED`, `COLOUR_BG_CONTAINER_DISABLED`, `COLOUR_BORDER_DISABLED`; opacities `RATIO_STATE_OPACITY_DISABLED_CONTENT`, `_CONTAINER` |
| read-only | `COLOUR_READ_ONLY_FILL`, `COLOUR_READ_ONLY_BORDER` |
| loading | `COLOUR_LOADING_OVERLAY` (over the content), `COLOUR_LOADING_SKELETON` (placeholder blocks), `METRIC_OPACITY_LOADING` |
| error | `COLOUR_ERROR`, `COLOUR_ERROR_BG`, `COLOUR_ERROR_BORDER`, `COLOUR_ERROR_OUTLINE` |
| hit box | `METRIC_CONTROL_HIT_SIZE` (>= 24, 48 in touch density): hit boxes are separate from the visual `METRIC_CONTROL_HEIGHT` |

**The focus outline (#233).** Paint draws one outline around every box drawn with `sdk_variant_focused` (all buttons, borderless boxes, fields, checks, selection rows, list rows), outside the box:
- a gap of `border_width`;
- then `sdk_token_focus_width` of `sdk_token_color_focus`;
- with the box's radius grown by the same amount, so a square box gets a square outline.

`sdk_box_focus_ring`, which packages draw themselves, uses the same token pair.

| | Colour (`COLOUR_FOCUS_RING`) | Width (`METRIC_LINE_WIDTH_FOCUS`) |
|---|---|---|
| Ant | `colorPrimaryBorder` | `lineWidthFocus` (3) |
| Material 3 | `secondary` | `focus.width` (3 dp) |

Ant's own outline is `outline: lineWidthFocus solid colorPrimaryBorder` with an offset of 1. The 10% tint `controlOutline` is left for input shadows.

Shape scale: `METRIC_SHAPE_EXTRA_SMALL` .. `_EXTRA_LARGE`, `_FULL`. Type scale: `METRIC_TYPE_<ROLE>_SIZE` and `_HEIGHT` for the 15 Material 3 roles
(display, headline, title, body, label in three sizes); Ant maps its ladder onto them.

## Preferences on the web (#132)

`platform/web/js/main.js` (`watchPreferences`) watches `prefers-color-scheme`, `prefers-contrast: more` and `forced-colors: active` (both mean high contrast),
`prefers-reduced-motion` and the page's text size (the height of a `1rem` probe against 16 px), and sends one `preferences` record
(kind 18: time, scheme, contrast, motion, text scale in percent) at start and on every change. The record kind is the web lane's until the
protocol lane adds it to `records/`. The stub core applies the record through `jui_theme_select`; the real core should do the same.
