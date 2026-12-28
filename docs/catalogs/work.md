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

A stub, filled by #1715. Scenario: `scenarios/packages/work_palette.jsonl`.

A field over the page that finds pages, panels and actions, with its answers below it. Properties, in the order of the schema: `open`,
`query`, `rows`, `placeholder`, `emptyText`, `label`, `action`, `queryAction`.

### MoveList

A stub, filled by #1725. Scenario: `scenarios/packages/work_move_list.jsonl`.

One to six short lists whose rows can be put in order and into another list. Properties, in the order of the schema: `lists`, `rows`,
`change`, `words`, `label`, `action`.
