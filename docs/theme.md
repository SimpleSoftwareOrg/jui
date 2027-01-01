# Themes

A theme is a set of `static const` tables built from DTCG 2025.10 token files by the build-time resolver (`tools/tokens`). Components read
semantic **slots** by index (`theme/theme_slots.h`); Ant Design, Material 3 and `work` fill the same slots, so switching the theme at run time changes
values and no component code. `work` is a calm dark theme with a light twin for daily team tools: its colours and key sizes are given in
`theme/tokens/work/*.tokens.json` (as `given.<slot>` tokens) instead of computed from a seed, and `tools/tokens/work.awk` lays them over Ant's
derivations, deriving high contrast by Ant's rules and restoring the given values in normal contrast. Its entry
in `theme/matrix.json` is `asked`: only a scenario that names it plays in it.

## Pipeline

```
theme/tokens/<theme>/*.tokens.json   seed, light, dark and density files (DTCG 2025.10)
theme/matrix.json                    themes, their files, and the axes (modes, densities, text scales, contrasts, motions)
theme/slots.txt                      the slots: colour, ratio, metric, shadow (order = enum order of theme_slots.h); `spare`: not in the tables
theme/ways.tsv                       the ways of a change: one line per look and kind with length, curve, library, version and file
  tools/tokens/resolve.sh            one theme x mode x density x axes -> slot values   (hct.awk, common.awk, ant.awk | material.awk | work.awk on ant.awk)
  tools/tokens/generate.sh           -> theme_slots.h, theme_axes.h, src/<theme>_palettes.c, src/<theme>_metrics.c, src/registry.c (committed)
  tools/tokens/ways.awk              ways.tsv -> theme_ways.h, src/ways.c, tests/ways_lines.h (part of generate.sh)
```

`tools/tokens/tests/tokens_test.sh` fails when the committed files are stale. The resolver is POSIX awk (mawk and gawk give the same output), jq
and bash. Run `tools/tokens/generate.sh theme/matrix.json` after changing tokens, slots or the matrix.

**Spare slots.** The token files know 300 slots, the programs read fewer than 60. A slot whose line in `theme/slots.txt` ends in `spare` is
resolved and tested like the others, but it has no name in `theme_slots.h` and no place in the tables: every place costs its bytes in every
mode, in the web download and in memory (all 300: 2.8 KB gzip and 13.8 KB). Whoever writes a theme sees
it there, beside the name, and in the last line of `generate.sh`: a token that feeds only spare slots changes nothing on screen yet. To
read one, delete the word `spare` and run `tools/tokens/generate.sh`. `tokens_test.sh` fails when a slot in the tables is read by no program. No ratio is read today, so the tables
hold none; the first one needs its column in `jui_theme_palette` and `table.awk` again.

## Ways

What changes over time takes the way of its look. A component says only what kind of change it is; the look says how long it takes and by which
curve. `theme/ways.tsv` has one line for each look and kind, with the library, the version and the file the numbers come from:

| Kind | What takes it |
|---|---|
| `colour` | a box that turns to another colour: hovered, released, checked |
| `opens` | what opens beside its anchor or in a corner: Menu, Popover, a list of choices, Toast |
| `covers` | what comes over the whole page with its scrim: Dialog, Modal |
| `moves` | what changes its place |

`ways.awk` turns a line into samples, one for every 16.384 ms, each a share of 256. The core only looks a sample up, so a curve costs the same as a
spring: a further look is a further block of lines, and one with springs gives its own samples. `core/tests/motion_test.c` reckons every
sample again from the same line. Six things to know:

