# Limits of the render binary (0.1)

Every pool the render core owns, its cap and its size on x86-64 and wasm32 (the two agree to a few bytes). All memory is static: nothing
is allocated at run time, and a pool that is full refuses the next item (the record is refused, the frame counts it in `refused`) instead
of growing. The budget is J19: at most 1 MiB of owned RAM for the render binary (core plus package windows), measured by
`tools/budget/measure.sh` over the libraries `budgets.json` lists. The protocol binary has its own budget and its own limits
(`docs/limits-draft.md`).

"Largest use" is the most any 0.1 scenario needs at any check (`scenarios/`, the gallery and the till of the demo agent included), so each
cap shows its headroom. The caps are compile-time constants in the headers named.

## Engine (`JuiEngine`, 469,368 bytes on x86-64, 467,000 on wasm32)

| Pool | Header | Cap | Bytes | Largest use |
|---|---|---|---|---|
| Component rows | `core/tables/tables.h` `jui_row_cap` | 1,024 rows | 36,864 (nine 4-byte columns) | 144 (gallery) |
| Row slots by component number | `records_cap_component` | 4,096 | 16,384 | |
| Row property bytes | `jui_row_arena_capacity` | 64 KiB | 65,536 | 13,800 |
| One row's block while it is rebuilt | `jui_row_block_cap` | 16 KiB | 16,384 | |
| Data-model nodes | `core/data/data.h` `jui_data_node_cap` | 2,048 | 81,920 (six 4-byte columns, a 16-byte number) | 402 (gallery's 100 items) |
| Data-model handles | `jui_data_handle_cap` | 4,096 | 16,384 | |
| Data-model strings and keys | `jui_data_arena_capacity` | 32 KiB | 32,768 | 5,616 |
| Expression stack | `core/expr/expr.h` `jui_expr_stack_cap` | 32 values | 1,792 | |
| Expression members (lists and objects being built) | `jui_expr_member_cap` | 256 values | 14,336 | |
| Expression scratch text | `jui_expr_scratch_bytes` | 4 KiB | 4,096 | |
| Data walk of a constant | `jui_expr_walk_cap` | 2,048 | 8,192 | |
| Program writer (constants back to programs) | `records_cap_program_ops` | 256 ops | 21,516 | |
| Frame nodes (layout tree) | `core/frame/frame.h` `jui_frame_node_cap` | 1,024 | 65,536 (16 columns) | 238 |
| Draws | `jui_draw_cap` | 1,024 | 32,768 | 225 |
| Frame text (labels, formatted values) | `jui_frame_text_bytes` | 8 KiB | 8,192 | 1,427 |
| Targets (hit test) | `jui_target_cap` | 512 | 10,240 | 60 |
| Clips | `jui_clip_cap` | 128 | 1,024 | 7 |
| Accessibility entries | `jui_a11y_cap` | 512 | 14,336 | 238 |
| Ink (text style of a subtree) | `jui_ink_cap` | 64 | 512 | |
| List window (items laid out per List) | `jui_list_window` | 48 items | | |
| Outbox (action records until the driver takes them) | `jui_outbox_bytes` | 16 KiB | 16,384 | |
| One action's payload | `jui_payload_bytes` | 8 KiB | 8,192 | |
| Local edit text, edit buffer | `jui_local_bytes`, `jui_edit_bytes` | 2 KiB, 1 KiB | 3,072 | |
| Catalog names | `jui_catalog_name_bytes` × `records_cap_catalog` | 8 × 256 B | 2,048 | |
| Visible ranges last reported (`jui.visibleRange`, [windowing.md](windowing.md)) | `jui_window_cap` | 8 Lists | 96 | 1 |
| Display digest per action in the outbox (#16, until the action record carries it) | `jui_action_digest_cap` | 64 actions | 512 | 1 |
| Scroll containers per frame (#129, extent and offset for wheel, drag, keys and `paint_scrollbar`) | `jui_scroll_cap` | 32 containers | 772 | 3 |
| Hidden subtrees this frame (`sdk_hide`), a bit per frame node | `jui_frame_hidden_bits` | 1,024 nodes | 128 | |
| Option text and item path of one `sdk_list_toggle` (static in `core/frame`) | `option_text_cap`, `path_cap` | 128 B, 160 B | 292 | |
| Drag and inertia state (one pointer) and the frame clock | `JuiDrag` | 1 | 56 | 1 |
| Length of an array with a declared length | `core/data/data.h` `jui_data_length_cap` | 16,777,216 items | | 100,000 |

## Web path (`//core:core`)

| Pool | Header | Cap | Bytes |
|---|---|---|---|
| Inbox (whole records from the driver) | `core/core.h` `jui_core_inbox_bytes` | `records_cap_record_bytes` | 65,536 |
| Replay ring and its snapshots (#26) | `core/replay/replay.h` `jui_replay_ring_bytes` | 64 KiB | 65,736 |
| Accessibility mirror (#45) | `core/a11y/a11y.h` | 512 nodes, 4 KiB update | 21,016 |
| Render instances | `jui_core_instance_cap` | 1,024 × 88 B | 90,112 |
| Glyph table and MSDF scratch of the atlas | `text/atlas/atlas.h` (render lane) | 256 glyphs | 75,264 |
| Atlas upload slab (tiles until the driver takes them) | `jui_core_upload_bytes` | 16 KiB | 16,384 |
| Font window (J17, docs/web-driver.md) | `jui_core_font_window_bytes` | 160 KiB | 163,840 |
| Host command buffer | `platform/web/host` (web lane) | | 5,124 |

The atlas texels live in the GPU texture on Vulkan and WebGPU (512 × 512 `rgba8unorm`), not in owned RAM.

Measured totals (`tools/budget/measure.sh`): x86_64 973,947 and wasm32 989,849 bytes of owned RAM against 1,048,576. The wasm module
fits 16 pages of linear memory (1 MiB) with a 32 KiB stack.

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

## Not yet bounded by a cap here

- A List of 100,000 items (#15) is laid out a window at a time (`jui_list_window`) and its data come a window at a time into an array with a
  declared length ([windowing.md](windowing.md)); a List over a plain array is still bounded by the data model (about 2,000 scalar items).
- Snapshots for replay (#26) live in the replay ring, written as records at surface and action boundaries (no copy of the engine,
  [scenarios.md](scenarios.md)); a data model too large for the ring leaves the session without a whole snapshot, and replay then
  needs the ring from the start.
