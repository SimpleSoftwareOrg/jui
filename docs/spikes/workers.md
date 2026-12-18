# Spike #92: worker topology and binary channel on the web

*2026-12-18 · ticket #92 · plan decision J14 · code: [`spikes/workers/`](../../spikes/workers) · reproduce:
`spikes/workers/run.sh` · clang 22.1.2 + lld (wasm32, no libc), Chrome 159 headless on the SwiftShader WebGPU
adapter, 5 runs per page, load average 9–14 on a shared machine*

## Result

The J14 split works in the browser as three parties:

- **Main thread.** It creates the workers and hands the canvas to the render worker with
  `transferControlToOffscreen()`. It turns DOM `pointerdown`/`pointerup`/`keydown` into 32-byte input records and
  holds nothing else.
- **Protocol worker** (`protocol.wasm`, 7.9 KB). It streams the canned A2UI JSON through the tokenizer from the
  protocol spike (#90) and writes binary records. It turns action records back into A2UI `action` JSON.
- **Render worker** (`render.wasm`, 4.4 KB). It owns the OffscreenCanvas and WebGPU. It checks every record in O(1),
  casts it to its fixed C struct, and draws one quad per component.

Every run in both page modes passed the end-to-end checks:

- 226 of 226 quad centres matched on readback.
- A synthetic click came back as A2UI `action` JSON naming the clicked component's id.
- There were zero protocol failures, zero rejected records and zero console messages.

**Channel latency is not a reason to require cross-origin isolation.** A SharedArrayBuffer ring wakes the render
worker in about 15–25 µs. `postMessage` with a transferred `ArrayBuffer` takes about 40–55 µs. Both are under
0.4% of a 60 Hz frame. Records are drained once per `requestAnimationFrame`, so what the user sees is set by the
frame clock (about 20 ms from first JSON byte to frame done), not by the channel.

### Recommendation

- **Transfer is the baseline.** JUI works on any host with `postMessage` plus transferred, pooled `ArrayBuffer`s.
- **Rings are an upgrade.** Use them when `crossOriginIsolated` is true, behind the same 4-method reader/writer
  interface (`send`, `drain`, `arm`, `stamp`).
- **Render in a worker wherever WebGPU-in-worker exists**, after a runtime probe. Fall back to rendering on the main
  thread with the same glue. See [the decision per browser](#decision-per-browser).

## Latency per record batch

The producer (protocol worker) asks `protocol.wasm` for N 32-byte component records. It stamps the time and
writes them into the channel.

The consumer (render worker) does three things:
- copies them into `render.wasm` memory;
- checks and applies every record (`render_accept`);
- stamps the time.

**One-way** is consumer stamp minus producer stamp, both on `performance.timeOrigin + performance.now()`.
**Round trip** is measured on the producer's clock alone: send to acknowledgement.

The producer idles 2 ms before each batch, so the consumer is asleep when the batch arrives, as an idle UI would
be. The first 10% of each series is dropped as warm-up. The samples are 270 per run × 5 runs = 1,350 per row.

**Cross-origin isolated page (COOP `same-origin` + COEP `require-corp`).** The timer step is 5 µs, so every value
is a multiple of about 5 µs.

| channel | batch | one-way median µs | mean µs | p90 µs | p99 µs | max µs | round trip median µs |
|---|---|---|---|---|---|---|---|
| SAB ring, consumer blocked in `Atomics.wait` | 1 | 15 | 14.4 | 25 | 35 | 530 | 25 |
| SAB ring, consumer blocked in `Atomics.wait` | 16 | 15 | 23.9 | 30 | 180 | 2,005 | 25 |
| SAB ring, consumer blocked in `Atomics.wait` | 256 | 15 | 13.8 | 25 | 35 | 335 | 25 |
| SAB ring, consumer in `Atomics.waitAsync` | 1 | 15 | 31.5 | 35 | 375 | 2,405 | 25 |
| SAB ring, consumer in `Atomics.waitAsync` | 16 | 20 | 30.6 | 35 | 550 | 1,565 | 30 |
| SAB ring, consumer in `Atomics.waitAsync` | 256 | 25 | 46.7 | 40 | 765 | 2,950 | 30 |
| `postMessage` + transferred `ArrayBuffer` | 1 | 55 | 84.8 | 125 | 890 | 2,500 | 70 |
| `postMessage` + transferred `ArrayBuffer` | 16 | 40 | 50.4 | 70 | 175 | 2,225 | 55 |
| `postMessage` + transferred `ArrayBuffer` | 256 | 40 | 41.0 | 60 | 95 | 690 | 50 |

An earlier full run, at a load average of about 12, gave these medians:
- `Atomics.wait`: 15 / 15 / 15 µs;
- `waitAsync`: 20 / 15 / 20 µs;
- transfer: 35 / 35 / 35 µs.

Medians are stable to about 5–15 µs. The p99 and max tails come from scheduling on a loaded machine and move
between runs. They are under 3 ms in every row, always below one frame.

**Page without COOP/COEP.** `SharedArrayBuffer` is undefined, so the page falls back to transfer by itself.
`performance.now()` steps by 100 µs here. One-way times are therefore below resolution:
- 2,602 of 4,050 round trips read ≤ 100 µs;
- the largest was 2.7 ms.

The mechanism is the same as the transfer rows above.

What the numbers mean:
- **Batch size barely matters up to 256 records (8 KiB).** Two copies of 8 KiB plus 256 O(1) checks cost less
  than the 5 µs timer step. The cost is the wake-up.
- **`Atomics.wait` is not usable in a render worker.** It blocks the worker's event loop, so WebGPU promises
  (`mapAsync`, `onSubmittedWorkDone`), `requestAnimationFrame` and messages stall. It was measured as the lower
  bound only.
- **The production consumer uses `Atomics.waitAsync`.** It costs a few µs more at the median and has a longer tail.
- **The protocol worker must not block either**, because it also reads the network.
- **Records reach the screen at the next `requestAnimationFrame`**, which adds 0–16.7 ms. So rings save about
  25 µs against transfer on a path that already waits up to 16,700 µs.

## First JSON byte to first presented frame

"Done" is the resolution of `queue.onSubmittedWorkDone()` after the frame's submit. That is the same end mark the
render spike (#6) used. Medians are over 5 runs.

| step | isolated page, median ms (each run) | page without COOP/COEP, median ms (each run) |
|---|---|---|
| **first JSON byte → first frame done (cold)** | **51.6** (49.7, 51.6, 78.4, 68.9, 50.2) | **45.2** (56.1, 62.5, 36.8, 45.2, 35.3) |
| first JSON byte → last record written (18.5 KB, 226 components) | 0.6 | 0.6 |
| first JSON byte → records read by the render worker | 21.5 | 1.7 |
| frame submitted → done (cold; includes SwiftShader pipeline compile) | 30.1 | 37.0 |
| **first JSON byte → frame done, warm update (16 more components)** | **19.8** (18.4, 12.6, 19.8, 21.0, 21.3) | **19.5** (20.2, 20.2, 18.8, 18.8, 19.5) |
| **pointerdown → A2UI `action` JSON in the protocol worker** | **1.5** | **2.2** |
| rAF ticks in the render worker between first byte and the drawn frame (cold / warm) | 1 / 1 in every run | 1 / 1 in every run |
| navigation → harness script runs | 171.6 | 97.0 |
| navigation → workers created (worker `timeOrigin`) | 184.6 | 301.9 |
| render worker: start → adapter + device (SwiftShader) | 22.8 | 4.7 |
| navigation → first frame done | 249.1 | 346.9 |

**Cold first frame.** The protocol side is done in 0.6 ms: tokenizer plus records for the whole 18.5 KB stream.
The rest of the time goes to two things:
- the render worker finishing its adapter and device;
- SwiftShader compiling the pipeline at the first submit (about 30 ms).

The cold frame is **one frame**: the records are drawn at the first `requestAnimationFrame` after the render worker
is ready.

**Warm update.** First byte to done is about one 60 Hz frame. Most of it is the wait for the next
`requestAnimationFrame`.

**Click to action.** 1.5–2.2 ms covers the whole loop:
- main thread writes the input record;
- render worker hit-tests it at its next frame;
- action record goes to the protocol worker;
- protocol worker writes the A2UI JSON.

The end-to-end numbers do not depend on the channel.

**Unexplained: worker start on the non-isolated page.** On that page, worker globals appeared about 200 ms after
`new Worker()`. On the isolated page it took about 13 ms. The isolated navigation itself was slower, because COOP
forces a fresh browsing context group. Both effects were seen only in fresh headless profiles and were not
investigated further. Neither changes the channel choice.

## Size of the plumbing

All sizes are in bytes. Each file is compressed on its own. "Minified" is terser `--module --compress --mangle`,
from the emsdk the render spike installed. The test harness (`harness.js`) and the measurement code (`bench.js`,
loaded only on request) are excluded.

| file | raw | gzip -9 | brotli 11 | minified raw | minified gzip -9 | minified brotli 11 |
|---|---|---|---|---|---|---|
| `main.js`: workers, canvas transfer, DOM input → records | 2,550 | 930 | 812 | 1,412 | 694 | 612 |
| `channel.js`: SAB ring + transfer port, same interface | 4,633 | 1,294 | 1,134 | 2,897 | 1,013 | 912 |
| `protocol_worker.js`: stream → wasm → records; actions → JSON | 2,350 | 879 | 775 | 1,519 | 706 | 637 |
| `render_worker.js`: frame loop, drain, accept, present | 3,082 | 1,182 | 1,011 | 2,024 | 991 | 872 |
| **worker plumbing JS** | 12,615 | **4,285** | **3,732** | 7,852 | **3,404** | **3,033** |
| `gpu_driver.js` (the render spike's driver, OffscreenCanvas-ready, unchanged API) | 4,233 | 1,589 | 1,398 | 2,782 | 1,312 | 1,162 |
| `render.wasm` (records check + table + grid layout + WGSL) | 4,375 | 2,087 | 1,879 | | | |
| `protocol.wasm` (tokenizer + ids + record writer + action JSON) | 7,864 | 3,911 | 3,553 | | | |
| `records.wasm` (`record_check` + `record_append` alone, for scale) | 399 | 289 | 266 | | | |

What the split adds over the single-thread page from #6:
- **about 3.0–3.7 KB brotli of JS** (the plumbing);
- **about 0.3 KB per wasm binary** for the record check and writer.

That is about 2.5% of the 150 KiB gz budget. A Simple client that sends binary records needs no `protocol.wasm`
and no protocol worker; it saves about 4 KB of today's stand-in and much more once the full protocol layer lands.

## Support table

Sources: [MDN browser-compat-data](https://github.com/mdn/browser-compat-data) `api/WorkerNavigator.json`
(`gpu`), `api/GPU.json`, `api/OffscreenCanvas.json`, `api/DedicatedWorkerGlobalScope.json`,
`javascript/builtins/Atomics.json`, `javascript/builtins/SharedArrayBuffer.json`,
`http/headers/Cross-Origin-Embedder-Policy.json` and `http/headers/Document-Isolation-Policy.json`, read on
2026-12-18. The `gpu` and `waitAsync` entries were re-read verbatim. Other sources are linked in the table.

| browser | `navigator.gpu` in a dedicated worker | OffscreenCanvas + `getContext('webgpu')` in a worker | rAF in a worker | SharedArrayBuffer (isolated only) | `Atomics.waitAsync` | COEP `credentialless` |
|---|---|---|---|---|---|---|
| Chrome Windows, macOS, ChromeOS | 113 | 113 (OffscreenCanvas 69) | 69 | 68 (92+ isolated only) | 90 | 96 |
| Chrome Linux | 144, **Intel Gen12+ GPUs only** ([Chrome blog](https://developer.chrome.com/blog/new-in-webgpu-144)); others need flags | same | 69 | yes | 90 | 96 |
| Chrome Android | 121 (Android 12+, per [web.dev](https://web.dev/blog/webgpu-supported-major-browsers)) | 121 | yes | 89 | yes | yes |
| Edge | mirrors Chrome | mirrors Chrome | yes | yes | yes | yes |
| Safari 26 macOS | 26 ([WebKit, Safari 26.0](https://webkit.org/blog/17333/webkit-features-in-safari-26-0/)); BCD lists the worker entry at 26. WebKit's posts do not mention workers. | 26 per BCD (OffscreenCanvas 16.4). **Unverified on a device.** Old WebKit bugs: [260241](https://bugs.webkit.org/show_bug.cgi?id=260241) (black worker output), [286302](https://bugs.webkit.org/show_bug.cgi?id=286302) (worker crash, Jan 2025) | 16.4 | 15.2 | 16.4 | **no** |
| Safari 26 iOS / iPadOS | 26 (BCD mirrors Safari). Other iOS browsers use WebKit outside the EU; no source states they get WebGPU. | as Safari, unverified | 16.4 | 15.2 | 16.4 | **no** |
| Firefox Windows | 141, "all contexts except service workers" | 141 (worker canvas bug [1882960](https://bugzil.la/1882960) fixed) | 99 | 79 | **145** | 119 |
| Firefox macOS | Apple silicon: Tahoe 145, older macOS 147; **Intel: no** ([2004105](https://bugzil.la/2004105)) | same | 99 | 79 | 145 | 119 |
| Firefox Linux | **no** ([2006676](https://bugzil.la/2006676)) | no | 99 | 79 | 145 | 119 |
| Firefox Android | **no** (`GPU.json`; web.dev "in progress") | no | yes | yes | yes | no |

Other facts that shape the design:
- `Atomics.wait` throws on the main thread in every browser
  ([MDN](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/Atomics/wait)). A
  main-thread renderer can only use `waitAsync` or messages.
- **Document-Isolation-Policy** isolates one document without COOP/COEP, so popups keep `window.opener`. It exists
  in Chrome 137 desktop and Chrome 146 Android only
  ([Chrome blog](https://developer.chrome.com/blog/document-isolation-policy)). Firefox has bug
  [2063367](https://bugzil.la/2063367) open; Safari has none.
- **Measured here:** Chrome 159 on Linux, headless, SwiftShader adapter. Firefox and Safari could not be run on
  this machine.
  - The Firefox and Safari columns come from the sources above only.
  - In particular, Safari 26 WebGPU inside a worker has no first-hand evidence. It needs a run on a real Mac or
    iPhone before 0.1 relies on it.

### Cross-origin isolation: requirements and pitfalls

**Requirements:**
- `SharedArrayBuffer` needs a secure context and `crossOriginIsolated === true`.
- The usual headers are `Cross-Origin-Opener-Policy: same-origin` with `Cross-Origin-Embedder-Policy: require-corp`,
  or `credentialless` in Chrome and Firefox only.
- Worker scripts must be same-origin and served under the same policy.
- Sources: [web.dev COOP/COEP](https://web.dev/articles/coop-coep) and
  [MDN SharedArrayBuffer](https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Global_Objects/SharedArrayBuffer).

**Pitfalls:**
- **Third-party subresources.** Under `require-corp`, every cross-origin image, font, script or iframe needs CORP
  or CORS. Otherwise it is blocked, often silently. Ads, analytics, CDN images and map or video embeds are the usual
  victims. Safari has no `credentialless`, so a page cannot loosen this there.
- **Popups.** COOP `same-origin` severs `window.opener`. OAuth and payment popups that report back through
  `opener.postMessage` break, and need redirect flows instead.
- **JUI inside an iframe.** It is isolated only if three things hold:
  - the embedding page is isolated too;
  - the iframe carries `allow="cross-origin-isolated"`;
  - the frame's own response opts in.

  Embedding into a third party's page therefore almost always means no SharedArrayBuffer. This is inferred from
  web.dev's "every ancestor" rule; no explicit statement was found.
- **Hosting.** The headers must be set on the HTML response and on the worker scripts. A static host or CDN that
  cannot set headers cannot isolate.

**What breaks without isolation (both observed in this spike):**
- **SharedArrayBuffer.**
  - `typeof SharedArrayBuffer` is `"undefined"`, so the rings cannot exist.
  - Posting a SAB throws.
  - Shared `WebAssembly.Memory` is unavailable, which rules out a future zero-copy ring inside wasm memory.
- **Timers.**
  - `performance.now()` steps by 100 µs instead of 5 µs. This spike measured exactly that.
  - Field telemetry of the channel becomes coarse.
- **Memory measurement.** `performance.measureUserAgentSpecificMemory()` is unavailable, so the 1 MiB budget
  cannot be checked in the field from the page.

What keeps working: workers, OffscreenCanvas, WebGPU in the worker, transferred `ArrayBuffer`s. The page here
rendered, answered the click and passed every check with no isolation.

### Decision per browser

| browser | where to render | channel | why |
|---|---|---|---|
| Chrome, Edge (Windows, macOS, ChromeOS, Android 12+) | **render worker** | ring if isolated, else transfer | WebGPU in workers since 113 (Android 121). Measured end to end here (SwiftShader). |
| Chrome Linux | **render worker** if the probe passes (Intel Gen12+); otherwise the WebGL2 fallback of plan 0.7, also in a worker | same | Most Linux GPUs, including the AMD in this machine, get no WebGPU without flags. |
| Safari 26 macOS / iOS / iPadOS | **render worker behind a runtime probe, main-thread fallback**; confirm on a device | ring if isolated (`require-corp` only), else transfer | BCD lists WebGPU in workers at 26, but WebKit's posts do not mention it and old worker bugs exist. Not testable here. |
| Firefox Windows, macOS on Apple silicon | **render worker** | ring if isolated, else transfer | WebGPU in all contexts except service workers (141 / 145 / 147). `waitAsync` only since 145; older versions use transfer. |
| Firefox Linux, macOS Intel, Android | no WebGPU: the WebGL2 fallback (0.7), in a worker (OffscreenCanvas WebGL2 since 105) | transfer or ring | WebGPU not shipped there. |

**The probe.** `transferControlToOffscreen()` is one-way, so the probe must run before the canvas moves:

1. The main thread starts the render worker first.
2. The worker checks `navigator.gpu`, then `requestAdapter()`, then `new OffscreenCanvas(1, 1).getContext('webgpu')`.
3. If all succeed, the worker replies "ok" and the main thread transfers the canvas. That costs one message round
   trip, and the adapter is needed anyway.
4. Otherwise the main thread keeps the canvas and runs the same `render.wasm` and driver itself.

That fallback works because the render glue never blocks: it uses `arm()`, meaning `waitAsync` or messages, and
`requestAnimationFrame`.

## How the spike is built

```
main thread                    protocol worker (protocol.wasm)          render worker (render.wasm + WebGPU)
-----------                    -------------------------------          ------------------------------------
pointer/key → InputRecord ─────────────── input ring/port ──────────────▶ drained each rAF → hit test
                               fetch(stream).body → tokenizer → records ─ records ring/port ▶ drained each rAF → cast → table
                               action JSON ◀── records → JSON ◀───────── actions ring/port ─ ActionRecord
canvas.transferControlToOffscreen() ───────────────────────────────────▶ adapter (SwiftShader check) → device → draw
```

**Records** (`records/records.h`) are a stand-in for #93, not that format:
- 16-byte header: length, kind, sequence, cause;
- one fixed struct per kind: surface, component, commit, input, action;
- no string tail yet.

**`record_check`** does the O(1) receiver check:
- the buffer is aligned;
- the header fits;
- the kind is known and the length equals the struct size;
- every index is below its cap.

It returns 0 on any failure. The render binary then casts the bytes to the struct. Both binaries compile the same
`records.c`.

**Copies.** Each side's wasm memory stays private: there is no shared wasm memory, and neither binary can address
the other.
- The JS glue copies the producer's outbox into the channel (copy 1).
- The channel is copied into the consumer's inbox (copy 2).
- `render_accept` checks the records **after** they are in private memory. A producer bug therefore cannot change
  a record between check and use: no double fetch.
- For 8 KiB batches the copies are invisible at 5 µs resolution.

**Ring** (`web/channel.js`) is single producer, single consumer:
- monotonically increasing 32-bit head and tail counters on separate 64-byte lines;
- a power-of-two data area of 64 KiB, equal to the render inbox, so a drain always fits;
- the writer copies with wraparound, then `Atomics.store(head)` and `Atomics.notify`;
- the reader copies, then `Atomics.store(tail)`.

A batch is published whole, so a reader never sees half a record.

**Transfer fallback.** A `MessageChannel` port per direction, created by the main thread and transferred into both
workers, so traffic is worker-to-worker.
- The consumer sends each buffer back after draining it, and the producer reuses it.
- So no allocation happens in steady state.

**Render loop.**
- A channel's `arm(callback)` wakes the worker once: through `waitAsync` or a message.
- The callback requests one `requestAnimationFrame`.
- The frame drains the records and input channels, applies them, sends action records and draws if a commit
  arrived.
- An idle UI uses no CPU.

## Native note (no code)

**Two threads, one process.** The same SPSC ring is a static struct:
- `_Atomic uint32_t head` and `tail` on separate cache lines, plus a fixed data array;
- the producer copies, then publishes with `atomic_store_explicit(release)`;
- the consumer reads with `atomic_load_explicit(acquire)`.

The wake-up should join the render thread's existing wait. On Linux:
- an `eventfd` polled next to the Wayland display fd;
- or a futex on `head`.

On Android: the same `eventfd` in the `ALooper`.

Write to the eventfd only when the consumer has said it is going to sleep, so a busy UI pays no syscall per batch.

Two simplifications are possible in one process:
- the render thread could cast records directly from the ring instead of copying, if records never straddle the
  wrap point (a padding record at the end, or a mirrored mapping);
- the protocol thread is in the same address space, so the bounds checks catch bugs but are not a security
  boundary.

Keeping the copy-then-check rule anyway keeps both platforms on one code path and costs a memcpy per batch.

**Protocol side as a separate process later.** Then the boundary becomes real.

What changes:
- **Shared memory.** The ring lives in `memfd_create` + `mmap` (Android `ASharedMemory`). It holds only offsets,
  never pointers, which #93's tail offsets already satisfy.
- **Copy then check is mandatory.** The other process can rewrite a record after the check, so the render side
  must copy the record into private memory first. The web design above already does this.
- **Wake-ups.** They need a shared (non-private) futex, or an `eventfd` passed over a Unix socket with
  `SCM_RIGHTS`.
- **Lifecycle.** The render process must detect a dead or hung protocol process (`pidfd`, heartbeat in the control
  block) and survive it.
- **Layout hash.** It moves from a build-time constant to a handshake check: J14's channel-open hash.
- **Sandboxing.** The gain is that the only code touching untrusted JSON can run under seccomp with no GPU, no
  files and no network beyond its socket.

The web already behaves this way. Two wasm instances in two workers have separate memories and talk only through
copied bytes. That makes the web build the model for a later process split, not a special case.

## GPU safety record

- **Chrome flags.** Every run used `--use-webgpu-adapter=swiftshader --use-vulkan=swiftshader --use-angle=swiftshader
  --enable-unsafe-swiftshader --enable-features=Vulkan --enable-unsafe-webgpu`, headless.
- **Profile.** Each run had a fresh throwaway `--user-data-dir` under the cache directory, deleted before each run.
- **Driver pin.** The Chrome process ran with `VK_ICD_FILENAMES` and `VK_DRIVER_FILES` both set to the lavapipe ICD,
  plus `LIBGL_ALWAYS_SOFTWARE=1`. The runner refuses to start without the pin.
- **Adapter check.** The render worker refuses any adapter whose `info.architecture` is not `swiftshader`, before
  creating a device. All 10 runs reported `google / swiftshader, fallback true`.
- **Device files.** The runner sampled every Chrome process's open file descriptors every 250 ms and saw **no
  `/dev/dri` descriptor in 72 samples**.
- No crash, and the desktop was unaffected.

## Not measured, and why

- **Firefox and Safari.** Neither can run headless with WebGPU on this machine. The support table comes from
  sources only, and Safari-in-worker needs a device check.
- **A hardware adapter.** It is forbidden by the GPU safety rule. Channel latency does not depend on the adapter.
  The cold-frame numbers are SwiftShader upper bounds.
- **A real network stream.** The "first JSON byte" is the first chunk of a local `fetch` body. Network time before
  that byte is the agent's, not JUI's.
- **IME textarea and accessibility DOM.** The main thread is where they will live. They are out of scope here, so
  the main thread only writes input records.

## Owner decisions

1. **Hosting headers.** Rings need COOP `same-origin` and COEP `require-corp` (`credentialless` is not enough for
   Safari) on the HTML and the worker scripts. That breaks opener-based OAuth and payment popups and
   non-CORP third-party embeds.
   - **Recommendation:** do not require it. Transfer is the baseline. Simple's own hosting may send the headers to
     get rings and 5 µs telemetry, if its pages have no such embeds or popups.
2. **Keep rings on the web at all?** They save about 25 µs per batch against a 16.7 ms frame and cost at most 0.9 KB
   brotli (all of `channel.js`, port code included). Keeping them matches the native ring and avoids GC churn under heavy streams.
   - **Recommendation:** keep both behind one interface, as built here.
3. **Safari device check.** Someone with a Mac or iPhone on Safari 26 should run this page, served with and without
   the headers, before 0.1 relies on WebGPU in a Safari worker.
4. **Linux browsers.** Chrome Linux offers WebGPU only on Intel Gen12+, and Firefox Linux has none. That confirms
   the plan's WebGL2 fallback (0.7) is needed for most Linux users. It should also run in the render worker.

## Reproduce

```bash
export JUI_CACHE=/path/on/a/big/disk/jui-workers
TERSER=/path/to/terser RUNS=5 spikes/workers/run.sh   # TERSER optional (only the minified size columns need it)
```

The script runs these steps:
1. Builds both wasm binaries with stock clang + lld.
2. Generates the canned A2UI stream (`tools/gen_stream.mjs`).
3. Serves the page from a local Node server, under `/coi/` with COOP/COEP/CORP headers and under `/plain/` without.
4. Drives headless Chrome over the DevTools protocol, including the synthetic click.
5. Writes `results/report.md` (every table above) and `results/sizes.md`.

The tokenizer under `spikes/workers/protocol/tokenizer/` is a copy of the protocol spike's
(`spikes/protocol/src` on branch `spike/protocol`, PR #90). `protocol/freestanding/` supplies the `memcpy` and
`memset` it needs without a libc.
