# Simple UI in WGSL (prototype, December 2026)

*Imported into JUI from Simple's UI exploration; see [../README.md](../README.md) for what carries over.*

A small UI component library written only in WGSL (compute, vertex and fragment shaders), plus a Rust test host
that runs it on the software Vulkan driver (lavapipe) and checks every logic-visible result byte for byte against
a plain integer CPU reference.

The UI is a pure function of a **node table** that the host fills from Simple state. Pointer and key input is a
second pure function: **input events in, UI events out, same order**. Nothing in the library allocates, nothing
grows, every loop is bounded by a constant, and every capacity has a defined overflow behaviour.

**Status (2026-12-06, lavapipe / llvmpipe LLVM 22.1.2):** `./run.sh` passes from a clean shell in about 11 s
of test time. Every logic-visible output (rects, clips, status, primitives, tile lists, check masks, hit results)
is byte-equal to the CPU reference on the demo, the defect scene, 3 pathological trees, 201 viewport widths and
1,000 random scenes, with 0 mismatches.

## Files

| File | Lines | What it is |
|---|---|---|
| `common.wgsl` | 493 (22 of them the generated contrast table) | capacities, tokens, palette, structs, integer geometry shared by every pass |
| `layout.wgsl` | 256 | compute: validation + top-down grid layout + clip rects |
| `emit.wgsl` | 226 | compute: 12 components → at most 4 primitives each, fixed slots |
| `bin.wgsl` | 73 | compute: 16×16 tile lists, overflow flags, summary |
| `raster.wgsl` | 164 | vertex + fragment: SDF boxes, borders, icons, text, overflow hatch |
| `hit.wgsl` | 149 | compute: input events → UI events (parallel targets, ordered fold) |
| `check.wgsl` | 141 | compute: per-node invariant bitmask + counts |
| `font.wgsl` | 250 (generated) | DejaVu Sans Mono ASCII 32–126 coverage atlas as a `const` array |
| **library total** | **1,752** (1,252 hand-written) | |
| `host/src/` | 2,886 (Rust) | `gpu.rs` wgpu driver, `reference.rs` CPU twin, `scene.rs` scenes + fuzz, `contract.rs`, `main.rs` tests |
| `tools/` | 157 | `gen_font.c` (stb_truetype), `gen_contrast.sh`, `spv_caps.sh` (shell and awk / vendored) |
| `run.sh` | 71 | validate, emit SPIR-V, build, test |

Everything under `host/`, `tools/` and `run.sh` is test scaffolding, not the library.

## Pass order

One frame is six passes, in this order. Each pass reads only what earlier passes wrote.

| # | Pass | Entry points | Invocations | Writes |
|---|---|---|---|---|
| 1 | `layout.wgsl` | `layout_nodes` | one per node | `rects`, `clips`, `node_status` |
| 2 | `emit.wgsl` | `emit_prims` | one per node | `prims` (fixed slots) |
| 3 | `bin.wgsl` | `bin_tiles`, then `summarise_bins` | one per 16×16 tile, then 1 | `tile_counts`, `tile_overflow`, `tile_entries`, `bin_summary` |
| 4 | `check.wgsl` | `check_nodes`, then `summarise_checks` | one per node, then 1 | `check_masks`, `check_counts` |
| 5 | `hit.wgsl` | `find_targets`, then `fold_events` | one per input event, then 1 | `hit_targets`, `ui_events`, `hit_state` |
| 6 | `raster.wgsl` | `fullscreen_vertex` + `shade_pixel` | 3 vertices, one fragment per pixel | the colour target |

Passes 4 and 5 do not depend on 2 and 3, so a host that only needs logic (a headless gate, a hit test for a
replayed input batch) runs 1, 4 and 5 and skips drawing entirely.

There are no atomics, no workgroup barriers and no inter-invocation communication anywhere. The three
`summarise_*`/`fold_events` entry points are single invocations that loop over a bounded array, which is what
makes their totals and their order deterministic.

## Buffer contract

All bindings are `@group(0)`. Binding numbers are global: the same number means the same buffer in every pass.
Every buffer is created once at startup at its capacity; the host never resizes anything. Structs use only
32-bit scalars and `vec4<i32>`, so the WGSL layout and the host's `#[repr(C)]` layout are identical (no padding
except where shown).

