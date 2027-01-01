# Limits of the render binary (0.1)

Every pool the render core owns, its cap and its size on x86-64 and wasm32 (the two agree to a few bytes). All memory is static: nothing
is allocated at run time, and a pool that is full refuses the next item (the record is refused, the frame counts it in `refused`) instead
of growing. The budget is J19: at most 1 MiB of owned RAM for the render binary (core plus package windows), measured by
`tools/budget/measure.sh` over the libraries `budgets.json` lists. The protocol binary has its own budget and its own limits
([below](#limits-of-the-protocol-binary-01)).

"Largest use" is the most any scenario needs at any check (every file under `scenarios/`: basic, the demo agent's gallery, till and rows,
the nav and table packages; measured 2026-12-19 by counting each pool at every check), so each cap shows its headroom. The caps are compile-time constants in the headers named.

## Engine (`JuiEngine`, 532,184 bytes on x86-64, 529,160 on wasm32)

| Pool | Header | Cap | Bytes | Largest use |
|---|---|---|---|---|
| Component rows | `core/tables/tables.h` `jui_row_cap` | 512 rows | 18,432 (nine 4-byte columns) | 144 (gallery) |
| Row slots by component number | `records_cap_component` | 4,096 (a 2-byte row number each; `jui_row_cap` must stay below 65,535) | 8,192 | |
| Row property bytes (an address packs into 17 bits, `core/src/web.c`) | `jui_row_arena_capacity` | 80 KiB | 81,920 | 14,160 (gallery) |
| One row's block while it is rebuilt | `jui_row_block_cap` | 16 KiB | 16,384 | |
| Binding index (`JuiBindIndex` in `JuiTables`) | `core/tables/tables.h` `jui_bind_entry_cap` | 1,024 open-addressed entries (an insert probes at most 1,023 slots) | 6,224 (paid for by the 2-byte row slots, 8,192 smaller: `JuiTables` is 1,968 bytes smaller than before #594) | |
| Data-model nodes | `core/data/data.h` `jui_data_node_cap` | 2,048 | 81,920 (six 4-byte columns, a 16-byte number) | 402 (`basic/list`, 100 items) |
| Data-model handles | `jui_data_handle_cap` | 4,096 | 16,384 | |
| Data-model strings and keys | `jui_data_arena_capacity` | 32 KiB | 32,768 | 5,616 (`basic/list`) |
| Expression values (#1143): the lists and objects built so far, from the front, and the values that still wait for theirs, from the back | `core/expr/expr.h` `jui_expr_member_cap` | 288 values: what `records_program_values` lets a program hold at once fits beside a small kept list. A call that answers with a plain value frees its arguments and all that was built for them; only answers of functions can fill the room, and a value without room is left out and counted in `refused` | 13,824 (11,520 on wasm32) | |
| Written lists kept for the next read: evaluated once, at the front of the expression values, dropped by every record (#1143) | `jui_expr_kept_cap` | 8 lists; what has no room is evaluated at every read | 136 | |
| Expression scratch text | `jui_expr_scratch_bytes` | 4 KiB | 4,096 | |
| Data walk of a constant | `jui_expr_walk_cap` | 2,048 | 8,192 | |
| Program writer (constants back to programs) | `records_cap_program_ops` | 768 ops | 25,612 | |
| Agent function calls (#31, `core/eval/src/route.c`): each routed call's id, `agent_call` program (arguments and the `call` op) and answer, and the errors waiting for the frame | `core/eval/eval.h` `jui_route_call_cap`, `jui_route_program_bytes`, `jui_route_value_bytes`, `jui_route_error_cap` | 16 calls of 384 + 384 B, 8 errors | 14,432 | |
| Routing scratch (the arguments as a constant, a decoded answer, the canonical argument hash, the template map) and one renderer function's answer (`jui_eval_rpc`) | `core/eval/src/route_value.c`, `core/eval/src/rpc.c` | 64 values, 2 KiB | 7,320 | |
| Open URL request (`JuiOpenUrl`, #614): the URL an activated action's `openUrl` evaluated, until the frame's `open_url` record | `core/eval/eval.h` `jui_route_open_bytes` | 2 KiB | 2,056 | 1 |
| Local function names (#523: per catalog slot, the `catalog` record's `functions` and the bound package's functions, as 64-bit hashes; [sdk.md](sdk.md#package-entry)) | `core/eval/eval.h` `jui_route_name_cap` | 32 names | 392 | 5 (nav, edit, table) |
| Frame nodes (layout tree) | `core/frame/frame.h` `jui_frame_node_cap` | 512 | 35,328 (17 columns and a byte) | 238 (gallery) |
| Draws. From 384 on, what is scrolled out of sight is left out | `jui_draw_cap`, `jui_draw_tight` | 512 | 16,384 | 225 (gallery) |
| Path points (chart lines, areas, fills: `sdk_path_point`) | `jui_point_cap` | 1,024 | 4,096 | 336 (the chart package's 7 by 24 heat map golden: two points a cell). Sized for one dashboard: a line chart of three 120-point series with their areas (360), eight 30-point sparklines (240), a 7 by 24 heat map (336) and two 14-bar charts (56), 992 points; held at 4 KiB or less by the lead's RAM decision |
| Frame text: drawn texts that are computed (`formatString`, a number, a text cut with "…", a masked one) and lie in view, values, descriptions, and the accessible names that cannot be read later ([below](#frame-text)) | `jui_frame_text_bytes` | 8 KiB | 8,192 | 990 (gallery) |
| Targets (hit test) | `jui_target_cap` | 256 | 5,120 | 60 (gallery) |
| Clips | `jui_clip_cap` | 64 | 512 | 7 |
| Accessibility entries | `jui_a11y_cap` | 512 | 14,336 | 238 |
| Rows and cells told to a screen reader, on the whole page: a DataGrid, a LogView, the options of a ChoicePicker, the parts of a Toast (`sdk_a11y_row`). Parts in view come first: those scrolled out of view share 64 (`jui_a11y_row_unseen_cap`). When all are taken, the control with the focus takes the place of another's last ones; a part without an entry is still pressed (#982). The core does not know where a reader stands that only reads: on a page with more parts than entries its part can lose the entry when the focus goes to another control. A DataGrid leaves 32 of them to the others. When its rows and cells are more than the rest, it tells whole rows around the one the cursor is on and hides the others (#1405) | `core/frame/rows.h` `jui_a11y_row_cap` (`sdk_a11y_row_cap`) | 192 | 7,680 | 158 (`table_rows_told`) |
| Ink (text style of a subtree) | `jui_ink_cap` | 64 | 512 | |
| List window (items of a template laid out per List, and per Row, Column or Tabs) | `jui_list_window` | 48 items, fewer when the frame nodes run out ([windowing.md](windowing.md)). A part of a package (the options of a Select, the items of a Menu) gets every item; when the frame nodes run out it gives way, down to 48 | | |
| Outbox (action records until the driver takes them) | `jui_outbox_bytes` | 16 KiB | 16,384 | |
| One action: its row and its payload, written straight into the free end of the outbox | `jui_outbox_bytes` | 16 KiB: three full text fields. A longer action is not sent: the page says "Not sent: too much text", the agent gets one error, and the texts stay (#1319) | | |
| One property value or list of children while it is put together | `jui_payload_bytes` | 8 KiB of text and its head | 8,224 | |
| One local write (a text and its path), the text being edited | `jui_local_bytes`, `jui_edit_bytes` | 4,736 B, 4 KiB. These are bytes, not letters: a field holds 4,096 letters of an English text and about 2,300 of a Bulgarian one, whose letters take two bytes each and its spaces one (`textfield_too_long`); `maxLength` counts characters. A longer paste keeps what fits, up to a whole letter, and the field says "Too long: the rest was left out"; a longer value of the agent is shown and closed, "Too long to edit here" (#611) | 8,832 | |
| Catalog names | `jui_catalog_name_bytes` × `records_cap_catalog` | 16 × 256 B | 4,096 | 15 (Basic and the fourteen packages) |
| Visible ranges last reported (`jui.visibleRange`, [windowing.md](windowing.md)) | `jui_window_cap` | 8 Lists in view with rows missing; more wait until one has its rows, so 8 that the agent never answers hold the others up | 260 | 1 |
| Display digest per action in the outbox (#16, until the action record carries it) | `jui_action_digest_cap` | 64 actions | 512 | 1 |
| Scroll containers per frame (#129, extent and offset for wheel, drag, keys and `paint_scrollbar`) | `jui_scroll_cap` | 32 containers | 772 | 3 |
| Hidden subtrees this frame (`sdk_hide`), a bit per frame node | `jui_frame_hidden_bits` | 512 nodes | 64 | |
| Option text of one `sdk_list_toggle`, and the item path of the list being written (static in `core/frame`, shared with the selection) | `option_text_cap`, `items_path_bytes` | 128 B, 160 B | 296 | |
| Overlays this frame (`sdk_overlay`) and open overlays across frames | `core/frame/frame.h` `jui_overlay_cap` | 8 + 8 | 256 | |
| Focus scopes this frame (`sdk_focus_scope`) and open scopes with their openers | `jui_scope_cap` | 8 + 8 | 224 | |
| Accessible descriptions this frame (`sdk_a11y_description` and the hint of `sdk_a11y_hint`; text in the frame text) | `jui_description_cap` | 128 | 1,540 | 60 (`form_long`) |
| Fields named or hinted by another node this frame (`sdk_a11y_name_from`, `sdk_a11y_hint`: a FormItem, a DescriptionItem, a chart), in view or not | `core/frame/marks.h` `jui_name_cap` | 128; past it the field has no name, flags or hint for a screen reader, and `refused` counts it | 3,076 | 60 (`form_long`) |
| Text editor (#126): the text of the last copy or cut, the flags of the focused editor (`sdk_text_editor`), a byte per frame node with the slot of an obscured text (#1072) | `jui_edit_bytes` | 4 KiB, 512 nodes | 4,676 | 1 |
| Undo history (#127): changes and their records (before and after values) | `jui_history_cap`, `jui_history_bytes` | 64 changes, 12 KiB (one change of a full text field) | 13,600 | |
| What was typed over (#1610): fields with their path, and older values as hashes | `jui_typed_fields`, `jui_typed_path`, `jui_typed_over` | 8 fields of 80 bytes of path, 32 values | 1,104; in a snapshot 264 for one field typed in and 120 for each more, nothing on a page where nobody typed | |
| Selection (#130): selection containers this frame (`sdk_selection`), keys staged per gesture (in the engine payload), one key (static in `core/frame`) | `jui_selection_cap`, `jui_selection_keys` | 8 containers, 256 keys, 255 B | 360 | |
| What a surface lost and was told ([below](#what-is-lost-is-said)): the first component of each kind of loss this frame, and per surface the kinds told and whether the line is shown | `core/frame/loss.h` `jui_limit_count`, `jui_surface_cap` | 19 kinds | 384 | |
| Shortcuts this frame (#131, `sdk_shortcut`): node, key code, modifiers | `jui_shortcut_cap` | 32 | 388 | |
| Pictures a press is judged by (#1284, #1440, [sdk.md](sdk.md)): where the controls and the rows of a grid stood before the agent's last changes | `core/frame/frame.h` `jui_shown_cap`, `jui_shown_pictures` | 200 controls and rows in 6 pictures | 5,704 | |
| The press (one pointer), what it meant, and the last one that acted (#1440, #1557) | `JuiPress` (two), `JuiMeant` | 1 | 128 | |
| Drag, inertia, overscroll and spring state (one pointer) and the frame clock | `JuiDrag` | 1 | 200 | 1 |
| Kept state of nodes: the state word, anchor and flags of an item of a List, the offset of every scrolled List, Row, Column, Card or DataGrid (#1021), and the anchor of a scrolled List (#1160) | `core/frame/states.h` `jui_item_state_cap` | 256 | 7,176 | |
| Parts held in place while the data changes ([scenarios.md](scenarios.md#the-agent-writes-while-a-person-acts)): what a finger is on, what has the focus and the parts in the window of what is scrolled | `core/frame/states.h` `jui_hold_cap` | 16 parts, from the top | 520 | |
| Words a component keeps for itself (`sdk_set_word`, [sdk.md](sdk.md)): 18 of 32 bits, such as the tabs a person opened in a Dock | `core/tables/tables.h` `jui_kept_cap`, `jui_kept_words` | 4 components, each item of a List counts | 320 | |
| Length of an array with a declared length | `core/data/data.h` `jui_data_length_cap` | 16,777,216 items | | 100,000 |
| Logs (#605, [log-view.md](log-view.md)): per log a text ring and a line ring | `core/log/log.h` `jui_log_cap`, `jui_log_text_bytes`, `jui_log_line_cap`, `jui_log_line_bytes` | 1 log, 8 KiB, 256 lines, 256 B a line (`desktop` profile `JUI_PROFILE=desktop`: 4 logs, 256 KiB, 8,192 lines, 1,024 B a line) | 10,272 (desktop: 1,310,848) | 50 lines (`packages/log`) |

## Web path (`//core:core`)

| Pool | Header | Cap | Bytes |
|---|---|---|---|
| Inbox (whole records from the driver) | `core/core.h` `jui_core_inbox_bytes` | `records_cap_record_bytes`, 32 KiB: a batch goes in pieces of whole records | 32,768 |
| Replay ring and its snapshots (#26); its 224-byte header holds a hash per catalog slot (`records_cap_catalog`) | `core/replay/replay.h` `jui_replay_ring_bytes` | 64 KiB | 65,808 |
| Accessibility mirror (#45). An element whose name, value and description are together longer than an empty update holds (4,556 bytes, 4,536 for a row or cell: a full text field with its label and its error) is cut at a whole character: the value gives way first, then the description, which can be the error that says why (#611), the name last. A value that is a text of the data model is read there and takes no frame text. It carries `sdk_a11y_shortened` (#1004) | `core/a11y/a11y.h` | 512 entries over 512 frame nodes, 4.5 KiB update | 19,480 |
| Render instances (largest use 811, the gallery) | `jui_core_instance_cap` | 1,024 × 88 B | 90,112 |
| Glyph table and MSDF scratch of the atlas | `text/atlas/atlas.h` (render lane) | 256 glyphs | 75,264 |
| Pictures (`JuiImages` in `core/draw/draw.h`: key, number, size and state of each; the texels are the driver's: three windows full, at least 16 MiB, [images.md](images.md)) | `core/draw/draw.h` `jui_draw_picture_cap` | 64 × 28 B | 1,800 |
| Images painted per frame (`JuiDrawing.pictures` in `core/draw/draw.h`: the picture of each image draw in view, found before painting so `render/paint` draws images in order; later images in a frame paint as placeholders) | `jui_draw_picture_cap` | 64 × 8 B | 512 |
| Atlas upload slab (tiles until the driver takes them) | `jui_core_upload_bytes` | 16 KiB | 16,384 |
| Long texts whose lines are known (`core/host/src/text.c`: a text of 96 bytes or more that grew at its end is measured from its last lines on; a text that finds no place is measured whole) | `known_text_count` | 64 × 40 B | 2,560 |
| Font window (J17, docs/web-driver.md) | `jui_core_font_window_bytes` | 160 KiB | 163,840 |
| Host command buffer | `platform/web/host` (web lane) | | 5,124 |

The atlas texels live in the GPU texture on Vulkan and WebGPU (512 × 512 `rgba8unorm`), not in owned RAM.

Measured totals (`tools/budget/measure.sh`, 2026-12-19, catalog cap 16): x86_64 831,969 and wasm32 849,498 bytes of owned RAM against 1,048,576. The wasm module
fits 16 pages of linear memory (1 MiB) with a 32 KiB stack. Once the core links into its window (docs/packages.md), its data must stay below 971,776 bytes (its window, `catalogs/windows.tsv`, less its stack): 400 bytes are left for the recording build on 2026-12-31, and 8,192 in the free pool, so a new pool of more than that takes its bytes from another (or from a package window).

### What is lost is said

*Epic #265 · ticket #588*

A frame that has no room for something calls `jui_frame_refuse` (`core/frame/refuse.h`) with the kind of loss, its cap and the node. It counts in
`frame.refused`, and unless the node is scrolled out of view, two are told:

- **The person**: the line "Some content is not shown" at the lower edge. The page is laid out again in the same frame, as much shorter as the
  line is high, so it covers nothing. Its words are a polite `status` for a screen reader and no Tab stop. A page that lost only shortcuts, entries of parts inside controls (`jui_limit_parts`), or marks
  of a kind (ink, drag areas, selections, scopes, clips), draws no line: nothing is missing on screen. Nor does one that
  lost only pictures: each keeps its grey box.
- **The agent**: one `VALIDATION_FAILED` error per surface and kind, with the first component: "At most 512 components in a frame; the rest is left out".
  For pictures the number is how many of those in view have room ([images.md](images.md)); the web core tells it.

Signs that no font has are told to the agent only, once per surface, with the first component that has one: "Signs no font has: 3, first U+1F389
U+2501". The number is what the picture of that moment lacks, a cluster (a flag, a family) counted once and a mark missing on its letter too; at
most the first four are named. It waits until the font's three chunks are there. The person sees U+FFFD in each place, for an
emoji a box (#1215, [sdk.md](sdk.md)). On the web the browser draws an emoji, so it is not counted, but for the one too many on a page
([web-driver.md](web-driver.md), Signs in colour). `signs.json` lets a server look before it sends ([web-driver.md](web-driver.md)).

A DataGrid with more than 256 rows and no `action` (#1148) loses nothing and draws no notice line, but it cannot sort or filter: the agent is
told "At most 256 rows without `action` are sorted or filtered", and the grid says it to the person in its own last line
([table.md](catalogs/table.md)).

An action that is larger than the outbox (#1319) is told in the same way, with other words: the person reads "Not sent: too much text", the agent
"At most 16384 bytes in an action; it is not sent". That line goes when the person changes a text or when an action is sent. When the outbox is more
than half full of actions that wait (#1819), the person reads "Not sent: too many steps waiting" and the agent "At most 16384 bytes of waiting
actions; the last is not sent".

A press whose action changed just before it or during it, or whose control became another kind meanwhile, sends nothing and the page shows no line for it
([sdk.md](sdk.md#package-entry)); the agent gets `INVALID_ACTION`. That check does not see:
- a control past the 200 that the kept pictures hold, or one that no kept picture shows: it is held to the data at the press, so only a
  change during the press stops it;
- a `functionCall` action, and a control that writes to the data model and sends nothing, but for a ChoicePicker's option by key.

The same line says "The last step may be lost" when the connection was cut between the act and the agent's answer
([transport.md](transport.md)); if the cut took the page away, it says so on the first page of the new session. The agent gets no error for it.
The Linux window says it too, for a failed `POST` (including one cut before its answer begins), a line thrown away after the clean end of the stream, or a line waiting at a disconnect.
A component of the core that has something to say there calls `jui_frame_say` with one of `JuiSaid` (`core/frame/loss.h`).

The line goes, and the same loss is told again, only when new records came for the page and it fits at its full height. When the line has come a
second time it stays until the surface is created anew or the window changes its size, so a stream does not make a page at the edge blink. The
height does not change while a pointer is down; it waits for the lift, unless the page itself goes. A record that the core refuses for want of room (`jui_apply_full`) also
shows the line, until the surface is created anew: the core no longer has what was in it.

**What it costs.** A page over a limit is already the dearest page there is, and the line adds to it. The frame that finds the loss lays the page
out twice: at full height, then shorter. While the line stands a frame lays it out once. When new records come and the shorter page fits, the full
height is tried too: twice in all if that fits, three times if it does not. After the line has come a second time nothing is tried any more.

### Frame text

The 8 KiB of a frame hold what a frame computes. A text that stands in a component or in the data model as it is drawn takes none of them (#1132).

- **Texts of the page.** The draw points to the text in the component or the data store (`jui_frame_words` finds it), so a page shows as many
  long answers as the stores hold. Applying a record can move the texts in the stores. So a record that comes while a frame is half painted
  ends that frame, and the next one starts from the beginning (`drop_outdated_frame` in `core/src/web.c`).
- **Computed text.** One that no longer fits into the 8 KiB is cut and ends in "…"; texts after it are only "…". Its accessible name stays whole.
- **Out of view.** A text that lies wholly outside the view of a scroll container around it has no bytes. Its record says so
  (`jui_text_unread`), and the frame digest covers the text all the same.
- **Accessible names.** A name that is also drawn shares those bytes. Any other name that comes from a slot of its node is read when the
  mirror sends it (`jui_frame_name`), so it is whole wherever its node is. Between applied records and the next frame the mirror waits, so it
  never reads a name of a newer model than the frame.
- **Names that keep their bytes:** a name whose expression calls an agent function, since reading it again could call it again; a name the
  package builds itself; a name taken from another node. An agent's answer has up to 384 bytes and 16 answers are held at once: 6,144 bytes
  if each is shown once. The same answer shown twice counts twice.
- **Values and descriptions** keep their bytes, in view or not.

What else does not fit is dropped. All of it is counted in `frame.refused`, and the accessible node is marked `shortened`.

A text has as many lines as it needs (#1130): each line is found from the one before, and none is kept. Its height ends at 65,535 pixels, the largest a
frame can name.

### RAM review (2026-12-19)

Before it, 4,316 bytes were left in the core's window (8,471 before the chart point pool). Every cap was checked against its largest use in all scenarios. The caps of the
component table and the frame, at four to eight times their largest use, were halved and keep more than twice it (wasm32 bytes):

| Pool | Cap before → after | Bytes before → after | Largest use |
|---|---|---|---|
| Component rows (`jui_row_cap`) | 1,024 → 512 | 36,864 → 18,432 | 144 |
| Row property bytes (`jui_row_arena_capacity`) | 64 KiB → 32 KiB | 65,536 → 32,768 | 14,160 |
| Frame nodes (`jui_frame_node_cap`, with its hidden bits) | 1,024 → 512 | 65,664 → 32,832 | 238 |
| Draws (`jui_draw_cap`) | 1,024 → 512 | 32,768 → 16,384 | 225 |
| Targets (`jui_target_cap`) | 512 → 256 | 10,240 → 5,120 | 60 |
| Clips (`jui_clip_cap`) | 128 → 64 | 1,024 → 512 | 7 |
| Accessibility mirror (its node index follows the frame nodes) | | 21,016 → 18,968 | 238 |
| **Owned RAM, wasm32** | | **998,180 → 896,228** | |

Kept: the data model (2,048 nodes; a List over a plain array is bounded by it), the frame text (8 KiB, a table's cells), the render instances (811 of 1,024 used by the gallery),
the accessibility entries (one per frame node), the inbox (one whole record, `records_cap_record_bytes`), the replay ring (J8), the font
window (one family whole, below) and the row slots (indexed by the protocol's component slot). The render instance (88 bytes) is the
largest per-item struct left; it belongs to the render lane's `render_instance`.

## CPU fallback (`//core/draw:cpu`, its own budget line)

The scenario runner and a device without a GPU rasterise on the CPU, so they keep the whole atlas in memory. `budgets.json` counts that
build separately (`cpu_fallback_owned_ram_bytes`, over `cpu_fallback_ram_from`): the engine and the text libraries as above, without the
web path, plus:

| Pool | Header | Cap | Bytes |
|---|---|---|---|
| Atlas texels | `core/draw/cpu.h` `jui_draw_cpu_atlas_side` | 512 × 512 × 4 B | 1,048,576 |
| Glyph table of its atlas | `text/atlas/atlas.h` | 256 glyphs | 75,344 |
| Render instances | `jui_draw_cpu_instance_cap` | 1,024 × 88 B | 90,112 |
| Raster strip | `render/raster` (render lane) | | 61,440 |

A 256-texel atlas holds too few glyphs for the gallery (two weights at 1x), so the CPU fallback uses 512. Measured: 1,280,994 bytes;
its budget line is that plus 10 % (1,409,093).

## Frame time and draw batches (#79, `scenario_frames`)

`render/tests/frames.sh` (vulkan job) runs the gallery, the till, 100,000 rows and five state scenarios with `JUI_FRAMES=1`: the
scenario runner writes each golden frame (its batches of `jui_draw_cpu_instance_cap` instances, the CPU atlas and the CPU raster's
pixels) beside the golden, with the CPU raster's time (paint and raster, fastest of five). `platform/linux/vulkan/build.sh frames`
then draws every frame on lavapipe in parts, as the native driver does, times it (fastest of five) and fails when a pixel is more than
three 8-bit steps from the CPU raster. Per scenario the budget line holds the largest of its frames over every theme:
`<scenario>_batches` (exact: one more batch is a regression to look at), `<scenario>_cpu_us` and `<scenario>_lavapipe_us` (three
times the CPU raster's and five times lavapipe's time on the free runner, whose cores lavapipe shares: guards against regressions rather than targets; no real GPU is measured).

A frame is painted about twice, however many batches it has (#1107): the first batch paints it to the end to count its instances, and
each later batch goes on at the item, and inside a text at the line, where the one before ended. Only a single line of more instances
than a batch holds is started again for each of its batches.

The same run times the core's side of each A2UI message and each input (#79): `<scenario>_message_ns` is the largest time over every
theme to apply one message's records (the records of one scenario line; the JSON side is the protocol worker's), and
`<scenario>_input_ns` the largest time from an input's first record to the end of the engine frame that shows it (layout, hit test,
accessibility and the snapshot; painting is in `_cpu_us`). Single runs, so the budgets are five times the free runner's first
measurement: guards, not targets.

## Work for one action (#1270, `work`)

`tools/work/run.sh` (job `web page tests`) counts what the web core does for one message of the agent, one turn of the wheel, one mouse move and
one typed letter, on ten pages: a chat with an answer of 8,000 letters, a talk of 60 texts, a form of 60 fields, one text field with 1,000
letters, a grid that holds 48 of 100,000 rows, a list of 100,000 rows whose agent sends the next ones, the till, a table, a table wider than the page, a long list of heavy cards and a `Row` of 300 texts, one on each line (`tools/work/pages.mjs`). Two more pages, of 60 answers and of 60 labels, are turned as a phone is; an edge of a window that is dragged costs the same in every frame (#1616). On the two long lists it also counts the way back up from
the end, over items nobody has seen yet. It counts instructions, not time. `tools/work/meter.mjs` puts a counter into a copy of the finished `jui.wasm` and of every
package; the shipped files stay as they are. The same modules give the same number every time.

- **Two limits.** A pull request's own run holds each number to main's plus 2 %, at least 0.05 M (main: the commit the run was merged with, from the ledger;
  else the newest record). The merge queue, where several changes come together, holds it only to the ceiling in `budgets.json`:
  min(main's number + 25 %, one frame of 20) on the day it was set (24 December 2026). Two numbers are
  the exception, those of the first picture (below).
- **Before the push,** `.github/factory/counts.sh [COMMIT]` holds the tree to both limits, with the numbers of the commit it began from in the place of main's.
- **Over a frame on purpose:** `work_answers_turn` (22.3), 60 texts of 20 to 750 letters that all get new lines when the phone is turned. Its ceiling
  is its number plus 5 %, 23.4.
- **Texts are measured once** (#1616): `jui_host_text_size` keeps the sizes of the last texts it measured (256 places, 3 KB, `core/host/src/text.c`), found by a hash
  of the text, its font, size, width and length. A frame that measures the same texts as the one before pays for the hash only.
- **Knowingly dearer:** the pull request adds `tools/budget/raises/<issue>` with a line `work_till_move 1.80 why`, the why saying what it buys.
  Up to 5 % over main the author writes it without asking; more than that needs a maintainer's agreement first. It counts up to the
  ceiling. A line that main has caught up with is printed as spent; whoever changes a budget next deletes it.

- **The number** `work_<page>_<action>` is the dearest frame of the action, in millions of instructions, with the records that led to it.
  The first step of an action is not counted, because it may draw letters for the first time.
- **The first picture** is counted by two numbers of their own: `work_club_open`, the frame that opens the page of cards, and
  `work_new_letters`, a frame with 50 letters nobody has drawn yet. They are the two known numbers over a frame, about four and a half frames
  each, nearly all of it making the letters (#1102). That is allowed because it happens once for a letter, not in every frame: the page
  stands still for that moment and then shows the finished text. Their budgets are the number of the day plus 5 %.
- **Everything in motion:** `work_ease_stream` turns 256 CheckBoxes at once, as many as a page may have, and each eases to its new colour (#1501);
  `work_ease_move` is the pointer on the same page. A picture on the way costs what any other picture of the page does.
- **What counts:** every WebAssembly instruction that computes, reads, writes, jumps or calls. Constants, locals and the ends of blocks do
  not. `memory.copy` and `memory.fill`, one instruction for much work, count 17, and one more for every 16 bytes. That fits the time:
  five builds of one core, in Chrome and in WebKit, put one of them at 9 to 31 instructions, 19 on average, bytes included (#1316).
- **Share of a frame.** The budget table shows each number as a part of one 60 Hz frame on a slow phone. We assume 20 million there: such a
  phone does 35 to 55 million native instructions in 16.7 ms, and the count is 54 to 58 % of the native instructions (measured on eight frames).
- **Not counted:** the JavaScript driver, the browser and the GPU.
- **Built for size** (#2093): a function of `core/`, `protocol/`, `platform/native/` or `platform/android/` that runs seldom may carry
  `__attribute__((minsize))`, which makes room in Android's library. Never one that runs in every frame, or for each line or letter of data
  that streams in (a log, an answer): count its instructions before and after. Never in `render/`: gcc builds it too and refuses the
  attribute. This count hardly sees the cost, because most of the web core is built for size already. Measure the stripped library each time:
  the compiler may cut such a function into shared pieces, each with about 50 bytes of unwind tables, so the library can also grow.
  `noinline` beside it keeps the compiler from copying a loop into its callers.
- **When a number is over its limit,** find the cause first. A raise needs its reason in the file; a higher ceiling needs it too, in `budgets.json` ([Budgets](../CONTRIBUTING.md#budgets)).
- **Layouts.** Each layout of the page costs as much as a frame. The rule `layouts_per_frame` ([scenarios.md](scenarios.md)) allows two
  for one frame, in every scenario, and four in a single frame after a jump to items nobody has seen.

## Not yet bounded by a cap here

- A List of 100,000 items (#15) is laid out a window at a time (`jui_list_window`) and its data come a window at a time into an array with a
  declared length ([windowing.md](windowing.md)); a List over a plain array is still bounded by the data model (about 2,000 scalar items).
- Kept state (`jui_item_state_cap`): a value of 0 takes no entry. When all 256 are in use, the oldest whose component and item have no node
  in the frame goes: a row opened long ago and scrolled away is closed when it comes back, or a List in it starts at its top again. When
  all 256 are on the page the new one is refused and counted in `frame.refused`.
- Kept words (`jui_kept_cap`): the first word that a component writes takes a place, reading takes none. When all four are in use, one whose
  component and item have no node in the frame is given away. With four on the page the fifth write is refused, counted in `frame.refused` and told to
  the agent once per surface.
- Snapshots for replay (#26) live in the replay ring, written at surface and action boundaries (no copy of the engine,
  [scenarios.md](scenarios.md)). The data model of a page is one dense entry, a few bytes for each value beside its key and content (#1627). A page
  that reaches several limits at once can still be over 57,344 B; then the session has times without a whole snapshot, and replay needs the ring from the start.
- Replay ring build id (`platform/native/driver/src/record.c`): mixes in the log profile caps, adding `0` for the default caps so
  default recordings remain readable. `jui-replay` is built with the default caps and refuses recordings made with another log
  profile (including `JUI_PROFILE=desktop`) as `another build (the log profile may differ)`.

# Limits of the protocol binary (0.1)

A2UI v1.0 leaves most sizes, counts and depths open. This page lists the cap the protocol (`//protocol`) sets for each, the
A2UI error code a message gets when it crosses the cap, and the error message. Nothing is allocated at run time: every cap is a
compile-time constant in `protocol/protocol.h`, `protocol/json/json.h` or `records/records.tsv`, and the whole protocol state is
one `Protocol` struct.

A refused message is rolled back as a whole: no table changes, one error line goes back with the code below, and the next
message is parsed normally. When it was refused for room (`components`, `propertyBytes`, `componentBytes`, `dataNodes`, `dataBytes`, `messageRecordBytes`) and its surface is on
the screen, the page keeps what it had and says "Some content is not shown" (an `error` record to the render core, [records.md](records.md)),
until the same place in the data model, or the components, come in a size that fits. Only the last such refusal is followed: when two places were
refused, the line goes away with the second, and the agent has an error for each. An agent that gives the refused list up sets its path to `null`;
without that the line stays as long as the page does.

After a refused `createSurface` the messages for that surface are refused too. The first of them is answered with "its createSurface was
refused; what follows for it is dropped", the rest are not, until a `createSurface` for it is taken or refused again. One surface is
remembered, the last one refused: with two refused at once, each message for the first is answered "send createSurface first".

**One place for a number.** What the render core holds is a `cap` in `records/records.tsv`, and the protocol refuses what does not fit there
before the first record goes out (#1145). The core's stores are held to these caps at build time (`core/engine/src/records.c`), and
`core/engine/tests/told_limits_test.c` fills them through the protocol and asks that the core takes every record. No cap is handled by a crash, an assert or by silently dropping data the agent sent.

## The caps

One table, `protocol_limits` in `protocol/src/limits.c`, holds every cap below: its capability name, value, code and message.
`protocol/tests/caps_test.c` walks that table, fills each cap one past its value and checks the code, the path and the message,
so a cap added to the table without a test fails the suite. `pendingAgentCalls` is the one cap no agent message can fill (render
fills it with `agent_call` records); `protocol/tests/agent_test.c` fills it instead. The same table is advertised to the agent (see below).

| Capability name | Cap | Constant | Code | Message | What it bounds |
|---|---|---|---|---|---|
| `messageDepth` | 50 levels | `protocol_depth_cap` | `RECURSION_LIMIT_EXCEEDED` | Global recursion limit exceeded; it is 50 levels | JSON nesting of one message below the envelope, counted as the reference processor counts it |
| `stringBytes` | 8,192 bytes | `json_string_cap` | `VALIDATION_FAILED` | A string holds at most 8192 bytes | one JSON string after unescaping |
| `numberBytes` | 64 bytes | `json_number_cap` | `VALIDATION_FAILED` | A number holds at most 64 bytes | one JSON number literal |
| `identifierBytes` | 255 bytes | `protocol_id_cap` | `VALIDATION_FAILED` | Identifier exceeds the atom caps | a surface id, component id, component type or catalog id |
| `propertyKeyBytes` | 255 bytes | `protocol_id_cap` | `VALIDATION_FAILED` | Property key exceeds the atom caps | a component property name |
| `componentIdBytes` | 73,728 bytes | `protocol_id_arena_bytes` | `VALIDATION_FAILED` | Component id arena cap reached | the component ids alive at once, 8 bytes of overhead each: room for the 512 `components` with ids of up to 136 bytes |
| `surfaces` | 16 | `records_cap_surface` | `VALIDATION_FAILED` | Surface cap reached | surfaces alive at once |
| `catalogs` | 16 | `records_cap_catalog` | `VALIDATION_FAILED` | Catalog cap reached | distinct catalog ids one connection names, the empty one included (a surface without `catalogId`); Basic and the fourteen JUI packages take 15 |
| `components` | 512 | `records_cap_component_row` | `VALIDATION_FAILED` | All surfaces together hold at most 512 components; show repeated items with a template | components alive at once, all surfaces together; an id that `children` names counts before its component comes |
| `componentProperties` | 256 | `protocol_property_cap` | `VALIDATION_FAILED` | Component property cap reached | properties of one component |
| `childReferences` | 8,192 | `protocol_edge_cap` | `VALIDATION_FAILED` | Component edge cap reached | child references (`child`, `children`, ComponentId properties) alive at once |
| `componentDepth` | 50 levels | `protocol_depth_cap` | `RECURSION_LIMIT_EXCEEDED` | Global recursion limit exceeded; it is 50 levels | the component tree below the root, checked before a message is applied |
| `valueOps` | 256 values | `records_program_values` | `VALIDATION_FAILED` | A property value holds at most 256 values, keys, lists and objects at once, 768 steps and 16 KiB of text; the refusal of a list adds how many entries it has and how many fit, and the advice to bind it with @path where the property takes one (#1568) | one compiled property value: what is held at once while it is worked out: a list of 255 numbers, 51 `{label, value}` options; a call frees its arguments when it answers, and a text the parts it joined; a `children` array of ids is not compiled (each id goes straight into the `children` record), so `childReferences`, `components` and `componentIdBytes` bound it instead |
| `valueBytes` | 16,384 bytes | `records_program_pool_bytes` | `VALIDATION_FAILED` | A property value holds at most 256 values, keys, lists and objects at once, 768 steps and 16 KiB of text; the refusal of a list adds how many entries it has and how many fit, and the advice to bind it with @path where the property takes one (#1568) | strings and numbers of one property value, equal ones once |
| `valueSteps` | 768 steps | `records_cap_program_ops` | `VALIDATION_FAILED` | A property value holds at most 256 values, keys, lists and objects at once, 768 steps and 16 KiB of text | the ops of one property value: each constant, path, call, list and object is one, a named argument two; the core works in steps, so a calculation is bounded here and not by `valueOps` |
| `messageRecordBytes` | 212,992 bytes | `protocol_record_outbox_bytes` − `protocol_record_reserve_bytes` | `VALIDATION_FAILED` | One message becomes at most 212992 bytes of records; send less at once, and a long list in parts with juiWindow | the binary records one message turns into |
| `dataNodes` | 2,047 | `records_cap_data_node` | `DATA_ERROR` | The data models hold at most 2047 values and 32768 bytes of keys and strings on all surfaces together; send a long list in parts with juiWindow | data-model objects, lists and scalars alive at once, all surfaces together |
| `dataBytes` | 32,768 bytes | `records_cap_data_bytes` | `DATA_ERROR` | The data models hold at most 2047 values and 32768 bytes of keys and strings on all surfaces together; send a long list in parts with juiWindow | data-model strings and keys alive at once, each rounded up to 4 bytes and with 8 bytes of overhead; numbers take none |
| `dataPathBytes` | 512 bytes | `protocol_data_path_cap` | `DATA_ERROR` | Path exceeds the path cap | the `path` of `updateDataModel` |
| `listIndex` | 4,095 | `protocol_list_index_cap` | `DATA_ERROR` | A list index is at most 4095 | a list index on write |
| `flatPathBytes` | 4,096 bytes | `protocol_flat_path_cap` | `DATA_ERROR` | Data path exceeds the flat path cap | the flattened path of one data-model value, as the records carry it |
| `templateDepth` | 100 levels | `protocol_template_depth_cap` | `VALIDATION_FAILED` | Max recursion depth reached in parse | nested `${...}` and calls in one `formatString` template, compiled by the protocol |
| `windowLength` | 16,777,216 items | `protocol_window_length_cap` | `VALIDATION_FAILED` | juiWindow length exceeds the window cap | the declared length of a `juiWindow` array ([records.md](records.md#jui-extensions)); the render core's `jui_data_length_cap` |
| `pendingAgentCalls` | 32 calls | `protocol_pending_call_cap` | `EXPRESSION_ERROR` | Too many pending agent function calls | `callAgentFunction` requests waiting for an `agentFunctionResponse` ([records.md](records.md#agent-function-calls)); a call past it is refused to render with a `function_result`, not to the agent |
| `propertyBytes` | 81,920 bytes | `records_cap_property_bytes` | `VALIDATION_FAILED` | All surfaces together hold at most 81920 bytes of component properties; show repeated items with a template; this message needs N, free are M | the values of all components alive at once ([below](#who-refuses-what-the-core-holds)) |
| `componentBytes` | 16,384 bytes | `records_cap_component_bytes` | `VALIDATION_FAILED` | One component holds at most 16384 bytes of properties; put a long text in the data model and bind it with @path | the values of one component |

How the caps meet:

- **Component ids.** Each id costs 8 bytes of arena header plus its length, so ids of up to 136 bytes fit for all 512 components.
- **Component properties.** A component takes 12 bytes, and each of its values 16 bytes and its text or path: `"text": "Row number 12"` takes
  29. A call, an action or a list takes 8 bytes more for each name and value in it, and their texts, an equal text of the same value once. A page of
  components with about 160 bytes each is full just before `components` is. A component that is sent again gives its old bytes back.
- **Data model.** The protocol holds the old and the new value until the message is applied, 4,096 nodes and 98,304 bytes in all (there a
  number takes the bytes of its text), and refuses what does not fit there with the same message. A string is written beside the one it
  replaces, so both must fit in `dataBytes` for a moment; a list or an object makes its room free first.
- **Rows.** A table of five columns with texts of ten letters fits in one message up to about 200 rows; [windowing.md](windowing.md) says what
  takes the room and how a longer one is sent.
- **List index.** The reference implementations cap a list index at 10,000; the A2UI v1.0 specification states no bound. Ours is
  `listIndex`, and in practice the node cap, because a sparse write pads with nulls: accepting index 10,000 would take a node pool
  of at least 10,004 nodes, 27 bytes each, about 160 KB more owned RAM for one sparse write, and the render core could not mirror
  such a list either (`jui_data_node_cap` is 2,048). `data_model/test_data_model_rejects_excessive_list_index` is therefore
  counted as not applicable ([conformance/README.md](../conformance/README.md)): it tests the reference SDKs' bound, and its
  refusals past the bound are the ones JUI gives past its own.
  An array with a declared length (`juiWindow`) takes indexes up to its length − 1 instead, from its window's offset on.
- **Messages.** There is no cap on the size of a message as text: the tokenizer streams, its memory is the depth and the
  longest string. The records a message turns into are bounded by `messageRecordBytes`.

### Who refuses what the core holds

The protocol counts what a message will take in the core's stores, and refuses the whole message before its first record goes out (#1145, #1469):

| Store of the core | Who refuses |
|---|---|
| Component rows (`jui_row_cap`), with a handle for each | the protocol, `components` |
| Property bytes (`jui_row_arena_capacity`), with a surface's metadata | the protocol, `propertyBytes` |
| One row's block (`jui_row_block_cap`) | the protocol, `componentBytes` |
| Data nodes, strings and keys | the protocol, `dataNodes` and `dataBytes` |
| Bindings (`jui_bind_entry_cap`) | nobody: what has no entry is found by a scan |
| One value while it is put together (`jui_payload_bytes`) | a single text fits (`stringBytes`). The core alone refuses an `@accessibility` whose texts are together longer than about 8,000 bytes, and more than about 2,040 names in one `children` |
| Logs (`jui_log_cap`) | the core alone ([log-view.md](log-view.md)) |

`propertyBytes` counts a text shorter than 8 bytes as 8, because the core keeps some words of the basic catalog as a number. That makes the count
at most 1.6 % larger than the store on the pages of the gallery, the club and the factory. Holes in the store do not matter: the core moves its
blocks together before it says that it is full. The core takes the components one after the other, so a message in which one component grows
before another shrinks needs the room of both.

## Fixed sizes that refuse nothing

| Size | Constant | What happens at the edge |
|---|---|---|
| 1,024 entries (an insert probes at most 1,023 slots, 6,224 bytes) | `jui_bind_entry_cap` | open-addressed linear-probing table with backward-shift deletion; an overflowing row is removed from the table, marked unindexed (`overflows` incremented), and `jui_tables_mark` falls back to scanning all rows (`fallbacks` incremented) until every unindexed row is deleted or re-indexed |
| 256 bytes | `protocol_error_path_cap` | the path in an error line is cut there; the error itself is unchanged |
| 4,096 bytes | `protocol_error_line_bytes` | room kept for one error line: the next message waits until the JSON outbox has it, but in the answer to an action ([transport.md](transport.md), Backpressure) |
| 49,152 bytes | `protocol_json_outbox_bytes` | room for the largest action of the core (16 KiB) with every letter written as two, a line end for example (#1319). JSON going back to the agent waits until the host drains it (backpressure); a line that does not fit an empty outbox (an action or a `callAgentFunction` with a large renderer data model attached, [records.md](records.md#renderer-data-model-on-renderer-to-agent-messages)) is refused |
| 16,384 bytes | `protocol_record_reserve_bytes` | records waiting for render: above this, parsing pauses until render drains them |
| 256 each | `records_cap_type`, `records_cap_key`, `records_cap_function` | the slots a record can carry for one catalog's component types, properties of a type and functions; the basic catalog uses 18, 7 and 14 |

Transport framing (`platform/linux/transport`) does not exist yet; its caps (frame size, connection count) will be added here
with it.

## Advertising the caps

`protocol_capabilities(config, out, capacity)` writes the renderer capabilities as one JSON line: the `a2uiRendererCapabilities`
object of `specification/v1_0/json/renderer_capabilities.json`, with the catalog ids of the configuration and the caps above.

```json
{"1.0":{"supportedCatalogIds":["https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"]},
 "org_simplesoftware_jui_limits":{"messageDepth":50,"stringBytes":8192,"numberBytes":64, ...},
 "org_simplesoftware_jui_window":{},
 "org_simplesoftware_jui_basic":{"Text":["juiVerbatim","juiTone","juiStrong"],"TextField":["readOnly","maxLength","disabled"],"Button":["juiShortcut","juiBusy","juiBusyOnPress","juiTone"],"Icon":["juiTone"],"Column":["juiRows"],"List":["juiSelection","juiSelectionMode","juiRows"],"CheckBox":["disabled"],"ChoicePicker":["disabled"],"Slider":["disabled"],"DateTimeInput":["disabled"]}}
```

The caps go under the key `org_simplesoftware_jui_limits` (`protocol_limits_key`). A2UI v1.0 asks third-party extensions to
use a UAX #31 identifier prefixed with the owner's reversed domain, joined with underscores, and reserves `a2ui_`. The `"1.0"`
object is closed (`additionalProperties: false`), and the capabilities object has no `metadata.extensions` container, so the
key is a sibling of `"1.0"` at the root, which the schema leaves open. An agent that does not know the key ignores it. Each
member is a capability name of the table above with its value as a JSON number. The other JUI extensions follow the same rule
([records.md](records.md#jui-extensions)): `org_simplesoftware_jui_window` (`{}`, no parameters) says the protocol takes `juiWindow`;
`org_simplesoftware_jui_basic`, written only when the configuration holds the protocol's basic table, names each Basic
component's JUI extension properties, the text `protocol_catalog_basic_extensions` that `tools/catalog/gen.sh` writes from
`tools/catalog/basic_extensions.json`.

## RAM

`sizeof(Protocol)` is 892,032 bytes on x86-64 and 891,904 bytes on wasm32, 8,580 of them the pending agent-call table, 8,240 the property bytes of each component and surface, 524 the place that was
refused for room, and 4,376 on x86-64 (4,304 on wasm32) the 16 catalog slots, a 256-byte name each. The protocol's wasm module
(`protocol_wasm32` in `budgets.json`) also owns the glue's inbox and outbox buffers and the catalog tables; the budget job of CI prints the
sum against the 1 MiB owned-RAM budget of J19 (`docs/plan.md`). The largest parts of the struct are the data model
(204 KiB, 32 KiB of it the window offset and declared length of every node), the component slots with their id arena
(184 KiB) and the record outbox (224 KiB).

## Not enforced yet

| Spec limit | Why not yet |
|---|---|
| Expression depth 100 | The protocol compiles values to programs; evaluation and its depth are core's. A `formatString` template nests at most 100 levels (`templateDepth`), as in the reference parsers. |
