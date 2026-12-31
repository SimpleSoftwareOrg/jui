# Spike #6: freestanding wasm32 C with a hand-written WebGPU driver

*2026-12-18 · ticket #6 · code: [`spikes/render/web/`](../../spikes/render/web) (hand-written) and
[`spikes/render/emscripten/`](../../spikes/render/emscripten) (comparison) · reproduce: `spikes/render/wasm.sh` ·
clang 22.1.2 + lld (wasm32, no libc), Emscripten 7.0.5 with its pinned emdawnwebgpu port (Dawn v20261105),
Chrome 159 headless on the SwiftShader WebGPU adapter*

## Result

Both builds render the same scene as the Vulkan spikes, with the same shader and the same C scene code.
Chrome's screenshots of the two pages are byte-identical PNGs, and the hand-written page's readback passes the
15 pixel checks (see [wgsl-toolchain.md](wgsl-toolchain.md)). The hand-written driver is **6–7× smaller** and
starts just as fast:

| Build | wasm raw | wasm gzip -9 | wasm brotli | JS raw | JS gzip -9 | JS brotli | **total gzip -9** | **total brotli** |
|---|---|---|---|---|---|---|---|---|
| hand-written (`jui.wasm` + `jui_driver.js`) | 3,730 | 1,717 | 1,536 | 4,267 | 1,594 | 1,399 | **3,311** | **2,935** |
| hand-written, driver minified with terser | 3,730 | 1,717 | 1,536 | 2,803 | 1,324 | 1,170 | **3,041** | **2,706** |
| emdawnwebgpu `-Oz` | 29,519 | 12,835 | 10,730 | 47,986 | 11,782 | 10,498 | 24,617 | 21,228 |
| emdawnwebgpu `-Oz --closure=1` (the port's recommended release setting) | 29,519 | 12,835 | 10,730 | 18,320 | 7,427 | 6,459 | **20,262** | **17,189** |
| emdawnwebgpu `-Oz --closure=1 -sMALLOC=emmalloc -sINITIAL_MEMORY=1MB -sSTACK_SIZE=16384` | 24,622 | 10,881 | 9,311 | 18,327 | 7,431 | 6,439 | 18,312 | 15,750 |

All sizes are in bytes. The page HTML and the test harness are excluded.
- The hand-written wasm includes the **2,499-byte WGSL source**, embedded with C23 `#embed`. Its code
  section is 852 bytes.
- The Emscripten builds embed the same WGSL. The rest of their size is the generic `webgpu.h` bindings,
  libc/libc++ pieces, malloc and the runtime.
- The emdawnwebgpu sizes match Dawn's own code-size test (24–40 KB wasm plus 9–31 KB JS, cited in the research
  report), so they are representative rather than an artefact of this build.

| | hand-written | emdawnwebgpu (closure) |
|---|---|---|
| wasm imports / exports | **4 / 3** | 31 / 34 |
| wasm linear memory | **1 page = 64 KiB**: 2.6 KiB data + 5.8 KiB bss + 8 KiB stack, no growth | 258 pages = **16.1 MiB** by default (1 MiB when tuned), `malloc` inside |
| toolchain | stock clang + lld, `-ffreestanding -nostdlib`, no SDK | emsdk (1.6 GiB on disk), C++ link required (`em++`), port fetched from GitHub at first build |
| WebGPU API exposed to C | 4 JUI-specific calls | all of `webgpu.h` |

### Startup to first frame (headless Chrome, SwiftShader adapter, 5 runs each)

The measurement runs from navigation start to the resolution of `queue.onSubmittedWorkDone()` after the first
frame's submit. Every run used a fresh page with `cache-control: no-store` and the GPU shader disk cache off.

| Page | Median ms | Min | Max | Breakdown (median ms) |
|---|---|---|---|---|
| hand-written | 431 | 305 | 477 | script 49 → adapter 321 → wasm compiled + device 328 → frame submitted 329 → done 431 |
| emdawnwebgpu closure | 428 | 403 | 448 | script 24 → done 428 |

The table above is from the final run, at a load average of 18–25 on a shared machine. An earlier run at a load
average of about 11, before the shader disk cache was turned off, gave **222 ms** (197–237) against
**238 ms** (208–250).