- A screen with 120 pictures a second shows each sample twice.
- Material's curve for places passes its end by 0.06 %, less than a pixel for a panel up to 1,600 px. Ours stops at the end: a share above the whole would touch every reader.
- With reduced motion every way is at its end at once.
- An overlay fades part by part, not as one picture: a button on a half clear panel is a little lighter than in a browser.
- The shadow of a popup comes in the last quarter of the way, for it is drawn under its own box too (#1681).
- The clock of a way has 32 bits of microseconds. Where a device sleeps in the middle of a way and wakes exactly 71.6 minutes later, to a quarter of a
  second, the way goes on instead of being over.

## Tables

Colours depend on theme, mode and contrast; lengths, durations and the type scale on theme, density, text scale and motion. The generator
checks that on every table. So there are two table families, not one per combination:

| Family | Index | Content | Size now |
|---|---|---|---|
| `jui_theme_palette` | mode x contrast | 44 colours (0xRRGGBBAA), 1 shadow of 3 layers | 212 B, 4 per theme |
| `jui_theme_metrics` | density x text scale | 27 bytes (pixels, milliseconds) | 27 B, 9 per theme |

The three themes together: about 3.2 KB of read-only data (plus 16 B `jui_theme_ease_table` and 6 B `jui_theme_scale_percent`). `jui_theme_select(request, &mode)` fills a caller-owned `jui_theme_mode` (two pointers and
the chosen axes; no allocation); `jui_theme_colour`, `jui_theme_metric` and `jui_theme_shadow_of` read it. The request carries
theme, mode, density and the user's preferences: `high_contrast`, `reduced_motion` and `text_scale_percent` (the nearest declared step, 100, 150 or
200, is used).

## Axes

| Axis | Values | What changes |
|---|---|---|
| mode | light, dark | palette |
| density | touch, comfortable, compact | control heights, spacing ladder, hit size, (Ant touch: 16 px text) |
| text scale | 100, 150, 200 | font sizes, line heights, type scale and icon size scale; control heights grow by the extra line height so text still fits; spacing stays |
| contrast | normal, high | palette: text and accents reach WCAG AAA (7:1) on the container colour, borders 3:1, placeholder 4.5:1 |
| motion | full, reduced | the three `motionDuration` metrics are 0; the easing `motionEaseX1`, `Y1`, `X2`, `Y2` (thousandths of a cubic Bézier, from the seed's DTCG `cubicBezier`: Ant `motion.easeInOut` 0.645, 0.045, 0.355, 1; Material `motion.standard` 0.2, 0, 0, 1) stays. A box that the component says `sdk_rect_eases` for goes from its old look to its new one within `motionDurationMid`, on one simple curve in both themes (`core/frame/src/motion.c`, [scenarios.md](scenarios.md#motion)) |

Material 3 high contrast is material-color-utilities' contrast level 1.0 (the same roles with the library's contrast curves); Ant has no high
contrast, so its text alphas go to 0.6 to 1.0, borders to 65 % and 45 % of the text colour, and every accent colour is mixed toward the text colour
until it reaches 7:1.
The main button of `work` is as dark or as light as its text, so in high contrast its hover and pressed colours go toward the container (15 % and 30 %),
and its links keep their own colour, strong enough for 7:1.

## What was ported, and how it is checked

| Part | Source (pinned in `tools/tokens/reference/README.md`) | Check |
|---|---|---|
| HCT solver, CAM16 hue and chroma, contrast ratio of tones | material-color-utilities 0.4.0 (Apache-2.0) `hct`, `utils`, `contrast` | 1176 (hue, chroma, tone) triples equal the library's ARGB (`reference/hct-grid.tsv`) |
| Material roles (tonal spot, spec 2021, light and dark, contrast 0 and 1) | `dynamiccolor` (`color_spec_2021`, `dynamic_color`, `contrast_curve`), `scheme_tonal_spot` | 37 roles x 7 source colours x 4 = 1036 values equal the library's (`reference/material-roles.tsv`) |
| Ant default, dark, compact algorithms, seed to alias | antd 6.7.4 (MIT) | every Ant slot equals antd's, for 5 seeds, plus compact, 200 % text, compact at 150 % (`reference/ant-*.tsv`) |

