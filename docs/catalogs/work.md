# The `work` catalog

*Ticket #1700 · catalog id `io.github.simplesoftwareorg.jui.work.v1` · schema [`catalogs/work/catalog.json`](../../catalogs/work/catalog.json)
· package [`packages/work`](../../packages/work)*

Parts of a screen that shows work: a line that says how a thing stands, small figures, a tree from data, a field that finds everything, and lists to
put in order.

**A part is a stub until its ticket fills it** (`protocol/src/undrawn.c` names the stubs): names, properties and places are settled, and a stub
draws its `label` (a Badge its `text`) as text and nothing else. The properties in full stand in the schema. Each part has a source file, a test and a scenario of its own, and is filled by
its own ticket, which rewrites its section here. Its rows in `catalogs/hover.tsv`, `catalogs/motion.tsv`, `tools/scenario/gestures.tsv` and
`tools/scenario/settings.tsv`, its name in `protocol/src/undrawn.c` (while it stands there the agent is told once that the part is not drawn yet),
its base in `tools/scenario/explore/settings_base.mjs` and its page in `tools/scenario/explore/motion_pages.mjs`
stand between blank lines, which stay: so two branches that fill two parts merge without a conflict (`tools/packages/tests/windows_test.sh`
tries it for every two neighbours). A part that is filled loses its name in `undrawn.c` and the `refusedMessages` of its scenario, and its lines in `settings.tsv`, and then often needs more in its base: a
property that is a list of objects, or one that shows only in another state (`emptyText` without rows), changes nothing until the base has
`values`, or with `judgedWith` the data, that let it act. Then each field of such a list is judged too (`steps.wait`):
the entries of the base need every field once.

## Tones and signs

`tone` is what a colour means, one list for all parts of `work`, `track` and `mark`: `quiet`, `accent`, `success`, `warning`, `error`. A
state is not a tone: what runs has the tone `accent` and says so with a word or a sign. `sign` is a small sign, one list too: `none`,
`question`, `review`, `waiting`, `stuck`, `failed`, `done`, `info`, `account`, `machine`, `folder`, `item`. A word in the data model that is in
neither list is no tone and no sign: the part is plain. `packages/shared` reads both, for a property and for a field of a row
(`shared_tone`, `shared_row_tone`; `words_fuzz` feeds it any text), and `tools/packages/tests/windows_test.sh` holds the catalogs to one list.

## Reading the fields of a row

`shared_row_field(node, slot, row, "label")` gives a reference to a field of an item, for any call that takes a text slot. **It holds only
until the next `shared_row_field`, `shared_row_tone` or `shared_row_sign`, and until the next `sdk_scratch_clear` or `sdk_scratch_put`**: the
name of the field stands in the one scratch text and is read when the reference is used. An older reference then reads the field that was
named last: a label taken before the tone is read prints the word of the tone. So the promise of `sdk_row_field` ([sdk.md](../sdk.md)), that
the last four references stay good, does not hold here. Read tone and sign first, then take one field and measure or draw it, and only then
take the next; take a field again rather than keep its reference (`a_reference_reads_the_field_that_was_named_last`).

## Parts

### StateRow

A stub, filled by #1712. Scenario: `scenarios/packages/work_state_row.jsonl`.

One line of a list: a sign, a title, a note below it, and at the end a label, a time and a count. Properties, in the order of the schema:
`sign`, `tone`, `title`, `note`, `label`, `time`, `count`, `value`, `due`, `selected`, `spoken`, `action`.

### Badge

A stub, filled by #1712. Scenario: `scenarios/packages/work_badge.jsonl`.

A word or a number on a soft ground. Properties, in the order of the schema: `text`, `tone`. It has no `label`: its `text` is all it says.

### PaceBar

Filled by #1713. Scenario: `scenarios/packages/work_pace_bar.jsonl`.