Both pages spend most of the time waiting for `requestAdapter()`. SwiftShader takes about 150–270 ms to set up
its adapter. Next comes SwiftShader's pipeline compilation at the first draw: about 40–100 ms between submit and
done.
- The hand-written driver compiles the wasm in parallel with the adapter request, so wasm costs no
  wall time.
- The two builds are **equal within noise**. Startup is bounded by the browser's WebGPU setup, not by the
  bindings.
- On a hardware adapter the absolute numbers will be lower and are not measured here (see below).

## How the hand-written driver works

```
C (wasm32, freestanding, static arrays)            JS driver (jui_driver.js, 82 lines, owns every GPU object)
---------------------------------------            ----------------------------------------------------------
                                                    compileStreaming(fetch(wasm)) ∥ requestAdapter → requestDevice
                                                    configure canvas, create uniform buffer + sampler
jui_start()  ─────────────────────────────────────▶ (export called by JS)
  gpu_create_pipeline(wgsl_ptr, wgsl_len)  ───────▶ createShaderModule + createRenderPipeline (layout 'auto')
  gpu_write_atlas(texels_ptr, w, h)        ───────▶ createTexture r8unorm + writeTexture + createBindGroup
  gpu_write_viewport(viewport_ptr)         ───────▶ writeBuffer(uniform)
  gpu_draw_quads(instances_ptr, n, clear)  ───────▶ writeBuffer(instances) + one render pass + draw(4, n) + submit
jui_frame()  ◀──────────────────────────────────── (JS calls it per frame)
```

- All arguments are `i32`: pointers into linear memory plus counts. Strings cross as pointer and length.
- Memory never grows, so `memory.buffer` never detaches. The driver can build `Uint8Array` views per call, or
  cache them.
- The wasm instance struct is the same 56-byte `QuadInstance` that the Vulkan path uploads. The scene module
  (`scene/quad_scene.c`) is shared unchanged by `quad_vk`, `quad_sc`, the wasm build and the Emscripten build.
- `-Oz -ffreestanding -nostdlib -fvisibility=hidden`, `--no-entry --strip-all --gc-sections -z stack-size=8192`.
  Imports are declared with `import_module`/`import_name` attributes. lld is invoked through a `wasm-ld`
  symlink to the system `ld.lld`.

## Recommendation for 0.1

### Driver structure

- **One display list, two drivers.** The core writes a fixed-capacity array of `QuadInstance` (56 B:
  rect, fill, edge, shape, atlas rect) into static memory every frame. Then it calls one narrow GPU interface.
  - The Vulkan driver (C, Linux/Android) implements that interface with one pipeline, one instance buffer,
    one atlas image and one render pass.
  - The web driver (JS) implements it with WebGPU.
  - The core never sees a GPU handle.
- **The web driver is hand-written JS with no Emscripten.** It costs 2.7–2.9 KiB compressed (driver plus the
  wasm render code), about 2% of the 150 KiB budget. emdawnwebgpu would cost 15.7–21 KiB before JUI writes a
  single line.
  - The hand-written driver also keeps "no malloc" true on the web: one 64 KiB page, fixed at link time.
    Set `--initial-memory` equal to `--max-memory` once the real arenas are sized.
  - The cost is following WebGPU spec changes in about 100 lines of JS ourselves. JUI needs no native
    `webgpu.h` (native is Vulkan), so the portability emdawnwebgpu offers buys nothing here.
- **Async setup stays in JS.** Adapter, device and canvas configuration happen before `jui_start`, in parallel
  with wasm compilation. C stays synchronous, with no Asyncify and no callbacks.
- **Device loss and resize** belong to the driver:
  - The driver re-creates its objects and calls an exported `jui_resize(width, height)` or re-runs
    `jui_start`.
  - Android's surface loss (plan §2) is the same contract on the Vulkan side.

### The JS↔wasm import surface (0.1 proposal)

| Direction | Function | Purpose |
|---|---|---|
| wasm → JS | `gpu_create_pipeline(source, length)` | once per pipeline; WGSL text in wasm data |
| wasm → JS | `gpu_write_atlas(texels, x, y, width, height)` | glyph atlas sub-rectangle upload (the spike uploads the whole atlas) |
| wasm → JS | `gpu_write_viewport(viewport)` | 16 B uniform |
| wasm → JS | `gpu_draw_quads(instances, count, clear)` | the whole frame: one call, one pass, one submit |
| wasm → JS | `text_input_state(state)`, `semantics_update(nodes, count)` | later in 0.1: the hidden textarea and accessibility mirror, which belong to other lanes |
| JS → wasm | `jui_start()`, `jui_frame(time)`, `jui_resize(w, h)`, `jui_input(kind, a, b, c)`, `jui_message(ptr, len)` | lifecycle, logged time and input records (replay rule), A2UI bytes in |

