# The `work` catalog

*Ticket #1700 · catalog id `io.github.simplesoftwareorg.jui.work.v1` · schema [`catalogs/work/catalog.json`](../../catalogs/work/catalog.json)
· package [`packages/work`](../../packages/work)*

Parts of a screen that shows work: a line that says how a thing stands, small figures, a tree from data, a field that finds everything, and lists to
put in order.

**Today every part is a stub**: names, properties and places are settled, and a part draws its `label` (a Badge its `text`) as text and
nothing else. The properties in full stand in the schema. Each part has a source file, a test and a scenario of its own, and is filled by
its own ticket, which rewrites its section here. Its rows in `catalogs/hover.tsv`, `catalogs/motion.tsv`, `tools/scenario/gestures.tsv` and
`tools/scenario/settings.tsv` stand between blank lines: so two branches that fill two parts merge without a conflict.

## Tones and signs

`tone` is what a colour means, one list for all parts of `work`, `track` and `mark`: `quiet`, `accent`, `success`, `warning`, `error`. A
state is not a tone: what runs has the tone `accent` and says so with a word or a sign. `sign` is a small sign, one list too: `none`,
`question`, `review`, `waiting`, `stuck`, `failed`, `done`, `info`, `account`, `machine`, `folder`, `item`. A word in the data model that is in
neither list is no tone and no sign: the part is plain. `packages/shared` reads both, for a property and for a field of a row
(`shared_tone`, `shared_row_tone`; `words_fuzz` feeds it any text), and `tools/packages/tests/windows_test.sh` holds the catalogs to one list.

## Parts

### StateRow

A stub, filled by #1712. Scenario: `scenarios/packages/work_state_row.jsonl`.

One line of a list: a sign, a title, a note below it, and at the end a label, a time and a count. Properties, in the order of the schema:
`sign`, `tone`, `title`, `note`, `label`, `time`, `count`, `value`, `due`, `selected`, `spoken`, `action`.

### Badge

A stub, filled by #1712. Scenario: `scenarios/packages/work_badge.jsonl`.

A word or a number on a soft ground. Properties, in the order of the schema: `text`, `tone`. It has no `label`: its `text` is all it says.

### PaceBar

A stub, filled by #1713. Scenario: `scenarios/packages/work_pace_bar.jsonl`.

A bar that says whether something is used too fast or too slowly. Properties, in the order of the schema: `label`, `value`, `due`, `goal`,
`forecast`, `text`, `tone`.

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
