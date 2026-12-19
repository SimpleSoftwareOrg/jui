# The `table` catalog

*Tickets #48–#54 · catalog id `io.github.simplesoftwareorg.jui.table.v1` · schema [`catalogs/table/catalog.json`](../../catalogs/table/catalog.json)
· package [`packages/table`](../../packages/table) · plan §5, milestone 0.4*

A virtualised data grid and two read-only detail components. Grid state (sort, filters, selection, page) lives in the surface data
model, where the agent, `sendDataModel` and replay see it; paging and edits reach the agent as actions.

## Components

| Component | Properties (slot order) | Children | Behaviour |
|---|---|---|---|
| `DataGrid` | `rows`, `rowKey`, `sort`, `filter`, `selection`, `selectionMode`, `action` | DataColumns | a fixed header over the rows in view; `rows` is an array of row objects, usually with a declared length ([windowing.md](../windowing.md)) |
| `DataColumn` | `field`, `title`, `type`, `width`, `align`, `pinned`, `editable` | none | a header cell: a tap, Enter or Space cycles its sort (none, ascending, descending; Shift adds it to the sort); cells show `field` of each row by `type` |
| `DataPager` | `page`, `pageSize`, `total`, `action` | none | previous and next, the page of the page count; Left and Right turn pages; each turn writes `page` and sends `action` |
| `Descriptions` | `title`, `columns`, `layout`, `bordered` | DescriptionItems | label/value cells in `columns` per row, label beside or above its value |
| `DescriptionItem` | `label`, `span` | `child`: the value | one cell, `span` columns wide |
| `Statistic` | `title`, `value`, `precision`, `prefix`, `suffix`, `trend` | none | a key figure: an integer with `precision` digits after the separator, so money is minor units and nothing is floating point |

Every component also takes `weight` (slot 7). Function: `exportCsv(grid, fileName)` exports the grid's rows as RFC 4180 CSV.

### Cell types

| `type` | Shown | Sorted by | Filter operators | Editor |
|---|---|---|---|---|
| `text` | as is | text | `contains`, `eq` | text field |
| `number` | grouped digits, end-aligned | value | `eq`, `ge`, `le` | digits, sign, separator |
| `money` | minor units with two decimals, end-aligned | value | `eq`, `ge`, `le` | as number, no floating point |
| `date` | ISO 8601 date | text (ISO sorts by date) | `eq`, `ge`, `le` | date characters |
| `boolean` | a check mark | false first | `eq` | toggle |
| `enum` | as is | text | `eq` | text field |

### State in the data model

- `sort`: `field:asc` or `field:desc` clauses, comma separated, first clause first: `price:desc,name:asc`.
- `filter`: `field:operator:value` clauses, comma separated, all must hold: `price:ge:250,name:contains:esp`.
- `selection`: the `rowKey` values of the selected rows.
- Client or server: without `action` the grid sorts and filters the rows it holds (up to 256 rows, a stable sort of a row index); with
  `action` it only writes the state and sends the action, and the agent answers with new rows.
- Edits (`editable` columns): Enter or a double tap opens the cell's editor; Enter commits, Escape cancels. A value that does not parse
  as the column's `type` keeps the editor open with an error and writes nothing; a valid one is written to the row
  (`rows/<index>/<field>`) and sends `action`.

### Keyboard and accessibility

Arrow keys move the cell focus, Home and End go to the row's ends, PageUp and PageDown by a view, Space selects a row, Shift+Space
extends the selection, Ctrl+A selects all. Headers are buttons with their title as name and the sort as state; rows are list items.

## Virtualisation (#49)

The grid materialises only the rows in view: it draws cells straight from the row objects, with no component per row, so frame and
memory costs do not depend on the row count. With a declared length the grid reports what it shows with the `jui.visibleRange` action of
[windowing.md](../windowing.md), and the agent sends the rows around it. RAM flat from 100 to 100k rows is checked by the scenario
`catalogs/table/scenarios/datagrid.jsonl` once it runs.

## Status

The package builds for the web and natively, registers with the core and runs in the scenario runner. Working today:

