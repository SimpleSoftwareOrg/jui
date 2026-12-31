# Spike #5: one WGSL source to SPIR-V and WebGPU

*2026-12-18 · ticket #5 · code: [`spikes/render/shaders/quad.wgsl`](../../spikes/render/shaders/quad.wgsl) ·
reproduce: `spikes/render/wgsl.sh` · naga 31.0.1, Chrome 159.0.8154.107 (Tint inside), Mesa 26.2.4 lavapipe,
Khronos Vulkan SC 1.0.22 emulation*

## Result

One 2,499-byte WGSL file drives all four targets, and they agree to within one 8-bit step per channel:

| Target | How the shader gets there | Result |
|---|---|---|
| Vulkan on lavapipe | naga → SPIR-V offline → `vkCreateShaderModule` | 15/15 pixel checks; validation layer with sync validation: **0 messages** |
| Vulkan SC emulation on lavapipe | naga → SPIR-V → `pcconvk` offline pipeline cache → `VkPipelineOfflineCreateInfo` (no shader modules in SC) | 15/15; SC validation layer: **0 messages**; `vkGetFaultData`: 0 faults |
| Chrome WebGPU, SwiftShader adapter | WGSL text as-is → Tint (Chrome's compiler) | 15/15; `getCompilationInfo()`: **0 messages** |
| Vulkan on radv (RX 6700 XT, from spike #4) | the same SPIR-V | 15/15; validation: 0 messages |

![The test scene as Chrome rendered it](quad-scene-chrome.png)

*The 512×320 top-left crop of the 1920×1080 test frame, as rendered by Chrome WebGPU on SwiftShader. The scene
has:*
- *a card with a 2 px border and 12 px radius;*
- *a filled button;*
- *a bordered pill;*
- *a translucent overlay;*
- *six glyph quads sampling a 64×64 R8 atlas.*

| Comparison of the 512×320 crop (163,840 pixels) | Pixels that differ | Max channel difference |
|---|---|---|
| lavapipe vs SC emulation on lavapipe | 0 | 0 (identical) |
| lavapipe vs Chrome/SwiftShader | 129 | 1 |
| lavapipe vs radv | 157 | 1 |

The differences sit on anti-aliased edges, as expected: SPIR-V and WGSL allow different float rounding (see
the plan's "compare digests, not pixels" decision).

| Toolchain check | Result |
|---|---|
| SPIR-V byte-identical across two builds | **yes**: SHA-256 `7b2774e5…5e113d7b` both times, 5,400 B |
| SPIR-V form | SPIR-V 1.0, `OpCapability Shader` only, no extensions; both entry points in one module |
| `spirv-val` (vulkan1.0, vulkan1.2; SC tools use the 1.2 environment) | pass |
| SC pipeline cache (`pcconvk`) byte-identical across two builds | **yes**, 16,776 B (JSON 5.8 KiB + the module stored twice, once per stage) |
| naga GLSL ES 3.00 output for a WebGL2 fallback | **compiles**: glslang accepts both stages. Vertex 2,634 B, fragment 1,798 B; naga merges the texture and sampler into one `sampler2D` |

## The shader

`quad.wgsl` draws one instanced quad per UI primitive. Each instance is 56 bytes:

| Field | Format |
|---|---|
| `rect` | `float32x4`: x, y, w, h in pixels |
| `fill` | `unorm8x4` |
| `edge` | `unorm8x4` |
| `shape` | `float32x4`: radius, border width, glyph flag |
| `atlas_rect` | `float32x4` |

- **Vertex stage**: a 4-vertex triangle strip per instance, positioned from `vertex_index` and the viewport
  uniform.
- **Fragment stage**:
  - analytic rounded-box SDF coverage;
  - a border band;
  - one `textureSampleLevel` of the glyph atlas;
  - premultiplied output, blended with `one, one-minus-src-alpha`.

Bindings are one uniform, one `texture_2d<f32>` and one `sampler`, all in group 0. They map one-to-one to a
Vulkan descriptor set with UNIFORM_BUFFER, SAMPLED_IMAGE and SAMPLER bindings.

Portability rules the spike settled:
- **Write WGSL in WebGPU's coordinate convention (clip-space y up) and keep naga's default y flip.** Then Vulkan
  and WebGPU produce the same image. The earlier Simple SC trial needed `--keep-coordinate-space` only because
  its shaders were written for Vulkan's convention.
- Sample with `textureSampleLevel(..., 0.0)` and choose between box and glyph colour with `select`, not a branch.
  WGSL rejects `textureSample` in non-uniform control flow, and the explicit-LOD form needs no derivatives.
- Mark per-instance varyings `@interpolate(flat)`. This is provoking-vertex-safe on both APIs.
- `unorm8x4` colours are the same bytes as `VK_FORMAT_R8G8B8A8_UNORM`. One C struct feeds both APIs.
- Avoid atomics. The SC layer flags them (`shaderAtomicInstructions`), as the earlier trial found.

## Is building Tint worth it? No, Chrome is the second compiler

The ticket asked for "Tint cross-checks in CI". Tint is not installed here.

- **Building it** means checking out Dawn with its third-party dependencies (abseil, SPIRV-Tools, glslang and
  others through `DAWN_FETCH_DEPENDENCIES` or gclient) and building a large C++ tree.
- **Chrome already runs Tint** on exactly the WGSL that ships, on every web test:
  - `getCompilationInfo()` exposes Tint's diagnostics. The spike records them and expects an empty list.
  - Chrome then runs the result, so the check covers code generation as well as front-end validation.
  - A standalone Tint would add only an offline SPIR-V or MSL second opinion, which no JUI target consumes.
- **The web lane needs headless Chrome with SwiftShader in CI anyway** (spike #6). Using it as the second
  compiler costs nothing extra. A Tint build would be a second large C++ toolchain to pin and update.
- **The real risk is front-end disagreement** (naga accepts, Tint rejects, or the reverse). The spike covers
  it: CI fails if Chrome reports any compilation message or if the pixel checks fail.

**Decision proposed: do not build Tint.** The CI shader gate becomes:
1. naga validates and emits SPIR-V, and its byte-identity hash is pinned.
2. `spirv-val` passes for Vulkan 1.2.
3. Headless Chrome/SwiftShader compiles the WGSL with 0 messages and renders the scene, with the same pixel
   checks as lavapipe.

Revisit if CI ever cannot run Chrome, or if JUI needs Tint's MSL output for Apple instead of naga's.

## Practical findings

- **Chrome flags.** On this headless Linux host, `--enable-unsafe-webgpu --use-webgpu-adapter=swiftshader`
  gives a SwiftShader adapter, but presenting to a canvas fails. Chrome logs
  "Could not find SharedImageBackingFactory" and the queue reports "A valid external Instance reference no
  longer exists".
  - Adding `--use-vulkan=swiftshader --enable-features=Vulkan` fixes it: Chrome's compositor then runs on
    SwiftShader Vulkan as well.
  - The full flag set is in `tools/chrome_run.mjs`.
  - The harness refuses any adapter whose `info.architecture` is not `swiftshader` before it creates a device.
- **SC pipeline JSON.** It is the hand-maintained twin of the C create-info: 304 lines for this one pipeline,
  generated once from the earlier trial's template. Both copies must agree, and nothing checks that beyond
  what the SC validation layer inspects. For 0.1, generate both from one pipeline table (see the
  recommendation in [wasm-webgpu.md](wasm-webgpu.md#recommendation-for-01)).
- **One module, two stages.** `pcconvk` accepts the same `.spv` for both stages and stores it twice. Emitting a
  per-stage module with `naga --entry-point` would remove the duplicate if cache size matters.

## Not measured, and why

- **Determinism across machines and naga versions.** Only two builds on one host were compared. CI should pin
  the naga version and compare its hash against a committed one.
- **Tint's own SPIR-V output**: not built (see above).
- **naga's GLSL ES output running in WebGL2**: only compiled with glslang, as the ticket asked. Running it
  belongs to the 0.7 WebGL2 fallback.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `5e29ed0e4`.

```bash
export JUI_CACHE=/path/on/a/big/disk/jui-render VKSC_ROOT=/path/to/vksc NAGA=/path/to/naga
spikes/render/deps.sh        # once: Vulkan-Headers, SPIRV-Tools, validation layer
spikes/render/wgsl.sh
```
