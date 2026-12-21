# Frame Pipeline Cost at 512, 2,048 and 8,192 Nodes

Measured numbers for one frame as the node count grows, so cap changes for a desktop build are decided on data.

## Command

```sh
bash tools/frame_cost/measure.sh
```

`tools/frame_cost/measure.sh` compiles `core/frame`, `core/engine` and their source dependencies directly with the gate's pinned `clang-19` and sysroot from `toolchains//:llvm` and `toolchains//:sysroot`. It writes the generated font chunk sources, objects and binaries into a temporary directory under `$TMPDIR` and removes it on exit; no measurement rule is in the Buck graph, and `tools/frame_cost/BUCK` keeps only the default-build `frame_cost_test`. `tools/frame_cost/frame_lib.bzl` does not exist, and no `core/*/BUCK` file differs from main except `core/frame/BUCK`, which adds `caps.h` to the `frame` library's `headers` list; no flag, define, dependency or target changed.

The compile flags are read from `gate/rules/c.bzl` (read only) and are the product's release flags and warnings:

```text
-O2 -ftrivial-auto-var-init=zero -fstrict-flex-arrays=3
-std=c17 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wshadow
-Wcast-qual -Wcast-align -Wcast-function-type -Wvla -Wexpansion-to-defined
-Wframe-larger-than=512 -Wformat=2 -Wnull-dereference -Wimplicit-fallthrough
-D__builtin_alloca(...)=__builtin_alloca(c_rigor_gate_bans___builtin_alloca)
-D__builtin_alloca_uninitialized(...)=__builtin_alloca_uninitialized(c_rigor_gate_bans___builtin_alloca_uninitialized)
-D__builtin_alloca_with_align(...)=__builtin_alloca_with_align(c_rigor_gate_bans___builtin_alloca_with_align)
-D__builtin_alloca_with_align_uninitialized(...)=__builtin_alloca_with_align_uninitialized(c_rigor_gate_bans___builtin_alloca_with_align_uninitialized)
-D__builtin_frame_address(...)=__builtin_frame_address(c_rigor_gate_bans___builtin_frame_address)
-D__builtin_return_address(...)=__builtin_return_address(c_rigor_gate_bans___builtin_return_address)
```

It also passes the product's target and toolchain flags (`--target=x86_64-unknown-linux-gnu`, `-nostdinc`, the LLVM resource directory and include directory, the sysroot include directories, `-fdebug-compilation-dir=.`, `-fcoverage-compilation-dir=.`) and links with the pinned `ld.lld`, sysroot and `libgcc` unwinder.

## Cap Overrides and the Measurement Flag

The caps in `core/frame/caps.h` (included by `core/frame/frame.h`) and `core/tables/tables.h` are overridable only when `JUI_FRAME_COST` is defined. `core/frame/caps.h` and `core/tables/tables.h` contain a static guard that makes any of the overridable cap macros defined without `JUI_FRAME_COST` a compile error, because the caps size arrays inside `JuiFrame` and `JuiTables`, which are embedded in `JuiEngine`; translation units compiled with different cap values would disagree on the structure layout and corrupt state silently. With the flag off the two tab-timing calls are empty static inline functions, the budgeted sizes are equal to main's, and behaviour does not change. `JUI_FRAME_COST` is off by default; `--check` also tests the static guards.

The measurement build raises these caps per size (defaults: `jui_frame_node_cap=512`, `jui_draw_cap=512`, `jui_target_cap=256`, `jui_frame_text_bytes=8192`, `jui_a11y_cap=512`, `jui_scroll_cap=32`, `jui_mark_words=16`, `jui_row_cap=512`, `jui_row_arena_capacity=32768`):

| Nodes | `jui_frame_node_cap` | `jui_draw_cap` | `jui_target_cap` | `jui_frame_text_bytes` | `jui_a11y_cap` | `jui_scroll_cap` | `jui_mark_words` | `jui_row_cap` | `jui_row_arena_capacity` |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 512 | 512 | 1,024 | 512 | 65,536 | 512 | 64 | 16 | 1,024 | 131,072 |
| 2,048 | 2,048 | 4,096 | 2,048 | 262,144 | 2,048 | 64 | 64 | 2,048 | 131,072 |
| 8,192 | 8,192 | 16,384 | 8,192 | 1,048,576 | 8,192 | 64 | 256 | 8,192 | 131,072 |