- **Grid body (#49, #51).** The row count is the length of the array `rows` is bound to (`sdk_list_count`), declared length included,
  so a grid over 100,000 windowed rows knows its extent with one window in the data model. The grid draws only the rows in view
  (at most 48), with no component per row, from its own scroll position: the first row in view and the row cursor live in the grid's
  state word, so replay restores them. The body is one focus target: a press puts the cursor on the row under it; Up, Down, PageUp,
  PageDown, Home and End move it and scroll the view to keep it in sight; the wheel scrolls the rows (`sdk_event_scroll`). The cursor row
  draws the focus ring when the focus is from the keyboard.
- **Header.** Columns in pinned order (start, middle, end), the selection column in `multiple` mode, a tap, Enter or Space cycles a
  column's sort (none, ascending, descending) and draws its mark as a triangle (`sdk_fill`).
- **DataPager (#51).** Numbered pages as Ant and Material draw them: previous, up to seven page cells (first, last, the current page with
  its neighbours, an ellipsis for each gap), next. A tap on a cell goes to its page; Left and Right turn pages, Home and End go to the
  ends; each turn writes `page` and sends `action`.
- **Descriptions and Statistic (#54).** The Statistic's figure is drawn by the core (`sdk_value_draw`: an int32 with `precision`
  decimals, no floating point) with its prefix, suffix and a trend triangle.
- Tested natively (`packages/table/tests`): figure formatting with grouping and minor units, CSV field quoting, the stable sort and the
  number filters.

What waits for the core (stubs in `packages/table/src/sdk_next.c`):

| Stub | SDK addition (core lane) | For |
|---|---|---|
| `table_draw_cell(grid, row, column, point)` | read field `field` (a column's text slot) of item `row` of the array in a slot: `sdk_row_text(node, slot, row, key_node, key_slot)` as a text reference that every text call takes (size, draw, hash, length), and `sdk_row_number(...)` | cells, sort keys, filters, CSV, the row key |
| `table_report_view(grid, first, count)` | `sdk_visible_range(node, slot, first, count)`: the `jui.visibleRange` action of [windowing.md](../windowing.md) for a package that draws its own rows | windowed rows |
| `table_write_sort(column, state)` | write package-made text (`price:desc,name:asc`) into a slot's binding of another node (the grid's `sort`) | `sort`, `filter` |
| (selection) | `sdk_selected` and `sdk_select` for items of the array in a slot keyed by a field (`rowKey`); today they need a template child | row selection, the check column, Space, Shift+Space, Ctrl+A |
| (editing) | an editor over a cell: `sdk_text_editor` on a rectangle of the grid with a row-field target, and the cross-node binding write | #52 inline editing |
| (export) | a host request to save bytes (`exportCsv`: web download, Android share sheet, Linux save dialog, platform lane) and a way for a package function to hand the core the CSV it made | #53 |

Also needed: Shift and Ctrl on key and press events (multi-sort, range selection), horizontal scrolling of the unpinned columns, and
frame timing in the scenario runner for #55 (the scenario `scenarios/packages/table_window.jsonl` is the benchmark's input: 100,000 rows,
End, PageUp, Home, the wheel).

## Scenarios

| Scenario | Covers |
|---|---|
| `scenarios/packages/table.jsonl` | header with a pinned column and the selection column, the pager on page 2 of 3, Descriptions with a Statistic (Ant, Material) |
| `scenarios/packages/table_window.jsonl` | 100,000 windowed rows: press, End, PageUp, Home, the wheel; the data model keeps one window |
| `scenarios/packages/table_pager.jsonl` | pager keys and actions, the numbered pages, light and dark |
| `scenarios/packages/table_details.jsonl` | Descriptions and the Statistic's figure, light and dark |
| `scenarios/packages/table_reach.jsonl` | keyboard reach (below) |

`catalogs/table/scenarios/datagrid.jsonl` waits for the stubs: typed cells, sort written to the data model, the visible-range action.

## Keyboard reach (#44)

`scenarios/packages/table_reach.jsonl` covers:

- Each DataColumn header takes Tab and cycles its sort with Enter or Space.
- The grid's rows take Tab; the arrow keys move the row cursor, drawn with the focus ring.
- The DataPager turns pages with the arrow keys.

In Ant, a focused header (a borderless box with the focused variant) draws no visible ring.