| Binding | Name | Type | Size at capacity | Written by | Read by |
|---|---|---|---|---|---|
| 0 | `frame` | uniform `Frame` (8 × u32) | 32 B | host | all |
| 1 | `nodes` | `array<Node>` (21 × u32 = 84 B) | 4096 × 84 = 344,064 B | host | layout, emit, check, hit |
| 2 | `track_lists` | `array<TrackList>` (32 × u32) | 256 × 128 = 32,768 B | host | layout |
| 3 | `rects` | `array<vec4<i32>>` (x0, y0, x1, y1) | 65,536 B | layout | emit, check, hit |
| 4 | `clips` | `array<vec4<i32>>` | 65,536 B | layout | emit, hit |
| 5 | `node_status` | `array<u32>` (`NODE_*` bits) | 16,384 B | layout | emit, check, hit |
| 6 | `prims` | `array<Prim>` (64 B) | 16,384 × 64 = 1,048,576 B | emit | bin, raster |
| 7 | `tile_counts` | `array<u32>` | 10,240 × 4 = 40,960 B | bin | raster |
| 8 | `tile_overflow` | `array<u32>` (0/1) | 40,960 B | bin | raster |
| 9 | `tile_entries` | `array<u32>` (prim index or `NO_PRIM`) | 10,240 × 48 × 4 = 1,966,080 B | bin | raster |
| 10 | `bin_summary` | `BinSummary` (4 × u32) | 16 B | bin | host |
| 11 | `text_words` | `array<u32>` (bytes, little-endian) | 16,384 × 4 = 65,536 B | host | raster |
| 12 | `check_masks` | `array<u32>` (`CHECK_*` bits) | 16,384 B | check | host |
| 13 | `check_counts` | `array<u32, 9>` (per bit, then nodes failing anything) | 36 B | check | host |
| 14 | `inputs` | `array<InputEvent>` (kind, x, y, key) | 256 × 16 = 4,096 B | host | hit |
| 15 | `hit_targets` | `array<u32>` | 1,024 B | hit | hit |
| 16 | `ui_events` | `array<UiEvent>` (kind, node, value, input_index) | 4,096 B | hit | host |
| 17 | `hit_state` | `HitState` (captured, hovered, focused, processed) | 16 B | host (in), hit (out) | host |

Total device memory at capacity: about 3.8 MB of buffers plus one 2048×1280 RGBA8 target (10.5 MB).

`Frame`: `viewport_width, viewport_height, node_count, text_bytes, input_count` and three reserved words. Every
pass clamps these to the capacities, so a hostile frame cannot index out of bounds.

`Node` (one row per UI element, all u32): `parent, kind, state, value, column, row, column_span, row_span,
grid_columns, grid_rows, gap, padding, column_tracks, row_tracks, text_start, text_length, fill_colour,
border_colour, text_colour, text_size, radius`.

- `kind` is one of 12 components: surface, label, button, toggle, checkbox, slider, progress, text field,
  list row, divider, badge, icon.
- `state` bits: hover, pressed, focused, disabled, checked, selected.
- `value`: slider/progress 0..1000, caret index for text fields, icon id for icons.
- `gap` and `padding` are spacing-token indices; `text_size` and `radius` are token indices; colours are palette
  indices or `COLOUR_NONE`. There are no pixel sizes or RGB values in a node.
- `column_tracks`/`row_tracks` index `track_lists`, or `NO_TRACK_LIST` for "every track 1fr". A track entry is
  `fixed units` (× 4 px) or `TRACK_FR_FLAG | weight`.

`Prim` (64 B): `bounds: vec4<i32>, clip: vec4<i32>, kind, colour, radius, stroke, text_start, text_length,
text_scale, icon`. Kinds: none, rounded box, border, text run, icon (check, chevron, cross, plus, dot).

### Capacities (all in `common.wgsl`)

| Name | Value | When it is hit |
|---|---|---|
| `MAX_NODES` | 4096 | `node_count` is clamped; the host must not submit more (the test host asserts) |
| `PRIMS_PER_NODE` | 4 | a component never emits more; every component is written to fit |
| `MAX_DEPTH` | 16 | a node at depth ≥ 16 is `NODE_TOO_DEEP`, and so is everything below it |
| `MAX_GRID_TRACKS` | 32 | a grid with more columns or rows is `NODE_BAD_GRID` |
| `MAX_TRACK_LISTS` | 256 | a node naming a list ≥ 256 is `NODE_BAD_GRID` |
| `MAX_FIXED_TRACK_UNITS`, `MAX_FR_WEIGHT` | 1024, 255 | larger (or fr weight 0) is `NODE_BAD_GRID` |
| `MAX_VIEWPORT_WIDTH/HEIGHT` | 2048 × 1280 | the viewport is clamped |
| `TILE_LIST_CAP` | 48 | the tile keeps the first 48 prims in paint order, sets its overflow flag, the fragment shader hatches it magenta, `bin_summary.overflowed_tiles` counts it |
| `MAX_TEXT_BYTES` | 65536 | a text range outside the text buffer is `NODE_BAD_TEXT` |
| `MAX_INPUT_EVENTS` | 256 | `input_count` is clamped; the host sends longer streams in batches (the fold state carries over, see below) |