`jui_row_cap` is 1,024 at 512 nodes because the tree defines 600 distinct component rows before the frame is built; the 2,048 and 8,192 builds raise it to the node count. Under `JUI_FRAME_COST`, `jui_a11y_cap` follows `jui_frame_node_cap`, `jui_scroll_cap` is 64 because the tree registers the outer horizontal List, 46 inner vertical Lists and the scrolling root, and `jui_mark_words` is `(jui_frame_node_cap + jui_mark_bits - 1) / jui_mark_bits` so disabled marks cover every frame node and main's static assert requires the node cap to be a multiple of 32. The `--check` build uses `jui_frame_node_cap=16384`, `jui_draw_cap=65536`, `jui_target_cap=16384`, `jui_frame_text_bytes=2097152`, `jui_row_cap=16384`, `jui_row_arena_capacity=262144` (with `jui_mark_words=512`, `jui_a11y_cap=16384` and `jui_scroll_cap=64` from the flag) so the pinned 512 run and the overflow and coordinate aborts run from one build; a second check build identical except `jui_target_cap=1024` runs the refusal probe without overflowing.

Under `JUI_FRAME_COST`, `order_key` in `core/engine/src/input.c` widens its key fields from the main constants (11-bit rank, 8-bit index) to 14-bit rank and 13-bit index, with 4 layer bits and 32 place bits: 4 + 14 + 32 + 13 = 63 bits fit in main's 64-bit key for 512, 2,048 and 8,192 nodes, and rank and index overflow is counted (layer is at most `jui_overlay_cap` = 8, within 4 bits). `target_at` is timed inline at its `hover` call site. `move_focus` is timed by two calls at the start and end of its body; with the flag off they are empty static inline functions in `core/engine/src/parts.h`, and main's lines of `move_focus` are unchanged. Timing uses `CLOCK_MONOTONIC` and a failed clock call is counted and aborts the measurement. The order-key overflow check runs in `core/engine/src/apply.c` after each rebuild; `jui_frame_coordinate_overflows` is reset with the timing state.

## Tree Shape

The benchmark generates its tree in memory at measurement time (so no scenario is added to `scenarios/demo/` and default CI scenario runs `tools/scenario/run.sh` and `tools/scenario/variants.sh` do not pick it up). The tree is realistic and its component identities are distinct:

- Root `Column` (1 node) containing one horizontal scrolling `List` (1 node), bound to `/sections` (declared length 46), with a `Card` section template.
- Each of the 46 section instances has its own 13 distinct component records and is nested `Card -> Column -> heading Text + caption Text + inner vertical List` (5 nodes per section). The inner `List` is bound to the relative path `items`; `/sections/<s>/items` is a declared array whose length distributes the items evenly over the 46 sections (at most 48 per inner List window).
- Each item template is a `Row` with its own component record per section and has 8 nodes: label `Text`, borderless `Button` (focusable) with a label `Text` child, note `Text`, caption `Text`, `Icon`, and `CheckBox` (focusable). The button and checkbox are focusable; every focusable has its own `(row, item)` identity: component rows are distinct per section and template items have distinct item keys.
- The node count is `2 + 5 * 46 + 8 * N = 232 + 8 * N`, where `N` is the total number of items: 35 at 512 nodes, 227 at 2,048, 995 at 8,192 and 2,019 at the 16,384 overflow probe. That gives 600 distinct component rows and 2 focusables per item (70, 454 and 1,990 targets).

No coordinate wraps: the 46-section horizontal list stays far below 65,536 pixels wide and each inner vertical list has at most 48 items, so all positions fit the 16-bit packed coordinate range. Raw layout coordinates and sizes in `oriented` (`core/frame/src/sdk_layout.c`) are checked against `sdk_pack_mask` under `JUI_FRAME_COST`; any value at or past `65536` increments the global `jui_frame_coordinate_overflows` and aborts the measurement. This check covers stack placement (`oriented`) only; card padding and control label placement are not checked. The coordinate abort probe is a separate `Column` with 2,045 `CheckBox` children (2,046 nodes) whose vertical cursor passes the range.

