# WCAG 2.1 AA: what the checks cover (#80)

#80 asks for an audit of the public ticket and reservation flows against WCAG 2.1 AA. WCAG 2.1 AA is the level that EN 301 549 requires
for the European Accessibility Act. This page maps each of the 50 level A and AA success criteria to the automatic check that covers it,
or to a new check we can write. It then lists what still needs a person.

Status, per criterion:

- **auto**: an existing check fails on a violation. It runs on every PR unless the row says nightly.
- **partial**: an existing check covers the part named; the rest is manual.
- **new**: no check yet, but one can be automated. The row says what the check would be and which lane it belongs to.
- **manual**: only a person can judge it (meaning, wording, real assistive technology).
- **content**: it depends on what the agent sends (texts, images, media), not on JUI. JUI must still carry what the agent gives (names,
  descriptions, captions); that part is checked where the row says.

The checks named below are described in [scenarios.md](scenarios.md): the invariants on every frame, the variants, `control_reachable`,
the looks lint and `ring_check` on browser rings.

## Perceivable

| SC | Level | Status | Check |
|---|---|---|---|
| 1.1.1 Non-text Content | A | partial | `accessible_name`: every visible `image`, and every icon-only `button` or `link`, has a name. Whether the text is a fitting alternative is manual or content |
| 1.2.1 Audio-only and Video-only (Prerecorded) | A | content | Basic `Video` and `AudioPlayer` play what the agent sends. Manual: that a transcript or alternative reaches the user |
| 1.2.2 Captions (Prerecorded) | A | content, new | new (catalog): `Video` exposes the agent's caption track and a captions control that is `control_reachable`. Caption quality is content |
| 1.2.3 Audio Description or Media Alternative | A | content | manual |
| 1.2.4 Captions (Live) | AA | content | manual (no live media in the ticket and reservation flows) |
| 1.2.5 Audio Description (Prerecorded) | AA | content | manual |
| 1.3.1 Info and Relationships | A | partial | `a11y` and `a11yRows` expectations (roles, row and column positions, levels); `paint_semantics` (what looks selected is selected; the box of a radio button is round, that of a check box is not); the role names of the web mirror, kept equal to `core/sdk/sdk.tsv` by the self test. New (checks): `heading_structure`, every text the theme draws in a heading style has role `heading` with a level |
| 1.3.2 Meaningful Sequence | A | partial | the `order` of `a11y` expectations; a container that draws its children out of data order reads them in drawn order (`sdk_a11y_drawn_order`, a reversed Timeline). New (checks): `reading_order`, the a11y node order of each container agrees with its drawn order (top to bottom, then by writing direction) |
| 1.3.3 Sensory Characteristics | A | manual | instructions that rely on shape, place or sound are content |
| 1.3.4 Orientation | AA | new | new (checks): an `orientation` variant runs each scenario in portrait and landscape (the viewport's sides swapped) and requires the same actions and data model, with every invariant held |
| 1.3.5 Identify Input Purpose | AA | new, gap | Gap: the web mirror sets `autocomplete="off"` on every field (`platform/web/js/main.js`). Name, e-mail, phone and address fields of a reservation need `autocomplete` tokens. Needs an SDK input purpose (core), the mirror attribute (platform) and the catalog property (catalog). Then new (checks): an `a11y` expectation on the purpose |
| 1.4.1 Use of Color | A | partial | `paint_semantics` (selection drawn as its own box); the looks lint's "states look distinct" requires a focus outline or a fill or border step, and the `theme` variant (light, dark, high contrast) requires the same geometry. Manual: charts and status colours carry a text or shape too |
| 1.4.2 Audio Control | A | content | manual: no audio starts by itself unless the agent asks; `AudioPlayer` has a pause control (`control_reachable`) |
| 1.4.3 Contrast (Minimum) | AA | auto | `text_contrast` on every frame (4.5:1, 3:1 for large text), also on browser rings; the looks lint for every text style on every box and state, Ant and Material, light and dark, normal and high contrast. Exceptions recorded in issues (Ant primary blue) |
| 1.4.4 Resize Text | AA | auto (nightly) | `textScale` variants at 100, 150 and 200 %: every invariant holds, `target_reachable` (nothing is cut off), `one_line` for single-line fields, `text_overlap` (no two texts of a component drawn over each other) |
| 1.4.5 Images of Text | AA | content | JUI draws all of its own text as text. Manual: agent images |
| 1.4.10 Reflow | AA | partial | `opening` variants: every screen as it opens, at 320 CSS px and 200 % text, keeps `target_reachable`, and a target that needs a sideways scroll is named with its reason in the scenario's header (`cutAtOpening`). new (checks): the same after the first input, and 256 px high for horizontal text |
| 1.4.11 Non-text Contrast | AA | partial, new | partial: the looks lint holds the focus ring to 3:1. New (checks): extend the looks lint to field borders, checkbox, radio and switch outlines, slider tracks and icons, at 3:1 against the page and their own fill |
| 1.4.12 Text Spacing | AA | new | new (core + checks): a `textSpacing` preference (line height 1.5, paragraph spacing 2, letter spacing 0.12, word spacing 0.16 of the font size) and a variant that requires the textScale relation (no clipped text, `one_line`, `target_reachable`) |
| 1.4.13 Content on Hover or Focus | AA | new | new (checks): `hover_content`, a tooltip or popover shown by hover or focus stays while the pointer moves onto it, stays until hover or focus leaves, and Escape closes it without moving focus |

## Operable

| SC | Level | Status | Check |
|---|---|---|---|
| 2.1.1 Keyboard | A | auto | `control_reachable`, keyboard: every interactive control is reached by Tab, Shift+Tab or an arrow key in a composite (CI on every PR; all densities, text scales, light and dark nightly). New (checks): `key_activates`, Enter or Space on each reached button, checkbox, switch, tab and menu item has the effect a tap has (same action or data change) |
| 2.1.2 No Keyboard Trap | A | auto | `control_reachable`: each Tab walk must come back to its first stop; `focus_return` when an overlay closes. In a browser Tab leaves the app after the last control: `tab_way_out.jsonl`, `mirror_keys_test.mjs` (#1645) |
| 2.1.4 Character Key Shortcuts | A | new | Basic `Button` takes a `shortcut`. New (checks): `shortcut_scope`, a shortcut without Control, Alt or Meta does not fire while a text field has focus. Manual: a way to turn such shortcuts off or remap them |
| 2.2.1 Timing Adjustable | A | manual | the core sets no time limits; an agent's own deadlines (a held reservation) are content |
| 2.2.2 Pause, Stop, Hide | A | partial | `settles`: 4 s after the last input nothing animates (glides, springs, long-press timers end). Manual: carousels or progress the agent drives |
| 2.3.1 Three Flashes or Below Threshold | A | new | new (checks): `no_flash`, from the frame digests and CPU rasters, no area over the WCAG flash size changes luminance more than three times in any second |
| 2.4.1 Bypass Blocks | A | manual | on the web, landmarks (`navigation` role) and a skip to the main content are host matters; check per site |
| 2.4.2 Page Titled | A | manual | the web host's document title; check per site |
| 2.4.3 Focus Order | A | partial, new | partial: `control_reachable` (every control in the Tab cycle), `focus_visible_after_move`, `focus_return`, `focus_in_tree` (the focused target always has an a11y node). New (checks): `focus_order`, along the Tab cycle focus moves in reading order (the order `reading_order` checks), except inside a modal |
| 2.4.4 Link Purpose (In Context) | A | partial | `accessible_name` for `link`. Manual: that the name says where it goes |
| 2.4.5 Multiple Ways | AA | manual | site structure, not a component matter |
| 2.4.6 Headings and Labels | AA | manual | descriptive wording is content |
| 2.4.7 Focus Visible | AA | auto | the looks lint: a focus outline in every focusable look, 3:1 against the page; `focus_visible_after_move` (the focused node is on screen after every focus move); `focused_exclusive`; `focus_shown` (after a key something on the page is drawn with the look of the focus, #1884) |
| 2.5.1 Pointer Gestures | A | partial, new | partial: `control_reachable`, touch (every control has a tap target). New (checks): `single_pointer`, every action a drag, swipe or pinch gives (DataGrid sideways scroll, drag areas #412, chart zoom) is also given by a tap or a key |
| 2.5.2 Pointer Cancellation | A | new | new (checks): `up_activation`, no action is sent and no value changes between a pointer down and its up, and a down followed by `cancel` or by a move off the target sends nothing (drag handles excepted) |
| 2.5.3 Label in Name | A | new | new (checks): `label_in_name`, when a control draws a text label and also has a description (`@accessibility`), the accessible name contains the drawn label |
| 2.5.4 Motion Actuation | A | n/a | JUI reads no device motion |

## Understandable

| SC | Level | Status | Check |
|---|---|---|---|
| 3.1.1 Language of Page | A | new | new (platform + checks): the web host sets `lang` from the surface's locale; a web driver check that it is set |
| 3.1.2 Language of Parts | AA | manual | content in other languages is the agent's to mark |
| 3.2.1 On Focus | A | new | new (checks): `focus_no_context_change`, a focus-moving input alone sends no action and opens or closes no surface or overlay |
| 3.2.2 On Input | A | partial | manual: a field change that sends an action which changes the screen is the agent's choice; the check above covers focus |
| 3.2.3 Consistent Navigation | AA | manual | site structure |
| 3.2.4 Consistent Identification | AA | manual | wording across screens is content |
| 3.3.1 Error Identification | A | partial, new | partial: the a11y flags `invalid` and `required` exist (#294) and reach the mirror. New (checks): `error_exposed`, a field drawn in the error look has `invalid` set and a description that holds the error text |
| 3.3.2 Labels or Instructions | A | partial | `accessible_name` for every `textbox`, `checkbox`, `radio`, `switch` and `slider`. Manual: the instructions themselves |
| 3.3.3 Error Suggestion | AA | manual | error texts are content |
| 3.3.4 Error Prevention (Legal, Financial, Data) | AA | manual | a ticket purchase or a paid reservation must be reversible, checked or confirmed before it is final. This is the flow's design, so audit each flow |

## Robust

| SC | Level | Status | Check |
|---|---|---|---|
| 4.1.1 Parsing | A | n/a | the web mirror is generated, not parsed markup (the criterion is removed in WCAG 2.2) |
| 4.1.2 Name, Role, Value | A | auto | `accessible_name` (every focus stop of any role, every dialog); `a11y` expectations (role, flags: checked, selected, expanded, disabled, multiline, ...); the self test keeps the mirror's role list equal to `sdk.tsv`; `ring_check` runs the invariants on browser rings. Manual: real screen readers (below) |
| 4.1.3 Status Messages | AA | partial, new | roles `status` and `alert` and the flags `live_polite` and `live_assertive` reach the mirror as `aria-live`. New (checks): `status_live`, a toast, snackbar or form result that appears without taking focus has a live role or flag |

## New checks, in the order to write them

Ordered by how much of the ticket and reservation flows they cover:

1. `up_activation` (2.5.2) and `key_activates` (2.1.1): invariants in `tools/scenario/invariants`, from the input records and actions already in the timeline (checks).
2. `error_exposed` (3.3.1) and `label_in_name` (2.5.3): frame invariants over the a11y nodes and draws (checks).
3. `reflow` (1.4.10) and `orientation` (1.3.4) variants in `tools/scenario/variants.sh`, nightly (checks).
4. `reading_order` (1.3.2), then `focus_order` (2.4.3) on top of it (checks).
5. Non-text contrast in the looks lint (1.4.11) (checks).
6. `status_live` (4.1.3), `hover_content` (1.4.13), `shortcut_scope` (2.1.4), `focus_no_context_change` (3.2.1), `single_pointer` (2.5.1), `no_flash` (2.3.1), `heading_structure` (1.3.1) (checks).
7. Needs other lanes first: input purpose and `autocomplete` (1.3.5: core SDK, platform mirror, catalog property); `textSpacing` preference (1.4.12: core); `lang` on the web host (3.1.1: platform); caption track on `Video` (1.2.2: catalog).

## Manual audit

The automatic checks run on the scenarios. #80's flows (a public ticket purchase and a table reservation) have no scenario yet. Write
them first (demo agent screens, core lane), so that every check above runs on them on every PR.

These parts need a person, for each flow in Ant and Material, light and dark:

- Screen readers on the real hosts: NVDA and JAWS with Chrome and Firefox, VoiceOver on macOS and iOS Safari, TalkBack on Android (Android
  tells descriptions after the name, or in a text box's hint). Check that names, descriptions, roles, states, live announcements and the
  reading order come out as the a11y tree says; a real device is still to be heard.
- Wording: link purpose (2.4.4), headings and labels (2.4.6), instructions (3.3.2), error suggestions (3.3.3), sensory references
  (1.3.3), consistent naming across screens (3.2.4).
- Error prevention for the payment and booking steps (3.3.4): review, correct and confirm before the purchase is final.
- Use of colour in charts, seat maps and status chips (1.4.1).
- Media alternatives, if a flow uses `Video` or `AudioPlayer` (1.2.x).
- The site around the flow on the web: page title (2.4.2), bypass blocks (2.4.1), multiple ways (2.4.5), consistent navigation (3.2.3),
  language of parts (3.1.2).
- Time limits the agent imposes, such as a seat held for 10 minutes (2.2.1): warn, and let the user extend.
- Real devices for what the software runners cannot show: Safari on iOS (zoom, Dynamic Type), Android system font scale, and Windows
  high contrast mode on the web.
