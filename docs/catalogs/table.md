# The `table` catalog

*Tickets #48–#54 · catalog id `io.github.simplesoftwareorg.jui.table.v1` · schema [`catalogs/table/catalog.json`](../../catalogs/table/catalog.json)
· package [`packages/table`](../../packages/table) · plan §5, milestone 0.4*

A virtualised data grid and two read-only detail components. Grid state (sort, filters, selection, page) lives in the surface data
model, where the agent, `sendDataModel` and replay see it; paging reaches the agent as an action.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `DataGrid` | `rows`, `rowKey`, `sort`, `filter`, `selection`, `selectionMode`, `action`, `selectAllLabel` (slot 8), `emptyText` (slot 9), `resizeHint` (slot 10) | DataColumns | a fixed header over the rows in view; `rows` is an array of row objects, usually with a declared length ([windowing.md](../windowing.md)); when the filter hides every row the grid holds the body says "No rows for this filter" (even with `emptyText`); when `rows` is an empty list it says `emptyText`, or without one "No rows for this filter" while a filter clause names a column of the grid with an operator that fits its type and "No rows" without one; nothing while the path has no value yet. When a filter hides chosen rows (up to 256 rows, no missing rows), a line below the rows says "Hidden by the filter: N chosen", wrapping when narrow; both sentences are part of the grid's accessible description. While no other description is told, `resizeHint` (never drawn, no built-in text) is the grid's accessible description |
| `DataColumn` | `field`, `title`, `type`, `width`, `align`, `pinned`, `currency`, `minWidth` (slot 8), `priority` (slot 9), `line2` (slot 10) | none | a header cell: a tap, Enter or Space cycles its sort (none, ascending, descending; Shift adds it to the sort); cells show `field` of each row by `type` |
| `DataPager` | `page`, `pageSize`, `total`, `action` | none | previous and next, the page of the page count; Left and Right turn pages; each turn writes `page` and sends `action` once, a new size too, which writes `page` and `pageSize`; undo takes back a page or a size without an `action`, first the size and then the page when both have changed; [read-only without a path](basic.md#an-input-without-a-path) in `page`: nothing turns and no `action` is sent; the size of the page is offered only when `pageSize` has a path. A page has 10 rows while `pageSize` is no number from 1; its place then shows "–", and for a 0, a -37 or a text the agent is told (#1776). `page`, `pageSize` and `total` are right up to 2^53 − 1 rows; for a larger `total`, or one that is no number, the agent is told (#1897) |
| `Descriptions` | `title`, `columns`, `layout`, `bordered` | DescriptionItems | label/value cells in at most `columns` per row, label beside or above its value: as many columns (at most 12) as let every label and value fit with the values of a column in one line, and in one column a value that does not fit there goes under its label (#891) |
| `DescriptionItem` | `label`, `span` | `child`: the value | one cell, `span` columns wide |
| `Statistic` | `title`, `value`, `precision`, `prefix`, `suffix`, `trend`, `since`, `status` | none | a key figure: an integer with `precision` digits (0 to 15, any other is refused, #1896) after the separator, so money is minor units and nothing is floating point; with `since` (a start in Unix ms) the time elapsed since then, `H:MM:SS`; `status: "passed"` draws the figure, prefix and suffix in the success tone with a check sign beside the figure or, where the width does not hold both, under it (#1961); `status: "failed"` draws them in the error style and marks it invalid (#615); assistive technology hears "passed" or "failed" in the description (after any `trend` word, as `"up, passed"` or `"down, failed"`); `trend` is a triangle that points up in the green of a success or down in the red of an error (#1489), beside the figure or, where the width does not hold both, under it (#1432), and a screen reader hears "up" or "down" as the description |

**Layout.** The DataGrid scrolls its rows (and its columns) itself, so it calls `sdk_scroller` for both axes in `constrain`: in a List
or any other parent that leaves its height unbounded it is at most the viewport tall and shows the rows that fit, never its whole row
window ([basic.md](basic.md#list)).

**Assistive tech.** The DataGrid is a `grid` and each DataColumn header a `columnheader`. Every visible row is an a11y row entry
(`sdk_a11y_row`, core #457) keyed by its data row: its row index counts the header (the first body row is 2) out of the view's rows
plus one, it is `selected` when chosen and `active` (the active descendant) at the cursor, and its cells follow with their column
index and the text the cell shows (a formatted figure; "yes" or "no" for a boolean). A row is
told whole or not at all (#1405): 16 rows of 9 columns or 26 of 5 fit. When there are more, the grid tells whole rows around the one the
cursor is on and hides the others; the row index says which are missing. In `multiple` mode one more entry is the header's select-all box: a
`checkbox` named by `selectAllLabel`, `checked` when every shown row is selected, `mixed` when some are, and off when none is. The grid's built-in texts are "yes" and "no" for a boolean, "No rows", "No rows for this filter", and "Hidden by the filter: N chosen" (when both the empty filter text and hidden chosen rows show, the description says both as "No rows for this filter, Hidden by the filter: N chosen"),
so an agent that leaves `selectAllLabel` out gets an unnamed box, which the `accessible_name` invariant reports (#757).

The DataPager is one `group` named "Pagination" whose value is the current page ("Page 3 of 3", with ", per page 25" while the size
changer shows); the value changes with every turn. A Statistic's name is its title (an untitled one takes its DescriptionItem's
label), its value the figure as drawn with prefix and suffix ("€1234.56"), and its description the trend ("up" or "down"), the
check status ("passed" or "failed"), or both ("up, passed", "down, failed").

Every component also takes `weight` (slot 7). Function: `exportCsv(grid, fileName)` exports the grid's rows as RFC 4180 CSV.

`formatMinorUnits(value, currency)` writes an amount in minor units, as a `money` column and a Statistic with `precision` 2 take it, in a Text
([form.md](form.md)), for example the total under a grid:

```json
{"@call": "formatMinorUnits", "catalogId": "io.github.simplesoftwareorg.jui.table.v1", "args": {"value": {"@path": "/total"}, "currency": "EUR"}}
```

**CSV export.** `exportCsv` finds the DataGrid whose id is `grid` in the caller's surface (`sdk_node_named`) and saves
`fileName.csv` (`grid.csv` when `fileName` is missing, empty, or only `.csv` in any letter case) through the core's save stage (`sdk_save_begin`, `write`, `end`): a name that already ends in `.csv` (in small or capital letters) and fits in 128 bytes is kept as written with no second ending, and a longer name is cut at a whole UTF-8 character so the name with `.csv` fits in 128 bytes (without adding a second ending when the cut name already ends in `.csv`). A header
line of the column titles (the field when a column has no title), then the rows in the grid's view order (sorted and filtered as
shown), every column, raw field text (numbers unformatted, so an amount stays in minor units whatever its `currency`). A field holding a comma, quote or line break is quoted with its quotes
doubled; lines end in CRLF. Bytes go out in chunks of up to 240 (the scratch); when the 8 KiB stage is full the export keeps its
place (row, column, chunk) in the grid's local text (`sdk_ref_local`, core state, so snapshots and replay cover it) and goes on in
the grid's paint on the next frames (`sdk_wake_after`). A second export of a grid that is still exporting, a grid with no
columns or an id that is not a DataGrid does nothing. The host turns the save into a download on the web; the Android and Linux
hosts (share sheet, save dialog) are the platform lane's. `scenarios/packages/table_export.jsonl` checks the bytes (`saved`), and `scenarios/packages/table_export_name.jsonl` checks long names, `.csv` endings and fallbacks.

### Cell types

| `type` | Shown | Sorted by | Filter operators |
|---|---|---|---|
| `text` | as is | text | `contains`, `eq` |
| `number` | grouped digits, end-aligned; right up to 2^53 - 1 either side of 0, "–" for anything else (#1543) | value | `eq`, `ge`, `le` |
| `money` | minor units with the decimals of the column's `currency` (JPY 0, EUR 2, KWD 3), two without one; no sign, end-aligned (#1600). The filter reads its amounts the same way | value | `eq`, `ge`, `le` |
| `date` | as is (ISO 8601 date text) | its digits (ISO 8601 dates order by digits) | `eq`, `ge`, `le` |
| `boolean` | yes is a tick in the colour of the text, no is empty, and assistive tech hears "yes" or "no" (#1477). A value that is not there is empty too, and assistive tech hears nothing | value (false 0, true 1; absent and null as 0) | `eq` |
| `enum` | as is | text (small letters, byte by byte) | `eq` |

A column without `type` counts as `text`. A filter clause whose operator does not fit the column's `type` (or whose `field` matches no column) is left out, and the other clauses still count. When two columns share the same `field`, the first column in `children` order decides the `type`.

### State in the data model

- `sort`: `field:asc` or `field:desc` clauses, comma separated, first clause first: `price:desc,name:asc`. A column named again changes nothing; the first 64 different columns count. A press with Shift on a header changes nothing when `sort` is longer than 256 bytes or would become longer; a press without Shift replaces it.
- `filter`: `field:operator:value` clauses, comma separated, all kept clauses must hold: `price:ge:250,name:contains:esp`. A clause whose `field` matches no column or whose operator does not fit that column's `type` is left out; the other clauses still count. When two columns share a `field`, the first one in `children` order decides. At most 64 clauses can count: with more the grid shows no row and says "No rows for this filter". It reads 256 bytes of one clause: a longer one on a `text` column passes no row.
- `rowKey`: the field that names a row, `id` when it is not set. A grid whose rows may come in front or go while the person uses it needs
  it: a press stays with the row that has the key, wherever new rows push it, and does nothing when that row is gone. A row without a key
  counts by its place, so rows that arrive during a press put another one under it (#1283). A press below the last row selects nothing.
  A check box, also the one in the header, changes at the lift, and only when the press began in the check column and lifts there, on the
  same row; with Shift held the range is chosen at the lift too (#1656).
  The keyboard's row, the start of a range and the rows in view stay with their keys too, between two actions as well: rows that arrive in
  front do not change which row Enter or Space takes, and a grid that is scrolled shows the same rows as before. At its first row it shows
  the new ones, except while a finger or button is down on it, and while it glides: then it too shows the
  same rows as before. The keyboard's row stays in view: when the new ones would push it out, the grid scrolls just as far as it needs. When more than 63 rows come at once in front of a grid that shows the new ones, it forgets the keyboard's
  row and the next arrow key starts at the first row in view; what is selected stays selected. When the keyboard's row goes, the row now in its place takes over (#1317). In a grid without `rowKey` and without `id`s all of
  this counts by the place, so rows in front move other rows into it. The grid looks for the keyboard's row and for a pressed row up to 256
  rows away from their old place, and for the start of a range up to 4,096 rows away from the row that ends it. When the start is further
  away, is gone or is not in the window of a windowed array, Shift+Space or Shift+click only selects or deselects the row that was
  to end the range, and a new range starts there. `scenarios/packages/table_row_kept.jsonl`, `table_range_kept.jsonl`,
  `table_held_in_front.jsonl`, `table_keyboard_in_front.jsonl`, `table_many_in_front.jsonl`.
- `selection`: the `rowKey` values of the selected rows.
- Client or server: without `action` the grid sorts and filters the rows it holds (up to 256 rows, a stable sort of a row index); with
  `action` it only writes the state and sends the action, and the agent answers with new rows.
- **Several grids on a page:** what the filter and the sort of a grid give is kept, so a frame in which nothing changed does not filter and
  sort again. There is room for five grids, and for 512 rows in another order than the given one, for all of them together; a grid whose
  rows stand as given, and one with more than 256 rows, needs no such room. A grid that is not painted for eight frames (for example on a
  hidden tab) gives up its room to shown grids. A page with more is right as well, but the grids that do not fit are filtered and sorted
  again in every frame, the others not.

### Keyboard and accessibility

Arrow keys move the cell focus, Home and End go to the row's ends, PageUp and PageDown by a view, Space selects a row, Shift+Space
extends the selection, Ctrl+A selects all shown rows. When the filter hides some of the rows the grid holds (up to 256), the header box and Ctrl+A tick only the rows shown, the box clears only those, and ticked hidden rows stay ticked. When it hides none (no filter, or an agent that sends only the matching rows), or over more than 256 rows (a windowed grid), they act on the whole list as before. Clearing also drops keys of rows that are no longer in the data. Up to 256 rows a press of the box and Ctrl+A are one step of undo each; a step that the history has no room for is not kept at all (#2123). Enter picks: in `single` mode it selects the cursor row (the selection becomes that row's
`rowKey`), and in every mode it sends the grid's `action` (#610). A row whose key has not arrived yet cannot be
selected; in `single` mode Enter then sends nothing. Headers are buttons with their title as name and the sort as state; rows are
list items. Left and Right on a header move the focus to the previous or next shown header (skipping columns hidden by `priority`), sliding columns sideways just far enough to show it whole; when no further header is shown in that direction they act as in the rows (so Right opens `"N more"`, and the next Right enters them). Alt+Left and Alt+Right on a header change the width of its column, and `resizeHint` tells this to a screen reader.

## Virtualisation (#49)

The grid materialises only the rows in view: it draws cells straight from the row objects, with no component per row, so frame and
memory costs do not depend on the row count. With a declared length the grid reports what it shows with the `jui.visibleRange` action of
[windowing.md](../windowing.md), and the agent sends the rows around it. The action's `path` is always the whole path: a grid in the items
of a List reports `/groups/1/rows`, not the relative `rows` it is bound to. RAM is flat from 100 to 100k rows by construction: every
pool is static (the package's window and the core's frame, neither grows with rows) and the data model holds one window, which
`scenarios/packages/table_window.jsonl` checks at 100,000 rows.

## Status

The package builds for the web and natively, registers with the core and runs in the scenario runner. Working today:

- **Grid body (#49, #51).** The row count is the length of the array `rows` is bound to (`sdk_list_count`), declared length included,
  so a grid over 100,000 windowed rows knows its extent with one window in the data model. The grid draws only the rows in view
  (at most 48), with no component per row, from its own scroll position: the first row in view and the row cursor live in the grid's
  state word, so replay restores them. The body is one focus target: a press puts the cursor on the row under it; Up, Down, PageUp,
  PageDown, Home and End move it and scroll the view to keep it in sight; the wheel scrolls the rows (`sdk_event_scroll`), and so does a finger (`sdk_scroll_rows`, #1395). With rows out of view the columns share 8 px less on the desktop and a bar beside the rows shows where the grid stands (#1382). The cursor row
  draws the focus ring when the focus is from the keyboard; without rows the grid draws it around itself.
- **Rows that shrink (#610).** When the rows bound to the grid get fewer than the first row in view (a server filter answering
  a grid scrolled far down), the grid shows them from the top and reports that range; the cursor reads as the last row while it
  is past the end. The state word keeps its old value until the next move, which stores the clamped one.
- **Typed cells (#49).** Each cell reads field `field` of its row through a row reference (`sdk_row_key`, `sdk_row_field`): `text`,
  `enum` and `date` as they are; `number` and `money` as grouped digits made by the package (`table_format_fixed`, money from
  minor units with the decimals of `currency`, `form_currency_digits` as in MoneyInput) and drawn from the scratch text, end-aligned; `boolean` as a tick, which is no control and takes no press. `align` overrides the side. An
  absent value (a row not loaded yet) draws nothing.
- **A column whose `field` no row has (#1688)** stays empty under its title, and the agent is told once, for the column (of the first 31). All rows are
  read; with more than 256 rows, those in view when data comes, and a column found in one of them once is not told later. A row counts as there when it
  has the `rowKey`, or without a `rowKey` the `field` of some column, so rows that have not come yet tell nothing. A field that is null or an empty text
  is there. `scenarios/packages/grid_field_no_row.jsonl`.
- **Sort and filter (#50).** A header tap, Enter or Space cycles its column's sort (none, ascending, descending) and writes the grid's
  `sort` text (`price:desc`) through the scratch text and `sdk_write_to`, then the grid sends `action`, if it has one. With Shift
  (once the SDK reports modifiers) it adds, replaces or removes its own clause and keeps the others (`price:desc,name:asc`); the sort
  edit is written and tested (`table_sort_edit`). The header's mark comes from the `sort` text,
  so a sort the agent writes or clears shows too; an unbound `sort` keeps the mark in the column's state, if the grid has an `action`. Over up to 256 rows the grid orders
  the rows itself: it keeps the rows that pass every kept `filter` clause (`price:ge:2.80,name:contains:t`: `contains` works on `text` and takes capital and
  small letters as the same, Latin, Greek and Cyrillic;
  `eq` compares money and numbers as fixed point, a boolean as `true` or `false`, and `text`, `date` and `enum` byte by byte;
  `ge` and `le` work on `number`, `money` and `date` only; a row without a value in a `number`, `money` or `date` column does not pass, except under `eq` with no bound on a `date` column) and sorts them stably by each clause from the last to the first. Numbers and amounts (`money`) sort by value, dates by their digits, and a row without one comes last whichever way the column is sorted (keeping the order of the data between such rows); booleans sort as 0 for false (and absent or null, which stand with false) and 1 for true (ascending false before true, descending true before false); texts and enums sort by their small letters (`sdk_text_fold`), byte by byte. Rows the agent already filtered
  and sorted stay as they are, so the same grid works in both modes. Clauses for a field no column shows, or whose operator does not fit the column's `type` (the first column in `children` order when two share a `field`; a missing `type` counts as `text`), are left out; the other clauses still count. If every clause is left out, every row is shown and the header box ticks all rows as without a filter.
  A filter never changes `selection`. It counts as on when at least one clause is kept. When it hides chosen rows
  that the grid holds (in a grid of up to 256 rows with no missing rows; a chosen key whose row is gone does not count), a line below
  the rows says "Hidden by the filter: N chosen" and wraps when narrow, and a screen reader hears it in the grid's description.
  A windowed grid or one with more than 256 rows says nothing about hidden rows. When the filter hides every row the grid holds, the
  body says "No rows for this filter" even when `emptyText` is set; when the grid holds no rows at all, it says `emptyText`, or without
  one "No rows for this filter" while a filter is on and "No rows" without one. When both are shown, the accessible description says
  "No rows for this filter, Hidden by the filter: N chosen".
- **More than 256 rows without an `action` (#1148).** The grid cannot order or filter them, so its header shows no mark, whatever `sort`
  says. When a header is pressed, or `sort` or `filter` is set, a line at the lower edge says "More than 256 rows: not sorted or filtered",
  taking a second line when it needs one (also the grid's accessible description), and the agent is told once: "At most 256 rows without `action` are sorted or filtered". A press
  then writes no `sort`. The line stays until the grid has an `action` or 256 rows or fewer; when no header was pressed, also until `sort`
  and `filter` are empty.
- **Columns with `weight`, `minWidth` or `priority` (#1698)** take their widths from their properties and the grid's width, never from the
  words of the rows in view, so scrolling moves no column. Columns with a `width` or a width dragged by hand take that width first; the free
  columns share what is left by `weight`, each at least its `minWidth` (default 48 px), with the remainder distributed a pixel at a time so
  their sum equals the grid's width. When not all columns fit and any column has a `priority` (1 to 9, 1 stays longest), the columns with the
  largest `priority` go first (rightmost on a tie) and the head shows `"N more"`; a press on it or Right in the focused grid shows all columns with the bar at the bottom.
  A grid with more than 64 columns takes none of the three into account and scrolls sideways.
  Widening the grid so all columns fit clears the expansion. A grid without `weight`, `minWidth` or `priority` behaves as before and scrolls
  sideways when columns do not fit. A column with `line2` draws that row field under `field` as a second caption line in `text`, `date` and `enum` columns when `field` is not empty; body rows grow if
  needed to hold both lines.
- **Columns without `width`** (when no column has `weight`, `minWidth` or `priority`) are as wide as their widest cell of all rows (with more than 256 rows, of those in view so far) and never get
  narrower again, so the header stands still while the grid is scrolled, sorted or filtered; another `field`, theme or text size measures anew
  (#1538). When the grid has not that much room, the columns of text give up
  what is missing and no more, the widest first and those of the same width alike, down to their title (#1943); a column of `number` or
  `money` does not, as a shortened number reads as another one (#1812). The rest is reached sideways. A column of numbers has room for the
  longest number. `scenarios/packages/grid_columns_stay.jsonl`, `grid_text_columns_stay.jsonl`, `grid_one_digit_more.jsonl`.
- **Columns with a `width`,** the agent's or one a person dragged, may be too narrow for a number. Then the cell shows it short with its unit (`4G`, `40M`), or
  `###` when that does not fit either or has no unit (999.99); never its first digits. The cell a person tapped, held or clicked last shows the whole number over its
  neighbours. It opens with the button of a mouse, and with the lift of a finger that tapped or while it holds; a finger that scrolls opens none. The box belongs to the row and the column that were pressed: it moves with its row when the grid scrolls a little or rows arrive in front, and it closes for
  good when the row leaves the view or is gone, the column goes out at the side, an arrow key moves to another row, another place is pressed (the header too) or the grid
  loses the focus. It never reaches out of the grid: beside the left edge it opens to the right, and when the whole number is wider than the grid there is none and the cell keeps its short form. In a grid without keys it also closes when another number stands in its place. A screen reader always reads the whole number
  (#1812). `scenarios/packages/grid_narrow_numbers.jsonl`, `grid_whole_number.jsonl`.
- **Header.** Columns in pinned order (start, middle, end), the selection column in `multiple` mode, the sort mark as a triangle
  (`sdk_fill`).
- **Pinned columns and sideways scrolling (#51).** Columns pinned to the start or the end stay at their edge; the unpinned columns
  between them scroll a whole column at a time: Left and Right in the rows, Left and Right on a header moving to a header off to the side, Shift with the wheel, or a sideways drag (a touch pan,
  `sdk_scroll_pan`: one column once the finger has moved half its width, so the columns follow the finger). The grid never scrolls past the
  last column, draws only the columns that fit whole (as Ant's `scroll.x` with `fixed` columns), and draws a divider on each pinned
  edge that has columns under it. With columns out of view a bar at the bottom shows where the grid stands (#1470): on the desktop it has 8 px
  of the height for itself, and a drag of it or a press on its track moves to the nearest whole column. A header scrolled out of view takes no focus. The scroll position lives in the grid's state word
  next to the first row and the cursor (first row 20 bits, cursor 6, columns 6), so replay keeps it; rows past 1,048,575 are not
  reached.
- **Pins on a narrow grid (#965).** Pinned columns stay at their edge only while the widest of the other columns fits beside them. Where
  it does not, as on a phone with large text, no column is pinned: all of them scroll in the order of `children`, so each can be reached. A
  column that is wider than the whole grid gets the width there is, and its cells are cut there. Only the widths of the
  columns and of the grid decide, never a scroll or which rows are there; a width changes only as #1538 lets it, and a kept width only grows,
  so pins do not come and go. The selection boxes always stay. `scenarios/packages/grid_narrow_pins.jsonl`, `grid_pins_stay.jsonl`.
- **DataPager (#51).** Numbered pages as Ant and Material draw them: previous, up to seven page cells (first, last, the current page with
  its neighbours, an ellipsis for each gap), next. The current page is a box with a border in the primary colour in Ant, a
  filled one in Material, with the corners of the size changer (#1777). A tap on a cell goes to its page; Left and Right turn pages, Home and End go to the
  ends; each turn writes `page` and sends `action`. Over 50 rows (Ant's `showSizeChanger` default) a size changer follows the pages:
  a tap or Down picks the next of 10, 20, 50 and 100 rows per page, Up the one before; it writes `pageSize`, moves `page` so the
  first row on screen stays on the page shown, and sends `action`.
  Previous and next are always in view (#888): when the width is short it draws fewer page cells (from five cells down, the
  pages around the current one), then moves the size changer to a second line. A cell is at least as wide as the last page's number.
- **Memory (#49).** All of the package's memory is static (the window table, `owned_ram_bytes`): a grid over 100 rows and one over
  100,000 windowed rows use the same bytes; the data model keeps one window (`scenarios/packages/table_window.jsonl` checks
  `$count` 100,000 with four rows loaded).
- **A Descriptions with a title and no children is a heading (#1364).** It is drawn in the `heading` size, its role is `heading`, and the space
  it needs stands above it, not below. When it is the first part of the page or of a Card, there is no extra space. With children the title
  keeps the size of the text. A Descriptions whose children come from the data is a heading while there are none.
- **Descriptions and Statistic (#54).** The Statistic's figure is drawn by the core (`sdk_figure`: an integer up to ±(2^53 − 1) with `precision`
  decimals, no floating point) with its prefix, suffix and a trend triangle.
- **A running clock (#612).** With `since` the Statistic shows the time from that Unix-ms start to the frame record's `wall`
  (`sdk_elapsed_ms`, never a system clock) as `H:MM:SS`, and asks for a frame at the next whole second (`sdk_wake_after`), so
  the client counts with no message from the agent. `value` stays required (send 0) and `precision` is not used. A start in
  the future, or one that is not a number, shows `0:00:00`; the clock stops at `1193:02:47` (`UINT32_MAX` ms).
- Tested natively (`packages/table/tests`): figure formatting with grouping and minor units, CSV field quoting, the stable sort, the
  number and text filters, sort and filter clause parsing, sort edits (replace, add, remove, overflow), fixed-point parsing and the
  sort keys.

With core #310 (`packages/table/src/select.c`):
- the grid reports the rows in view with `sdk_visible_range`, so a windowed `rows` array gets `jui.visibleRange`;
- Shift on a header (`sdk_modifiers`) adds a sort clause;
- row selection reads and writes `selection` through the row's `rowKey` field (`sdk_row_key` and `sdk_row_field` as the source of
  `sdk_list_has`, `sdk_list_flip` and `sdk_list_pick`): the check column, Space, Ctrl+A, a press in `single` mode.

Still missing, each waiting for an SDK or host addition (core and platform lanes):

| Gap | Needs | For |
|---|---|---|
| column resize | pointer moves while a press is held (a drag) reaching a package, and keys with modifiers on a header (Alt+Left/Right) | #51 |
| Shift+Space range selection, Shift-click | a selection anchor over package-drawn rows, or `sdk_select` for rows of an array keyed by a field | #51 |
| inline editing | an editor over a cell: `sdk_text_editor` on a rectangle of the grid with a row-field target, and a write of a row field | #52 |
| CSV export on Android and Linux | the share sheet and the save dialog for the core's save stage (the web downloads it) | #53 |
| a signed or affixed cell (`+12`, `−4`) | `prefix` and `suffix` on DataColumn for number cells | #615 (column titles carry the sign meanwhile) |

Also needed: frame timing in the scenario runner for #55 (the scenario
`scenarios/packages/table_window.jsonl` is the benchmark's input: 100,000 rows, End, PageUp, Home, the wheel).

## Scenarios

| Scenario | Covers |
|---|---|
| `scenarios/packages/table.jsonl` | header with a pinned column and the selection column, the pager on page 2 of 3, Descriptions with a Statistic (Ant, Material) |
| `scenarios/packages/table_grid.jsonl` | typed cells (money, number, date, boolean), a header tap sorting by money and by date, a filter (Ant, Material) |
| `scenarios/packages/table_window.jsonl` | 100,000 windowed rows: press, End, PageUp, Home, the wheel; the data model keeps one window |
| `scenarios/packages/table_pick.jsonl` | Tab to the rows, Down, Enter: the row is selected and the action sent with the selection; rows that shrink under the view (Ant, Material) |
| `scenarios/packages/table_pick_window.jsonl` | End in 1,000 windowed rows, then Enter and Space on a row whose data is not here yet: no change, no action; after the window has arrived Enter picks it (Ant) |
| `scenarios/demo/issue_picker.jsonl` | the issue picker (#610): 500 windowed issues, the wheel to row 400, a server-side text filter from an AutoComplete, Tab to the rows, Down, Enter picking one (Ant) |
| `scenarios/demo/issue_picker_material.jsonl` | the same in Material 3, dark: its rows are 40 px, so the wheel delta to row 400 differs from Ant's |
| `scenarios/packages/table_pager.jsonl` | pager keys and actions, the numbered pages, light and dark |
| `scenarios/packages/table_details_heading.jsonl` | a title without children: size, space above, role |
| `scenarios/packages/table_details.jsonl` | Descriptions and the Statistic's figure, light and dark |
| `scenarios/demo/run_status.jsonl` | an Elapsed Statistic (`since`) counting on the frame wall clock beside three figures, one tick with no agent message (#612) |
| `scenarios/packages/table_pager_narrow.jsonl` | the pager on a 390 px phone, with its size changer on a second line, and at 200 % text (#888) |
| `scenarios/packages/table_scroll.jsonl` | pinned start and end columns with four unpinned ones scrolled by Left and Right, the pinned edge dividers, the pager's size changer (Ant, Material) |
| `scenarios/packages/table_reach.jsonl` | keyboard reach (below) |
| `scenarios/demo/result.jsonl` | the run result: 40 changed files sorted by path with a 120-character path clipped with an ellipsis, Statistics for files, lines added and removed and the checks (passed in the success tone with a check sign, then failed in the error style), Tab and arrow keys through the rows (Ant, Material) |

## Keyboard reach (#44)

`scenarios/packages/table_reach.jsonl` covers:

- Each DataColumn header takes Tab and cycles its sort with Enter or Space.
- The grid's rows take Tab; the arrow keys move the row cursor, drawn with the focus ring.
- The DataPager turns pages with the arrow keys.

In Ant, a focused header (a borderless box with the focused variant) draws no visible ring.
