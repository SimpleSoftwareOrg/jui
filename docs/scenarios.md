# Scenarios

*Ticket #124 · decision J20*

A scenario is one A2UI session written down: the messages an agent sends, the input a user gives, and what must come out. The same
file runs natively in CI (`tools/scenario/run.sh`: records into the render core, the CPU rasteriser for images) and in headless Chrome
(the web lane's `platform/web/scenario.html`). Every Basic component has scenarios for its states and its actions in
[`scenarios/basic`](../scenarios/basic).

## The file

`scenarios/<group>/<name>.jsonl`: one JSON value per line, run top to bottom. Empty lines and lines starting with `//` are skipped.

| Line | Meaning |
|---|---|
| `{"scenario": {"title": "...", "matrix": ["ant-light-comfortable"], "agent": "till"}}` | optional, first: a title, the theme entries to run (default: every entry of [`theme/matrix.json`](../theme/matrix.json)), and a screen of the demo agent; also `known` (invariant violations with an issue) and `knownLive` (those only a browser ring shows, [ring_check](#browser-rings-under-the-native-invariants)), `"device": "phone"` and `"pointer": "touch"` ([invariants](#invariants-on-every-frame)), `variants` (opt-outs, [variants](#variants)), `cadence` (the cadence variant to run in; a scenario made from a session uses `checks`, [sessions](#sessions-from-the-site)), and `"packages": "late"` (no package binds until a `{"packages": "load"}` line, #116) |
| `{"agent": "start"}` | the demo agent's first messages for its screen |
| `{"agent": "respond"}` | the demo agent's answer to the actions the previous `expect` lists (those actions must have been sent, or that check fails); `{"agent": "respond", "actions": [...]}` answers these actions instead (a scenario made from a session lists every action the agent was sent) |
| `{"version": "1.0", ...}` | an A2UI v1.0 message from the agent (`createSurface`, `updateComponents`, `updateDataModel`, `deleteSurface`); `updateDataModel` may carry the `juiWindow` extension ([windowing.md](windowing.md)) |
| `{"viewport": [width, height, scale]}` | the window: CSS pixels, `scale` device pixels per CSS pixel (default 1) |
| `{"preferences": {"scheme": "dark", "contrast": "high", "motion": "reduced", "textScale": 150, "scroll": "ios"}}` | the user's display preferences (`preferences` record); `scroll` is `android`, `ios` or `desktop`; missing keys are light, normal, full, 100, android (the live run in Chrome sends these defaults before the first line, whatever its pointer) |
| `{"frame": wall}` | a frame tick: the wall clock in Unix ms, the only time the core sees (action timestamps) |
| `{"pointer": [phase, x, y, ...modifiers]}` | `down`, `up`, `move` or `cancel` at device pixels (CSS pixels times the viewport's `scale`, as the platform's `pointer` record carries them), with modifiers (`shift`, `control`, `alt`, `meta`) and `right` for the secondary button |
| `{"scroll": [x, y, delta, across]}` | a wheel at x, y: `delta` down (negative: up), `across` to the right (optional), all in device pixels as for `pointer` |
| `{"key": "Tab"}`, `{"key": ["a", "control"]}` | a key press with modifiers (`shift`, `control`, `alt`, `meta`); names below |
| `{"type": "text"}` | committed text (typing, IME result, paste) |
| `{"ime": {"phase": "preedit", "text": "при", "start": 6, "end": 6}}` | a text record of another phase (`preedit`, `delete_surrounding`, `selection`, `compose_region`; [records.md](records.md)): `start` and `end` are its `cursor_start` and `cursor_end` |
| `{"burst": [{"key": "Tab"}, {"key": "Home"}]}` | input lines (pointer, key, type, ime, ...) delivered together with no frame between them, as a host that batches the input of one frame does; the runner draws once before the first |
| `{"packages": "load"}` | with `"packages": "late"`: the packages the surface asked for bind now; the frames before drew placeholders. With `"bound": MASK` only the catalog slots of the mask bind (a session's package entry, #449) |
| `{"tap": "componentId"}`, `{"tap": ["componentId", item]}`, `{"tap": ["surfaceId", "componentId", item]}` | a press and release at the centre of the component as drawn now (a scroll's sub-row rest taken off); `item` picks one instance of a template |
| `{"record": "pointer", "values": {...}}` | any platform record (`pointer` and after in [records.md](records.md)) with these field values, for input the lines above cannot say (a touch pointer id, held buttons, a key release, a numbered frame tick); a `text` value is a string |
| `{"expect": {...}}` | a check: draws a frame, then compares (below) |

A component may name its catalog with `"@catalogId"`. For a catalog under `catalogs/`, the compiler reads the model
(`tools/packages/catalog.sh json`): the `catalog` record carries its hash and type count, and the component carries its type index. Each
property carries its slot, an enumeration string is sent as its index plus one, and `Child`/`ChildList` properties become children
records. The compiler writes children records the way the protocol binary does ([records.md](records.md#child-locations)), from each
type's Child-typed locations:
- For the basic catalog it reads the locations from the protocol's own tables (`protocol/catalogs/basic.c`), along with the catalog hash,
  the type count, type indices and property indices. It refuses what the protocol binary refuses there: a component without one of its
  required properties (a Button without `action`) and an enumeration string the catalog does not list (an unknown icon `name`), so every
  scenario is valid A2UI and can also play live in the browser.
- For a catalog under `catalogs/` it derives them from `catalog.json`.
- A top-level location (`child`, `children`, Modal's `trigger` and `content`) becomes one `children` record named after it, and no
  `property` record.
- A location inside a property (Tabs' `tabs/*/child`) keeps the property and adds one `children` record per component id, named by its
  pointer (`tabs/1/child`) and keyed by the property.

`tools/scenario/tests/compile_test.mjs`, run by `self_test.sh`, checks these records. The runner registers the native package of a catalog the engine asks for (`tools/scenario/src/packages.c`, nav, overlay, table, form, display, pos, chart and edit);
`scenarios/packages/` holds their scenarios.

Every input record carries a time: the line's `"time"` (µs) if it has one, else 16 ms after the previous record (a `"time"` moves the clock, so the records after it follow it). Keys: `Enter`,
`Escape`, `Backspace`, `Tab`, `Space`, `Delete`, `Insert`, `Home`, `End`, `PageUp`, `PageDown`, `ArrowLeft`, `ArrowRight`, `ArrowUp`,
`ArrowDown`, `ContextMenu`, `F1`–`F12`, and any single character; a named key becomes `records_key_named_base` plus its index in the
generated named-key table (`enum named` rows of `records/records.tsv`, the name in snake case: `ArrowLeft` is `arrow_left`), a character its Unicode scalar, as the records format says
([records.md](records.md)).

### Expectations

All keys are optional; `{"expect": {}}` still checks the defaults.

| Key | Checks |
|---|---|
| `actions` | the A2UI `action` messages sent since the last check, in order, each matched as a subset of `{name, surfaceId, sourceComponentId, timestamp, context, userMessage}`. Missing means none |
| `data` | `{"/json/pointer": value}` in the data model of the shown surface; `"$absent"` for a missing value, `{"$count": n}` for an object or array of n members |
| `refused` | how many records the core refused since the last check (default 0: any refused record fails the check) |
| `digest` | the display-list digest, 16 hex digits (`jui_web_digest` in the browser) |
| `caret` | `[x, y, width, height]`: the caret rectangle the host gives the IME (`jui_frame_edit_state`), where the caret is drawn, a scroll's sub-row rest taken off; `null` when no field is being edited |
| `edit` | `{"selection": [anchor, caret], "compose": [start, end]}` (UTF-8 byte offsets, either key optional): the edit state an IME reads (`jui_frame_edit_state`); `compose` is `[0, 0]` when nothing is composing; `null` when no field is being edited |
| `a11y` | `{"componentId": {"role": "textbox", "flags": {"multiline": true}, "name": "Filled", "value": "Filled text", "description": "..."}}`: the component's first a11y node has that role, each named flag (`sdk_a11y_*` in camel case) set or clear, and that own name, value and description, each an exact string (`""`: none; the name is the node's own, not one taken from its content), and `order`, its index among its a11y siblings in reading order (tree order, or drawn order, top then left, under a node with `sdk_a11y_drawn_order`, as `core/a11y` sends it), and `box` (`[left, top, width, height]`, after scrolling, as drawn); live, a `multiline` flag is also checked on the mirror (`aria-multiline`), and each non-empty name, value and description must be on some mirror element (name: `aria-label`, or the text of an element that is not a textbox; value: `aria-valuetext`, or a textbox's text; description: `aria-description`), and with a `name` and a `box` a mirror element of that name must cover that box (#838) |
| `a11yRows` | `{"componentId": {"count": 9, "entries": [{"row": 0, "role": "row", "position": [1, 100000, 0, 3], "active": true}, {"row": 0, "column": 1, "role": "cell", "name": "Espresso"}]}}`: the row entries the component gave this frame through `sdk_a11y_row` (#368): their number and, per `row`/`column` (column 0 = the row; `"row": "header"` for a DataGrid's header box), the role, name, `position` (row index, row count, column index, column count), `level`, whether it is the active descendant, and `flags` as for `a11y` |
| `focus` | `"componentId"`, `["componentId", item]` or `null`: the engine's focus (the check dump's `focus` line) is that component, that template item of it, or nothing. Native only |
| `cursor` | `"default"`, `"pointer"`, `"text"` or `"column_resize"`: the mouse cursor the core asks the host for (`jui_engine_cursor`, the check dump's `cursor` line: 0 to 3 in this order), derived from the hovered target's role; `"default"` in a touch run. Native, and the canvas's CSS cursor in the live web test |
| `saved` | `{"name": "orders.csv", "text": "...", "ended": true}`, each key optional: the last file the surface saved (`sdk_save_begin`, `write`, `end`; a DataGrid's `exportCsv`), the runner draining the stage after every frame as a host does; `null` when nothing was saved. Native only |
| `golden` | a name: the display list must equal `goldens/<scenario>.<name>.<theme family>-<density>.list` (e.g. `ant-comfortable`), and the CPU raster `goldens/<scenario>.<name>.<theme>.png` |

A frame that hits a cap (`frame.refused`) always fails the check.

### Invariants on every frame

*Epic #265 · tickets #264, #267*

The runner builds a frame before every pointer, key and text record (as a host draws between inputs) and at every check, and checks
each frame against `tools/scenario/invariants` (a small library other harnesses can link, never shipped). Instances are keyed by
(component, template item), since node ids are not stable across frames.

| Rule | Assertion on every frame |
|---|---|
| `pressed_exclusive` | at most one instance (component, item) draws a rect with the pressed variant |
| `focused_exclusive` | at most one instance draws the focused variant, and at most one a11y node is focused (focus derived as `core/a11y` does: the node is a target and its row and item are the focus) |
| `single_select` | a single-selection list has at most one item with `sdk_a11y_selected`; at most one selected `tab` per `tablist`; at most one checked `radio` per parent |
| `one_line` | every `textbox` without `sdk_a11y_multiline` (#270) draws its text on one line inside its field box (the node when it draws no `field` box): a text draw that meets the box is one line, inside the box from top to bottom, and inside it across or clipped at its sides; a label or supporting text clear of the box may wrap, and one that wraps into the box fails (#344); while it (or any `textbox`, a multi-line one too, #696) is edited, its caret lies inside the field, inside the field's clip, and (while the field is on screen, judged only in a frame after a key, text input or a focus change, as a browser scrolls a caret into view only then, not after a scroll or a reflow, #685) inside the viewport, and the IME caret of `jui_frame_edit_state` equals the drawn caret with the scroll's sub-row rest taken off |
| `paint_semantics` | a `listitem` with `sdk_a11y_has_selected` is `selected` exactly when a `sdk_box_selection` rect of its own covers its own row: the item's box down to the first visible nested selectable `listitem` (an open tree folder's selection covers its row, not its children, as Ant and Material highlight it) |
| `focus_visible_after_move` | after a focus-moving input (Tab, Shift+Tab, arrows, Home, End, PageUp, PageDown, an a11y `focus` action) that changed the focus, the focused node is not hidden and meets the viewport and every enclosing scroll container. Not checked after wheel or drag scrolls, which may leave focus off screen |
| `hover_exclusive` | per component, at most one template item draws the hover variant; in a touch run (`"device": "phone"` or `"pointer": "touch"`) nothing draws hover |
| `accessible_name` | every visible `button`, `checkbox`, `textbox`, `link`, `tab`, `menuitem`, `radio`, `switch`, `slider` and `image`, and every visible node of any role that takes focus (`frame.targets[]`: `tablist`, `menu`, popover `group`, `grid`, ...; #742), has a name: its own text, a description (`@accessibility`), or for the name-from-content roles of the web mirror (`button`, `tab`, `menuitem`, `link`) the text of a descendant a11y node; a row entry (`sdk_a11y_row`) of these roles has its own text (#757) |
| `target_size` | every target (`frame.targets[]`: the hit area, not the visual box) that is wholly on screen (not hidden, inside the viewport and every enclosing scroll container, above an open modal's floor) is at least 24 CSS px on its short side, or its 24 px circle (radius 12 around its centre) meets no other target and no other small target's circle (WCAG 2.2 SC 2.5.8, spacing exception; a target inside another does not count). In a phone run (`"device": "phone"`) the bound is 44 CSS px, with no exception. Targets partly scrolled out are skipped |
| `thumb_under_pointer` | while a scrollbar thumb is dragged (#298), it sits where the pointer holds it: the grab offset kept, clamped at the ends, within a pixel plus one offset step (the detail is the drift in pixels) |
| `text_contrast` | every text draw meets WCAG 1.4.3 against what lies under it: 4.5:1, or 3:1 for large text (24 px, or 19 px strong). The ink is the style's resolved colour; the background is the most common colour of the CPU raster in the text's box, or the second most common when the most common is the ink itself (see below) |
| `text_overlap` | no two text draws of one component overlap: their boxes, taken without the half leading above and below (the line height less the font size of the style), share no pixel. A label and a price drawn on one line, or a chip label wrapping onto the next chip's label, fail (#679); text of different components is not compared |
| `text_inside_card` | every text draw of a component that draws a card (`sdk_box_card`) lies inside that card; the detail is how many px it reaches past the card's edge. A Kpi figure wider than its tile failed (#794); text of the card's children is not compared |
| `overlay_inside` | an open anchored overlay (menu, popover, select list, suggestions, context menu) lies inside the viewport, its panel box and every focus ring drawn in it (#682). The core keeps them there: a panel that does not fit flips to the other side of its anchor (above, or right-aligned to it; a context menu around the pointer), else it moves inside with an 8 px margin (the detail is the overflow in pixels) |
| `overlay_separated` | an anchored overlay panel (`sdk_overlay_box` of a Menu, Popover, Select or AutoComplete) is drawn in the popup look (`sdk_box_popup`: the theme's popup fill and its `boxShadow`), not a card's, so it stands apart from the card under it (#792); the detail is the look it used. The looks lint checks that the popup look casts a shadow or has a fill distinct from a card's in every theme, mode and contrast |
| `focus_in_tree` | while anything has focus, the focused target (the engine's focus, component and template item) has an a11y node that is not hidden, so a screen reader always finds it: a virtualised List keeps its focused item built while it scrolls away (#694); the engine keeps this true: a focused control that turns disabled or hidden hands focus to the next stop in reading order (else the previous one), a focused control that is removed, closed or popped leaves nothing focused unless its overlay scope returns focus to its opener (`focus_return`), as browsers do with a removed or disabled element (#810) |
| `same_picture` | two of the last 64 frames with one picture digest (`jui_draw_digest`, by which a host skips the draw of an idle pointer move, #868) have the same render instances (only the place of a glyph or image in the atlas does not count) |
| `icon_readable` | every icon draw that is not hidden is at least 12 px on both sides (the detail is its width and height). Icons follow `sdk_token_icon_size`, the theme's `iconSize`, which keeps its size in compact density: before #787 it was the spacing step `size`, 8 px in compact |
| `target_reachable` | only with the runner option `invariant_reach` (the `textScale` variants): every target that is not hidden lies wholly inside the viewport, or inside a scroll container that can bring it into view |

**Text contrast** (#274) is the frame-level companion of the looks lint (`//tools/looks:looks_test`). The runner rasterises with its
own CPU drawing and glyph atlas, so the goldens never see these extra rasters, and only the rows of text it has not judged yet. A verdict
is kept per look: the text style, the kind and style of every other draw that meets the text's box, the theme tokens and the scale. A
look judged once is not rastered again, and a failing look is still reported for each new component that shows it. Not judged: disabled
text (a disabled box or a11y node at or above it), text over an image or under a modal scrim, and text that leaves no ink in its box
(clipped or covered). Placeholder text is judged as text, as in the looks lint. The detail names the style and the ratio found.

**Temporal rules** (#273) look across frames. They keep a history per instance (component, item), with gesture boundaries taken from the
input records: pointer down to up or cancel is one gesture, and an action sent to the next agent message is one round trip.

| Rule | Assertion over the frame stream |
|---|---|
| `gesture_monotone` | within one gesture or round trip, an instance's selected, pressed, checked and expanded state each turns on at most once and off at most once. A key, text or a11y input, or a new pointer down, starts the count again; pressed changes after pointer moves alone (sliding off a button and back) do not count |
| `no_ghost_frame` | a frame with no record at all since the last one has the last one's digest, unless `jui_engine_animating` holds at either frame |
| `input_reflected` | when only input records arrived since the last frame and they changed the data model (the values under the surface roots) or sent an action from a pointer press, the new frame's digest differs. Not checked at `cadence: checks`, where frames are sparse (the runner sets `invariant_sparse`) |
| `settles` | 4 s (of record time) after the last input, `jui_engine_animating` is false: long-press timers, springs and glides end (an iOS momentum glide takes about 2.6 s) |
| `focus_return` | when an overlay's focus scope closes with focus inside it, and no pointer press moved focus elsewhere, focus is on the scope's opener in the same frame (if the opener is still a target). A Tab or Shift+Tab that closes it may instead move focus on to another target, the next stop (catalog #364, core #363); losing focus still fails |

The `tap` step draws a frame between its pointer down and up, as a host does, except at `cadence: checks`. The rules that no component
breaks on purpose have unit tests in `//tools/scenario/invariants:timeline_test`.

The runner writes each first occurrence of a (rule, component, item) to `invariants.txt` beside the checks, with the frame, the input
record before it and a rule detail, and the CPU raster of that frame as `invariant-<frame>.png` (at most 16 per run). A failure names
the scenario, the theme, the frame, the scenario line of the input before it, the rule and the instance:

```
FAIL tools/scenario/tests/invariants/unnamed_button.jsonl (1 checks)
  unnamed_button [ant-light-comfortable] frame 1 (after line 5): accessible_name: close: button without an accessible name; see .../invariant-1.png
```

**Known violations.** The scenario line may list violations that have an open issue: `"known": ["accessible_name#292"]` excuses the
rule in that scenario, `"known": ["accessible_name:amount#294"]` only for one component. A listed violation passes, an unlisted one
fails, and a listed one that occurs in none of the scenario's theme entries fails with `fixed: remove accessible_name#292 from known`, so
the list cannot go stale. `"knownInVariants"` lists violations that only the variant runs show (they play every scenario on the
ant-light entry and in other densities and scales); `variants.sh` reads both lists, and with every relation picked it fails an entry
of `knownInVariants` that no variant used. `tools/scenario/tests/self_test.sh` runs the cases in `tools/scenario/tests/invariants`;
`//tools/scenario/invariants:invariants_test` covers the rules no component can break on purpose (two radios checked, a selected item
without its box, a 20 px icon Button beside another, a 32 px Button in a phone run).

**Phone runs.** `"device": "phone"` makes a run a touch run with the 44 px bound; `"pointer": "touch"` only a touch run (no hover,
24 px bound). `scenarios/basic/targets_phone.jsonl` plays the demo gallery at 390×844 in touch, comfortable and compact density.

## Variants

`tools/scenario/variants.sh [SCENARIO.jsonl ...]` (`RELATIONS=cadence,density` picks some) runs each scenario in several variants on the
ant-light entry and checks a relation between their results. Every variant also keeps the invariants (with the scenario's `known`).

| Relation | Variants (the first is the base) | Must hold |
|---|---|---|
| `cadence` | `input`: a frame before every pointer, key and text record (the default); `checks`: frames only at `expect`; `every`: also a frame after every platform record; `random`: after a seeded random half of them | the same actions, data model and display list at every `expect` as the base, except the pressed look: a tap with no frame between press and release shows its press in the next drawn frame (#371); the replay verifies |
| `density` | `compact`, `comfortable`, `touch` | no target (component, item) gets smaller towards touch while it is below 48 CSS px |
| `textScale` | `100`, `150`, `200`: a `preferences` record with that text scale first, and the scale added to the scenario's own `preferences` lines that set none | every invariant holds, and the variants also check `target_reachable`: every target (not hidden) lies inside the viewport or inside a scroll container (WCAG 1.4.4: 200 % text without loss of content) |
| `deviceScale` (nightly) | `dpr1`, `dpr2`, `dpr3`: the viewport's scale and every pointer position and wheel delta multiplied | the same actions, data model and display list (CSS px) at every `expect`, so the hit test at the same CSS point finds the same target |
| `theme` (nightly) | `light`, `dark`, `contrast` (high), `dark_contrast` | the same actions, data model, draw geometry (kind, x, y, width, height) and targets; styles may differ |
| `coalescing` (nightly) | `whole`; `moves`: each move of a held pointer as four moves over the same time; `characters`: each typed string one character at a time; `ime`: each typed string composed one character at a time, then committed | the same actions, data model and display list at every `expect` |

A broken relation names both variants and the first difference: an action, a data path, or a display-list record. A scenario may leave
out a relation or a variant, with a reason that the report lists:
`"variants": {"cadence.every": "#303: replay from a snapshot moves focus in an open overlay"}`. A reason is an issue, or why the
difference is by design (undo steps differ between one commit and typed characters). The output of a relation that holds is deleted as
soon as it is judged; that of a broken one stays.
CI runs `cadence`, `density` and `textScale` on every PR,
about 30 s; `.github/workflows/nightly.yml` runs `textScale` and the other three every night (about a minute) and on demand, with the failing frames as an
artifact. A nightly failure is a finding: an issue with a lane label, plus an opt-out that cites it.
`tools/scenario/tests/variants/cadence_dependent.jsonl` (a Button that arrives with the click) must break the cadence relation.
`tools/scenario/tests/variants/text_scale_cut.jsonl` (a TextField that fits at 100 % text and runs past the viewport at 200 %) must break
the text scale relation.
The runner options behind them (`runner.h`): `option_checks_only` (256), `option_extra_frames` (512) and a 16-bit seed from bit 16, in
the options step.

## Every control by keyboard and by touch

`tools/scenario/explore/reach.mjs` (`control_reachable`, #472) plays a scenario's opening screen (its lines up to the first input, without
the expectations) in the stepping runner and asks of every interactive control (an a11y node with role button, checkbox, textbox, tab,
menuitem, link, radio, switch, slider, date_time, combobox, option or treeitem that is not disabled or hidden) two things:

- **keyboard**: Tab or Shift+Tab focuses it, or an arrow key does from a Tab stop of a composite (a stop whose role is tablist, menu, list,
  listbox, tree, grid or radiogroup, or a component with more than one control among its items). Each walk runs until focus comes back
  to its first stop; when both walks close, a control that only one of them reaches is a `shift_tab` finding; a walk that never comes back
  to its first stop is a `trap` finding (WCAG 2.1.2), named by the first stop of the cycle it falls into (#694);
- **touch**: it has a pointer target that is not hidden and has a size.

Controls under an open modal (targets before the frame's `modal_first`, the `modal` line of a check) are inert and not asked about. The
check dump's `focus SLOT ITEM` line is the engine's focus. By default it runs the gallery and every package scenario (one per distinct
opening) in ant and material, light, in the touch, comfortable and compact densities, at 100 and 200 % text. CI runs touch and compact at
100 % on every PR (about 4 s); the nightly runs all of it in light and dark. A finding names the component, what fails and the entries; a
known one goes in the scenario header as `"knownReach": ["control_reachable:componentId#issue"]`, and an entry that excuses nothing fails
the default run. `tools/scenario/tests/reach/menu.jsonl` (a Menu opened by its data, whose items only the arrow keys reach) must fail with
`--arrows off`.

## Hover

[`catalogs/hover.tsv`](../catalogs/hover.tsv) says what every part of every component does under the mouse, and
`tools/scenario/explore/hover.mjs` (`hover_expected`, #870) holds the components to it. It finds both faults: a control that does not
react (**missing hover**) and a static part that does (**unwanted hover**). A component of the Basic catalog or of a
`catalogs/*/catalog.json` without a row fails, and so does a row without its component.

```sh
RUNNER=... node tools/scenario/explore/hover.mjs                          # the table
RUNNER=... node tools/scenario/explore/hover.mjs --sweep                  # and every control of every demo screen, as in CI
RUNNER=... node tools/scenario/explore/hover.mjs --matrix material-dark-touch
```

### What a verdict means

| Verdict | Under the pointer | Give it when |
|---|---|---|
| `feedback` | its look changes, no new text | a press acts on it, on exactly the region that the press would take |
| `hint` | new text appears, what was there stays as it is | JUI knows something that the picture does not say |
| `feedback+hint` | both | both, as an icon-only Button |
| `none` | nothing it draws changes | neither: a reaction promises an action. Also every disabled control |
| `hold` | nothing it draws changes, but a timer waits | a Toast |

Only the draws of the component itself count (the `owners` line of the check dump); its children have rows of their own.

### Adding a row

One row per part that behaves differently, tab-separated, next to its component's other rows (`*` as catalog and component: a rule for all):

- `shows`: what a hint says. `cursor`: `default`, `pointer`, `text` or `column_resize`, checked at every point of the probe (#868); `-` is not checked,
  nor is the cursor of a row whose whole verdict waits for a gap, nor `default` where the point is also on another component's target.
- `touch`, `keyboard`: how a hint is reached without a mouse (`tap`, `long_press`; `focus`, `arrows`, or `name`: only a screen reader gets
  it). The check does the same gesture and the same keys (for `arrows` ArrowRight, then ArrowDown) and wants the same text, so a hint that
  only a mouse can reach fails. For the other verdicts the two columns are documentation.
- `gap`: `-`, or `#N`, the open issue because of which the part does not do this yet. The row must then still fail its verdict: once
  the part behaves, the check fails with `fixed: remove gap #N`, and the pull request that fixed it puts `-` there. `touch:#N` excuses only
  the touch way. The job summary lists the gaps a pull request adds.
- `probe`: `SCREEN#component@x,y`, points in percent of the component's box. `SCREEN` is a demo agent screen (`gallery_pos`) or a file
  under `scenarios/`, played up to its first input, or up to a golden with `basic/button_busy.jsonl:busy`. `component[2]` is an item of a
  template. `x,y;x,y` are two regions that must react separately, or the finding is `reacts as one`. Several probes are separated by a space.
  `component!` puts the component alone on the screen first: a component without an accessibility node needs it, since its draws cannot be
  told from its parent's.
- `reason`: one line, why. The finding prints it.

A probe that finds nothing to hover fails as `not placed`, in a row with a gap too: the component is not on the screen, the opening is
gone, or the runner is older than the catalog and draws placeholders. Only a part that draws nothing (a chart's `Series`) may have `-`.

The sweep (`--sweep`) needs no rows: it hovers the centre of every a11y node and target of every demo screen. A component whose rows are
all `none` and a disabled control must not react anywhere.

A stroke or a filled shape that only moves its points looks unchanged to the check: the dump has its colour and width, not its points.

### Arguing for another verdict

Change the row and its `reason` in a pull request. Ask, in this order: does a press here do something (`feedback`)? Does the user want to
know something that the picture does not say (`hint`)? If neither, it is `none`. "It looks livelier" is no reason, and "nothing happens today"
is a `gap`, not a verdict. A verdict that breaks these rules on purpose says so in its reason, as the row of a DataGrid does.

## Looks lint

`//tools/looks:looks_test` (#274) needs no scenario. It resolves every look of `render/paint` against the theme tokens, in Ant and
Material, light and dark, normal and high contrast:

- **States look distinct.** For button, primary button, borderless button, field, checkbox off and on, and the selection box, every pair of
  base, hover, pressed, focused and disabled must differ: a focus outline, or a fill or border at least 8 of 255 apart in some channel
  after compositing over the page. Pressed counts only for controls that are pressed (not the field, which takes focus). Selected is the
  selection box against a borderless item, and checked is checkbox on against off.
- **Focus is visible.** The focus outline is at least 3:1 against the page background it sits on (WCAG 2.4.13).
- **Text buttons look pressable** (#671). A resting borderless Button differs from body text on the page: a fill or border, or a label
  colour (`borderless` style, theme slot `colorTextButton`) 8 of 255 apart from the text colour. Material only: Ant's `type=text` button
  keeps a neutral label by design and shows its fill on hover.
- **Text meets AA.** Each text style on each box it is drawn on, in each of that box's states: 4.5:1, or 3:1 for large text (24 px, or
  19 px strong). Disabled text is exempt. Placeholder text is judged as text: WCAG has no exemption for it, and in an empty field it is
  the only label shown.

Findings print as `looks: <theme> <mode> <contrast> <what>`. The `known` table in the test lists patterns (`*` matches any run) with
their issue; an unused pattern fails, so a fix must delete its entry. The lint fails on the looks from before #243 (no focus outline on
primary and borderless Buttons: `button_primary: focused looks like base`).

## Goldens

Next to the scenarios, in `goldens/`. The display list is text, one draw per line (`kind x y width height style clip "text"`), the same
for every mode (light, dark) of one theme family and density, so a review sees what moved. The image is a PNG of the CPU rasteriser (`render/raster`) per
matrix entry; `TOLERANCE` sets the largest channel difference allowed (default 0: the rasteriser is deterministic on x86-64).

`UPDATE=1 tools/scenario/run.sh [files]` writes the goldens instead of comparing them; look at every image before committing it.

## A failure

The report names the scenario, the theme, the expectation and its line, and says what differs:

```
FAIL scenarios/basic/button.jsonl (6 checks)
  button [ant-light-comfortable] expect #0 (line 7): display list differs at record 1:
    expected: 1 0 0 78 80 1539 0 ""
    actual:   1 0 0 78 80 3 0 ""
  button [ant-light-comfortable] expect #0 (line 7): image differs in 332 pixels (largest channel difference 208); see .../button.variants.ant-light-comfortable.{expected,actual,diff}.png
  button [ant-light-comfortable] expect #1 (line 9): actions: expected [...], got [...]
```

The diff image marks differing pixels red over a faded copy of the actual one. CI uploads the output directory (`failed-linux`).

## Running it

```sh
tools/scenario/run.sh                           # every scenario under scenarios/
tools/scenario/run.sh scenarios/basic/list.jsonl
UPDATE=1 tools/scenario/run.sh scenarios/basic/list.jsonl
tools/scenario/tests/self_test.sh               # a wrong scenario fails with the report above
```

`RUNNER` names a runner binary (default: Buck2 builds `//tools/scenario:runner` for `linux_release`), `OUT` the output directory
(default `buck-out/scenarios`). CI runs both scripts in the `build linux` job.

In CI the scenario step saves each check's output and `tools/scenario/summary.mjs` writes one table to the job summary: every check, pass
or fail, its count line and opt-out count, the first failures, and the known entries and opt-outs that scenario headers gain against the
base of the PR or merge group (`known`, `knownInVariants`, `knownLive`, `knownReach`, `variants`) and the gaps `catalogs/hover.tsv` gains, so a reviewer sees what a PR excuses.

## How it runs

1. `tools/scenario/js/compile.mjs` turns the file into steps: batches of binary records, taps and checks. It reads the record layouts
   from [`records/records.tsv`](../records/records.tsv), so it cannot drift from the C header.
2. `tools/scenario/runner` (C, `//tools/scenario:runner`) applies the records to the render core, lays out a frame at each tap and check
   and before each pointer record that follows a change (a browser draws after every input, so a press hits what is on screen: a drag
   right after the tap that focuses a field selects the same letters natively and live), and writes per check the digest, the outbox (action records), the data values asked for, the a11y nodes, the targets (`place` lines
   give each target's slot, item, left and top on screen, width, height and whether it is hidden), the display list and, for a golden, the
   image: the frame through `render/paint` (`paint_frame`, by way of `core/draw`) into a `render_list` with real glyphs and icons from
   the CPU-fallback atlas (`//core/draw:cpu`, 512 texels square), rasterised in strips by `raster_rows`. The runner links the font
   chunks (`//tools/scenario:fonts`) and hands them to the text host before the first frame, so layout and paint measure the same
   text.
3. `tools/scenario/js/check.mjs` turns action records back into A2UI `action` messages and compares everything.
4. Every run is also a replay test (#26): the runner records the session in a replay log (`core/replay`) while it runs, then replays
   the log into a fresh core and stops with the first frame whose digest differs. It writes the log as `replay.log` beside the checks.

## Replay logs

`core/replay` keeps what the core cannot read again by itself, in a 64 KiB ring that drops the oldest entries when full:

- a header: format, build hash (records layout hash xor SDK ABI hash), the hash of each catalog slot, the face hashes of the fonts
  in use (set by the text host through `jui_replay_set_font`; the scenario runner records the seven faces of the theme's family and
  the icon font), entry and dropped counts;
- every input record (pointer, key, text, viewport, frame: the only way time, locale and input reach the core) in full;
- per protocol message, its message number and the sequence range of its records, not the records: the agent's session keeps those;
- per frame, the display-list digest and whether a surface was created or deleted or an action left since the last frame;
- per package registration (#336), a package entry (`jui_replay_package`, `jui_snapshot_note_packages`) with the mask of catalog slots
  that have a package bound, so a replay binds each package at the point the recording did and frames drawn with placeholders
  replay too. The web core notes one after each `jui_web_package_register` that binds; the runner after each load;
- **snapshots** (#26, `core/snapshot`): before a frame that follows a surface or action boundary, the compact current state is written
  into the ring as records, with no copy of the engine: the viewport, preferences and wall-clock records, the data model of every live
  surface as `data_write` records in tree order (sparse arrays with their declared length), and one state entry (last protocol
  sequence applied, current surface, focus, caret and selection, the scroll offset and measured extent of every component that has
  one, the visible ranges last reported, the outbox sequence, the mask of bound packages). Components are not in it: they come from the protocol messages, which
  the agent's session keeps. Of an obscured TextField a snapshot holds the current text, as part of the data model, and the ring holds what was
  typed while those entries last; text erased before the snapshot is not in its undo history (#909). A snapshot is whole when all its records are still in the ring (the state entry counts them).

Entries are 8-byte aligned: `{kind, length}` then the bytes. `jui_replay_export` writes header plus entries oldest first;
`jui_replay_next` walks them. The web driver keeps one ring per core (`jui_core_replay`).

**Restarting from a snapshot** (`jui_snapshot_find`, `jui_snapshot_apply`): a fresh core takes the protocol records up to the state's
sequence from the agent's session, then the snapshot's records and state, then the ring's entries after it, skipping protocol records
it already has. The runner checks both ways after every scenario: from the start when the ring dropped nothing, and from the newest
whole snapshot always (and only that way when the ring has dropped its oldest entries). The gallery's snapshot is about 19 KiB.

**Stand-ins until other tickets land**, each replaced without changing a scenario:

- A2UI to records is the JavaScript compiler above until the protocol binary (#94) exists; then the runner feeds the JSON lines to it.
  It knows only `${/path}` templates in `formatString`.
- A scenario without `matrix` runs in the comfortable density of every theme and mode; one that names an entry of another density
  (`material-light-compact`) runs there too, with goldens of that density (`scenarios/basic/theme_family.jsonl`).

## Sessions from the site

A saved session (the site's Save session button, #277) is a file holding the driver's replay ring export, then a JSON object to the end of the
file: `version` (the site's commit), `screen` (the demo agent's screen), `matrix` (a matrix entry such as `ant-light-comfortable`), `device`
(`ios`, `android` or `desktop`), and any other keys the site adds. The file starts with the ring header, so `ring_check` (#276) reads it as a ring.

The site's **Save session** button (header, #277) makes this file on a press only, never by itself: the driver hands the ring back
(`uploadReplay(false, '')`, no request), and the page appends `version`, `screen` (or `scenario` for a scenario view), `matrix`, `device`,
`viewport` (CSS px), `scale` (device pixel ratio) and `scroll` (the scroll profile), then downloads `jui-session-<commit>-<UTC time>.bin`
(a share sheet where a browser cannot download). The footer's **Report a bug** link asks for the file. `site/test.sh WORK` builds the site
and checks it in headless Chrome by touch on a phone viewport: the button, the file's name, header, entry count and JSON, no request while
saving, and the round trip of the fresh file through `from_replay.mjs` with the session's digests (but frame 1, #379). CI runs it in the
wasm32 job. `tools/scenario/tests/sessions/till_touch.bin` is one such file (two taps on the till screen), recorded with
`SAVE=tools/scenario/tests/sessions/till_touch.bin site/test.sh WORK`; `self_test.sh` converts it and checks its touches and header. It does
not compare its digests, which move with every paint change; the fresh recording in `site/test.sh` does.

```
RUNNER=... node tools/scenario/js/from_replay.mjs SESSION.bin > found.jsonl     # or --messages FILE.jsonl, --agent SCREEN, --matrix ENTRY, --title TEXT
```

`from_replay.mjs` turns every input record into a line with its `"time"`: `pointer`, `scroll`, `key`, `type`, `ime`, `viewport`,
`preferences` and `frame` where one says it exactly, a `record` line otherwise. A run of protocol message entries becomes
`{"agent": "start"}` (the first) or `{"agent": "respond", "actions": [...]}`, since the site's in-page demo agent is deterministic; with
`--messages` each message entry takes the next A2UI line of that file instead. Every frame entry becomes an `expect` of that frame's digest,
and the scenario runs at `cadence: checks`, so the runner draws exactly the frames the session drew. The tool runs the scenario natively,
fills in each `expect`'s actions and each `respond`'s, and prints the scenario. The header keeps the session's JSON under `session`, with the
ring's build hash.

It exits 0 when every frame has the session's digest, 3 on a replay gap (stderr names the first differing frame and its line), and 2
when it cannot convert: a ring that dropped its oldest entries (the session must be saved before 64 KiB of entries) or one the runner stops on.

The flow for a bug report with a session attached:
1. `node tools/scenario/js/from_replay.mjs SESSION.bin > found.jsonl`. A replay gap is a bug of its own: the ring misses something the page did (#336: a package
   that loaded while the page drew).
2. `tools/scenario/run.sh found.jsonl` runs the invariants on every frame of the session, and `tools/scenario/variants.sh found.jsonl` the
   variants.
3. Cut it down to the lines that still show the bug (by hand, or with the shrinker of #279), drop the digests that no longer matter, and
   keep it as `scenarios/found/<issue>.jsonl` with the issue in its title.

Tests: `self_test.sh` converts the till scenario's own ring and runs the result, then flips one frame digest and expects a replay gap at that
frame. The live web test (`platform/web/tests/scenario_live.mjs`) saves each live scenario's ring from headless Chrome as a session (touch and
mouse input, real times) and requires the same digests natively. A ring's package entry (`jui_replay_package`) becomes a
`{"packages": "load", "bound": MASK}` line under a `"packages": "late"` header, and ring_check binds at the same entries (#449), so a package
binds natively where the page bound it. It skips the scenarios whose `cadence.every` variant is opted out, since a session draws a frame after every record and meets the same bug.

## Browser rings under the native invariants

`ring_check` (`//tools/scenario:ring_check`, #276) replays a ring, or a saved session, into a fresh core natively and runs every invariant
on each frame the browser drew, at the browser's cadence (rAF, worker round trips, the protocol worker's batching):

```
RING_CHECK=... node tools/scenario/js/ring_check.mjs SESSION.bin SCENARIO.jsonl [--matrix ENTRY] [--touch] [--native OUT]
ring_check RING STEPS OUT THEME MODE DENSITY OPTIONS     # the binary: STEPS is the scenario compiled by compile.mjs
```

- It reads the ring header and then exactly the header's entry count of entries, so a session file's JSON after the ring is never read
  as entries. It refuses (exit 2) a ring of another build (records layout or SDK ABI) and one that dropped its oldest entries.
- Each input entry is applied as it is. Each protocol message entry takes the next `count` protocol records of the scenario's compiled
  steps, in order (the browser's protocol worker numbers its records itself, so sequences are not compared); the last one must be the
  message's commit. Each frame entry draws a frame, compares its digest with the ring's and runs the invariants, `text_contrast` included
  (on its own CPU raster and atlas, as the runner does). `ring.txt` lists the
  digest gaps, `invariants.txt` the findings as the runner writes them, with the ring entry of the last input as the cause.
- `ring_check.mjs` compiles the scenario, excuses findings the scenario's `known` or `knownLive` lists (`knownLive`: violations only a
  browser's cadence shows, kept apart from `known` because a native run never meets them and would call them stale; a tap whose press
  and release reach the core before the same frame needs no excuse, since the core holds its pressed look for one drawn frame, #371),
  and reports each other one with the browser frame,
  the input before it (as a scenario line, with its time), and whether the native run of the scenario (`--native`, its out directory)
  shows it too or only the browser's cadence does. It exits 0 when every digest holds and nothing fails, 1 on a finding, 3 on a replay
  gap and 2 when it cannot read the ring.
- The live web test runs it on every live scenario's ring in both passes (`--touch` in the touch pass, so a hover drawn under a finger
  fails), skipping the same scenarios as the session conversion above.

## Exploring

`tools/scenario/explore/explore.mjs` (#279) generates input with a seed and uses the invariants as the oracle:

```
RUNNER=... node tools/scenario/explore/explore.mjs --start gallery --seed 7 --seconds 600 [--steps N] [--matrix ENTRY]
  [--viewport 390x844] [--scale 2] [--text-scale 150] [--pointer touch] [--out DIR] [--trace FILE]
```

- **The start** is a demo agent screen (`gallery`, `till`, `rows` or another), a package area (`table`, `nav`, `overlay`, `form`, `pos`,
  `chart`: the opening of `scenarios/packages/<area>.jsonl`, up to its first input), or a scenario file whose lines become the opening. It also
  takes the viewport, scale, text scale, pointer and matrix entry of the variant. Findings that the opening alone already shows are
  background, not findings.
- **The generator** works in batch mode: after each run it reads the last frame's targets (`place` lines in the check dump: slot, item,
  left, top, width and height on screen, and whether the target is hidden) and its a11y nodes, then picks one action:
  - pointer: tap, Shift+tap, right click, long press, double tap, drag or fling at the centre, an edge, a corner or inside a target; a
    hover that rests there; or a wheel over it;
  - keys: Tab, Shift+Tab, the arrows (also with Shift), Enter, Space, Shift+Space, Escape, Home, End, PageUp, PageDown and ContextMenu;
  - the focused node is the check dump's `focus` line (generator 2; generator 1 read a flag the dump never set, so it never boosted text);
  - text from a grammar (a long sentence, a long single word, emoji, Cyrillic, Greek, spaces, digits, a paste of about 600 bytes), and
    IME preedits then a commit;
  - a page scroll, a viewport resize, a preferences change;
  - `{"agent": "respond", "actions": [...]}` whenever an action was sent.

  A touch run (`--pointer touch`, or a scenario start whose header has `"pointer": "touch"` or `"device": "phone"`) picks no hover,
  wheel, right click or Shift+tap, which a phone never sends, and its page scroll is a swipe at the viewport's centre (generator 3).
  Pointer positions and wheel deltas are written in device pixels: the targets' CSS pixels times `--scale` (generator 3; generator 2
  tapped at CSS pixels, a third of the way at scale 3).
- **Coverage.**
  - Every (component type, a11y flags, action) triple counts. The kind of action is weighted by how new its triples are, then the target
    by its own count, so unseen triples come first.
  - A step whose frame and semantics tree hash were seen before is kept only half the time, so episodes (60 steps from the opening) drift
    toward new frames.
  - The report counts actions and (state, action) pairs per component type, and is written to `coverage.txt`.
- **Every input line carries `"time"`.** The same seed and generator version (`generatorVersion` in `generate.mjs`, bumped on any change
  to what it picks) give the same steps. `--trace` writes them, one JSON array per step.
- **A new finding** stops the episode and shrinks while the same rule fires on the same component type, and while the opening alone
  stays clean. The passes, in order:
  1. drop chunks of lines, then single lines; pointer presses stay well formed (in a touch run no `move` is left outside a press);
  2. drop whole presses (down to up);
  3. shorten typed text;
  4. turn drags into taps;
  5. shrink the opening's viewport;
  6. drop preferences.

  A runner that stops is a finding too (`runner_stopped`).
- **The result** is `<rule>-<type>-<n>.jsonl` in `--out` (default `scenarios/found/`). Its header holds the seed, the generator version
  and the variant. It has no `known` entry yet: file an issue and add `"known": ["rule:componentId#issue"]`, and the scenario runs in CI
  until the fix deletes that entry.

`self_test.sh` checks the shrinker on a planted failure (an unnamed Button with keys, drags, typing and preferences around it: 24 lines
down to 5) and that two runs with one seed take the same steps; that a touch run's shrinker keeps a drag's moves inside its press
where a mouse run's keeps the bare move; and that a touch run of the till at scale 3 generates and keeps no button-less move, wheel,
right click or Shift+tap. The `explore` workflow (`.github/workflows/explore.yml`) runs the
explorer by hand only (`workflow_dispatch`: seconds, seed, screens, pointer) and uploads the findings and reports as an artifact.

**Stepping mode.** With `-` for the steps file (`runner - OUT THEME MODE DENSITY`), the runner reads steps on stdin. At each check step
it writes the facts on stdout, then `checked N`:

- the `found` lines of the frames since the last check, as in `invariants.txt`;
- the check dump, as in `check-N.txt`.

Images and `replay.log` still go to OUT, and the replay is verified when stdin ends. `tools/scenario/explore/stepper.mjs` drives it:
`advance(lines)` takes the scenario so far, ending in an `expect` line, sends only the steps after the last check it sent, and returns
the last check's facts with the findings of every frame since the last advance. One process can then play a whole exploration, and a
choice can read the state the last input left (#279, shared with the LLM agent of #280).

The explorer steps: each step is one `advance` on the episode's runner. A step it drops (a dull frame) cannot be taken back, so the
explorer starts a new runner on the kept lines in one `advance`. Shrinking still replays in batch mode. The same seed takes the same
steps as the batch explorer did, three to six times faster (150 steps on the gallery: 7.6 s down to 1.3 s). `tests/step_test.mjs`
checks that stepping gives every check and finding of batch mode, one check at a time and all in one advance.

### The findings page

`site/findings.html` lists the findings for review on a phone, with no backend (#281). It reads a bundle written by
`RUNNER=... node tools/scenario/explore/bundle.mjs OUT [FILES | DIRECTORIES]`. By default the bundle covers `scenarios/found/`. For
each finding, the bundle replays its scenario and keeps:

- the CPU raster of the frame at the finding;
- the frame before the last input;
- the scenario itself;
- the class (the rule), the explorer's signature, the matrix entry, the charter (seed, generator, start, pointer, viewport) and the
  issues of its `known` entries;
- the rule's text from the table above, as the rationale.

A committed finding that no longer fires (its fix landed) is shown as fixed: the frame before its last input and the frame now, its
issues from the title, and only Play and Scenario.

`findings.json` names the build. The page shows each finding with Play (the scenario in the site's player; `scenarios/found/` is a group
of the site's scenario list) and its file. Accept, Reject and Duplicate open a prefilled GitHub issue:

- Accept carries `ux-checks` and the lane.
- Reject asks for the reason for the not-a-bug list.

The page stores nothing. The Pages build bundles `scenarios/found/` (`RUNNER` for `site/build.sh`). The explore workflow writes the
bundle of its own findings with the page into its artifact as `page/`; serve that folder to review it. `site/test.sh` checks the page
on a 390 px screen.

### LLM exploration (#280)

`tools/scenario/explore/ux.mjs` is the tool surface an LLM agent (or a person) explores with, by shell commands over the stepping mode
above. It keeps no process: a session is a directory with `meta.json` (header, start, variant, charter, the digest of every check so far,
the signatures the opening already shows) and `session.jsonl` (the scenario so far), and each call replays it in one `advance` (well under
a second on the till, about a second on the gallery). [`AGENT.md`](../tools/scenario/explore/AGENT.md) is the agent's guide; the owner's
rule holds: **the agent finds, code checks**, and nothing an agent says fails CI.

```
RUNNER=... node tools/scenario/explore/ux.mjs start DIR --start SCREEN|AREA|SCENARIO.jsonl [--charter FILE] [--viewport 390x844] [--scale 2]
  [--text-scale 150] [--pointer touch] [--device phone] [--matrix ENTRY]
ux.mjs step DIR '{"tap": "product[2]"}' '{"key": "Tab"}' ...    ux.mjs tree DIR [--depth N] [--width N] [--all]
ux.mjs shot DIR [--region x,y,w,h] [--out FILE]                 ux.mjs facts DIR HANDLE
ux.mjs save DIR --title T --class C --rationale R [--kind rule|predicate|relation|expect|golden|visual --check TEXT] [--node HANDLE] [--out DIR]
ux.mjs verify FILE...    ux.mjs signature FILE...    ux.mjs dedupe FILE|DIR...    ux.mjs charter FILE
```

- **The tree.** One a11y node per line, indented under its parent: role, accessible name (its own text, its description, or for
  `button`, `tab`, `menuitem` and `link` the text of its descendants), value, a handle, the component type, the rect in CSS px, the
  flags a user perceives, `*focus*`, and `hidden` or `offscreen`. The handle is the component id, `[item]` for a template instance and
  `~2` for a second node of one instance. Unnamed groups and the text inside a content-named node are folded; runs of three or more
  offscreen nodes become one line; `--all`, `--depth` and `--width` show more. A table's `sdk_a11y_row` entries print one line per row.
  The runner's check dump carries what this needs: a `node` line per a11y entry (its parent entry, rect after scrolling, hidden,
  name, value and description in hex) and an `owners` line (the a11y entry that owns each draw).
- **A step** appends the lines with their `"time"` (16 ms apart unless given; `{"tap": HANDLE, "hold": ms}` becomes a pointer down
  and up at the centre of the node's hit area, in device pixels: the CSS centre times the session's scale; with `hold` a frame line between them, past the long-press threshold) and an `expect`; when the step sent actions and the screen has a demo agent, `{"agent":
  "respond", "actions": [...]}` and another `expect` follow. It prints the actions, the changes of the data model (the paths the
  messages write or bind, up to 64), the focus change, the tree diff and the invariant violations of every frame of the step (with the
  frame's PNG; a signature the opening already shows is marked background). A step that fails leaves the session as it was.
- **shot** writes the CPU raster of the frame now (device pixels, `--region` in CSS px); **facts** a node's flags, name source,
  hit areas, its subtree's draws (kind, rect, box or text style with its state variants, text) and the most common colours of the
  raster under the node and under each text.
- **save** writes `<class>-<type>-<n>.jsonl` (the session, every `expect` filled with the actions it saw, the header's `ux` holding
  the charter, the variant, the class, the rationale, the proposed check, the node and the check index of the frame), the finding record
  `<name>.json` (with the signature, the digests and the build) and the frame as `<name>.png`, into `--out` or `UX_OUT`. It first replays
  the session three times in batch mode and refuses, writing nothing, unless every replay has the same frame digests and the same image
  of the last frame, and those are the digests the session was explored with; then it checks the written scenario the same way.
  The scenario runs under `run.sh` like any other; turning it into a regression scenario with its check is a person's (or the lead's) step.
- **verify** replays saved findings three times; a record whose digests differ on the build that saved it fails, on another build it
  is noted. **dedupe** groups findings by signature: class, check kind (with the rule, predicate or relation name, or for `expect` the
  key paths of the expect line to three levels, such as `expect:a11y.line_remove.role`), component type, catalog. **save** refuses a
  `predicate` check that does not start with its `name:` and an `expect` check that is not an expect line; **signature** and **dedupe**
  sign saved records again with the current rule.
- **Charters** (`tools/scenario/explore/charters/*.json`) are data: `id`, `title`, `persona`, `start` (screens or areas), `variant`
  (`viewport`, `scale`, `textScale`, `pointer`, `device`, `matrix`), `focus`, `checklist` (class ids), `budget` and `notABug`
  (`{signature, what, reason}`, fed by triage). `classes.json` lists the issue classes of epic #265, with the code checks that already
  cover each (`covered`), which `ux charter` and `ux start --charter` print so the agent does not report them again.
- **Bundle.** `bundle.mjs` takes these findings too (a header with `ux`): the page shows the agent's rationale and proposed check, the
  frame of its last check and the frame before its last input.

`tools/scenario/tests/ux_test.mjs`, run by `self_test.sh`, plays a till session (start with a charter, a tap by handle, two Tabs), checks
that two sessions print the same and keep the same lines and digests, writes a shot and facts, saves and verifies a finding, and requires
the refusals: a session whose digests are not its replay's, and a finding whose frames moved on the same build.

## Scroll physics

`tools/scenario/physics/physics.mjs` (#275) records the scroll curves of `core/engine/src/scroll.c` per platform profile and compares
them with reference curves. `self_test.sh` runs it, in about a second:

```
RUNNER=... node tools/scenario/physics/physics.mjs [OUT]    # default OUT buck-out/physics
```

**How it records.** Every case is a generated scenario on a 400×800 viewport with a List of 150 Button rows (40 px apart). A scenario
header with `"trace": "scroll"` makes the runner write `scroll.txt` in OUT, one line per pointer or frame record:
`kind offset over velocity speed forward dragging gliding springing`. Here `offset` is the first scroller's state in px, `over` is the
signed rubber-band shift, `velocity` is the last tracked speed in px/s, and `speed` is the iOS glide speed in px/ms·1000. The tool pairs
the lines with the records' times. Every case runs twice, and the two traces must be equal (`deterministic:<case>`).

**The cases**, for every profile:

- flicks at 300, 1000, 2000, 4000 and 8000 px/s: moves every 8 ms with seeded ±2 ms timestamp jitter (positions at the true times; the last
  move is on time), released on a 16 ms frame tick, then ticks for 4 s;
- the same 2000 px/s flick with ticks every 8, 16 and 33 ms, released 20 ms after a tick;
- wheel steps past the bottom, then past the top, then a 4000 px/s fling back into the top;
- reduced motion: a flick, wheel steps and a pull past the top;
- iOS only: pulls of 40, 200 and 800 px past the top, held, then released; a second 2000 px/s flick 200 ms into the first one's glide.

**The reference curves** are `tools/scenario/physics/<profile>.json`. Each holds `sources` (where every number comes from), `momentum`,
`rubberBand`, `spring`, `carry` and `known`:

- `momentum.model` `exponential` (ios): the speed keeps `keepPerMs` of itself per ms and the glide ends under `stopSpeed`;
  x(t) = v₀·(1 − keepᵗ)/(−ln keep)/1000.
- `momentum.model` `spline` (android): Android's `SplineOverScroller`, built from `inflexion`, `startTension`, `endTension`, `friction` and
  the physical coefficient `gravity · inchesPerMetre · ppi · tuning`.
- `momentum.model` `none` (desktop): no glide.
- `flickMax` caps the speed the reference starts from; `rubberBand` is `c·x·d/(c·x + d)`, capped at `capShare` of the view; `spring.rate`
  is the critically damped spring's ω, x(t) = x₀·(1 + ωt)·e^(−ωt).

The glide is compared from the release velocity the engine measured, so a wrong estimate fails `release:*` and not the curve.

| check | passes when | tolerance |
|---|---|---|
| `release:<v>` | the engine's release velocity is near the finger's | ±10 % |
| `distance:<v>` | the glide's distance matches the reference | ±10 % |
| `rest:<v>` | the glide stops when the reference does | ±15 % |
| `curve:<v>` | every frame's offset is near the reference curve | 10 % of the distance |
| `monotone:<v>` | the offset never goes back during the glide | exact |
| `jerk:<v>` | the speed between frames changes by at most 10 % plus 2 px of rounding per frame | |
| `still:<v>` | desktop: the offset does not move after the release | exact |
| `rates` | ticks of 8, 16 and 33 ms give the same offsets every 528 ms | ±1 px |
| `rubber:<x>` | ios: a pull of x px shows the rubber band, capped | ±1 px |
| `spring:<x>` | ios: the spring back follows the critically damped curve, never crossing the bound | ±2 px |
| `bounce`, `bounce settle` | ios: a fling into the top overshoots and settles within 1 px, between 300 and 600 ms after it hits | |
| `edge clamp` | no rubber band: a fling into the top shows no overscroll | exact |
| `wheel clamp` | wheel steps past either end leave the offset exactly at the bound on every frame | exact |
| `carry` | ios: the second flick starts at the glide's speed plus its own, up to `maxSpeed` | ±15 % |
| `reduced glide`, `reduced overscroll` | reduced motion: no glide, no overscroll, no spring | exact |
| `deterministic:<case>` | two runs give the same trace | exact |

**Known.** A failing check listed in the profile's `known` (`"check": "#issue"`) passes with a note. A listed check that passes, or a key
no check has, fails, so the fix deletes the entry. All four first findings are fixed in `core/scroll` and no profile lists any: #423 (the
release velocity came from the last two samples; now a least-squares fit over the last 100 ms, as Android's `VelocityTracker`), #424 (the
android glide is now the OverScroller spline), #425 (the iOS glide stops under 20 px/s) and #426 (the glide counts time from the
release, so it does not depend on the frame rate).

## The demo agent

[`demo/agent`](../demo/agent) is a small A2UI agent with these screens: `till` (product tiles, cart lines, total, Clear and Pay, modelled
on a venue's point of sale), `gallery` (every Basic component in its variants and data states, the last action it received shown at
the top), `gallery_more` (ChoicePicker, Slider, DateTimeInput, Tabs, Modal, Image, Video and AudioPlayer: the pictures load in a browser
only, so the main gallery that the web core test replays holds none), `gallery_<package>` for each package catalog (chart, display, edit, form, nav, overlay, pos and table: every component of the
package with data, the same last-action line; `packages_view.mjs` and `packages_input.mjs`) and `rows` (100,000 rows sent a window at a
time, [windowing.md](windowing.md)). `till.jsonl`, `gallery.jsonl` and `rows.jsonl` there are their first messages (`node demo/agent/server.mjs --dump till`). The server:

```sh
node demo/agent/server.mjs --port 8040      # GET /till.jsonl or /gallery.jsonl starts a session; POST /till/actions answers an action
node demo/agent/server.mjs --replays DIR    # also keeps each client's replay ring (POST /till/replay) with the session's messages
node demo/agent/server.mjs --stdio till     # the messages on stdout, then one answer per action line read on stdin
```

Answers are A2UI JSONL. The HTTP side allows any origin and sends `Cross-Origin-Resource-Policy: cross-origin`, so an isolated page
can read it. Theme and density are the renderer's choice, not the agent's: the drivers pick a `theme/matrix.json` entry.
`scenarios/demo` drives both screens, the agent's answers included.

## In the browser

`platform/web/tests/scenario_live.mjs` plays the same files live in headless Chrome on SwiftShader, through the web driver as a user meets
it: messages as JSONL streams through the protocol worker, input lines as DOM events (CDP), a `tap` where the native runner pressed, and at
every `expect` the native frame digest and the expected actions ([web-driver.md](web-driver.md#scenarios-and-the-gallery)).
