# Prototypes (December 2026)

Two pieces of Simple's UI exploration of 2026-12-05/06, imported as they were, with their tests. They are reference for JUI, not
product: nothing here is built by Buck2 or graded by the gate, and nothing here ships. The plan they feed is
[docs/plan.md](../docs/plan.md); decision J7 says what is kept and what is dropped.

| Directory | What | Test |
|---|---|---|
| [`shaders/`](shaders/README.md) | A UI library written only in WGSL: integer grid layout, 12 components, 16×16 tile binning, per-pixel raster (SDF boxes, borders, icons, bitmap text), hit testing and invariant checks; a Rust host (wgpu on Vulkan) and a plain integer CPU reference in Rust | `shaders/run.sh`: naga validates every pass and emits SPIR-V 1.0 per entry point; the host runs the passes on lavapipe and compares every logic-visible output byte for byte with the CPU reference over the demo, a defect scene, pathological trees, 201 viewport widths and 1,000 random scenes |
| [`vksc/`](vksc/README.md) | Scripts that build the Khronos Vulkan SC 1.0 developer stack from source (loader, SC validation layers, the emulation ICD over ordinary Vulkan, pipeline-cache tools), and `hello_sc.c`, a C11 program written under SC rules | `vksc/run.sh`: `hello_sc` runs compute and graphics through SC loader → SC validation → emulation ICD → lavapipe with an offline pipeline cache, exact object reservation and `vkGetFaultData`; it fails on any validation message |

## Running them

Both refuse any device but lavapipe (llvmpipe): `shaders` checks `VK_ICD_FILENAMES` and the adapter name, `vksc/env.sh` pins the
emulation ICD's inner loader to the lavapipe ICD, and `hello_sc` aborts on any other device. Never point them at a hardware GPU.

```sh
sudo apt-get install mesa-vulkan-drivers libvulkan1                  # lavapipe; vksc also needs cmake, ninja-build, python3-pyparsing
prototypes/shaders/run.sh                                            # naga 31.0.1 and the host are built into shaders/.cache
cd prototypes/vksc && ./fetch_sources.sh && J=8 ./build_stack.sh     # sources, build and SDK go to work/ (VKSC_WORK)
NAGA_BIN=/path/to/naga ./run.sh && NAGA=1 NAGA_BIN=/path/to/naga ./run.sh
```

CI: `.github/workflows/prototypes.yml` runs both on hosted runners when a pull request or a push to `main` changes `prototypes/`,
every Monday, and by hand. It is not part of `ci green`.

## What carries over to the C core

| From the prototype | Into JUI |
|---|---|
| Integer-only layout, hit testing and checks (`layout.wgsl`, `hit.wgsl`, `check.wgsl`, and their twin `host/src/reference.rs`) | Ported to C pure modules on the CPU: layout, hit + focus and the checks of plan §3, integer, top-down, parent-first storage so cycles cannot exist, every loop bounded by a capacity. The Rust reference and its 201 widths and 1,000 fuzz scenes become the first oracle for the C port's tests, until the C has its own |
| Overflow behaviour defined for every cap (flagged and drawn, never a hang), validation of the input table before layout | JUI's fixed caps per table, refused with A2UI's own error codes (plan §3, "Limits") |
| Input events in, UI events out in the same order; `hit_state` as a fold over the UI's own output | The core's `apply(state, input)` fold and the input ring (J8): an input record changes state only through the fold, so replay gives the same bytes |
| The raster's shapes: SDF rounded boxes, borders, icons, coverage text (`raster.wgsl`, `emit.wgsl`) | The one WGSL source of the renderer's instanced quads (rects, rounded rects, borders, glyphs, icons), naga → SPIR-V offline for Vulkan, WGSL as is for WebGPU |
| naga 31 with `--spirv-version 1.0 --index-bounds-check-policy Restrict`; every module needs only the `Shader` capability; no atomics, subgroups, workgroup memory or barriers | The renderer's shader rules, checked on every build (`tools/spv_caps.py` is the model) |
| `contract.rs`: host constants checked against the WGSL constants | One source of constants that generates both the C tables and the WGSL, so they cannot drift |
| The SC stack and `hello_sc.c`: everything created at startup, exact `VkDeviceObjectReservationCreateInfo`, offline pipeline cache with pool sizes read from the cache, no `vkCreateShaderModule`, `vkGetFaultData`, no frees | The Vulkan driver is plain Vulkan written under these rules; the SC emulation stack on lavapipe becomes a CI job that fails on any SC validation message (plan §2) |
| `font.wgsl` from DejaVu Sans Mono through `stb_truetype` (`tools/gen_font.c`), a `const` coverage array | Text is a CPU-rasterised glyph atlas per size (plan §3, J4, J5); the text spike decides the rasteriser. A shipped DejaVu subset carries `shaders/FONT_LICENSE.txt` |

## What is dropped

- **The stored display list (J7, the earlier plan's UR5).** The earlier plan stored the display list as events, 21–35 MB a day and two
  fsyncs per frame. JUI rebuilds the display list every frame from state; the client logs only its input ring, and every `action` carries
  a digest of the screen the user saw (plan §3, J8). Nothing in these prototypes is kept for that design.
- **Layout and checks as GPU passes on the main path.** They run on the CPU in C; the GPU only rasterises. The GPU passes may stay as a
  bulk checker for width sweeps and fuzzing, byte-equal to the C.
- **The 16×16 tile binning and the full-screen fragment raster.** JUI's renderer draws instanced quads; the render spike measures both.
- **The node table filled from Simple's selectors.** JUI's tables are A2UI's: components, data model and bindings from the agent's messages.

## Licences

| Files | Licence |
|---|---|
| everything written for the prototypes (WGSL, Rust, C, scripts, shims, pipeline JSON) | the repository's, Elastic License 2.0 |
| `shaders/font.wgsl` (generated from DejaVu Sans Mono) | Bitstream Vera licence, DejaVu changes public domain: `shaders/FONT_LICENSE.txt` |
| `shaders/tools/vendor/stb_truetype.h` | public domain or MIT, at the user's choice (its own text, at its end) |
| Khronos sources, fetched by `vksc/fetch_sources.sh`, never committed | Apache-2.0 with MIT, BSD and BSL-1.0 parts, per repository (`vksc/README.md`) |
| Rust crates of `shaders/host` (wgpu, pollster, png, bytemuck and their 76 dependencies on Linux), fetched by Cargo, never committed | permissive: MIT or Apache-2.0 for most, some also Zlib, ISC, BSD-2-Clause, 0BSD or Unicode-3.0 (`cargo metadata` lists each) |