## Measurement Method

Each repetition runs one warmup frame (not sampled), then 20 frames. One sample per frame records:

- `build`, `constrain`, `measure` and `paint` accumulated over that frame's rebuilds (`build` is `build_frame`; `paint` is `paint_layer`, and the tree has no overlays).
- `frame_now` for the frame pipeline, and the CPU raster (`jui_draw_settle` plus `raster_rows`).
- `tab order` is the average time of one Tab key move over 8 starting targets spread evenly through the tree's target list; each start is taken from the baseline focus and scroll state, and the engine's focus and table state are restored after the input measurements.
- `hit test` is the average time of one `target_at` call over 8 pointer-move hit tests at the centres of targets spread evenly through the tree.
- `total frame` is `frame_now + CPU raster + one averaged hit test + one averaged Tab` for that sample.

Every sample reports 8 Tab calls and 8 hit-test calls (the `tab_calls` and `hit_calls` per sample are 8–8 at every size).

The CPU raster and total frame rows use the tool's own 65,536-instance buffer passed to `jui_draw_settle` and `raster_rows` instead of the product CPU rasteriser's 256 × 64 = 16,384 instance budget, so the 8,192-node CPU raster completes. These rows include that buffer.

Rebuilds per frame stay at 1 (median and max) at all three sizes because this workload never triggers overlay eviction, focus settle or caret reveal; `frame_now` can rebuild up to four times in one frame (first build, overlay eviction, focus settle, caret reveal).

## Machine Class

- Architecture: x86_64
- Logical cores: 32
- Single-threaded benchmark process
- Renderer: CPU rasteriser (software only)
- Repetitions: 5 independent runs per size, each measuring 20 frames after one warmup frame
- Measured: 2026-12-21

## Results

Times are medians across the 5 repetitions, with `min–max` in parentheses. Spread is `(max - min) / median × 100`.

| Metric | 512 nodes | 2,048 nodes | 8,192 nodes |
|---|---:|---:|---:|
| Frame nodes | 512 | 2,048 | 8,192 |
| Draws | 418 | 1,954 | 8,098 |
| Targets | 70 | 454 | 1,990 |
| Text used (bytes) | 2,618 | 9,914 | 39,098 |
| Refused / overflows / coordinates / clock failures | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 | 0 / 0 / 0 / 0 |
| Rebuilds per frame (median, max) | 1, 1 | 1, 1 | 1, 1 |
| Tab calls per sample (min–max) | 8–8 | 8–8 | 8–8 |
| Hit-test calls per sample (min–max) | 8–8 | 8–8 | 8–8 |
| `build` (µs) | 17.9 (16.6–18.4) | 104.0 (102.8–104.1) | 440.5 (431.6–442.8) |
| `constrain` (µs) | 7.2 (7.1–7.3) | 25.4 (25.0–25.6) | 105.8 (104.0–106.1) |
| `measure` (µs) | 230.1 (227.7–234.3) | 841.7 (832.8–851.6) | 3,318.1 (3,303.5–3,326.5) |
| `paint` (µs) | 327.9 (326.2–330.5) | 1,323.4 (1,318.4–1,327.5) | 5,540.0 (5,466.8–5,624.6) |
| `tab order`, one Tab (µs) | 1.4 (1.3–1.4) | 6.3 (6.3–6.3) | 25.9 (25.7–26.1) |
| `hit test`, one call (µs) | 2.6 (2.6–2.7) | 17.7 (17.5–17.7) | 79.2 (78.9–79.4) |
| `frame_now` total (µs) | 602.2 (598.8–610.4) | 2,363.0 (2,356.2–2,376.7) | 9,688.3 (9,599.6–9,763.6) |
| CPU raster, own 65,536-instance buffer (µs) | 17,075.1 (17,012.0–17,111.1) | 19,233.4 (19,168.1–19,372.6) | 24,359.8 (24,321.2–24,506.6) |
| Total frame, own 65,536-instance buffer (µs) | 17,677.9 (17,615.0–17,719.5) | 21,639.0 (21,555.0–21,792.2) | 34,246.5 (34,016.3–34,297.9) |
| `sizeof(JuiFrame)` (bytes) | 169,520 | 624,944 | 2,446,640 |
| `sizeof(JuiEngine)` (bytes) | 614,480 | 1,110,864 | 3,178,320 |
| Static data in `core/frame` + `core/engine` (bytes) | 5,824 | 11,968 | 36,544 |
| **Engine + frame RAM** (bytes) | **620,304** | **1,122,832** | **3,214,864** |

