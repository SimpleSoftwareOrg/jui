# Windowed lists

*Ticket #15 (0.1 scope), lead decision on #15 · later: the table catalog (#49, #55)*

A List of 100,000 items must not make 100,000 data-model nodes: the data model has 2,048 nodes in all
([limits.md](limits.md)). JUI keeps both sides small. The renderer lays out and draws only the items in view (the List window), and the
agent sends only the items near the view, into a sparse array whose length is declared up front. The renderer tells the agent what it
shows through an action of the JUI extension `org_simplesoftware_jui_window` (A2UI extension keys allow no dots; see [records.md](records.md#jui-extensions)).

## How many rows one message may bring

Rows without `juiWindow` are for short lists: **up to about 200 rows of five columns**. What takes the room (the numbers are in
[limits.md](limits.md#the-caps), and an agent finds them in `org_simplesoftware_jui_limits`):

| | One row of five columns | Full at |
|---|---|---|
| `dataNodes` 2,047 | 6: the row and its five values | 341 rows |
| `dataBytes` 32,768 | the key and the text of every cell, 8 bytes more for each: about 155 with keys of 5 and texts of 10 letters | about 210 rows |
| `messageRecordBytes` 114,688 | about 90 for a cell and 72 for the row | about 230 rows |

Cyrillic letters take two bytes each. A message over a limit is refused as a whole: the agent gets an error that names the limit and `juiWindow`,
with the path `/value`, and the page keeps the rows it had and says "Some content is not shown". The answer is the same list with `juiWindow`:
its length, and the rows near the view.

## The data model: a sparse array with a declared length

Arrays in the data model are sparse already: a node exists only for an index that was written, and the array's length is one past the
highest index written. A **declared length** fixes the length without any item:

| Record | Means |
|---|---|
| `data_write` with `value = array` and `number = N` (N > 0) | the array at `path` is replaced by an empty array of length N; its old items are freed |
| `data_write` at `path/i/...` | item `i` as usual; `i` may go up to N − 1 (an array without a declared length stops at index 10,000) |

So a window is "declare the length, then write the items": the declaration frees the previous window, and the data model holds one
window at a time whatever N is. N is capped at `jui_data_length_cap` (16,777,216). A plain `data_write` of an array (number 0) is the
empty array it always was, so nothing changes for agents that do not use the extension. Reading an index with no item gives an absent
value: a template item bound to it renders with empty bindings.

**A2UI form** (`org_simplesoftware_jui_window` extension; the protocol binary turns it into the records above, the scenario compiler already does):

```json
{"version": "1.0", "updateDataModel": {"surfaceId": "rows", "path": "/rows", "value": [{"name": "Row 75"}, "..."],
 "juiWindow": {"offset": 74, "length": 100000}}}
```

`value` holds the items from `offset` on. An agent sends `juiWindow` only to a renderer that lists `org_simplesoftware_jui_window` among its extensions.

## The renderer: what is laid out

The List builds frame nodes only for the items from its scroll position on, at most `jui_list_window` (48) per List, whether the item
exists or not (`core/engine/src/build.c`). Layout, paint, hit testing and accessibility see those nodes only, so the cost of a frame does
not depend on the array's length.

A frame has 512 nodes for everything on the page. When they do not suffice, Lists build fewer items, so that every item that is
built is whole (#1202, `core/engine/src/crowd.c`). All Lists on the page give up the same share of their items, whichever comes
first, but none goes below what its view needs (by the average height of its items) unless the nodes still do not suffice; then
`frame.refused` tells it. A List inside an item of a templated List keeps its items: its item is built whole or not at all.
Templates of other components are not shortened. A single item that needs more nodes than a frame has is still cut off.
`scenarios/hosts/posting_keys.jsonl` is a page of 32 heavy cards.

### Where a scrolled List stands: the anchor

Items have the heights they have, and a List knows only those of the items it built. So it keeps, beside its offset, an **anchor**
(`core/engine/src/anchor.c`, #1160): the first item in view, by its key, and where that item starts in the content.

- The items after the anchor are placed from it by their real sizes, so a wheel of 30 px moves every item in view by 30 px.
- An item that comes in above the anchor is laid out first and placed upwards from it.
- The items that were not built count with the mean size of those that were; only the length of the thumb and the place that End,
  or a drag of the thumb, leaps to depend on it. At the first and at the last item the place is made exact.
- Items put in front of a scrolled List, or taken away there, leave the picture where it is: the anchor follows the item's `id` (#1177).
- When a leap lands where nothing is built, the same frame is laid out again, three times at most. A List at rest asks for no frame.

Every List has an anchor of its own, along its `direction`, also when two Lists name the same template (#1013).

One more item is built when the focus is on an item outside that window (#694), as browsers keep a focused element in the
accessibility tree: it takes the slot just before the window (the content begins one item higher) or just after it, outside
the List's clip, so it is not painted or hit but keeps its a11y node and its focus target. Tab from it scrolls the List so its next item
is built and moves there; Shift+Tab does the same for the item before it. `scenarios/basic/list_focus_held.jsonl` checks both sides.
A List with listed children (no template) skips the children wholly above its scroll position; the one holding the focus stays built the same way (#811), its slot before the first built child, and Tab and Shift+Tab leave it the same way (`scenarios/basic/list_listed_focus_held.jsonl`).

## The action: `jui.visibleRange`

After each frame the core looks at every templated List bound to an array with a declared length. If an item in view has no data (a
hole), and the range in view differs from the one it last reported for that List, it sends an ordinary A2UI action from the List:

```json
{"version": "1.0", "action": {"name": "jui.visibleRange", "surfaceId": "rows", "sourceComponentId": "list",
 "timestamp": "...", "context": {"path": "/rows", "first": 100, "count": 13, "length": 100000}}}
```

- `path` is the template's path as the agent wrote it; when it is relative (a List or DataGrid in the items of a List) it is sent whole,
  `/groups/1/rows`, so the agent knows whose rows are asked for (#1014); `first` is the first index in view, `count` how many items are in view (by
  their laid-out rectangles against the List's), `length` the declared length.
- Only a hole in view sends it, so an agent that answers with some overscan (the demo agent sends two screens either side) hears from
  the renderer once per window, not once per scrolled pixel. The same range is never sent twice in a row for one List, so an agent that
  does not answer is not asked again until the view moves.
- One question at a time (#1623): while the range last asked for still has a hole, a new range waits. It is asked for as soon as that
  range is filled, or when the view has rested on the new one for 100 ms, answered or not. So a drag of the scroll bar with a slow agent
  sends one question while it moves and one for the rows in view when it rests, and an agent that never answers is still asked at each
  new rest. The wait is a wake-up of the core's own (`jui_engine_wake_at`); at rest there is none left.
- The action is a plain action record (`records/` kind `action`); its payload is a constant program `{name, context}` written by the core
  (`core/engine/src/window.c`). No new record kind is needed. The last reported range is kept for `jui_window_cap` (8) Lists that have a hole in view, each item of an
  outer List on its own. With more of them the others wait: as soon as one has its rows, the next is asked for.

The agent answers with a window around `first` (declared length plus items). Until the answer arrives a grey line stands for each missing row (#1623);
when it arrives the next frame draws the items. In a List the item's own box is drawn, a Card for example, and what it holds is left out, so no button
of a row that is not there can be pressed; in a DataGrid the line
begins where the text of the first column begins, and the row is told as busy. It costs one draw for each missing row in view.

## The demo agent and the scenario

`demo/agent/rows.mjs` is a screen of 100,000 rows: its first messages declare the length and send rows 0–49; on `jui.visibleRange` it
sends `count × 5` rows starting `2 × count` before `first`. `scenarios/demo/rows.jsonl` scrolls past the first window, checks the action,
lets the agent answer, and checks the data model holds the new window only. `core/engine/tests/window_test.c` scrolls to row 99,000 and
checks that the data model's node count and the frame's node count are the same as at the top.

## For the protocol lane

- Turn `juiWindow` on `updateDataModel` into one `data_write {value: array, number: length}` at `path`, then the items at
  `path/offset + i` as usual; advertise the extension as `org_simplesoftware_jui_window` in the client capabilities.
- Actions named `jui.*` are actions of JUI extensions; they go out to the agent like any other action.

## Later (table catalog, #49 / #55)

Scroll extents over the whole declared length (the scrollbar of #129), keyboard
paging across holes, and prefetch hints in the action (direction, velocity) belong to the table work.
