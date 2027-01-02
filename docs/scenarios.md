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
| `{"scenario": {"title": "...", "matrix": ["ant-light-comfortable"], "agent": "till"}}` | optional, first: a title, the theme entries to run (default: the `comfortable` entries of [`theme/matrix.json`](../theme/matrix.json) whose theme does not set `"asked": true`; a theme with `"asked": true`, such as `work`, runs only when a scenario's `matrix` names it), and a screen of the demo agent; also `known` (invariant violations with an issue) and `knownLive` (those only a browser ring shows, [ring_check](#browser-rings-under-the-native-invariants)), `"device": "phone"` and `"pointer": "touch"` ([invariants](#invariants-on-every-frame)), `"browser": true` (Tab does not go round but lets go after the last control, as on a web page, #1645; without it the live test asks the driver to go round, as the runner does), `"page": true` (the surface fills the window: the core keeps the space beside the page and the invariant `page_space` judges it; every scenario of `scenarios/hosts` and `scenarios/demo` has it, #1376), `variants` (opt-outs, [variants](#variants)), `cadence` (the cadence variant to run in; a scenario made from a session uses `checks`, [sessions](#sessions-from-the-site)), and `"packages": "late"` (no package binds until a `{"packages": "load"}` line, #116) |
| `{"agent": "start"}` | the demo agent's first messages for its screen |
| `{"agent": "respond"}` | the demo agent's answer to the actions the previous `expect` lists (those actions must have been sent, or that check fails); `{"agent": "respond", "actions": [...]}` answers these actions instead (a scenario made from a session lists every action the agent was sent) |
| `{"version": "1.0", ...}` | an A2UI v1.0 message from the agent (`createSurface`, `updateComponents`, `updateDataModel`, `deleteSurface`); `updateDataModel` may carry the `juiWindow` extension ([windowing.md](windowing.md)). `juiAnswered` ([records.md](records.md#jui-extensions)) names any press in the fixed form: natively it counts as one of this session, and the live run puts in the number of the last action the page sent |
| `{"viewport": [width, height, scale]}` | the window: CSS pixels, `scale` device pixels per CSS pixel (default 1) |
| `{"preferences": {"scheme": "dark", "contrast": "high", "motion": "reduced", "textScale": 150, "scroll": "ios"}}` | the user's display preferences (`preferences` record); `scroll` is `android`, `ios` or `desktop`; missing keys are light, normal, the header's `motion`, 100, android (the live run in Chrome sends these defaults before the first line, whatever its pointer) |
| `{"frame": wall}` | a frame tick: the wall clock in Unix ms, the only time the core sees (action timestamps). It hands no picture over, only an `expect` does (`{"expect": {}}` is enough): a press after the agent wrote twice with a frame line and no `expect` between is refused, because nobody saw the page in between. When it moves the clock (`"time"`), it stands before the agent's message, not after: a browser draws the message at once, the runner after the line, and a press within 200 ms of that would be judged by two different pages (refused, `js/late_change.mjs`). The sweeps (`stepper.mjs`) refuse one that goes back or more than a day on, unless it says `"jump": true` |
| `{"pointer": [phase, x, y, ...modifiers]}` | `down`, `up`, `move` or `cancel` at device pixels (CSS pixels times the viewport's `scale`, as the platform's `pointer` record carries them), with modifiers (`shift`, `control`, `alt`, `meta`) and `right` for the secondary button |
| `{"scroll": [x, y, delta, across]}` | a wheel at x, y: `delta` down (negative: up), `across` to the right (optional), all in device pixels as for `pointer` |
| `{"key": "Tab"}`, `{"key": ["a", "control"]}` | a key press with modifiers (`shift`, `control`, `alt`, `meta`); names below |
| `{"type": "text"}` | committed text (typing, IME result, paste) |
| `{"ime": {"phase": "preedit", "text": "при", "start": 6, "end": 6}}` | a text record of another phase (`preedit`, `delete_surrounding`, `selection`, `compose_region`; [records.md](records.md)): `start` and `end` are its `cursor_start` and `cursor_end` |
| `{"burst": [{"key": "Tab"}, {"key": "Home"}]}` | input lines (pointer, key, type, ime, ...) delivered together with no frame between them, as a host that batches the input of one frame does; the runner draws once before the first |
| `{"packages": "load"}` | with `"packages": "late"`: the packages the surface asked for bind now; the frames before drew placeholders. With `"bound": MASK` only the catalog slots of the mask bind (a session's package entry, #449), 0 is none; bit 30 (1073741824) holds the regular expressions back, a mask without it gives them (#265) |
| `{"tap": "componentId"}`, `{"tap": ["componentId", item]}`, `{"tap": ["surfaceId", "componentId", item]}` | a press and release at the centre of the component as drawn now (a scroll's sub-row rest taken off); `item` picks one instance of a template |
| `{"a11y": ["activate", TARGET, argument]}`, `{"a11y": ["activate", TARGET, 0, [row, column]]}` | assistive technology acts on the component's node (an `a11y_action` record, [records.md](records.md#accessibility-actions)): `focus`, `activate`, `set_value`, `increment`, `decrement`, `dismiss`, `scroll_forward`, `scroll_backward` or `long_press`; TARGET is written as for `tap`, `argument` is 0 when left out; `[row, column]` picks one of the component's row entries (`a11yRows` below; `["soy"]` is the option with that value). After `set_value` (argument: the text's length in bytes) a `type` line gives the text. A frame is drawn before the step. The live web test acts on the mirror's element instead |
| `{"record": "pointer", "values": {...}}` | any platform record (`pointer` and after in [records.md](records.md)) with these field values, for input the lines above cannot say (a touch pointer id, held buttons, a key release, a numbered frame tick); a `text` value is a string |
| `{"expect": {...}}` | a check: draws a frame, then compares (below) |

A `{"frame": wall}` stands before the first input when a `jui.visibleRange` is expected after a later one: in the browser a list's question after its rest (#1685) would else carry the real time, and the compiler refuses such a scenario.

A component may name its catalog with `"@catalogId"`. For a catalog under `catalogs/`, the compiler reads the model
(`tools/packages/catalog.sh json`): the `catalog` record carries its hash and type count, and the component carries its type index. Each
property carries its slot, an enumeration string is sent as its index plus one, and `Child`/`ChildList` properties become children
records. The compiler writes children records the way the protocol binary does ([records.md](records.md#child-locations)), from each
type's Child-typed locations:
- For the basic catalog it reads the locations from the protocol's own tables (`protocol/catalogs/basic.c`), along with the catalog hash,
  the type count, type indices and property indices. It refuses what the protocol binary refuses there: a component without one of its
  required properties (a Button without `action`) and an enumeration string the catalog does not list (an unknown icon `name`).
- For a catalog under `catalogs/` it derives them from `catalog.json`.
- A top-level location (`child`, `children`, Modal's `trigger` and `content`) becomes one `children` record named after it, and no
  `property` record.
- A location inside a property (Tabs' `tabs/*/child`) keeps the property and adds one `children` record per component id, named by its
  pointer (`tabs/1/child`) and keyed by the property.

Before a scenario plays, `run.sh` gives its messages, the agent's included, to the protocol's C code with the catalogs of the web build
(`runner messages`: messages on stdin, on stdout `INDEX REPLY` for each refusal and `INDEX {"page":CODE}` when the page is told of it). A message that is refused there never reaches the page in
a browser, so the scenario fails with the line, the path and the reason, and is not played. A scenario that sends such a message on purpose
lists each refusal in its header, `"refusedMessages": ["/components/2/field: city (Select): \"field\" is missing"]`; one that does not
occur fails, also in the live run, where no other error of the protocol may come. The native run still applies a listed message, so check its effect in the browser only.

A key that a component's catalog does not have is dropped without a word. `node tools/scenario/js/unknown_keys.mjs PATH...` names each
one in a file or folder of messages, with the nearest known name; a host can run it over its own pages, and the `gate` job runs it over
`scenarios/`. The older names the protocol takes (`catalogId`, `metadata`, `accessibility`, `checks`) pass. A scenario that sends an
unknown key on purpose says so in its header: `"unknownKeys": ["TextField.nonsense"]`. A component that no catalog has is named the same
way, and listed by its name. It reads the keys of a component, not what is
inside their values.

`tools/scenario/tests/compile_test.mjs`, run by `self_test.sh`, checks these records. The runner registers the native package of a catalog the engine asks for (`tools/scenario/src/packages.c`, nav, overlay, table, form, display, pos, chart and edit);
`scenarios/packages/` holds their scenarios. `scenarios/hosts/` holds real pages of hosts, the messages as a host sent them with invented data, played by touch at 390 px (`scenarios/hosts/club/` also has one in a desktop window); the header's title names the host and its commit or the date of its drafts, and the pages are not changed to hide what a sweep finds in them.

Every input record carries a time: the line's `"time"` (µs) if it has one, else 16 ms after the previous record (a `"time"` moves the clock, so the records after it follow it). A press that states its `"time"` less than 1 s after the last release, with an `expect` between, is refused until a line with both `"frame"` and `"time"` pins the clock (`{"frame": 1766000000000, "time": 0}` before the first press, tap or key: what is sent earlier carries the real time): the live page lets its clock go on at every `expect`, so the two would be one double click natively and two clicks there. Keys: `Enter`,
`Escape`, `Backspace`, `Tab`, `Space`, `Delete`, `Insert`, `Home`, `End`, `PageUp`, `PageDown`, `ArrowLeft`, `ArrowRight`, `ArrowUp`,
`ArrowDown`, `ContextMenu`, `F1`–`F12`, and any single character; a named key becomes `records_key_named_base` plus its index in the
generated named-key table (`enum named` rows of `records/records.tsv`, the name in snake case: `ArrowLeft` is `arrow_left`), a character its Unicode scalar, as the records format says
([records.md](records.md)).

### Expectations

All keys are optional; `{"expect": {}}` still checks the defaults. A key that nothing reads, here, in an `a11y` or `a11yRows` entry or in the
scenario's header, fails the scenario: a misspelled check would check nothing (#1052). So does a misspelled pointer phase, modifier or preference, a scenario
without an `expect` line or with a line after its last one, and a `golden` of a blank page (no draws, or one colour). A step fails whose value does not
have the form of the table above, and so does a line with a second step or a key beside its step that nothing reads (`js/forms.mjs`, #1762).

| Key | Checks |
|---|---|
| `actions` | the A2UI `action` messages sent since the last check, in order, each matched as a subset of `{name, surfaceId, sourceComponentId, timestamp, context, userMessage}`. Missing means none |
| `data` | `{"/json/pointer": value}` in the data model of the shown surface; `"$absent"` for a missing value, `{"$count": n}` for an object or array of n members |
| `refused` | how many records the core refused since the last check (default 0: any refused record fails the check) |
| `digest` | the display-list digest, 16 hex digits (`jui_web_digest` in the browser) |
| `caret` | `[x, y, width, height]`: the caret rectangle the host gives the IME (`jui_frame_edit_state`), where the caret is drawn, a scroll's sub-row rest taken off; `null` when no field is being edited |
| `edit` | `{"selection": [anchor, caret], "compose": [start, end]}` (UTF-8 byte offsets, either key optional): the edit state an IME reads (`jui_frame_edit_state`); `compose` is `[0, 0]` when nothing is composing; `null` when no field is being edited |
| `a11y` | `{"componentId": {"role": "textbox", "flags": {"multiline": true}, "name": "Filled", "value": "Filled text", "description": "..."}}`: the component's first a11y node (`"nth": 2`: its second; an open Modal has its trigger and its dialog) has that role, each named flag (`sdk_a11y_*` in camel case) set or clear, and that own name, value and description, each an exact string (`""`: none; the name is the node's own, not one taken from its content), and `order`, its index among its a11y siblings in reading order (tree order, or drawn order, top then left, under a node with `sdk_a11y_drawn_order`, as `core/a11y` sends it), and `box` (`[left, top, width, height]`, after scrolling, as the platforms get it: what is seen of the component, cut by the scroll containers around it); live, a `multiline` flag is also checked on the mirror (`aria-multiline`), and each non-empty name, value and description must be on some mirror element (name: `aria-label`, or the text of an element that is not a textbox; value: `aria-valuetext`, or a textbox's text; description: `aria-description`), and with a `name` and a `box` a mirror element of that name must cover that box (#838) |
| `a11yRows` | `{"componentId": {"count": 9, "entries": [{"row": 0, "role": "row", "position": [1, 100000, 0, 3], "active": true}, {"row": 0, "column": 1, "role": "cell", "name": "Espresso"}]}}`: the row entries the component gave this frame through `sdk_a11y_row` (#368): their number and, per `row`/`column` (column 0 = the row; `"row": "header"` for a DataGrid's header box, `"row": "soy"` for the option of a ChoicePicker with that value), the role, name, `position` (row index, row count, column index, column count), `level`, whether it is the active descendant, and `flags` as for `a11y` |
| `focus` | `"componentId"`, `["componentId", item]` or `null`: the engine's focus (the check dump's `focus` line) is that component, that template item of it, or nothing. Native only |
| `keyboard` | `"none"`, `"text"` or `"number"`: the platform keyboard the core asks for: something edits and has no keys of its own (`sdk_editor_own_keys`, [sdk.md](sdk.md)). Native, and in the live web test a focused textarea and its `inputmode` |
| `cursor` | `"default"`, `"pointer"`, `"text"` or `"column_resize"`: the mouse cursor the core asks the host for (`jui_engine_cursor`, the check dump's `cursor` line: 0 to 3 in this order), derived from the hovered target's role; `"default"` in a touch run. Native, and the canvas's CSS cursor in the live web test |
| `saved` | `{"name": "orders.csv", "text": "...", "ended": true}`, each key optional: the last file the surface saved (`sdk_save_begin`, `write`, `end`; a DataGrid's `exportCsv`), the runner draining the stage after every frame as a host does; `null` when nothing was saved. Native only |
| `told` | the errors the agent is told about the page since the last check, in order, each matched as a subset of `{componentId, message}`. Missing means that nothing is asked, but for one thing: a text with signs no font has is a failure ("Signs no font has: ...", [limits.md](limits.md)). Native only |
| `opened` | the URLs of the `open_url` records emitted since the last check, in order (`[]` when none): an activated action's successful `openUrl` calls |
| `golden` | a name: the display list must equal `goldens/<scenario>.<name>.<theme family>-<density>.list` (e.g. `ant-comfortable`; the text of a record outside the view is `-`, [limits.md](limits.md#frame-text)), and the CPU raster `goldens/<scenario>.<name>.<theme>.png` |
| `sameLook` | why the picture of this `golden` is, byte for byte, that of the golden of another name before it. Without it such a golden fails, for the steps between the two changed nothing a person sees: a hover that misses its button, a Tab that went elsewhere (#1762). It fails too once an entry of the matrix changes. The same name used again needs no reason |
| `notShown` | `true`: the frame lost something on purpose and draws the line "Some content is not shown" ([limits.md](limits.md#what-is-lost-is-said)); without the key the line fails the check |
| `notSent` | `true`: an action was too large to send and the page draws the line "Not sent: too much text" ([limits.md](limits.md#what-is-lost-is-said)); without the key the line fails the check |
| `pageChanged` | `true`: what the person pressed had just changed, so nothing was sent; the page draws nothing for it ([sdk.md](sdk.md#package-entry)). Without the key such a press fails the check |

### Invariants on every frame

*Epic #265 · tickets #264, #267*

The runner builds a frame before every pointer, key and text record (as a host draws between inputs) and at every check, and checks
each frame against `tools/scenario/invariants` (a small library other harnesses can link, never shipped). Instances are keyed by
(component, template item), since node ids are not stable across frames.

Each rule has one file in [`tools/scenario/invariants/rules`](../tools/scenario/invariants/rules), named after it: the comment at its head says what the
rule asserts and all that is particular to it, and its export words the detail of a finding. Text about one rule goes there, not here. The C source
that finds a violation names the rule (`pass_found`). Rules have
no numbers and no shared list; `tools/scenario/tests/rules_test.mjs` checks that every name in C has a file and every file is named in C.

**Temporal rules** (#273) look across frames. They keep a history per instance (component, item), with gesture boundaries taken from the
input records: pointer down to up or cancel is one gesture, and an action sent to the next agent message is one round trip. They are `gesture_monotone`, `no_ghost_frame`, `input_reflected`, `settles` and `focus_return`.

The `tap` step draws a frame between its pointer down and up, as a host does, except at `cadence: checks`. The first press after a message
of the agent comes 250 ms later unless it has a `time`: the core judges a finger by the picture of 200 ms before it (#1284). The runner and the
browser's player take these times from one file, `tools/scenario/js/pace.mjs`. Two taps on one text field need a `time` of their own: within
500 ms they pick a word. An Enter or Space straight after such a message, whose action is expected, needs a `time` 250 ms after it (#2243); `.github/factory/early.sh` says which, and names a raw `record` that no browser can play.
The rules that no component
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
of `knownInVariants` that no variant used. `"knownAtOpening"` lists those that only the `opening` relation shows; an entry that
excuses nothing fails whenever that relation runs. `tools/scenario/tests/self_test.sh` runs the cases in `tools/scenario/tests/invariants`;
`//tools/scenario/invariants:invariants_test` covers the rules no component can break on purpose (two radios checked, a selected item
without its box, a 20 px icon Button beside another, a 32 px Button in a phone run).

**Phone runs.** In a touch run the presses are a finger's (`records_button_touch`), except those with a modifier or `right`; else a mouse's.
`hover` plays a mouse and, for its `touch` ways, a finger; `twins` plays a mouse; `swipe` plays a finger; `press` plays both; `reach` plays a finger only in a scenario with
`"device": "phone"`. The live web test by touch compares with a native run that plays a finger too. `"device": "phone"` makes a run a touch run with the 44 px bound; `"pointer": "touch"` only a touch run (no hover,
24 px bound). `"pointer": "mouse"` marks a page about the mouse (a cursor, a drag from the press on): it is played natively and live by mouse,
and the live web test leaves it out by touch. `scenarios/basic/targets_phone.jsonl` plays the demo gallery at 390×844 in touch, comfortable and compact density.

A mouse arrives somewhere before it presses, so a scenario has a `hover` at the place before a press with a modifier or `right`: without one it
plays what no person can do, and WebKit, whose driver always moves the mouse there first, draws something else (#1618). A touch run may have a
mouse, as a tablet with a trackpad does: hover may be drawn after a hover or a mouse's press, and not after the next finger's press.
An `expect` with a `cursor` after a finger's press is judged as `"default"`.

## Variants

`tools/scenario/variants.sh [SCENARIO.jsonl ...]` (`RELATIONS=cadence,density` picks some) runs each scenario in several variants on the
ant-light entry and checks a relation between their results. Every variant also keeps the invariants (with the scenario's `known`).

| Relation | Variants (the first is the base) | Must hold |
|---|---|---|
| `cadence` | `input`: a frame before every pointer, key and text record (the default); `checks`: frames only at `expect`; `every`: also a frame after every platform record; `random`: after a seeded random half of them | the same actions, data model, focus, place of every target on screen and display list at every `expect` as the base, except the pressed look: a tap with no frame between press and release shows its press in the next drawn frame (#371); the replay verifies. A press goes to what stood there in the last picture (#1280), so with no frame between a message and a press the press rightly acts on the old picture: `checks` draws a frame there too, and `both_at_once` plays that case |
| `density` | `compact`, `comfortable`, `touch` | no target (component, item) gets smaller towards touch while it is below 48 CSS px |
| `textScale` | `100`, `150`, `200`: a `preferences` record with that text scale first, and the scale added to the scenario's own `preferences` lines that set none | every invariant holds, and the variants also check `target_reachable`: every target (not hidden) lies inside the viewport or inside a scroll container (WCAG 1.4.4: 200 % text without loss of content) |
| `opening` | `narrow_ant`, `narrow_material`: only the lines before the first input, at most 320 px wide, 200 % text (over the scenario's own) and touch density; `high`: the same lines in a window of 720 x 2,100 px, touch density | every invariant with `target_reachable` holds, and a target that is cut at the side is named, with its reason, in the scenario's header: `"cutAtOpening": {"componentId": "reason"}` |
| `deviceScale` (nightly) | `dpr1`, `dpr2`, `dpr3`: the viewport's scale and every pointer position and wheel delta multiplied | the same actions, data model and display list (CSS px) at every `expect`, so the hit test at the same CSS point finds the same target |
| `theme` (nightly) | `light`, `dark`, `contrast` (high), `dark_contrast` | the same actions, data model, draw geometry (kind, x, y, width, height) and targets; styles may differ |
| `bound` | `written`, `data`: every setting written in the page that its catalog lets be bound comes from the data model instead, but for what an input writes (`js/inputs.mjs`): without a path it is read-only by design (#1500) | the same display list and accessibility tree at every `expect` (#1171) |
| `desktop` | `desktop`: the scroll profile of a mouse, for a scenario that names none (one that names its own keeps it); phones hide their bar at rest, so only here `under_scroll_bar` sees most containers | nothing is compared; the variant keeps the invariants (#1093) |
| `finger` (every scenario with a `tap` or a `pointer` that comes down) | `one`: every press is a finger's; `two`: right after it a second finger comes down 70 px beside and 40 px below it, moves with every move of the first, and lifts before it on every second press and after it on the others (`tools/scenario/src/beside.c`). Both on the first entry of the scenario's `matrix`, for which its places were written | the same actions, data model and display list at every `expect` (#1873): the page follows the first finger only ([gestures.md](gestures.md#a-second-finger)) |
| `script` (every scenario that types letters or filters with `contains`) | `written`; `cyrillic`: every Latin letter a person reads or types becomes the Cyrillic one of the same place and case; ids, paths, enums, formats and addresses stay | with the letters told back, the same actions, data model, focus, tree of components, accessible rows and drawn words (a field's value only as data) at every `expect`. Pictures are not compared: the letters are wider, so lines break elsewhere. The last line says how many scenarios it judged |
| `coalescing` (nightly) | `whole`; `moves`: each move of a held pointer as four moves over the same time; `characters`: each typed string one character at a time, but the commit that ends a composition stays whole; `ime`: each typed string composed one character at a time, then committed. A string of more than 1,000 characters, a paste, comes in 1,000 pieces in both | the same actions, data model and display list at every `expect` |

A broken relation names both variants and the first difference: an action, a data path, or a display-list record. A scenario may leave
out a relation or a variant, with a reason that the report lists:
`"variants": {"cadence.every": "#303: replay from a snapshot moves focus in an open overlay"}`. A reason is an issue, or why the
difference is by design (undo steps differ between one commit and typed characters). The output of a relation that holds is deleted as
soon as it is judged; that of a broken one stays.
CI runs `cadence`, `density`, `textScale` and `opening` on every PR,
about 45 s; `.github/workflows/nightly.yml` runs `textScale` and the other three every night (about a minute) and on demand, with the failing frames as an
artifact. A nightly failure is a finding: an issue with a lane label, plus an opt-out that cites it.
`tools/scenario/tests/variants/cadence_dependent.jsonl` (a Button that arrives with the click) must break the cadence relation, and so must
`tools/scenario/tests/variants/cadence_scrolled.jsonl` (the wheel turns before the first frame, which shows only in where the targets are).
`tools/scenario/tests/variants/text_scale_cut.jsonl` (a TextField that fits at 100 % text and runs past the viewport at 200 %) must break
the text scale relation.
`tools/scenario/tests/variants/opening_side.jsonl`, `opening_full.jsonl` and `opening_stale.jsonl` must break the opening relation: a
Button cut at the side, more text than a frame holds, and a known violation that is gone.
The runner options behind them (`runner.h`): `option_checks_only` (256), `option_extra_frames` (512), `option_beside` (32768) and a 16-bit seed from bit 16, in
the options step.

Every night all relations run on every scenario. A pull request gets cadence, density, textScale, opening, desktop, bound and finger on every scenario, and all
relations on the scenario files it adds or changes (`tools/scenario/changed_variants.sh RANGE`), so a new scenario fails in its own
pull request and an excuse in it that nothing needs is reported there. One that changes how typed text is handled (the script names the four files) also gets
`coalescing` on every scenario with a `type` or an `ime` line (#1859).

## At rest nothing runs

After the last line of every scenario the runner lets 20 s pass on the engine's clock and calls the core as a driver does: at its
wake-up (`jui_engine_wake_at`), and at most once in a display frame (`tools/scenario/src/rest.c`, #1089). The first 10 s are there to come
to rest: a glide, a fading scrollbar, a Toast. In the second 10 s the core is not called, no frame is drawn, and at the end no wake-up is
left. `run.sh` fails a scenario that breaks this:

```
  settles_clock_widens [ant-light-comfortable]: rest: it does not come to rest: 10 calls of the core and 10 frames drawn between 10 and 20 s after the last line (component)
```

The last word is what asked for the last call: `glide`, `spring`, `component` (`sdk_wake_after`) or `scrollbar`. What is meant
to go on (an Elapsed clock, a Toast that stays for a minute) stands in `tools/scenario/rest.tsv` with its rate, its end and what runs, at most one frame a second; a listed scenario that runs
faster fails, and so does one that comes to rest. A run of the whole set also opens every screen of the demo agent on a phone. The line
`rest: judged N scenarios and demo screens in M runs` says what was judged; a run without an answer of the runner fails as not judged.

It judges the state after the last line only. What the web driver does around the core (timers, animation frames, messages between the
threads) is judged in the browser, after the last line of every live scenario ([web-driver.md](web-driver.md#at-rest-1089)).

## Every control by keyboard and by touch

`tools/scenario/explore/reach.mjs` (`control_reachable`, #472) plays a scenario's opening screen (its lines up to the first input, without
the expectations) in the stepping runner and asks of every interactive control (an a11y node with role button, checkbox, textbox, tab,
menuitem, link, radio, switch, slider, date_time, combobox, option or treeitem that is not disabled or hidden) two things:

- **keyboard**: Tab or Shift+Tab focuses it, or an arrow key does from a Tab stop of a composite (a stop whose role is tablist, menu, list,
  listbox, tree, grid or radiogroup, or a component with more than one control among its items). Each walk runs until focus comes back
  to its first stop; when both walks close, a control that only one of them reaches is a `shift_tab` finding; a walk that never comes back
  to its first stop is a `trap` finding (WCAG 2.1.2), named by the first stop of the cycle it falls into (#694);
  while a modal is open, the controls of the page behind it stay where they are through both walks, one ArrowDown and one PageDown: else
  a `behind` finding (#1508);
- **touch**: it has a pointer target that is not hidden and has a size.

Controls under an open modal (targets before the frame's `modal_first`, the `modal` line of a check) are inert and not asked about. The
check dump's `focus SLOT ITEM` line is the engine's focus. By default it runs the gallery and every package and host scenario (one per distinct
opening) in ant and material, light, in the touch, comfortable and compact densities, at 100 and 200 % text. CI runs touch and compact at
100 % on every PR (about 4 s); the nightly runs all of it in light and dark. A finding names the component, what fails and the entries; a
known one goes in the scenario header as `"knownReach": ["control_reachable:componentId#issue"]`, and an entry that excuses nothing fails
the default run. `tools/scenario/tests/reach/menu.jsonl` (a Menu opened by its data, whose items only the arrow keys reach) must fail with
`--arrows off`.

In every sweep, a known entry whose fault is cured ("fixed: remove ...") is a warning in a pull request and in the queue and red in the nightly
run (`explore/stale.mjs`, `JUI_STALE=red`): the cure and the removal of the line can come with two pull requests.

## A list with many entries

`tools/scenario/explore/roots.mjs` (`all_in_reach`, #1611) makes a page of 24 entries for every component that takes children, once with the
component as the root and once with a weight in a Column, in a window of 320 x 480. The last entry must come into sight whole by the wheel and
by a finger that swipes, and Tab must reach it where it is a control. The list `fits` in the file names the components that are not meant to
scroll, each with its reason; `known` names the issue of what is still open. Its second rule, `room_filled` (#1663), asks that a List with a
`weight` takes the room of the page inside Card, Tabs and NavHost, and inside each of them in each other.

`tools/scenario/explore/many.mjs` (`many_entries`) gives every list that a page writes out by hand as many entries as an agent may send (40; less
where more is not a real page, with the reason in `lists`), plays the page again and lets the invariants judge: what they find only then is a
finding. A long `Select` that reaches past the window is one.

## A component as a row of a scrolled List

`tools/scenario/explore/rows.mjs` (`rows`) takes for each component type the first pages that have it, makes what they hold the rows of a
short `List`, and tries each component there: cut at the upper and at the lower edge of the List, pressed, opened by the data where its `open`
is bound, and scrolled out of sight. The invariants judge every frame. Beside them: a press does not move what was pressed, what the data
opens shows, and opening moves no row of the List.

## A swipe from every control

`tools/scenario/explore/swipe.mjs` (`swipe_scrolls`, #677) asks whether a page can be scrolled wherever the finger lands. It shows the
opening of every scenario in a small phone's window (320 x 480, touch density) and goes down the page. Where the wheel over a control
moves the page, a finger that swipes from that control must move it too, and no value, action, selection or focus may change. The
finger then swipes back and moves sideways: the page stays, and a text field keeps focus and text.

It also slides, by finger and by mouse, across and down over the first control of each type, on pages that do not scroll too (#1622). Who lifts on
another part of a control than the one that was pressed has taken the press back. Whether these are two parts the sweep finds out by itself:
a tap where the slide began and a tap where it ended, each on a fresh page. When they do different things, the slide must not do what the
first tap does. Buttons are one part, and a Slider ends where the pointer lifts, so both pass. The mouse is played in the first window only.

`tools/scenario/explore/finger.mjs` (`finger_reaches`, #1395) asks the other way round: whatever a wheel moves, a finger must move. It tries
a wheel step down and across at points over every component, in a phone's window 480 and 240 high. Where the text on the screen moves, a swipe
from that place must move it too, Page Down with the focus there must move it or change the value of the focused control (a Slider takes the
key itself; one at its lowest value must go up by Page Up and back by Page Down). Where the control takes the key, Page Down without the focus
on it must move the place. Swipes alone must show what the wheel shows at its end.
Known findings stand in its `known` table, per component and rule with an issue; a line that excuses nothing fails.

`tools/scenario/explore/nest.mjs` (`finger_leaves`, #1329) asks whether a finger gets past every component. It puts each opening into a longer
page and swipes up from the middle of a component until the last text is in sight or nothing moves any more. Where the wheel then goes on
from the same place, the part holds the finger. It judges one of each kind of component in each kind of holder, and with `--all` every one.

`tools/scenario/explore/over.mjs` (`under_a_toast`, #1561) opens a Toast over every opening in a window of 320 x 480. No control may have its
middle under it, unless a finger can drag the control away. A page where fixed controls leave no free place in the lower half is counted and
is no finding, since the Toast then stays at the bottom.

`tools/scenario/explore/large.mjs` (`large_text_floats`, #1987) opens a Toast, a chart hint, a Tooltip, a Popover and a Dialog in windows 320
and 360 px wide at 150 and 200 % text, each from the opening of a scenario. Every text of the component is drawn with a whole word inside the
window, a chart's hint with a row and its number, and no two texts of the opening overlap. Known faults stand in `known` in the script.

`tools/scenario/explore/cut.mjs` (`cut_reads`, #1470) asks whether a text that is cut on a phone, 360 or 390 px wide, can be read whole: by a
finger that pulls sideways, a tap, a long press or Arrow Right. Cut is what ends in "…" and what goes on past the edge its component cut
it at. The texts that stay cut until #873 shows a hint stand by name in the script: a new one fails, and so does one that is cured and still
stands there.

CI runs it on every PR. The last line says from how many controls a finger swiped, on how many pages, and how many long pages were left
before their end; no control at all fails. Known faults stand with their issue in `known` in the script, and an entry that excuses
nothing fails. `--pointer mouse` plays a mouse, which must fail on a text field; the self test uses it.

```sh
RUNNER=... node tools/scenario/explore/swipe.mjs [SCENARIO.jsonl ...]
```

## A press that lasts

`tools/scenario/explore/press.mjs` (#1230) presses the first two controls of each type on every opening, by finger and by mouse (the mouse with the
desktop scroll profile, as in `swipe.mjs`), for
100 ms and for 700 ms at the same place:

- `hold_acts`: the long press sends the same actions and leaves the same data and states as the tap. It is excused when it did something
  itself before the lift: it changed data or a state, opened something or selected text.
- `tap_stays`: after the tap the control stands where it stood, unless a component came or went or another one's text changed. Each control is
  tapped once more where the lower and the upper edge of the window cut it in half (#1551). There only a caret that the edge would cover
  may be brought into view, and only as far as it needs.
- `window_rests`: the page that got a lower window for this stands still in the next frame.
- `unseen_key` (#1473): when the focus then stands on another control than the pressed one, without a ring or a caret, Enter and Space send
  nothing and change no data, and neither does the first Left, Right, Up, Home, End, PageUp or PageDown (#1521). The same for a page that opens with something open.
- `named_parts` (#1440): each control is also clicked at fifteen points. When two points do different things or leave another picture, the component must tell the core
  which part lies under them ([`sdk_event_part`](sdk.md)); without that the core cannot know that the page moved another part under the mouse.

CI runs it on every PR. The last line says how many controls were pressed; none at all fails. Known faults stand with their issue in
`known` in the script, and an entry that excuses nothing fails.

```sh
RUNNER=... node tools/scenario/explore/press.mjs [SCENARIO.jsonl ...]
```

## The agent writes while a person acts

`tools/scenario/explore/both.mjs` (`both_at_once`, #1280, #1317) plays each action twice, on a quiet page and on one the agent writes into,
and compares what the two leave behind. The messages put a text in front, let one grow, put an entry in front of rows, options, tabs, chart
values and named children, give every row other contents under the same id, or delete the page and build it anew.
A Calendar and a DateRangePicker also get another month and a DataPager another page (`turn`, #1654): what a press writes is what it writes on
a quiet page, or it writes nothing and the page says so.

- `press`: a tap or a click, with the message before the press, between press and lift, or in one batch with the lift; a tap also with the
  message drawn 60 ms before it (#1284);
- a click whose control, row or part is no longer there may do nothing only when the core refused it because the page had just changed (#1440);
- `quick`: five clicks 40 ms apart send and leave what five slow ones do, each alone and with an agent that answers every click with the values
  the page already has. What the person changed is no news to them. When a click puts something else at that place, as a Dialog that opens, the
  quick ones after it do nothing (#1557);
- `double`: the first press on a row's control takes the row away, and a second press at the same place 180, 300 and 450 ms later acts on
  nothing (#1557);
- `letters`: the message comes between two letters typed into a field;
- `glide`: the message comes while a page glides after a flick;
- `then`: a tap and perhaps a key, then the message, then a second key. What was chosen, the keyboard's place and what a tab or a card shows
  stay the same, and the second key does the same. In a List that gets a new item in front this is judged item by item, without the new one;
- `read`: a page was scrolled, then the message comes. What stands in the window stays there. When the new entry comes into the window something
  has to move: then what is below it stays (#1912). So does what a
  finger tapped when the tap sent an action, except in a List at its very start, where new entries show. Played on the first and on the last text in
  the window, and with a finger that comes down in the middle of a page at its very top.
  What stays, in this order, is what a finger is on, what has the focus, the first part that begins in the window, and else the one its upper edge
  cuts. Of a part that is cut, its own children count too. When that part is gone the next one takes its place, up to 16 of them (`jui_hold_cap`).
  This holds for a page and a List alike, also for a List in a page that is scrolled, where both move for it (`core/engine/src/hold.c`). At offset 0
  only a finger holds, and without one a new entry shows on top; at the end nothing follows, and an entry below stays below. Only a LogView
  follows its end, by itself. A page made anew begins at its own place. What cannot be held is a page that no longer has room to scroll.
  What a finger is on is held as long as the page moves by less than one window for it, for Lists and pages alike; further than that nothing
  follows, and the press is refused (#1927). The limit is how far the page would move, and not whether the control
  would still be in the window: else an ordinary entry of one line would take away the last control at the window's edge.
  A part that draws its rows as lines (a DataGrid that shows all of them) and has grown or shrunk under a finger on such a row is not held:
  the core does not know that row, so what is below the new row stays, as without a finger; in a List the grid stays where it begins. Its header is
  held. A DataGrid that scrolls by itself keeps its own first row.

A PR plays the openings in `watched` and those it changes (`--since REV`); the nightly run plays all. Known faults stand by kind with their
issue in `known` in the script, so a new kind is red; each entry must excuse something in an opening of `watched`, or the run fails.

```sh
RUNNER=... node tools/scenario/explore/both.mjs [--since REV] [--jobs N] [SCENARIO.jsonl ...]
```

## A page that is too large says so

`tools/scenario/explore/limits.mjs` (`nothing_lost`, #588) asks what happens to a page that outgrows a cap. It plays pages of one kind
that grow (`limits_pages.mjs`: a chat, a list of cards, a long answer, a table) on a phone's and a desk's window, scrolls each to its end and looks for
everything the agent sent:

- every text is drawn somewhere, whole, and every row shows as many cells as the others;
- every message of a chat reaches a screen reader;
- after a press on a header the last row stands first;
- no message, record or item of the frame was refused.

A page may lose something only if it says so twice: a note on the page ("not shown", "earlier lines dropped", "not sorted or filtered") and an error to the agent
that names the limit ("at most 256 ..."). Anything else is a finding.

`tools/scenario/limits.tsv` lists where a page loses something today: page, windows, the first size of the page that loses, the issue and
the kinds of loss (`unread`: a text no screen reader gets, a grid's row names counted; `untold`: a row draws more cells than it tells, #1405). Each listed page is played at that size, where it must lose something and nothing the line does not name, and at the
size before, where it must lose nothing; a page without a line is played at its largest size. So a fix must take its line out or move it to the next size that loses,
and a page that loses earlier, or more, fails. CI runs it on every PR. The nightly plays every size, also at 200 % text, and prints the
exact number from which each page loses.

The same run plays what a refusal advises (`advice_works`, #1568, `limits_advice.mjs`): every property of every catalog whose value is a list gets 300 entries, more
than one value holds. The refusal must say how many of them fit; that many must be accepted and one more refused. A list it says to bind with `@path` must be accepted
bound, and one that can be bound must say so. A component that names its type after the list is refused before the type is known and gets the numbers without advice. The
advice of the other limits (templates, `juiWindow`) is not played.

It also judges what a refusal says (`refusal_says`, #1581, `limits_refusals.mjs`): every property of every component gets values of each wrong kind. The refusal must read
`ID (TYPE): "PROPERTY" is VALUE; EXPECTED`, name every word of an enum, and what it says it takes must be taken when it is sent.

```sh
RUNNER=... node tools/scenario/explore/limits.mjs [--night] [PAGE ...]
```

## Every screen twice on one page

`tools/scenario/explore/twins.mjs` (`twins`, #999) asks whether a component does the same when the page shows it once or twice. It puts the
opening of the gallery and of every package and host scenario twice on one page, in two Lists of one item that name the same template, and plays
the same input on a second page where each List has its own copy of the components. The data model is one for all copies, and both pages
look the same, so after every input both must have the same picture, actions, data, focus, semantics and cursor. A focus, a hover, an open
menu, a scroll offset or a typed text that reaches the other copy fails, and so does a tap that does nothing. Comparing one copy with the
other would miss a fault that hits both alike.

Each pointer target is hovered, tapped, typed into and left with Escape, in the second copy and in the first; then Tab walks over the page.
CI runs it on every PR (about 25 s, light Ant).

```sh
RUNNER=... node tools/scenario/explore/twins.mjs [SCENARIO.jsonl ...]
```

- A known finding goes in the scenario header as `"knownTwins": ["componentId#issue"]`, or `"opening#issue"` for the page as it opens and
  the Tab walk. An entry that excuses nothing fails.
- `"noTwins": "reason"` marks an opening that does not fit twice into the core's stores. Without it such an opening fails, and with it one that fits.
- `"notLive": {"PASSES": "#N reason"}` names a scenario the web does not play yet (docs/web-driver.md, the live tests).
- The last line says how many cases were judged and names the openings without room. An opening that judged nothing fails.
- `tools/scenario/tests/twins_test.mjs` holds pages that are wrong on purpose; each must fail with its message.

It presses pointer targets only: the days of a calendar or the pages of a pager are parts inside one target and are not pressed one by one.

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
  it). The check does the same gesture and the same keys (for `arrows` ArrowRight, then ArrowDown, then line by line as in a grid) and wants the same text, so a hint that
  only a mouse can reach fails. For the other verdicts the two columns are documentation.
- `platform_keyboard`: `none`, `text` or `number`: the keyboard a tap at the probe's first point asks the platform for (#1016).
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
all `none` and a disabled control must not react anywhere. It also hovers the middle of everything drawn inside a target, and presses
every point where nothing shows (no draw changes, the default cursor): a press that changes the frame or sends an action there fails, so
a part that no row names is found too. A press that only moves the focus or the text caret passes. A component with a `gap` row for a
part that a press takes is left out until the gap closes.

A stroke or a filled shape that only moves its points looks unchanged to the check: the dump has its colour and width, not its points.

### Arguing for another verdict

Change the row and its `reason` in a pull request. Ask, in this order: does a press here do something (`feedback`)? Does the user want to
know something that the picture does not say (`hint`)? If neither, it is `none`. "It looks livelier" is no reason, and "nothing happens today"
is a `gap`, not a verdict. A verdict that breaks these rules on purpose says so in its reason, as the row of a DataGrid does.

## Motion

[`catalogs/motion.tsv`](../catalogs/motion.tsv) says for every component and every change of its state whether it moves or jumps, in the Ant
and in the Material theme, and for how long; `tools/scenario/explore/motion.mjs` (`motion_expected`, #1501) plays the changes and holds the
components to it. A component of the Basic catalog or of a `catalogs/*/catalog.json` without a row fails, and so does a row without its component.

```sh
RUNNER=... node tools/scenario/explore/motion.mjs                     # the table, as in CI
RUNNER=... node tools/scenario/explore/motion.mjs --only Button       # the rows of one component, or of one change: Button.hovered
```

Every row has a page of its own (`explore/motion_pages.mjs`): the component alone in a small window, its state bound to the data. The check
lets the page come to rest, makes the change and then draws a picture every 16 ms until nothing changes any more. It compares what is painted,
item by item as the graphics chip gets it (`paint` lines of the check dump, `"trace": "paint"` in the header), so it sees an animation wherever it
is made, in the core or in the painter. `explore/motion_judge.mjs` judges the pictures:

| Finding | What is wrong |
|---|---|
| `jumps` | it should move, and no picture shows it between its two ends |
| `moves` | it is seen between its ends, and the table says that it jumps, or names other things that move |
| `long` | it ends more than two frames after the time in the table |
| `flickers`, `runs backwards` | an item goes and comes back, or a value turns round on its way. An effect may come and go once |
| `asks` | it wants frames after its end: the page does not rest |
| `still` | it moves without asking for the next frame: a browser would show it standing still |
| `waits` | at the first picture, what can be pressed, the focus or what a screen reader is told is not yet as at the end, or an action is sent later |
| `flashes` | on real pictures, a bare spot of a panel that comes in goes darker or lighter and back, by more than 5 of 255. Measured against the page beside it, for a scrim darkens both |
| `reduced` | with reduced motion a picture shows it between its ends |
| `end` | its last picture is not, item by item, the one with reduced motion |
| `turned round half way, it jumps` | the row's next step comes in the middle of this one, and it does not go back from where it is |
| `nothing changes` | the steps change nothing, so the row judges nothing |

The columns, tab-separated:

- `ant`, `material`: `WORDS MS (WORDS)`: the first words must move and be done after so many milliseconds, those in brackets may move with them.
  The words are `place`, `size`, `shape` (radius, width of the edge), `colour`, `opacity`, `text` and `effect` (something that is there only on
  the way, as a ripple). `jumps` is a jump on purpose. `none`: the component has no state of its own; its row has no probe and no steps.
- `mui`, `antd`: what Material UI and Ant Design do for this change, and the file or page where it is written; `-` for nothing.
- `gap`: `-`, or `#N`, the open issue because of which it does not do this yet; `ant:#N` and `material:#N` for one theme. It excuses `jumps`
  and `moves`, nothing else, and once the row does what it says, the check fails with `fixed: remove gap #N`. The job summary lists the gaps a
  pull request adds.
- `probe`: `PAGE#component@x,y`, the point in percent of the component's box where the pointer goes.
- `play`: the steps, separated by a space: `hover`, `leave`, `down`, `up`, `drag:DX,DY`, `wheel:DY`, `tab`, `shift_tab`, `key:NAME`,
  `type:TEXT`, `log:LINE`, `data:/PATH=JSON`. A step with `*` is judged; the others lead to it. Where a second step takes the first one back,
  the check also turns the change round half way.
- `reason`: one line, why. A jump on purpose needs it most.

**In a scenario no colour eases and no overlay fades in**, so that a picture does not depend on when it is taken; scrolling is as a person has it. `"motion": "full"` in
the header lets both happen: `motion_hover`, `motion_replay` and `motion_overlays` (also in the browser, on WebGPU and WebGL2). In the browser a page without it
runs with reduced motion, so a page whose digest hangs on a glide says full as well. A page that says full gives its `frame` lines a `time`: only
then the browser reads the runner's clock too. The runner then gets the time before each input, as every host sends it before it draws. The finding
`end` above is what makes this safe. A way begins with the first picture after the change, and a `frame` line alone draws none: put an `expect`
right after the line that starts it, or the plays of the `cadence` relation begin at different times.

A new component needs its rows, in three steps:

1. Give it a small page in `explore/motion_pages.mjs`, with the state that changes bound to the data: `open: bound('/open')`.
2. Copy the row of a component that is like it, put `PAGE#id` into `probe` and the change into `play`: `data:/open=true* data:/open=false*`. A component without a state gets `none`, `-`, `-`.
3. Run `motion.mjs --only NAME`. If it says `jumps` though it should move, name the open issue in `gap`; if nothing should move, write `jumps` and why.

## Nothing jumps

`tools/scenario/explore/smooth.mjs` (`nothing_jumps`, #1595) scrolls every page by the wheel and by a finger and moves the mouse over it, and looks for
what changes from one picture to the next and was not asked for. [smooth.md](smooth.md) has the rules, the number a change gets and the list of
known jumps, `tools/scenario/smooth_known.tsv`.

It needs more than `paint` lines, so with `"trace": "paint"` the check dump also has:

- `scroll SLOT ITEM AXIS LEFT TOP WIDTH HEIGHT CONTENT OFFSET OVER GUESSED`, one for every scroller, in CSS px;
- `clear RRGGBBAA`, the colour under everything;
- the `paint` lines of the scroll bars, after those of the last draw and with the number that would follow it.

## Gestures

[`tools/scenario/gestures.tsv`](../tools/scenario/gestures.tsv) says for every component what a slide, a swipe that throws it away, a hold, a double
tap and Enter do with it, beside what Ant, Material, Android and iOS do; `tools/scenario/explore/gestures.mjs` (`gesture_kept`, #1624) plays the
rows. The columns, the steps and the sources stand in [gestures.md](gestures.md).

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

`UPDATE=1 tools/scenario/run.sh [files]` writes the goldens instead of comparing them; look at every image before committing it. It fails, naming the first record, when two themes of a family draw other parts: they share one list.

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
tools/scenario/tests/self_test.sh --step hover  # one step of it alone; the whole plays them side by side (tests/beside.sh)
```

`RUNNER` names a runner binary (default: Buck2 builds `//tools/scenario:runner` for `linux_release`), `OUT` the output directory
(default `buck-out/scenarios`). A runner built before a catalog of the tree changed is refused (rebuild it), and a scenario whose
`matrix` names no entry of `theme/matrix.json` fails. CI runs `run.sh` in the job `scenarios sweeps`, `variants.sh` in `scenarios relations` and `changed_variants.sh` in `scenarios changed`.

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
- every input record (pointer, key, text, viewport, frame: the only way time, locale and input reach the core) in full, but for what is
  typed into an obscured TextField (#1072): there each letter is a stand-in of the same number of bytes (`x`, or a private character), in
  text, compositions and keys. Named keys and commands (Backspace, Tab, Ctrl+V) stay. The stand-ins are written before the core takes the record
  and the letters put back after it when no obscured field has the focus, so also a recording that ends in a crash holds no secret;
- per protocol message, its message number and the sequence range of its records, not the records: the agent's session keeps those;
- per frame, the display-list digest, whether a surface was created or deleted or an action left since the last frame, and whether a
  stand-in was typed before it (`jui_replay_after_secret`);
- per package registration (#336), a package entry (`jui_replay_package`, `jui_snapshot_note_packages`) with the mask of catalog slots
  that have a package bound, so a replay binds each package at the point the recording did and frames drawn with placeholders
  replay too. The web core notes one after each `jui_web_package_register` that binds; the runner after each load. Bit 30 says that the
  regular expressions were not there yet ([packages.md](packages.md#the-regular-expressions-as-a-late-file)); the web core notes that first;
- **snapshots** (#26, `core/snapshot`): before a frame that follows a surface or action boundary, or when the newest snapshot would soon be dropped
  (7/8 of the ring written since it began, 1/8 of it new entries, #1353), the compact current state is written
  into the ring, with no copy of the engine: the viewport, preferences and wall-clock records, one entry for the data model of every live
  surface (#1627), and one state entry (last protocol
  sequence applied, current surface, focus, caret and selection, the state of every component that has
  one, the kept state of List items, the kept words of components, the scroll offsets and the anchors of the Lists, the visible ranges last reported, the outbox sequence, the mask of bound packages). Components are not in it: they come from the protocol messages, which
  the agent's session keeps. The value of an obscured TextField is a stand-in there too ([below](#a-password-in-the-log)). The snapshot that
  only a full ring asks for waits while a composition is open.
  A snapshot is whole when all its entries before the state are still in the ring (the state entry counts them).
  The entry of a data model (`core/snapshot/src/data.c` writes it, `values.c` reads it) is a record header and then the values in tree order. A value is
  its kind and its depth, one byte each, its own key (an index inside a list) and what it holds: the length and bytes of a text, the digits and the scale
  of a number, the declared length of a list. Whole numbers take as many bytes as they need. So a value costs a few bytes beside its key and content,
  and a page with all 2,048 values fits when they are short. A snapshot over 57,344 B can lose its start before the next one is due; until then a recording that dropped
  entries has no place to restart from. Reading refuses anything a page cannot hold; `core/engine/tests/snapshot_fuzz.c` tries it.
  The state entry starts with `jui_snapshot_layout_hash`, a layout marker (#618). The compiler makes it (`core/snapshot/src/layout.c`) from the
  name, offset and size of every member of `JuiSnapshotState`, of every struct nested in it, and of every saved element and private local-text,
  routing and told record (with the sizes of the state and of what follows it). Nobody writes the number: a new member or field gets a line there
  and in `core/snapshot/tests/snapshot_layout_test.c`, which fails when a line is missing, reordered or wrong. A change of meaning that no name,
  offset or size shows needs a new last name in the sum. What the saved item keys mean is part of it too (#999).

### A password in the log

A snapshot is only ever a part of the log (#1072). Nothing gives a page back to a person from one: after a lost graphics device
or a closed window the same core goes on, with the real value in its data. So the log holds stand-ins, and actions, functions and the screen
get what was typed.

- **What is a secret:** the value that an obscured TextField shows, whoever wrote it. The recorder marks the text in the data model
  (`jui_data_hide`) before it notes what is typed, before each snapshot and after each frame. The mark goes on when the text is replaced, and stays when
  the field shows its letters again. If the agent replaces the object around it, the next look marks the new text.
- **In a snapshot** the value has as many bytes and characters as the real one, so the dots, the caret and the selection are right. The state has no
  hash of the text that was cut or composed over. It never has the programs of the calls to the agent, whose arguments can be the value.
- **A value that was shown before:** the frame that obscures it empties the ring when the ring may hold it (letters noted as they are, or an
  earlier snapshot), and the next frame writes a snapshot. The header then counts dropped entries. The same happens when the agent replaces the object
  around a secret. A snapshot written just before the first frame of such a value is taken out alone. If letters were typed in sight, the undo history may
  hold them, so later snapshots have none, and an undo after a restart from one does nothing.
- **Still held:** a value while no field has ever obscured it; one that was typed in sight and is gone from the data before its field
  becomes obscured, until the ring drops it; and copies of it, such as the answer of a function or a text of the agent that quotes it.

Entries are 8-byte aligned: `{kind, length}` then the bytes. `jui_replay_export` writes header plus entries oldest first;
`jui_replay_next` walks them. The web driver keeps one ring per core (`jui_core_replay`).

**Restarting from a snapshot** (`jui_snapshot_find`, `jui_snapshot_apply`, both returning `JuiSnapshotStatus`): a fresh core takes the protocol records up to the state's
sequence from the agent's session, then the snapshot's records and state, then the ring's entries after it, skipping protocol records
it already has. A state entry whose marker is not `jui_snapshot_layout_hash` is refused with `jui_snapshot_layout` before any other
field is read; a log without a whole snapshot and a malformed entry give `jui_snapshot_malformed`. The runner
checks both ways after every scenario: from the start when the ring dropped nothing, and from the newest whole snapshot always (and
only that way when the ring has dropped its oldest entries). The gallery's snapshot is about 19 KiB.

**Stand-ins until other tickets land**, each replaced without changing a scenario:

- A2UI to records is the JavaScript compiler above until the protocol binary (#94) exists; then the runner feeds the JSON lines to it.
  It knows only `${/path}` templates in `formatString`.
- A scenario without `matrix` runs in the comfortable density of every theme that is not `asked` (`work` is) and every mode; one that names an entry of another density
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

It says from which frame on stand-ins were typed: such a frame differs when the page shows or judges what was typed, and not when it only draws the
dots. It exits 0 when every frame has the session's digest, 3 on a replay gap (stderr names the first differing frame and its line), and 2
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
- **A hover step** (`{"hover": "HANDLE"}`, `"at": [x, y]` in percent of the hit area) takes the pointer away, then rests it on the node,
  and prints `hover: nothing`, `feedback on <component>` or `hint "words"`, the cursor, and the component's rows of `catalogs/hover.tsv`;
  `{"leave": true}` takes the pointer away. Findings of the class `hover` propose a row with a `hover_row:` predicate.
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

## Every setting changes something

`tools/scenario/explore/settings.mjs` (`settings`, #1158) asks of every property of every component in every catalog whether it does anything, and of every field of
a list it takes (`tabs.title`). It plays a page of the component (`settings_base.mjs`: one use in which the settings have something to act on) with each of a set of
values, by the same hands, and compares what is drawn, what assistive technology reads, what is sent and what is written. The values are only such as the catalog
accepts (`settings_values.mjs`): a number where a date stands, read as another setting, does not count. Two of them must differ; that leaving the setting out differs
is not enough. In a closed list each word must differ from every other but `auto`, which stands for one of them. What changes nothing is red unless
`tools/scenario/settings.tsv` names it with its issue: `searchable`, `steps.wait` for a field, `layout=inline` for a word. Such a line is red once it does something
(a warning in a pull request, red at night: `stale.mjs`), and red at once when no catalog has the setting. While a list as a whole is named, its fields are not
judged. A component without a page is red too.

It does not say whether a setting does the right thing, and it judges one page of each component: a word that differs only on another page needs that page
(`values`, `judgedWith`, `judgedBeside`). Not judged: `@accessibility` and `@checks`, the arguments of functions, the theme of a surface, and the fields of rows
whose catalog names none (a DataGrid's).

Then the same run asks whether a number that is read is the number that was sent (`tools/scenario/explore/figures.mjs`, #1543). Every property that takes a path
(and the cells of a DataGrid) gets 37 through it; where 37 stands on the page, or in what assistive technology reads, ten values follow: 0, -37, 2^31 - 1, 2^31, 3e9, 1e15, 2^53, a fraction, a
text and null. The number has to stand there too, whole or short (`3G`), or "–" with a line to the agent; a text or null never reads as a number, but null where the
component writes is the empty field. A text in a date's place stands there or is told. `tools/scenario/figures.tsv` names what is not cured, each with its issue, and
such a line is red once it is. It does not judge the length of a bar, a slice or a colour, nor a number the component counts from others (a sum, a share).

```
RUNNER=... node tools/scenario/explore/settings.mjs [Component[.property[.field]] ...]
```

## Every field that takes text is the same editor

`tools/scenario/explore/editors.mjs` (`editors`, #1471, #1507) goes through every component of every catalog with Tab; whoever asks for the platform keyboard is an
editor. In each, "select all, type X" must leave X and nothing else, and a tap at the start and at the end of the text, by mouse and by finger, must put the caret
there. Then three letters are typed and an older value comes back from the agent, the one after the first letter or the whole model of before it: the next letter
goes behind the three (`late`, #1610). Then ten amounts as people write them, such as `12,50 €` and `1/2`, are typed and pasted into each `variant`
(`readings`, #1799): a field of text holds what was written, a number field holds the number that was meant or says that it did not read it, and then never holds digits joined over a refused sign. An editor without a line in the file is red, so is a line whose component asks for no keyboard. `known` names the issue of one that fails today, and is red
once it does not. Not judged: a Keypad, which draws its own keys, and the first tap into a field at rest (`form_money`, `touch_first_long_press`).

```
RUNNER=... node tools/scenario/explore/editors.mjs [Component ...]
```

## An input without a path

`tools/scenario/explore/fixed.mjs` (`fixed_input`, #1500) finds the components that write by itself: it gives each property of each component of each catalog a path, presses the
component all over, types and uses the keys, and sees which paths change. Then it plays the same with fixed values: no data changes, no action goes out and the
tree says read-only. A component that writes nothing must not say read-only. Three short lists in the file, each red once a line is no longer true: `stays`, what writes and is no input
(a Dialog's `open`, a Tree's `selection`); `turns`, what is read-only and still sends an action (a Calendar that turns its months); `keeps`, what keeps its state itself and must still
change by a press (Tabs, Modal). A number in `needsPath` (`js/inputs.mjs`) is then given a text, a list and 2^53 + 2 by the agent (#1543): read-only and unchanged again.
Each input is played once more as the field of a FormItem with an error of the agent: the error is drawn until the hands change the value, then no more (#1559); and once as a
required field without a value: the press on the form's button sends nothing and a message stands (#1583). On every frame of every scenario the rule `fixed_input_told` asks the same
of the inputs it can tell by their role.

```
RUNNER=... node tools/scenario/explore/fixed.mjs [Component ...]
```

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
- ios and android: a finger that speeds up from 1000 to 4000 px/s over its last 80 ms, one that slows from 2000 to 1000, and one that brakes to
  a stop, each released at once;
- iOS only: pulls of 40, 200 and 800 px past the top, held, then released; a second 2000 px/s flick 200 ms into the first one's glide; seven quick
  flicks of 1000 px/s, each into the glide before.

**The reference curves** are `tools/scenario/physics/<profile>.json`. Each holds `sources` (where every number comes from), `momentum`,
`release`, `speedUp`, `rubberBand`, `spring`, `slop`, `carry` and `known`. The numbers of `ios.json` are UIKit's own, measured in the iOS 27.2 simulator
([how an iOS list scrolls](gestures.md#how-an-ios-list-scrolls)):

- `momentum.model` `exponential` (ios): the speed keeps `keepPerMs` of itself per ms and the glide ends under `stopSpeed`;
  x(t) = v₀·(1 − keepᵗ)/(−ln keep)/1000.
- `momentum.model` `spline` (android): Android's `SplineOverScroller`, built from `inflexion`, `startTension`, `endTension`, `friction` and
  the physical coefficient `gravity · inchesPerMetre · ppi · tuning`.
- `momentum.model` `none` (desktop): no glide.
- `release` (ios): the speeds of the last three moves, the newest first, times `weights`; no glide when the last two times `smooth` are `slowest` px/s or
  less. Without it the reference is the speed at the lift.
- `speedUp` (ios): from flick `normalFlicks` + 1 of a series on, the start is the finger's speed times a gain, which grows by (flicks before - 1) times
  the finger's way after the slop (at most `mostWay`) over `wholeWay`, up to `mostGain`.
- `flickMax` caps the speed the reference starts from; `rubberBand` is `c·x·d/(c·x + d)` for x after the `slop`; `spring`
  is a mass of 1 with `stiffness` and `damping`, which a lift past the end starts with the finger's speed less `liftLoss` times the place.

The glide is compared from the release velocity the engine measured, so a wrong estimate fails `release:*` and not the curve.

| check | passes when | tolerance |
|---|---|---|
| `release:<v>` | the engine's release velocity is near the finger's; ios: it follows `release` for the moves as they were told | ±10 %; ios: ±1 % and 1 px/s |
| `release:sharp`, `release:half`, `release:braked` | the release velocity of a finger that changes its speed does so too | ±10 % of its highest speed; ios: ±1 % and 1 px/s |
| `distance:<v>` | the glide's distance matches the reference | ±10 % |
| `rest:<v>` | the glide stops when the reference does | ±15 % |
| `curve:<v>` | every frame's offset is near the reference curve | 10 % of the distance |
| `monotone:<v>` | the offset never goes back during the glide | exact |
| `jerk:<v>` | the speed between frames changes by at most 10 % plus 2 px of rounding per frame | |
| `still:<v>` | desktop: the offset does not move after the release | exact |
| `rates` | ticks of 8, 16 and 33 ms give the same offsets every 528 ms | ±1 px |
| `rubber:<x>` | ios: a pull of x px shows the rubber band | ±1 px |
| `spring:<x>` | ios: the spring back follows the curve of `spring`, never crossing the bound | ±2 px |
| `bounce`, `bounce settle` | ios: a fling into the top overshoots and settles within 1 px, between 300 and 900 ms after it hits | |
| `edge clamp` | no rubber band: a fling into the top shows no overscroll | exact |
| `wheel clamp` | wheel steps past either end leave the offset exactly at the bound on every frame | exact |
| `carry` | ios: the second flick, into the glide of the first, starts at its own speed | ±15 % |
| `series:<n>` | ios: flick n of a quick series starts at its own speed times the gain of `speedUp` | ±2 % |
| `reduced glide`, `reduced overscroll` | reduced motion: no glide, no overscroll, no spring | exact |
| `deterministic:<case>` | two runs give the same trace | exact |

**Known.** A failing check listed in the profile's `known` (`"check": "#issue"`) passes with a note. A listed check that passes, or a key
no check has, fails, so the fix deletes the entry. All four first findings are fixed in `core/scroll` and no profile lists any: #423 (the
release velocity came from the last two samples; now a least-squares fit over the last 100 ms, as Android's `VelocityTracker`, and in the
iOS feel UIKit's weights for the last three moves), #424 (the android glide is now the OverScroller
spline), #425 (the iOS glide stops under 10 px/s) and #426 (the glide counts time from the release, so it does not depend on the frame rate).

## The demo agent

[`demo/agent`](../demo/agent) is a small A2UI agent with these screens: `till` (product tiles, cart lines, total, Clear and Pay, modelled
on a venue's point of sale), `gallery` (every Basic component in its variants and data states, the last action it received shown at
the top), `gallery_more` (ChoicePicker, Slider, DateTimeInput, Tabs, Modal, Image, Video and AudioPlayer: the pictures load in a browser
only, so the main gallery that the web core test replays holds none), `gallery_<package>` for each package catalog (chart, display, edit, form, nav, overlay, pos and table: every component of the
package with data, the same last-action line; `packages_view.mjs` and `packages_input.mjs`), `issue_picker` (500 issues in a DataGrid
sent a window at a time, an AutoComplete whose text filters them on the agent, Enter picking one; `issues.mjs`, #610)
and `rows` (100,000 rows sent a window at a
time, [windowing.md](windowing.md)). `till.jsonl`, `gallery.jsonl` and `rows.jsonl` there are their first messages (`node demo/agent/server.mjs --dump till`). The server:

```sh
node demo/agent/server.mjs --port 8040      # GET /till.jsonl or /gallery.jsonl starts a session; POST /till/actions answers an action
node demo/agent/server.mjs --replays DIR    # keeps the replay ring a client sends (POST /till/replay: a page with replay=till/replay) with the session's messages
node demo/agent/server.mjs --stdio till     # the messages on stdout, then one answer per action line read on stdin
```

Answers are A2UI JSONL. The HTTP side allows any origin and sends `Cross-Origin-Resource-Policy: cross-origin`, so an isolated page
can read it. Theme and density are the renderer's choice, not the agent's: the drivers pick a `theme/matrix.json` entry.
`scenarios/demo` drives both screens, the agent's answers included, and also holds recorded screens such as `team.jsonl` (a small bicycle workshop showing the `work` theme: side menu with count, sign and foot entry on a wide window and bottom bar at 390 px, `juiRows` on Today and Repairs with tones and right-edge sums, a Customer form, and two one-sentence pages).

## In the browser

`platform/web/tests/scenario_live.mjs` plays the same files live in headless Chrome on SwiftShader, through the web driver as a user meets
it: messages as JSONL streams through the protocol worker, input lines as DOM events (CDP), a `tap` where the native runner pressed, and at
every `expect` the native frame digest and the expected actions ([web-driver.md](web-driver.md#scenarios-and-the-gallery)).