`Engine + frame RAM` is `sizeof(JuiEngine)` plus the defined data and BSS symbols of the `core/frame` and `core/engine` objects (`llvm-nm` types `D d B b S s G g V v`), including the measurement flag's timing state. It is not the budget's `owned_ram_bytes`, which measures the shipped libraries at their default caps.

## Growth and Classification

Growth per size step is the exponent `log(time ratio) / log(node ratio)`, computed from the medians and from the minimum and maximum samples so each step has a `min–max` range.

The rule is: a pass is **superlinear** when either step is above `1.15` at the lower (favourable to the pass) end of its spread; a pass is **linear** only when it is not superlinear and both steps are within `1.15` at the upper end of their spreads; anything else is **not determined by this data**.

| Pass | 512 → 2,048 exponent min–max (median) | 2,048 → 8,192 exponent min–max (median) | Classification |
|---|---:|---:|---|
| `build` | 1.24–1.33 (1.27) | 1.03–1.05 (1.04) | superlinear |
| `constrain` | 0.89–0.93 (0.91) | 1.01–1.04 (1.03) | linear |
| `measure` | 0.91–0.95 (0.94) | 0.98–1.00 (0.99) | linear |
| `paint` | 1.00–1.01 (1.01) | 1.02–1.05 (1.03) | linear |
| `tab order` | 1.08–1.12 (1.09) | 1.01–1.03 (1.02) | linear |
| `hit test` | 1.35–1.38 (1.38) | 1.08–1.09 (1.08) | superlinear |
| `frame_now` total | 0.97–0.99 (0.99) | 1.01–1.03 (1.02) | linear |
| CPU raster | 0.08–0.09 (0.09) | 0.16–0.18 (0.17) | linear |
| Total frame | 0.14–0.15 (0.15) | 0.32–0.34 (0.33) | linear |

Two passes meet the superlinear rule: `build` in its 512 → 2,048 step (1.24–1.33, median 1.27) and `hit test` (1.35–1.38 then 1.08–1.09). `hit test` is superlinear in nodes only because this tree's targets grow faster than its nodes (70 → 454 → 1,990 targets); the time per target is flat: 0.038, 0.039 and 0.040 µs, so `target_at` is linear in targets. `build` is linear in its 2,048 → 8,192 step (1.03–1.05); its 512 → 2,048 step is above the rule; this data does not isolate the cause; item nodes are 55%, 89% and 97% of the three trees (11 inner lists are empty at 512). `constrain`, `measure`, `paint`, `tab order` and `frame_now` are within the linear bound across their spreads; CPU raster and total frame stay well below linear growth at both steps (raster 0.08–0.09 and 0.16–0.18; total 0.14–0.15 and 0.32–0.34), consistent with being bounded by the fixed viewport.

## Check Command

CI does not run the measurement or its check. Run the check with:

```sh
bash tools/frame_cost/measure.sh --check
```

`--check` builds the check binary with `JUI_FRAME_COST` on, verifies that a `-DJUI_FRAME_NODE_CAP` override of `core/frame/caps.h` and a `-DJUI_ROW_CAP` override of `core/tables/tables.h` fail to compile without the measurement flag, runs the pinned 512-node counts (`nodes=512`, `draws=418`, `targets=70`, `rebuilds=1/1`, all counters zero), and runs isolated abort tests: a second build with `jui_target_cap=1024` refuses targets at 8,192 nodes with zero overflows, coordinates and clock failures; the check build overflows the order key at 16,384 nodes with zero refused, coordinates and clock failures; and the 2,046-node tall tree overflows coordinates with zero refused, overflows and clock failures. Every probe asserts its expected counter is non-zero and the other counters are zero; any mismatch or missing abort exits non-zero.
