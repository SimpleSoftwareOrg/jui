# The `form` catalog

*Tickets #63–#66 · catalog id `io.github.simplesoftwareorg.jui.form.v1` · schema [`catalogs/form/catalog.json`](../../catalogs/form/catalog.json)
· package [`packages/form`](../../packages/form) · plan §5, milestone 0.6*

Inputs beyond Basic and the layout that holds them. Every value lives in the data model; nothing here uses floating point.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Select` | `label`, `value`, `mode`, `placeholder`, `open`, `searchable` | SelectOptions | a field that opens its options below it; a tap, Enter or Space opens and closes it, Escape and leaving it close it; while closed its options are hidden and out of the Tab order; `multiple` keeps it open and shows chips |
| `SelectOption` | `label`, `value` | none | one option: a tap, Enter or Space chooses it (writes `value` into the select's `value`) |
| `AutoComplete` | `label`, `value`, `placeholder`, `action` | SelectOptions (suggestions) | a text field; every edit writes `value` and sends `action`, and the agent answers with suggestions, shown while it has focus and text |
| `DateRangePicker` | `label`, `start`, `end`, `min`, `max`, `open` | none | `start - end` in a field with a calendar icon; a tap, Enter or Space opens a month grid below the field (in the page flow, as the Select's options; `open` is written); the arrow keys, Home and End move a ringed cursor, and the first Enter, Space or tap on a day sets `start` and `end` to it, the second sets `end` (the two swap when the second is earlier) and closes the grid; Escape or a tap on the field closes it. Days from `start` to `end` are filled, the ends in the primary colour. One month, the one of `start` (else today) |
| `Calendar` | `value`, `rangeEnd`, `month`, `view`, `mode`, `marked`, `action` | none | a month grid starting on Monday; the chosen day (`value`) is filled in the primary colour, and the keyboard cursor is a focus ring that starts on it; Left and Right move the cursor a day, Up and Down a week, Home and End go to the month's ends, Enter, Space or a tap chooses it (writes `value` as ISO 8601, moves the fill and sends `action`) |
| `MoneyInput` | `label`, `value`, `currency`, `locale`, `min`, `max`, `placeholder` | none | an integer in minor units: a digit appends, Backspace removes the last, Delete clears; shown with the currency's minor digits (ISO 4217: EUR 2, JPY 0, KWD 3) and the locale's separators; kept within `min`..`max`; focused, it is a key editor (`sdk_key_editor`, `sdk_editor_number`), so a phone shows the number keyboard |
| `Form` | `layout`, `labelWidth`, `summary` | FormItems | label column and field column (`horizontal`), labels above (`vertical`) or one line (`inline`) |
| `FormItem` | `label`, `required`, `help`, `error` | `child`: the field | a required mark, the label, the field and, under it, `error` if set, else `help` |

Every component also takes `weight`. Validation: a field's Basic `checks` write the item's `error` when the form's action runs;
the agent may write `error` too. With `summary`, the form lists every error above itself, each focusing its field.

## Status

Done and tested natively (`packages/form/tests`, 9 tests): money formatting and parsing in minor units (grouping, sign, overflow
refused, no floating point), the minor digits of ISO 4217 currencies, ISO 8601 date parsing and formatting with leap years, weekdays
(Monday first) and month lengths, and the case-insensitive word-prefix match the searchable Select uses. Drawn today: the field boxes
with labels, placeholders, the Select's option list and the AutoComplete's suggestions (placed below the field), the calendar grid
and its focused day, the Form's label and field columns with help and error lines. Keys and taps work as the table above says where
they only need numbers and flags.

`packages/form/src/sdk_next.c` holds the package's text helpers over the SDK text reading (#259): `form_read_text` copies a
text slot's bytes (`sdk_text_byte`), `form_write_text` writes bytes through the scratch text (`sdk_scratch_put`,
`sdk_write_text(node, slot, sdk_ref_scratch)`), and `form_draw_bytes` draws package-made text (money, ranges). Still stubbed there:

| Stub | SDK addition (core lane) | For |
|---|---|---|
| `form_choose(option)`, `form_chosen(option)` | `sdk_parent(node)` and list writes: add, remove and test a value in the parent's bound list | Select choices |
| `form_today()` | today's date from the frame clock (the core sees only the wall clock of the frame record) | the Calendar's default month |

Also needed: an `error` text style and box (red), an `expandMore` icon for the Select (it shows `moreVert` today), ArrowUp/ArrowDown keys in the option list, an overlay layer so open lists float over
later siblings instead of pushing them down (the overlay catalog's `overlay_layer`), and locale data for separators (today
`,` and a space, the Bulgarian and most of Europe's format).

## Scenarios

`scenarios/packages/form.jsonl` runs now: an open Select with its options, an AutoComplete, a date range field and a Form with a
required MoneyInput and an item with an error, as goldens. `catalogs/form/scenarios/` holds the interactive ones that wait for the
stubs (choosing, suggestions, the calendar month and keys, typing money); moving them under `scenarios/packages/` turns them on.

## Keyboard reach (#44)

`scenarios/packages/form_reach.jsonl` covers each field in Tab order:

- Select opens with Enter; while it is open its options join the Tab order, and Escape closes it.
- AutoComplete takes typing.
- DateRangePicker opens with Enter; the arrow keys move its cursor, and two Enters choose the first and last day and close it (#349).
- Calendar moves its cursor ring with the arrow keys, Home and End, keeps the chosen day filled, and Enter moves the fill and sends its action (#350).
- MoneyInput takes digits and Backspace.

The Calendar's title is its month as `YYYY-MM` (from `value`, else `form_today()`), drawn from the scratch text in the strong
style; its day numbers go through `sdk_value_draw`. Choosing a day writes `value` as ISO 8601 (`form_write_text`, above).