An invalid node (any `NODE_*` bit) gets an empty rect and clip, emits no primitives, is never a hit target, and
reports `CHECK_INVALID`. Its siblings and the rest of the tree are unaffected.

## How layout avoids cycles

- **Topological order is the invariant.** A node's `parent` must be smaller than its own index (root 0 is its
  own root). Any cycle in a parent graph must contain an edge that points forward or to itself, so checking
  `parent < index` on every step of the walk rejects every cycle without detecting it as such.
- **One invocation per node walks its own ancestor chain**, at most `MAX_DEPTH` steps. A forward edge stops the
  walk (`NODE_BAD_ORDER` on the node with the edge, `NODE_INVALID_ANCESTOR` below it); running out of steps is
  `NODE_TOO_DEEP`. The walk cannot hang: it is a counted loop.
- **Strictly top-down.** The invocation then walks back down from the root, computing each rect only from the
  parent's rect, the parent's grid spec and the child's slot. A child can never influence its parent's size, so
  there is no fixed-point iteration and no measure pass. Content that does not fit is clipped (text) or reported
  (`CHECK_OUTSIDE_PARENT`, `CHECK_TEXT_OVERFLOW`); it never moves anything.
- **Integer track sizing.** Fixed tracks take `units × 4 px`. The remaining space is split over fr tracks by
  `floor(space × weight / total)`, and the leftover pixels go one each to the leftmost fr tracks. Spans include
  the gaps they cross. The clip is the intersection of the node's rect with every ancestor's rect.
- Each node redoes its ancestors' work (O(depth × tracks) per node). That is the price of zero inter-invocation
  dependency; at depth 16 and 32 tracks it is still a few thousand integer operations per node.

## What is bit-exact and what is not

Bit-exact on every conforming WebGPU/Vulkan implementation, because they are pure integer functions of the
inputs with no float, no atomics and no order dependence:

- layout rects, clips and status; every primitive's geometry, colour and text reference;
- tile lists, their order, counts, overflow flags and the bin summary;
- check bitmasks and counts (the WCAG contrast decision comes from a precomputed integer table);
- hit targets, UI events and the fold state.

The host proves this on lavapipe for the demo, the defect scene, three pathological trees, 201 widths and the
fuzz scenes by comparing the raw bytes with an independent CPU implementation of the same rules
(`host/src/reference.rs`).

Not bit-exact across implementations: the **pixels**. Coverage uses `f32` SDFs, `length`, division and bilinear
glyph sampling; WGSL allows 2.5 ULP on division and leaves some built-ins implementation-defined. The host only
checks that the raster is deterministic run to run on one device and that overflow hatching appears exactly in
overflowed tiles. Pixel reftests need one pinned rasteriser (this one on lavapipe, or a CPU twin) as the golden.

## Overflow behaviours

| Situation | Behaviour |
|---|---|
| parent ≥ index (self-parent, cycle, forward edge) | `NODE_BAD_ORDER`; subtree `NODE_INVALID_ANCESTOR`; nothing drawn; no hang |
| depth ≥ `MAX_DEPTH` | `NODE_TOO_DEEP` for that node and below |
| slot outside the parent grid, span 0 | `NODE_BAD_SLOT` (+ subtree) |
| bad grid, track list or spacing token | `NODE_BAD_GRID` (+ subtree) |
| unknown kind | `NODE_BAD_KIND` (+ subtree) |
| text range outside the text buffer | `NODE_BAD_TEXT` (+ subtree) |
| text wider or taller than its text area | clipped to the area; `CHECK_TEXT_OVERFLOW` |
| fixed tracks wider than the parent | children extend past it, clipped by the clip rect; `CHECK_OUTSIDE_PARENT` |
| fixed tracks leave no room | fr tracks get 0 px; `CHECK_EMPTY` |
| > 48 prims touch one tile | first 48 kept in paint order, tile flag + global count, magenta hatch on the tile |
| colour index outside the palette | drawn in diagnostic magenta; `CHECK_TOKEN` |
| icon id outside the set | solid diagnostic square; `CHECK_TOKEN` |
| non-printable byte in text | drawn as `?` |
| > `MAX_INPUT_EVENTS` | clamped per batch; the host splits and carries `hit_state` |
| fold state names a node ≥ `node_count` | treated as no node (the scene changed under it) |