A bar from 0 to 1,000 that says whether something is used too fast or too slowly. Properties, in the order of the schema: `label`, `value`, `due`,
`goal`, `forecast`, `text`, `tone`.

- `value` draws the used part in its `tone` (`quiet`, `accent`, `success`, `warning`, `error`; default `accent`). Values under 0 count as 0; values
  over 1,000 fill the bar and keep the words. The bar and the used part have round ends; a used part narrower than the bar is round and stays inside
  the bar.
- `due` draws a solid vertical mark where usage should be now.
- `goal` draws a dashed vertical line where usage should be at the end.
- `forecast` draws from `value` on as a translucent ground with a border in its `tone`.
- `label` stands above the bar, with `text` (or the value as a percentage when `text` is absent) at the end of the line; when both do not fit on one
  line, `text` moves below `label` so text never overlaps.
- An empty `label` without a `text` draws only the bar, 6 px high at every density and with nothing above it, and is not spoken: it belongs to a line
  whose own words already say the figure. Below that line it has one length in every row, so the bars of a list can be compared; beside the words a
  bar gets the width they leave. `scenarios/packages/work_pace_bar_line.jsonl`.
- A missing or null `value` draws an empty bar with a centered horizontal dash and no percentage text, and is spoken as `unknown`; it never looks like
  0.
- The bar height is fixed by density from theme tokens; it takes the width it gets, at least 48 px.
- Exposed as `progressbar` with `label` as its name and `text` (or percentage, or `unknown`) as its value. When `value` is unknown and `text` is
  present, `text` is exposed as its description so it still differs from 0 in what is spoken.
- No action, no focus, no animation.

### Sparkline

A stub, filled by #1713. Scenario: `scenarios/packages/work_sparkline.jsonl`.

One small line without axes: how a figure moved. The last value is a dot. Properties, in the order of the schema: `values`, `low`, `high`,
`label`, `tone`.

### TreeList

A stub, filled by #1714. Scenario: `scenarios/packages/work_tree_list.jsonl`.

A tree drawn from a list in the data model, for thousands of entries. Properties, in the order of the schema: `rows`, `selection`,
`label`, `action`, `toggleAction`.

### Palette

Filled by #1715. Scenario: `scenarios/packages/work_palette.jsonl`.

A modal field over the page that finds pages, panels and actions, with its answers below it. Properties, in the order of the schema: `open`,
`query`, `rows`, `placeholder`, `emptyText`, `label`, `action`, `queryAction`, `chosen`.

- **Open and closed.** While `open` is true, it sits on `sdk_overlay_modal` with a trapping `sdk_focus_scope` and the dimmed ground of a Dialog;
  opening focuses the field and selects `query` once. Escape, pressing the dimmed ground or taking a row writes `open: false`, and focus returns
  to where it was; server-written `open: false` does the same. Closed, it draws nothing and takes no focus.
- **Shape.** On viewports 600 px and wider it is at most 640 px wide, centered horizontally, an eighth of the window's height from the top, and
  at most two thirds high, with the card box, border and corners of a Dialog. Under 600 px it fills the window from the top. Only the rows
  scroll; at 320 px and 200 % text the field and two rows stay in sight.
- **Rows and order.** Up to 100 valid rows from `rows` are considered (rows missing `key` or `label` are skipped and reported through
  `sdk_unshown`), and at most 48 visible rows are drawn. Each row is one line at least `control_height` tall (48 px at touch density) showing
  an optional `sign`, `label`, `note` in secondary colour, and `keys` at the end (omitted under 600 px). `note` shrinks or disappears before
  `label` is cut with "…". A `group` value different from the previous valid row's draws a quiet heading that cannot be chosen or pressed.
  The palette never filters or reorders `rows`.
