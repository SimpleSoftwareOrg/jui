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
| `DateRangePicker` | `label`, `start`, `end`, `min`, `max`, `open` | none | `start - end` in a field with a calendar icon; a tap opens a range Calendar |
| `Calendar` | `value`, `rangeEnd`, `month`, `view`, `mode`, `marked`, `action` | none | a month grid starting on Monday; Left and Right move the day, Home and End go to the month's ends, Enter, Space or a tap chooses it (writes `value` as ISO 8601 and sends `action`) |
| `MoneyInput` | `label`, `value`, `currency`, `locale`, `min`, `max`, `placeholder` | none | an integer in minor units: a digit appends, Backspace removes the last, Delete clears; shown with the currency's minor digits (ISO 4217: EUR 2, JPY 0, KWD 3) and the locale's separators; kept within `min`..`max` |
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

Stubbed in `packages/form/src/sdk_next.c` (each named after what the SDK addition would do):

| Stub | SDK addition (core lane) | For |
|---|---|---|
| `form_read_text(node, slot, out, capacity)` | copy a text slot's bytes into the package (or compare them: `sdk_text_equal`) | dates, currency codes, search |
| `form_write_text(node, slot, bytes, length)` | write text into a slot's binding | Calendar and range values |
| `form_draw_bytes(node, bytes, length, point)` | draw package-made text (the scratch text of the table catalog) | money, ranges |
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
- DateRangePicker opens and closes with Enter.
- Calendar moves its day with the arrow keys, Home and End, and sends its action with Enter.
- MoneyInput takes digits and Backspace.

The Calendar draws its day numbers and month through `sdk_value_draw`; it writes no value yet (`form_write_text`, above).