## Driving it from a Simple host

The library is a pure module in Simple's sense; the GPU is a worker.

1. **Selectors build the node table.** The UI subsystem has a selector that folds the order, catalog and session
   events into a node table plus a text buffer. Nodes are appended in tree order, so `parent < index` holds by
   construction; the validator only catches bugs.
2. **A GPU driver** takes one request event, "render frame N" (node table, text, frame, viewport), runs the six
   passes, and answers with result events: `layout_done` (rects, status), `check_report` (masks, counts) and,
   if presenting, the frame. On replay the driver does not run: the stored results are used, and because layout,
   check and hit are bit-exact, re-running them on any GPU (or the CPU reference) gives the same bytes.
3. **Input** arrives from the window driver as pointer/key events. The host batches them (≤ 256) together with the
   current `hit_state` and the node table they were aimed at; the hit pass returns one UI event per input:
   `hover(node)`, `press(node)`, `activate(node, value)` (toggle/checkbox new state, slider value),
   `drag_value(node, value)`, `focus(node, caret)`, `key(node, code)`, `cancel(node)`, or `none`. Each UI event
   carries its input index, which is its `cause`.
4. **`hit_state` is itself a selector.** It is a fold over the UI's own output events (captured, hovered and
   focused node). The test host proves that folding a stream in two batches, carrying the state, gives the same
   events and final state as one batch.
5. **Application modules** subscribe to UI events, not to pixels: `activate(product button 7)` becomes
   `item_added`, `drag_value(tip slider, 500)` becomes `tip_set`, which changes state, which changes the node
   table on the next frame.
6. **The check pass is the gate.** Its output is a few integers per node; an agent or CI reads the grouped report
   (see the defect run below) instead of a screenshot.

## Vulkan SC notes

- Nine fixed pipelines (eight compute entry points, one render pipeline with one vertex and one fragment entry
  point), created once at startup; no pipeline is created per frame or per scene. The test host creates a second
  device once, only to prove replay on a fresh context.
- Every buffer and the one render target are allocated once at their capacity; resource counts never depend on
  the scene. The render target is 2048×1280; smaller viewports use viewport + scissor.
- `run.sh` writes one SPIR-V module per entry point to `out/spv/` with naga 31 (`--spirv-version 1.0`,
  `--index-bounds-check-policy Restrict`). Every module needs only the `Shader` capability and the
  `SPV_KHR_storage_buffer_storage_class` extension (no Int64, Float64, Int16/8, atomics, image or subgroup
  capabilities); modules are 22–55 KB each (`tools/spv_caps.sh` lists them on every run).
- No atomics, no subgroup operations, no workgroup memory, no barriers, no images or samplers (the font is a
  `const` array, the target is a plain colour attachment), no push constants, no dynamic offsets.

## How to run

```sh
./run.sh                    # naga validation, SPIR-V, build, all tests (exit code 0 = pass)
FUZZ_SCENES=1000 ./run.sh   # longer fuzz
REGENERATE_FONT=1 ./run.sh  # rebuild font.wgsl from DejaVuSansMono.ttf and the contrast table
```

`run.sh` sets `VK_ICD_FILENAMES` to lavapipe (`/usr/share/vulkan/icd.d/lvp_icd*.json`; Ubuntu 24.04 names it
`lvp_icd.x86_64.json`). The host refuses to start unless that variable names a lavapipe ICD in that directory, and
then refuses any adapter whose name does not contain `llvmpipe`. It never touches a hardware GPU. naga, Cargo's home
and its target go to `$PROTOTYPE_CACHE` (default `.cache/` here, ignored by git); builds use `-j $JOBS` (default 8).

Outputs: `out/frame.png` (demo), `out/frame_defects.png` (injected defects, with hatched overflow tiles),
`out/wgsl/` (the exact concatenations validated and loaded), `out/spv/`. `images/` keeps a copy of both frames as
they came out on 2026-12-06.

## Font

`font.wgsl` is generated by `tools/gen_font.c` (stb_truetype, vendored in `tools/vendor/`) from
`/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf`: ASCII 32–126, 9×18 px cells, 4-bit coverage, 1,924 u32
words. Text size tokens are integer scales 1, 2, 3 of that cell (bilinear upsampling), so text measurement is
`chars × 9 × scale`, an integer. Licence: Bitstream Vera licence with DejaVu changes in the public domain,
recorded in `FONT_LICENSE.txt`.

## Measured results

lavapipe (llvmpipe, 256-bit LLVM 22.1.2) on a 32-thread desktop that was heavily loaded by other jobs during the run
(load average above 100), so absolute times are pessimistic. Device + 9 pipelines: 2.0 s, once.

