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

The package builds for the web and natively and registers with the core. Today it draws the header (columns in pinned order, the
selection column, sort marks), the row grid and its dividers, the pager, Descriptions and the Statistic's title, prefix and suffix; a
header tap cycles the column's sort, the pager turns pages through its binding and sends its action. The figure formatting
(`table_format_fixed`: grouping, sign, minor units, `INT64_MIN`), CSV field quoting, the stable sort and the number filters are done and
tested natively (`packages/table/tests`). What waits for the SDK is stubbed in `packages/table/src/sdk_next.c`:

| Stub | SDK addition (core lane) | For |
|---|---|---|
| `table_row_count(grid)` | the declared length of the array a slot is bound to: `sdk_rows(node, slot)` | row count, scroll extent |
| `table_draw_cell(grid, row, column, point)` | read a row field by the column's `field`: `sdk_row_text(node, slot, row, key_node, key_slot)` drawable and measurable like a text slot, and `sdk_row_number(...)` | cells, sort keys, filters, CSV |
| `table_report_view(grid, first, count)` | `sdk_visible_range(node, slot, first, count)`: the `jui.visibleRange` action for a package component | windowed rows |
| `table_draw_digits(node, bytes, length, point)` | drawing text the package made: a per-frame scratch text, `sdk_scratch_put(byte)` then `sdk_scratch_draw(node, point, style)` (no pointer crosses the SDK) | Statistic values, pager labels, cell numbers |
| `table_write_sort(column, state)` | `sdk_parent(node)` and a text write into a slot's binding (`sdk_write_text`) | `sort`, `filter`, `selection` |

Also needed: package dispatch of `constrain` and `event`, names for package catalogs, horizontal scrolling in a package component
(pinned columns stay, the others scroll: #174's scroll containers), a host request for files (`exportCsv`: web download, Android
share sheet, Linux save dialog), Shift and Ctrl on key and press events (multi-sort, range selection), and the arrow icons
(`arrowUpward`, `arrowDownward`) for sort marks and trends.

## Scenarios

`scenarios/packages/table.jsonl` runs now (the runner registers the native package): a DataGrid header with a pinned column and the
selection column, a pager and an order's Descriptions with a Statistic, as goldens. `catalogs/table/scenarios/` holds the scenarios that
wait for the stubs: the grid (100,000 windowed rows, sort cycling, keyboard, the visible-range action), the pager's page label and
actions, and the Statistic's figure; moving them under `scenarios/packages/` (and writing their goldens with `UPDATE=1`) turns them on.

## Keyboard reach (#44)

`scenarios/packages/table_reach.jsonl` covers:

- Each DataColumn header takes Tab and cycles its sort with Enter or Space.
- The DataPager turns pages with the arrow keys.

In Ant, a focused header (a borderless box with the focused variant) draws no visible ring.