Not from the libraries (JUI's own derivations, checked by properties in `tokens_test.sh` and `theme/tests`): the success, warning and info roles of
Material (custom colours: palettes from the source colour's hue and chroma, tones of the secondary family; no harmonization), the Ant touch
density, the Ant high-contrast rules, interaction states, shape scale and type scale of Ant.

## Component slots (theme fidelity pass)

Some component sizes differ between Ant and Material 3 by more than a ratio of the shared ladder, so a component cannot derive them
without branching on the theme. These slots carry them, per density and text scale. Ant derives them from its alias tokens the way the
antd 6 component styles do. Material 3 uses the component spec values; heights grow with the text scale like `controlHeight`, lose 8 px
in compact density, and never drop below `controlHeight`. Most are `spare` in `theme/slots.txt`: no component reads
them yet, and a change to them is not seen.

| Slot | Ant (comfortable) | Material 3 (comfortable) |
|---|---|---|
| `buttonRadius`, `buttonPaddingInline`, `buttonFontWeight` | `borderRadius` 6, `paddingContentHorizontal - lineWidth` 15, 400 | `shapeFull`, 24, 500 (Label Large) |
| `fieldHeight`, `fieldRadius`, `fieldPaddingInline` | `controlHeight` 32, `borderRadius` 6, `paddingSM - lineWidth` 11 | 56, `shapeExtraSmall` 4, 16 (outlined text field) |
| `fieldFontSize`, `fieldLineHeight` | `fontSize` 14, `fontHeight` 22 | Body Large 16, 24 |
| `controlInteractiveSize` (check box), `checkboxRadius`, `checkboxStroke` | `controlHeight / 2` 16, `borderRadiusSM` 4, `lineWidth` 1 | 18 (`checkbox.size` in the seed), 2, 2 |
| `radioSize` (`sdk_token_radio_size`, #1365) | `controlInteractiveSize` 16 | 20 |
| `switchTrackWidth`, `switchTrackHeight`, `switchHandleSize`, `switchHandleSizeChecked` | 44, `fontHeight` 22, 18, 18 | 52, 32, 16, 24 |
| `tabBarHeight`, `tabIndicatorHeight` | `paddingSM * 2 + fontHeight` 46, `lineWidthBold` 2 | 48, 3 |
| `listItemHeight` | `paddingContentVertical * 2 + fontHeight` 46 | 56 (one-line item) |
| `cardRadius`, `cardPadding` | `borderRadiusLG` 8, `paddingLG` 24 | `shapeMedium` 12, 16 |
| `dialogRadius`, `dialogPaddingInline`, `dialogPaddingBlock` | `borderRadiusLG` 8, `paddingContentHorizontalLG` 24, `paddingMD` 20 | `shapeExtraLarge` 28, 24, 24 |
| `dialogTitleSize`, `dialogTitleHeight`, `dialogTitleWeight` | `fontSizeLG` 16, `fontHeightLG` 24, `fontWeightStrong` 600 | Headline Small 24, 32, 400 |
| `menuRadius`, `menuPadding`, `menuItemHeight`, `menuItemRadius`, `menuItemPaddingInline` | `borderRadiusLG` 8, `paddingXXS` 4, `controlHeight` 32, `borderRadiusSM` 4, `controlPaddingHorizontal` 12 | `shapeExtraSmall` 4, 8, 48, 0, 12 |
| `tableRowHeight`, `tableHeaderHeight`, `tableCellPaddingInline` | `padding * 2 + fontHeight + lineWidth` 55, 55, `padding` 16 | 52, 56, 16 (Material 2 data table; M3 has none) |
| `iconSize` (`sdk_token_icon_size`, #787) | `sizeUnit * sizeStep` 16 at every density and text scale: compact shrinks spacing, not icons | the same 16 |
| `colorBgPopup` | `colorBgElevated` | surfaceContainer (menus) |
| `colorTextButton` | `colorText`: Ant's `type=text` button keeps a neutral label | `colorPrimary`: the label of an M3 text button (#671) |
| `colorFillAlterSolid` | `colorFillAlter` over `colorBgContainer`, opaque (`fafafa`): table header and row hover | surfaceContainer |

Ant's `focusRingWidth` is `lineWidthFocus` (3), the width the focus outline is drawn with (#233); before this pass it was the 2 px
`controlOutlineWidth`.

Gaps found in the pass that are not token gaps go to other lanes:

- **Wiring (`core/host/src/tokens.c`):**
  - `sdk_token_color_fill_hover` should read `controlItemBgHover`, not `colorFillTertiary`. Material's hover then becomes 8 %.
  - The selection should read `controlItemBgActive`.
  - Several slots need `sdk_token_*` entries: the disabled colours, `colorBgElevated`/`colorBgPopup`, `colorBorderSecondary`, `focusRingOffset`, the radius steps, the shadows and the component slots above.
- **Paint (`render/paint`):**
  - Only the popup box (anchored overlay panels: Menu, Popover, Select, AutoComplete) draws a shadow: the layers of `boxShadow`, read through `jui_host_shadow` (#792).
  - One radius serves every box.
  - Pressed uses the hover fill.
  - Disabled uses the hover fill and the placeholder colour.
  - Card and dialog share one look (container fill and a `colorSplit` border); dialogs should use the elevated fill with a shadow and no border, as menus do since #792.
  - Fields draw the focus outline on pointer focus too.
  - The outline offset is `border_width`, not `focusRingOffset`.
- **Components:**
  - Tabs: the inactive label uses the caption style; the active label should be the primary colour; the indicator should span the label.
  - List has no item rows.
  - There is no Switch.
  - The DataGrid's rows use `controlHeight`.
  - Menu items have no panel inset.
  - The dialog title uses the strong body style.

Still open as a token question: Material's `colorBgContainer` is surfaceContainerLowest. M3's outlined cards and fields sit on surface, and
in dark mode the lowest container (`0f0d13`) is darker than the page (`141218`). Moving it to surface changes every Material golden, so
it waits for the lead to time it.

## Code text (#604)

`sdk_style_code` draws in Noto Sans Mono Regular in every theme (SIL Open Font License 1.1,
`tools/fonts/chunks/OFL-NotoSansMono.txt`). It uses the body size, line height and text colour (`font_size_body`,
`line_height_body`, `color_text`), so it passes the same contrast checks as body text. `sdk_style_added` and
`sdk_style_removed` use the same monospaced face, body size and line height with the text colours
`sdk_token_color_success_text` (`colorSuccessText`) and `sdk_token_color_error_text` (`colorErrorText`), for a LogView's
`diff` lines (#1031). In Ant they are made legible on page and container like `colorError`; the plain Ant success colour is
2.3:1 on white.

- **Scripts.** The face is cut in Latin and Cyrillic only. A Greek letter falls back to the theme's regular face and
  is not monospaced.
- **Web.** The web page does not load the monospaced chunks yet, so there `code` and the lines of a LogView draw in the
  theme's regular face ([web-driver.md](web-driver.md), Fonts).
- **Android.** The Android app does not fetch the monospaced chunks yet, so there `code` draws in Roboto Regular.

## Signs and widths of the fonts (#1215)

`tools/fonts/chunks/advances.tsv` says which signs the shipped fonts have and how wide each one is, so a server can check a text before it
sends it. It is made together with the font chunks; `tools/fonts/tests/signs_test.c` holds it to those of Noto Sans and Roboto.

The program that cuts the chunks from Noto Sans, Roboto and Material Symbols is not part of this repository: it was Python (last in 64832f1f5, `tools/fonts/cut.py`),
and its output rarely changes. Ask the maintainers for a new letter or icon. `tools/fonts/tables.sh --check` holds every file of `tools/fonts/chunks` to its SHA-256 in `tools/fonts/chunks.sha256`.

- **Lines.** Each line is one range of code points without a gap, in one face: `family`, `weight`, `units_per_em`, `first`, `last`, and
  `advances` with one width for each sign from `first` to `last`, then `max_kerning`: for the signs of the range that kerning can make
  wider, the most it adds, as `U+XXXX=units`. A sign that is in no line of a face has no glyph there.
- **Width.** In pixels a sign is `advance * font size / units_per_em` wide. Kerning moves some pairs of letters closer together or further
  apart. The pairs are not in the file: a sum of widths is an estimate, and with each sign's `max_kerning` added it is an upper limit.
- **Accents.** Send composed text (Unicode NFC, é as U+00E9). A letter and its accent as two signs, as macOS sends file names, are drawn too,
  for the common marks U+0300 to U+0304, U+0306 to U+0308, U+030A, U+030C, U+0327 and U+0328. That looks right on small letters; on capitals
  the accent sits too low, and i and ї keep their own dots. `code` has no such marks.
- **Faces.** Ant draws in `noto-sans` regular and semibold, Material in `roboto` regular and medium, `code` in `noto-sans-mono`, which the
  web page does not load yet. Linux and Android also look in the fonts of the system for a sign that is missing here; the web page does not.

## WCAG adjustments (#384, #385, #386)

The looks lint (`tools/looks/looks_test.c`) holds every theme to WCAG: 4.5:1 for text, 3:1 for the focus ring, and a distinct look per
state. Ant's defaults miss these in a few places. `accessible()` at the end of `tools/tokens/ant.awk` makes the smallest change that passes,
in both modes and contrasts, and these are the only places JUI's Ant departs from Ant's own tokens:

| Slot | Ant's value | JUI | Why |
|---|---|---|---|
| `colorPrimary` | `#1677ff` light, `#1668dc` dark | Ant's own in normal contrast (#525); in high contrast mixed toward the text colour until it reaches 7:1 on both the page (`colorBgLayout`) and the container | the link style is drawn in the primary colour |
| `colorLink` | the same blue as the primary | Ant's own in normal contrast (#525); in high contrast mixed on until it also reaches 7:1 on the hover fill (`colorFillTertiary`) over the container (`#0e4faa` light, `#8fb6ee` dark) | a link keeps its contrast while the pointer or a finger is on it in high contrast (#1073) |
| `colorTextLightSolid` | white | Ant's white in normal contrast (#525); in high contrast white while it reaches 7:1 on the primary, otherwise black | the high-contrast primary is legible as a link, so too light for white text |
| `colorPrimaryHover`, `colorPrimaryActive` | lighter and darker palette steps | Ant's own in normal contrast (#525); in high contrast 15 % and 30 % of the way from the primary away from the text on it | high contrast had one colour for all three states (#384) |
| `colorFocusRing` | `colorPrimaryBorder` (`#91caff`) | the primary mixed toward the text colour to 4.5:1 (7:1 in high contrast) on page and container: `#146be6` light, `#387ee2` dark | the light outline has 1.5:1 to the page (#385) |
| `colorError` | `#ff4d4f` light, `#dc4446` dark | mixed toward the text colour to 4.5:1 on page and container: `#bf3a3b` light, `#de4d4f` dark | 2.9:1 on the light page (#386) |
| `colorSuccessText` | `#52c41a` light, `#49aa19` dark | mixed toward the text colour to 4.5:1 on page and container: `#357f11` light, `#49aa19` dark | 2.3:1 on the light container (#1031) |
| `colorWarningText` | `#faad14` light, `#d89614` dark | mixed toward the text colour to 4.5:1 on page and container: `#8a5f0b` light, unchanged in dark | 1.9:1 on the light container; a warning is words, so it must be read before it must match antd's orange (#1484) |
| `colorErrorHover`, `colorErrorActive` | lighter and darker palette steps | 15 % and 30 % of the way from `colorError` away from the text on it, as for the primary | the filled red Button keeps 4.5:1 under its words (#1484) |
| `colorErrorOnSolid` | white (`colorTextLightSolid`) | white while it reaches 4.5:1 on `colorError`, otherwise black (dark) | words on the filled red Button (#1484) |
| `colorErrorText` | `#ff4d4f` light, `#dc4446` dark | mixed toward the text colour to 4.5:1 on page and container: `#bf3a3b` light, `#de4d4f` dark | 3.3:1 on the light container (#1031) |
| `colorMarkText` | the link colour, `#1677ff` light | the link colour, mixed toward the text colour to 4.5:1 on `controlItemBgActive` and on the hover fill over the page | the words of the current destination stand on that ground (#1474) |
| `colorTextPlaceholder` | text at 25 % alpha | the same colour made opaque on the container, then mixed toward the text colour to 4.5:1: `#737373` light, `#848484` dark | 1.8:1; WCAG has no placeholder exemption (#386) |

**Ant's exact blue (owner decision, #525).** In normal contrast Ant keeps its own primary and link tokens, so white text on a light
primary button is about 4.1:1, and links and words in the `accent` tone are about 3.7:1 on the light page and 3.5:1 on a dark card, all under AA. The owner chose
fidelity to Ant over AA, for Ant only. `tools/scenario/invariants/src/contrast.c` (`excused_525`) excuses only those exact token pairs
for Ant in normal contrast, and `tools/looks/looks_test.c` lists only those exact entries under `#525`, so any other text under 4.5:1
still fails. High contrast still reaches AAA, and the focus ring, error, success text, error text and placeholder keep the adjustments
in this table. Material stays AA.

Material keeps its roles; words on a red fill take its `onError`. The exception is the selection fill (`colorPrimaryBgHover`) in high contrast. It is mixed toward the container until
body text has 4.5:1 on it, because the high-contrast primary container is dark and the text on a selected row is body text (#386).

## Slots for interaction states (#128)

The core lane's components read these; every theme fills them.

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
