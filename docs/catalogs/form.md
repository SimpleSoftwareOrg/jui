# The `form` catalog

*Tickets #63–#66 · catalog id `io.github.simplesoftwareorg.jui.form.v1` · schema [`catalogs/form/catalog.json`](../../catalogs/form/catalog.json)
· package [`packages/form`](../../packages/form) · plan §5, milestone 0.6*

Inputs beyond Basic and the layout that holds them. Every value lives in the data model; nothing here uses floating point.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `Select` | `label`, `value`, `mode`, `placeholder`, `open`, `searchable` | SelectOptions | a field that shows the chosen options' labels and opens its options in a list floating below it (the anchored overlay layer); a tap, Enter or Space opens and closes it, a list too long for the window scrolls in its panel and opens with the chosen option in sight (#1556); Down or Up opens it and then enters the list at the chosen option, without one at its first or last; while open, typing a letter moves focus to the next option whose label begins with it (case-insensitive, wrapping round to the first; from the field it starts after the chosen option, or at the first; moving chooses nothing; a space or a letter that matches no option moves nothing); Escape, a press outside (`sdk_event_dismiss`) and focus leaving the field and its list close it; while closed its options are hidden; `multiple` keeps it open while options toggle. A11y: a combobox with expanded state whose value is the chosen options' labels, comma separated (its description is the placeholder while nothing is chosen); options are list items with selected state; [read-only without a path](basic.md#an-input-without-a-path) |
| `SelectOption` | `label`, `value` | none | one option: a tap, Enter or Space chooses it: in `single` mode it replaces the Select's `value` list with its `value`, closes the list and returns focus to the Select; in `multiple` mode it adds or removes its `value`. Up, Down, Home and End move between options, Escape closes the list. Under an AutoComplete it writes its `value` as the text and sends the action. Options can come from a template, with `label` and `value` bound ([below](#options-from-the-data-model)) |
| `AutoComplete` | `label`, `value`, `placeholder`, `action` | SelectOptions (suggestions) | a text field edited through the core editor (`sdk_text_editor`: IME preedit and commit, selection, clipboard, undo); every change of the text sends `action` once (`sdk_event_change`), and the agent answers with suggestions, floating below the field while it or a suggestion has focus and it has text; Down or Up enters them; [read-only without a path](basic.md#an-input-without-a-path) |
| `DateRangePicker` | `label`, `start`, `end`, `min`, `max`, `open`, `firstDayOfWeek` | none | `start - end` in a field with a calendar icon; a tap, Enter or Space opens a month grid below the field (in the page flow, as the Select's options; `open` is written); the arrow keys, Home and End move a ringed cursor, and the first Enter, Space or tap on a day holds it locally (writing nothing to `start` or `end`, showing it as the start of a new range and `<day> - last day` in the field), the second writes `start` and `end` in order and closes the grid; Escape or a tap on the field closes it, and the old range stays; a tap outside or the focus leaving forgets the held day and leaves the grid open. The end is never before a `start` that cannot be written. Days from `start` to `end` are filled, the ends in the primary colour. One month, the one of `start` (else today). When the two dates do not fit on one line, the field grows by a line and the grid starts below it (#921); [read-only without a path](basic.md#an-input-without-a-path) in `end`, also when `start` has one; with a path in `end` and a fixed `start` it writes `end` |
| `Calendar` | `value`, `rangeEnd`, `month`, `view`, `mode`, `marked`, `action`, `min`, `max`, `firstDayOfWeek`, `today`, `emptyText`, `days` | CalendarEntries | a month grid (or the cursor's week, `view: week`) under a title with paging arrows and a weekday row that starts on `firstDayOfWeek` (default Monday); the chosen day (`value`) is filled in the primary colour (beside entries it has the soft ground of a selection and a frame, so that the tones stay to be seen), and the keyboard cursor is a focus ring that starts on it; Left and Right move a day, Up and Down a week, Home and End to the week's first and last day, PageUp and PageDown a month (with Shift a year), writing `month` when it changes; Enter, Space or a tap chooses (writes `value` as ISO 8601 and sends `action`; `mode: range` takes two days into `value` and `rangeEnd`). Days before `min` or after `max` are drawn disabled and cannot be chosen; `min` and `max` take an ISO day or a path to one. Without children, `emptyText` and `today`, a day column is as wide as the control is high, or a seventh of the width when that is less, so all seven days fit (#893). `today` marks that ISO date on a filled pill and tells screen readers "today" (in `view: month` and `mode: single`); without it no day is marked as today, whatever the device's clock says. With `CalendarEntry` children, or with `emptyText` set (so that a month without entries keeps its shape), in `view: month` and `mode: single` (children are not drawn in `DateRangePicker`, `view: week` or `mode: range`), the calendar fills its width and chooses wide (a column is at least `8 x font_size_body` wide) or narrow automatically: narrow shows signs under each day by default (`days: "signs"`; main bar first, then worst tones, at most three or two and `+n`, fewer when they do not fit beside each other, and a count with `!` and main bar when the column is too narrow for three signs; a main entry with `warning` or `error` has the sign beside its bar) and lists every entry below the month from the chosen day (or the first day) to the end of the month, in a day the main entry first and then by `time`, showing `emptyText` (default "Nothing planned") when the chosen day has none; `marked` is not drawn then; wide shows up to three entry lines inside each day cell (or two and `n more`). With `days: "boxes"` narrow days with entries are boxes instead of signs: before `today` a box filled with `sdk_box_placeholder` (soft, round, no border), from `today` on a `sdk_box_day` frame with no ground, a `focus_width` border in the text colour and a button's corners, and in the `warning` or `error` text colour when the day's worst tone is one and the day is not before `today`; a disabled day's frame is dimmed (`sdk_variant_disabled`); the chosen day with entries is the `sdk_box_button_primary` box with an inverse number and keeps its tone frame drawn over it in the tone with the same corners when it has one, without entries it keeps only the outline of the chosen day; today without an entry keeps its pill, with one it takes the frame and a strong number without a pill; the number of a day to come is `sdk_style_strong`, with its tone when it has one, a day that was and a day without an entry are plain; when the number and twice the frame width plus 2 px do not fit the box, the number takes the caption style of its kind, and when that does not fit either the box takes the whole column less 2 px; without `today` every entry day is to come. Signs, `+n` and the dividers between weeks are not drawn then; a row is the box's height, the larger of 44 px on touch (the theme's control height elsewhere) and the number's line plus 8, with 4 px between rows, and a box is square where the column allows it, else the column less 4 px, centred, with a button's corners; taps on the whole cell, hover, the focus ring, disabled days, the list below and the keyboard stay as they are, and any other word for `days` is reported and drawn as `signs`. [Read-only without a path](basic.md#an-input-without-a-path) in `value`: no day can be chosen, the months still turn and send `action` |
| `CalendarEntry` | `day`, `text`, `time`, `state`, `icon`, `juiTone`, `main`, `action` | none | an entry child of a `Calendar` (written out or from a `ChildList` template; up to 200 in the month that is shown; entries of other months only cost their place on the page). Give them in the order of the day, main entry first: that is the order in which Tab reaches them. `day` is an ISO date (an invalid one is reported with `sdk_unshown`), `time` and `state` are optional short words (times of one form, `09:00` and not `9:00`, because they are ordered as text), `icon` uses the Basic catalog icon names, `juiTone` takes the five Basic tones (literal or path), `main` marks the day's main entry (the first marked one in data order), and an optional `action` makes the row (narrow) or line (wide) its own press, hover and focus target that sends only its own action. Without `action` it is not a target. An entry with a tone and no `icon` shows the tone's sign (`warning`, `error`, `check`). For assistive tech, each day cell reads its date, `today`, main text (with its state when it is in trouble), per-state counts of non-main `error`/`warning` entries (default words `trouble`/`needs you`), and remaining count; each drawn entry is a `button` (with `action`) or `text` after the grid in day order |
| `WhenInput` | `label`, `value`, `time`, `min`, `max`, `step`, `today`, `placeholder`, `open`, `disabled`, `action` | none | a day and wall-clock time field (`YYYY-MM-DD`, or `YYYY-MM-DDTHH:MM` without a zone; the page names the zone in its own text). Closed, it draws a field like `DateRangePicker` with a calendar sign and words (`Sat 9 Jan 2027, 20:00`), `placeholder` when empty, or the raw text marked invalid when it is not a moment (never overwritten by itself). Days after the year 2870 are not read: such a `value` is shown as raw text, such a `min` or `max` (`9999-12-31`) sets no limit. Open, it shows the month of `value` (else `today`, else `min`, else January 2027; never the device clock) with days outside `min`/`max` disabled, and `today` marked only when given. With `time` (default `true`), a computed list of times from `00:00` in `step` minutes (`5`, `10`, `15`, `30`, `60`, default `15`) stands beside the month at 480 px or wider, or below it in a bottom sheet over the page below 480 px (scrolling when shorter than the panel); an off-step value (`20:07`) stands at its place. Without `time` a press on a day writes and closes; with `time` a day writes the kept time (or first allowed step at or after `09:00`) and stays open, and a time writes and closes; every write is one whole moment within `min`/`max`, sending `action` once. On a closed focused field, letters are ignored, and Up/Down (with or without Alt), Enter or Space open, changing nothing; in the panel arrows walk days, Tab switches month/times where forwarded, Home/End jump to the first/last allowed time, Enter picks, and Escape closes without changes. Screen readers see a `combobox` with words when closed, and the `Calendar` `grid` plus a `listbox` of `option` rows with position, count, selected and disabled states when open |
| `MoneyInput` | `label`, `value`, `currency`, `locale`, `min`, `max`, `placeholder` | none | an integer in minor units; at rest shown with the currency, its minor digits (ISO 4217: EUR 2, JPY 0, KWD 3) and the locale's separators. Focused, it is a text editor as the other fields are (`sdk_text_editor`, #1471) over the amount without currency and grouping: caret, selection, clipboard; Tab selects the amount, a tap puts the caret at the digit it points at, a phone shows the number keyboard. `75` is 75.00; comma and point both are the decimal sign, unless a locale's grouping sign stands before exactly three digits; letters are left out. A `.` or `,` before the first digit or after the last one is left out of account when another `.` or `,` stands between digits, so pasted short currency names such as `12,50 лв.`, `лв. 12,50` and `Fr. 12.50` are read while `5,` and `,5` keep their meaning. Every change writes the amount. An amount past `max` or below `min` is written too, with the error border and a line below ("At most 1 000,00 €") once the focus has left the field; what is no amount ("1,2,3") says so, is not written, and gives way to the last amount when the focus leaves. Up and Down step one major unit within the limits. Without `max` the limit is 2,147,483,647 minor units. Digits from the right are the Keypad's; [read-only without a path](basic.md#an-input-without-a-path) |
| `Form` | `layout`, `labelWidth`, `summary` | FormItems, and Rows or Buttons for the actions | label column and field column (`horizontal`; where `labelWidth` would take more than a quarter of the form's own width the labels stand above the fields instead, #1367), labels above (`vertical`; an item without a label keeps no row for one) or side by side (`inline`, #1958: each FormItem puts its label above the field with tops in one line and the theme `gap` between items; each item takes the width it wants (a small control that of its label, up to 240 px scaled by body text size relative to 14 px; fields stay 240 px), at least 120 px scaled by body text size relative to 14 px, wrapping to the next line when it does not fit, and takes the whole form width when it alone is wider than the form or when two minimum-width items cannot fit side by side; an error or help text below a field makes its line higher and overlaps nothing; non-FormItem children such as Buttons and FormItems without a label stand on the same line when there is room, aligned with the field boxes rather than the labels, whether the label comes from the FormItem, from a Basic `TextField`, `DateTimeInput`, `Slider` or `ChoicePicker` (via `sdk_label_space`), or from a `Select`, `AutoComplete`, `DateRangePicker` or `MoneyInput` (a line without a label or a required mark keeps no room above; when both FormItem and control have a label, both are shown above the aligned box), and Tab follows reading order); in `horizontal` and `vertical`, a child that is no FormItem stands in the field column at its own height, without label, hint or summary line (#887) |
| `FormItem` | `label`, `required`, `help`, `error` | `child`: the field | a required mark, the label, the field and, under it, `error` if set (in the error style, and the field's box in the error variant, so its border takes the error colour, #789), else `help`. A line of message moves nothing (#1559): below every field stands free room for one line, and the message takes it. Only a message of more lines pushes what is below. A field outside a FormItem has no such room |

**A required field** (#1583). An item with `"required": true` whose field is empty holds the send of its Form. The first press sends nothing, "This field is required" stands under
every such field and in the summary, and the first one gets the focus. It works for every input, also for those without `checks` (Select, AutoComplete, MoneyInput,
DateRangePicker). Empty is: no text, nothing chosen, no amount, no date, a CheckBox that is off. 0 is a value. An item that nobody can fill in, disabled or without a path, holds nothing.
A person who empties such a field and leaves it reads the message too; a page never opens with it.
"This field is required" is fixed and English until the host can give the core its words (#1181). For words of your own, or another language, give the field a `checks` entry with
`required` and a `message`: that message stands instead, not both (`scenarios/packages/form_required_phone.jsonl`).

What is held is the primary Button of the Form, or the only component in it that sends an action. "Save draft" or "Cancel" beside a primary Button is not held: it sends what is there.
With two Buttons that send and no primary one neither is held, so give the one that sends the form `"variant": "primary"`. A Button that calls a function is never held, nor is one outside of the Form.
`scenarios/packages/form_required.jsonl`.

Every component also takes `weight`. Validation: a field's own `checks` show below the field, after the person has changed and left it
([when a field says that it is wrong](basic.md#interaction-states-128)); they do not write the item's `error`, that is the agent's.
The agent's `error` is about the value it has seen (#1559): it goes with the first change the person makes to the field, not when a list is only opened, and it is
back as soon as the agent writes it again, with the same words too. A message of several lines keeps its room until then, so nothing below moves while the field is corrected. An empty text is no error. While the field shows a failed check of its own the agent's error is left out,
below the field and in the summary, so that nothing stands there twice. With `summary`, the form lists every error above itself, one line each in the error style ("Label: error", also one for each failed check that the item's field shows, with the check's message; the lines are text, a tap on one does not yet move focus to its field). A FormItem flags its field `required` and, with an `error`, `invalid`, and gives the field the error text as its description (else `help`): `aria-required`, `aria-invalid`, `aria-description` on the web.

For assistive tech a Calendar is a `grid` named by its month (with no `hasSelected`/`selected` on the grid itself): each
shown week is an a11y row entry (`sdk_a11y_row`, core #457) with its week index (counting the weekday heading row as 1) and
7 columns, and each day is a `cell` named by its ISO date with both its week index (`sdk_axis_vertical`, matching its row)
and column index (`sdk_axis_horizontal`, 1 to 7), `selected` inside the chosen range (never a hover or cursor preview),
`disabled` outside `min`/`max`, and `active` (the active descendant) at the cursor day.
A full month emits at most 37 entries (6 weeks and 31 days); in `week` view only the cursor's week is emitted. A
DateRangePicker's open month shares `form_month_a11y` and the same row and cell entries (closed, the picker is an expandable
`button` named by its `label`; while open, its node becomes a `grid` that keeps its `label` as its name and keeps
`hasExpanded`/`expanded` so TalkBack can collapse it, with its value text set to the cursor's date and no
`hasSelected`/`selected` on the grid node; after the first day is picked, its description is `<day> - last day`). Each day cell sets `hasSelected` alongside `selected` so assistive tech exposes
`aria-selected` on the web, `selectable` on AT-SPI, and `selected` on Android.

**An amount in a text.** `formatMinorUnits(value, currency, decimals, grouping)` writes the integer a MoneyInput holds with its currency (#1580), so
the same `/due` serves the field and a Text:

```json
{"@call": "formatMinorUnits", "catalogId": "io.github.simplesoftwareorg.jui.form.v1", "args": {"value": {"@path": "/due"}, "currency": "EUR"}}
```

25047 in EUR reads €250.47, 1500 in JPY ¥1,500 and 1234 in KWD KWD 1.234. `decimals` and `grouping` are those of `formatCurrency`, which takes the
amount itself, 250.47. The form, table and pos catalogs have the same function, so a page needs no catalog more for it. The core runs it
(`core/eval`), so the text does not wait for a package. In a sentence it is written as any call:
`Due: ${formatMinorUnits(value: ${/due}, currency: 'EUR')}`; there it takes no `catalogId`, and a checker that knows only the Basic catalog may refuse it.
Signs are placed the English way, as `formatCurrency` does; a MoneyInput follows its `locale`. `scenarios/packages/money_same.jsonl` holds all of
them side by side.

## Options from the data model

A `Select` and an `AutoComplete` take their options from a list of the data model as a List takes its items (#1568):

```json
{"id": "country", "component": "Select", "label": "Country", "value": {"@path": "/country"}, "children": {"path": "/countries", "componentId": "option"}},
{"id": "option", "component": "SelectOption", "label": {"@path": "name"}, "value": {"@path": "code"}}
```

- Give each item a field `id`, as in a [List](basic.md). When the list changes while it is open, a finger then chooses the option it was put on, and a
  mouse press is not taken, "Not sent: the page has just changed".
- The value is compared and written as text: with 17 in the data the option of `value` `[17]` is marked, and choosing it writes `["17"]`.
- An option whose path finds nothing, or a list or an object, is never marked and cannot be chosen. Two options with the same value are both marked.
- A page holds about 400 options: every option is built, also those out of sight.

## Status

Done and tested natively (`packages/form/tests`, 9 tests): money formatting and parsing in minor units (grouping, sign, overflow
refused, no floating point), the minor digits of ISO 4217 currencies, ISO 8601 date parsing and formatting with leap years, weekdays
(Monday first) and month lengths. Drawn today: the field boxes
with labels, placeholders, the Select's option list and the AutoComplete's suggestions (placed below the field), the calendar grid
and its focused day, the Form's label and field columns with help and error lines. Keys and taps work as the table above says where
they only need numbers and flags.

`packages/form/src/sdk_next.c` holds the package's text helpers over the SDK text reading (#259): `form_read_text` copies a
text slot's bytes (`sdk_text_byte`), `form_write_text` writes bytes through the scratch text (`sdk_scratch_put`,
`sdk_write_text(node, slot, sdk_ref_scratch)`), and `form_draw_bytes` draws package-made text (money, ranges). Choosing goes
through `sdk_parent` and the list writes (`sdk_list_has`, `sdk_list_pick`, `sdk_list_flip`; `src/select.c`). `form_today()` reads
today from `sdk_today()` (days since 1970-01-01, UTC).

Also needed: an `expandMore` icon for the Select (it shows `moreVert` today), combobox, listbox and option roles (the Select is a button with
expanded state and its options list items today), the searchable Select's typed filter (a local text, as #452), and locale data for separators (today
`,` and a space, the Bulgarian and most of Europe's format).

## Scenarios

`scenarios/packages/form.jsonl` runs now: an open Select with its options, an AutoComplete, a date range field and a Form with a
required MoneyInput and an item with an error, as goldens. `scenarios/packages/form_select.jsonl` chooses by tap and keyboard in single and multiple Selects and
takes an AutoComplete suggestion. `catalogs/form/scenarios/` holds the interactive ones that still wait (the calendar month,
typing money); moving them under `scenarios/packages/` turns them on.

## Keyboard reach (#44)

`scenarios/packages/form_reach.jsonl` covers each field in Tab order:

- Select opens with Enter; Down enters its option list, and Escape closes it and returns focus to the Select.
- AutoComplete takes typing.
- DateRangePicker opens with Enter; the arrow keys move its cursor, and two Enters choose the first and last day and close it (#349).
- WhenInput opens with Enter, Space, Up or Down (with or without Alt), which changes nothing; letters are ignored, arrows walk the month, Home/End jump to the first/last allowed time, and Escape closes without changing `value`. Note: `core/engine/src/input.c` intercepts Tab/Shift+Tab for focus traversal, so Tab inside a live engine moves past `WhenInput` instead of switching between its month grid and time list (handled directly in `form_when_event`).
- Calendar moves its cursor ring with the arrow keys, Home and End, keeps the chosen day filled, and Enter moves the fill and sends its action (#350).
- MoneyInput is selected by Tab, so that digits replace the amount; Up and Down step it.
- MoneyInput holds amounts up to 2^53 - 1 minor units, below zero too, when `min` allows it. Typing beyond that says "At most ...", a step stops there. With a text, a list or
  a larger number at its path it is read-only, shows "–" and the agent is told (#1543). When the agent puts such a value there while a person types, the typed text stays with
  "Changed elsewhere" under it until a right amount comes or the person leaves the field.

The Calendar's title is its month as `YYYY-MM` (from `value`, else `form_today()`), drawn from the scratch text in the strong
style; its day numbers go through `sdk_value_draw`. Choosing a day writes `value` as ISO 8601 (`form_write_text`, above).