Demo screen, 1280×800, 98 nodes, 197 primitives in 392 slots, 4,000 tiles, 15,711 tile entries, longest tile
list 7. Median of 7 runs with every pass submitted and waited for separately (so each includes a submit/fence
round trip of roughly 0.1–0.2 ms):

| Pass | Time |
|---|---|
| upload (node table, text, tracks, inputs) | 0.13 ms |
| layout | 0.43 ms |
| emit | 0.25 ms |
| bin + summary | 1.93 ms |
| check + summary | 0.41 ms |
| hit (33 inputs: targets + fold) | 0.22 ms |
| raster 1280×800 | 38 ms |
| readback of all logic buffers | 1.9 ms |
| whole frame in one submission, incl. image readback | 49 ms |

| Test | Result |
|---|---|
| contract | 91 host constants equal to `common.wgsl`; contrast table exact over 400 pairs; font cell = advance × line |
| demo | GPU = CPU; zero check failures; all 98 nodes valid; 33 scripted inputs give the expected 33 UI event kinds |
| raster determinism | two renders of the demo are byte-identical |
| defects (184 nodes) | 13 invalid (self-parent, 2-cycle + child, slot outside grid, 8 nodes of a 20-deep chain past depth 16); 60 overflowed tiles, all 60 hatched; clean frame has 0 diagnostic pixels; report below |
| every edge forward, 4,096 nodes | only the root valid, no hang, 13.8 ms frame, GPU = CPU |
| 4,096-node chain | exactly 16 valid (depth cap), 11.8 ms frame, GPU = CPU |
| 4,096 flat nodes at 2048×1280 | all valid, 0 overflow, 39.5 ms (no raster), GPU = CPU |
| replay | 33 inputs → 528 bytes of UI events, identical across 2 runs, a rebuilt scene on a fresh device, the CPU reference, and a two-batch fold carrying `hit_state` |
| width sweep 320..1920 step 8 | 201 widths, 0 mismatches, 6.8 ms per width including CPU reference and readback; the demo is clean at 87 widths, from 1232 px up |
| fuzz | 1,000 seeded scenes (100 also rasterised), 140,453 nodes (45,125 invalid), 29,554 overflowed tiles, 47,435 inputs → 9,628 non-empty UI events, 0 mismatches, 4.6 s |

The defect scene's check report, as an agent would read it:

```
invalid           13 nodes, e.g. #159 badge, #160 surface, #161 surface, #162 label, #175 surface
outside-parent     1 nodes, e.g. #88 label
text-overflow      3 nodes, e.g. #18 button, #36 button, #87 label
tap-target         1 nodes, e.g. #11 button
sibling-overlap   66 nodes, e.g. #30 button, #48 button, #68 surface, #71 surface, #98 label
token              1 nodes, e.g. #36 button
contrast           1 nodes, e.g. #19 badge
empty              1 nodes, e.g. #87 label
```

(66 overlaps: the 60 stacked badges that cause the tile overflow and the product button they cover, the "Promo"
label and the two cards it spans, and the first node of the deep chain plus the button whose slot it shares.)

## Known limits

- **ASCII only, monospace only, no shaping, no kerning, no bidi, no wrapping.** One text run per node, one line.
- **Upscaled glyphs are soft.** Sizes 2 and 3 are bilinear samples of the 9×18 atlas, not re-rasterised outlines.
- **Binning is O(tiles × prims).** Every tile scans every primitive. Fine for a few thousand prims at
  1280×800 on a real GPU; on lavapipe it dominates a full-capacity frame. A coarse pre-bin (per 128×128 block)
  or a prefix-sum compaction would fix it, at the cost of an extra pass.
- **Layout is a grid, not flex.** Sizes come only from parents; there is no intrinsic sizing ("as wide as the
  text"). This is the design choice that rules out cycles and measure passes; it means labels must be given
  room, and the check pass tells you when they were not.
- **Sibling overlap is O(siblings²)** per parent.
- **Every node re-walks its ancestors**, O(depth) per node instead of O(1); bounded at 16.
- **48 prims per tile** is a fixed cap: dense overlapping content is a designed failure (hatched), not a
  degradation.
- **No scrolling, no clipping masks other than rectangles, no images, no gradients, no shadows, no animation
  clock.** A scroll offset per node would fit the model (it is just another top-down input).
- **No accessibility tree.** The node table has what one needs (kind, text, state, rect) but nothing exports it.
- **Keyboard focus traversal** (tab order) is not implemented; keys go to the focused node only.
- **Contrast check uses the nearest filled ancestor**, not the actual composited pixels.