- **Choice and taking.** The first valid row starts chosen, marked with `sdk_box_selection` and `sdk_box_focus_ring`. New rows keep the choice
  on the same `key` when it is still present (the first match if duplicated); otherwise it resets to the first row. `Up`, `Down`, `PageUp`
  and `PageDown` move the choice (stopping at the ends) and keep it in sight; `Home`, `End`, `Left` and `Right` stay with the text editor.
  Hovering a row draws hover feedback without moving the choice. `Enter` (unless an IME composition is active) or clicking a row takes it:
  `chosen` is written (when bound), `action` is sent, and `open` becomes `false`. A press or `Enter` on rows that have just been replaced under
  the person's hand does nothing, as everywhere in JUI. While no answer to the typed text has come, `Enter` takes a row only when the person
  has moved the choice or the row's label holds the text.
- **Asking.** Editing writes `query`. `queryAction` fires at once for the first edit and at most once every 120 ms afterward, always sending
  the final text, also while an IME composes a word. Old rows stay visible while awaiting a response, and a thin bar under the field moves until `rows` changes or 2 s pass
  (stationary under reduced motion).
- **Accessibility.** The field is a `combobox` named `label`, with a `listbox` row (`column == 0`) holding `option` children with position
  and count (the chosen option active and selected; a row starting a group includes its heading in its name). A polite `status` row announces
  the result count when it changes, not on every keystroke.

Example:

```json
{
  "version": "1.0",
  "updateDataModel": {
    "surfaceId": "main",
    "value": {
      "open": false,
      "query": "",
      "chosen": "",
      "rows": [
        { "key": "costs", "label": "Costs", "note": "Monthly spend", "group": "Pages", "keys": "Ctrl+1", "sign": "item" },
        { "key": "alerts", "label": "Alerts", "note": "Open items", "group": "Actions", "keys": "Ctrl+A", "sign": "info" }
      ]
    }
  },
  "updateComponents": {
    "surfaceId": "main",
    "components": [
      { "id": "root", "component": "Column", "children": ["find_btn", "finder"] },
      { "id": "find_btn", "component": "Button", "child": "find_label", "juiShortcut": "Mod+K", "action": { "event": { "name": "openPalette" } } },
      { "id": "find_label", "component": "Text", "text": "Search" },
      {
        "id": "finder",
        "@catalogId": "io.github.simplesoftwareorg.jui.work.v1",
        "component": "Palette",
        "label": "Find anything",
        "open": { "@path": "/open" },
        "query": { "@path": "/query" },
        "rows": { "@path": "/rows" },
        "chosen": { "@path": "/chosen" },
        "placeholder": "Type to search",
        "emptyText": "No matching entries",
        "action": { "event": { "name": "takeItem", "context": { "key": { "@path": "/chosen" } } } },
        "queryAction": { "event": { "name": "searchItems", "context": { "query": { "@path": "/query" } } } }
      }
    ]
  }
}
```

### MoveList

A stub, filled by #1725. Scenario: `scenarios/packages/work_move_list.jsonl`.

One to six short lists whose rows can be put in order and into another list. Properties, in the order of the schema: `lists`, `rows`,
`change`, `words`, `label`, `action`.

### SplitBar

Filled by #2194. Scenarios: `scenarios/packages/work_split_bar.jsonl`, `scenarios/packages/work_split_part.jsonl`.

A bar that shows a sum in parts, one piece beside the next, with up to eight `SplitPart` children, written out or from a
`ChildList` template. Properties, in the order of the schema: `label`, `children`, `weight`.

- Pieces stand left to right in child order and share the bar's whole width (1,000 to the whole). A piece whose length is
  missing, null or no number is unknown and is not drawn; it is not zero. A known length of 0 draws nothing and is not
  unknown. When no piece has a known length the bar draws a centred dash and says `unknown`; a length over 1,000 fills the
  bar to its end.
- `start` is where a piece begins, from 0 to 1,000; without it, or with 0, a piece begins where the one before ended. A
  `start` past that leaves a gap before the piece; a `start` before it is ignored. There are 3 px of ground between two
  pieces of one run, and each drawn piece is at least 4 px wide (a smaller share takes width from the longest; a run too
  narrow for that grows to 4 px per piece and the 3 px gaps, starting at the left edge unless the bar is too narrow).