Rules:
- Integers and pointers only.
- No callbacks from JS into wasm during a wasm → JS call.
- Ten or so imports in total.
- Every call that changes GPU state is batched per frame.

The input ring and replay need nothing from the GPU path, because time and input enter as exports with plain
integer arguments.

### Shader pipeline

1. **One WGSL file per pipeline** (0.1 needs exactly one: `quad.wgsl`), written in WebGPU's coordinate
   convention.
2. **Vulkan**: naga, pinned version, offline → SPIR-V. CI checks the SHA-256 against a committed value
   (byte-identical across builds was confirmed). Embed the SPIR-V as a `const` array.
3. **Vulkan SC**: `pcconvk` turns the same SPIR-V plus a pipeline JSON into the offline cache (also
   byte-identical). Generate the JSON and the C create-info from **one pipeline table**, instead of keeping
   the spike's hand-maintained 304-line JSON twin.
4. **Web**: the WGSL text goes in the wasm data section via `#embed`. Strip comments and whitespace at build
   time if size matters (2.5 KiB raw, about 1 KiB compressed now). The browser's Tint compiles it at startup;
   create the pipeline before the first frame.
5. **CI shader gate**:
   - naga validate;
   - `spirv-val` (Vulkan 1.2);
   - lavapipe run with the validation layer: 0 messages;
   - SC-emulation run with the SC layer: 0 messages;
   - headless Chrome/SwiftShader run: 0 `getCompilationInfo()` messages, and the same pixel checks.

   No standalone Tint (see [wgsl-toolchain.md](wgsl-toolchain.md)).
6. **WebGL2 later**: naga's GLSL ES 3.00 output already compiles. Keep the shader free of storage buffers and
   atomics so that this path stays open.

## Not measured, and why

- **Startup on a hardware WebGPU adapter.** It would put Chrome on the real GPU, which the owner's safety rule
  forbids outside the one approved Vulkan memory measurement. Chrome on Linux also enables hardware WebGPU only
  for some GPUs. SwiftShader numbers are an upper bound for setup, not a forecast.
- **Firefox and Safari.** Neither is available in headless form on this machine with WebGPU.
- **Memory of the browser process.** Chromium does not attribute GPU-process memory to the page (see the
  research report). The library-owned figure is the 64 KiB linear memory above.
- **A long-running frame loop.** The spike measures the first frame only. `jui_frame` exists, but steady-state
  frame cost on SwiftShader says little about real hardware.

## GPU safety record

- Every Chrome run used `--use-webgpu-adapter=swiftshader --use-vulkan=swiftshader --use-angle=swiftshader` with
  a throwaway `--user-data-dir` under the cache directory.
- The Chrome process ran with `VK_DRIVER_FILES` set to the lavapipe ICD and `LIBGL_ALWAYS_SOFTWARE=1`. Any
  Vulkan or GL use outside SwiftShader would therefore also land on a CPU driver.
- Both pages refuse any adapter whose `info.architecture` is not `swiftshader`, before creating a device. The
  check is in the harness for the hand-written page and in C for the Emscripten page. All runs reported
  `vendor google, architecture swiftshader, fallback true`.
- A sampled run that watched every Chrome process's file descriptors saw **no `/dev/dri` descriptor at any
  point**.
- **One crash during flag exploration.** The Chrome GPU process segfaulted with exit code 11 once, for the
  combination `--use-angle=vulkan` plus `VulkanFromANGLE`.
  - That combination ran with the lavapipe-only Vulkan pin above, so no real GPU was involved.
  - The desktop was unaffected, and the flag set was dropped.

## Reproduce

The study code was removed from the tree; it stays in the history at commit `5e29ed0e4`.

```bash
export JUI_CACHE=/path/on/a/big/disk/jui-render
EMSDK=/path/to/activated/emsdk spikes/render/wasm.sh   # without EMSDK only the hand-written build runs
```