- A ninth child and those after it are left out from the end, and the agent is told once (`sdk_unshown`).
- `tone` colours a piece as PaceBar's five tones do (default `accent`, and an unknown word is plain); `framed` draws only
  a line in that tone instead of a filled piece.
- The bar draws no words itself: its `label` is the accessible name of a `group`, and each piece is an `image` named by its
  `text`. The page writes the figures as words below the bar because the bar speaks them only to a screen reader. It takes
  no press, no focus, no action and does not move.

Example:

```json
{
  "version": "1.0",
  "updateDataModel": {
    "surfaceId": "main",
    "value": {
      "venue": 500,
      "food": 300,
      "left": 200
    }
  },
  "updateComponents": {
    "surfaceId": "main",
    "components": [
      { "id": "root", "component": "Column", "children": ["bar", "venue_row", "food_row", "left_row"] },
      {
        "id": "bar",
        "@catalogId": "io.github.simplesoftwareorg.jui.work.v1",
        "component": "SplitBar",
        "label": "Where the money went",
        "children": ["venue_part", "food_part", "left_part"]
      },
      {
        "id": "venue_part",
        "@catalogId": "io.github.simplesoftwareorg.jui.work.v1",
        "component": "SplitPart",
        "text": "Venue 500.00",
        "length": { "@path": "/venue" },
        "tone": "success"
      },
      {
        "id": "food_part",
        "@catalogId": "io.github.simplesoftwareorg.jui.work.v1",
        "component": "SplitPart",
        "text": "Food 300.00",
        "length": { "@path": "/food" },
        "tone": "accent"
      },
      {
        "id": "left_part",
        "@catalogId": "io.github.simplesoftwareorg.jui.work.v1",
        "component": "SplitPart",
        "text": "Left 200.00",
        "length": { "@path": "/left" },
        "tone": "quiet"
      },
      { "id": "venue_row", "component": "Row", "justify": "spaceBetween", "children": ["venue_name", "venue_figure"] },
      { "id": "venue_name", "component": "Text", "text": "Venue", "juiTone": "success" },
      { "id": "venue_figure", "component": "Text", "text": "500.00", "juiTone": "success" },
      { "id": "food_row", "component": "Row", "justify": "spaceBetween", "children": ["food_name", "food_figure"] },
      { "id": "food_name", "component": "Text", "text": "Food", "juiTone": "accent" },
      { "id": "food_figure", "component": "Text", "text": "300.00", "juiTone": "accent" },
      { "id": "left_row", "component": "Row", "justify": "spaceBetween", "children": ["left_name", "left_figure"] },
      { "id": "left_name", "component": "Text", "text": "Left", "juiTone": "quiet" },
      { "id": "left_figure", "component": "Text", "text": "200.00", "juiTone": "quiet" }
    ]
  }
}
```

### SplitPart

Filled by #2194. Scenario: `scenarios/packages/work_split_part.jsonl`.

One piece of a `SplitBar`, placed and spoken by it; a `SplitPart` outside a `SplitBar`, or alone, draws nothing and is not
spoken. Properties, in the order of the schema: `length`, `start`, `tone`, `framed`, `text`, `weight`.

- `length` is 0 to 1,000 of the whole width; left out, null or unknown it is not zero (see SplitBar).
- `start` is where it begins, 0 to 1,000; left out or 0 it follows the piece before.
- `tone` is `quiet`, `accent`, `success`, `warning` or `error` (literal or a binding; default `accent`; an unknown word is
  plain). `framed` is a boolean or a binding and draws only a line in the tone.
- `text` is what the piece is, with its figure; it is never drawn, only spoken as the piece's accessible name. `label` on the
  bar and `text` on its pieces belong to the page's words below the bar.
- It takes no hover, press, hold, slide, swipe, double tap or Enter, and it does not move.
