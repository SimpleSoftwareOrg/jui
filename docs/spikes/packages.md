# Spike #101: component packages as separately loaded wasm modules

*2026-12-18 · ticket #101 · plan decision J14 · code: [`spikes/packages/`](../../spikes/packages) · reproduce:
`spikes/packages/run.sh` · clang 22.1.2 + lld (wasm32, no libc), NDK r29 clang 21 (arm64), node 22.23.1,
Chrome 159 headless (SwiftShader flags, no WebGPU use), 5 runs per row, load average 2–11*

## Answer

**Split the render binary into a core and packages that share the core's linear memory, each package in a fixed
window assigned at build time (linkage a).** It is the smallest of the three linkages, ties with side modules
for the fastest, keeps every static-memory rule, and needs a 220-byte loader:

- A package costs about **130 bytes of brotli** beyond its own code (its import names). The core pays 430 bytes
  once to export the SDK.
- Crossing the boundary costs **about 1.2 ns** in Chrome. A frame with 196 package components and 2,616
  crossings costs 3 µs more than the same code linked as one module.
- A package is ready **0.4–1.2 ms** after `createSurface` names its catalog: localhost, cold or cached.

**On native, link the packages statically** (Linux and Android). Use the same C interface and descriptor, and
select the packages per app at build time. `dlopen` works with the same sources, but it allocates in the dynamic
loader (9.6 KB here). It also adds 2.7 KB per package and costs 24% more per frame. On Android every `.so` also
maps whole 16 KiB pages.

- **Private memories with records (linkage b)** work, but a frame takes 2.1× as long as with windows (2.7× the
  monolith), and each package is twice as large. They also force the core to answer every question a package
  might ask before it asks. Keep them for untrusted code, which JUI does not plan to load.
- **Position-independent side modules (linkage c)** are a close second on speed. Their size costs more: about
  190 B per package and a 480 B loader. They need a growable table. Keep them as the fallback if packages built
  outside JUI's release (third-party catalogs) ever matter.

All three linkages, both native variants and the monolith reference draw **the same frame**. Every run of every
build ended on display-list, focus and accessibility digest `2095197044`.

## The three linkages compared

The toy: a core (component table, scene, integer layout, display list of 56-byte quads, the SDK) and two packages:
- **basic**: Text, Button, Row;
- **chart**: a bar chart with a 4 KiB static pool.

The scene is one `createSurface` naming both catalogs. It holds a core Column with 48 Rows (Text, Button, Text) and
4 charts of 24 bars: 197 nodes, 852 quads. Per frame that is 392 package calls (measure and paint of 196 nodes)
and 2,224 calls back into the SDK. Times are Chrome medians of 15 navigations.

| | monolith (reference) | **(a) window** | (b) records | (c) side module |
|---|---|---|---|---|
| how | core and packages in one `.wasm` | one imported `WebAssembly.Memory` and `Table`; each package linked at its own `--global-base`/`--table-base`; packages import the SDK straight from the core instance; the core calls packages through the shared table | each package has its own memory; per tree level, the core sends a batch of node records and the package answers with draw/size records; JS copies both ways | `-fPIC`, `wasm-ld --experimental-pic --shared`; loader reads `dylink.0`, places data in a core-owned arena slot, grows the table, applies data relocations |
| core `.wasm` brotli | 2,651 (includes packages) | 2,260 | 2,496 | 2,272 |
| basic / chart `.wasm` brotli | — | **530 / 551** | 1,065 / 1,032 | 604 / 605 |
| total wasm brotli, files compressed alone | 2,651 | **3,341** | 4,593 | 3,481 |
| JS loader, minified brotli | 108 | **220** | 361 | 483 |
| per-package overhead beyond its code, brotli | — | **≈130 B** | ≈640 B (record shim) | ≈190 B |
| Chrome µs per frame | 11.12 | **14.20** | 30.39 | 14.33 |
| extra ns per boundary crossing, Chrome / node | — | **1.18 / 0.68** | 7.36 / 10.19 | 1.23 / 0.86 |
| records traffic per frame | — | — | 6 exchanges, 42,400 B copied | — |
| `createSurface` → both packages registered, Chrome cold / HTTP cache / Cache Storage | 0.18 / 0.04 / 0.03 ms | **1.17 / 0.49 / 0.48 ms** | 1.19 / 0.59 / 0.59 ms | 1.12 / 0.55 / 0.48 ms |
| linear memory | 6 pages | 7 pages, every window reserved up front | 6 pages + **1 page (64 KiB) per loaded package** | 7 pages: 64 KiB side arena (4 slots × 16 KiB) always reserved |
| no malloc, fixed memory | yes | **yes**: fixed memory, fixed table | yes, per module | data yes (arena); the table grows at load |
| a package bug can corrupt the core | — | yes (one memory) | **no** | yes (one memory) |
| packages built outside the release | — | no: needs a window in the table | yes | yes |

Notes on the table:
- **Brotli overhead.** "Per-package overhead" is the two package files minus the 825 bytes of brotli the same code
  adds to the monolith (2,651 − 1,826 for `core_only.wasm`), divided by two.
- **Load times.** They are on localhost, so network round trips are not included. "Compile" runs from `fetch` to
  the compiled module: 1.0–1.1 ms per package from the (local) network, 0.4–0.5 ms from the HTTP cache or Cache
  Storage. The two caches are equal here; neither turns compilation into a no-op for modules this small.
- **Monolith load.** Its 0.18 ms is the `core_load_static` call: nothing is fetched.

### Per module (bytes)

| module | raw | gzip -9 | brotli 11 | imports | exports | import section | export section | code | data | other |
|---|---|---|---|---|---|---|---|---|---|---|
| `monolith` | 6,226 | 2,884 | 2,651 | 0 | 10 | 0 | 158 | 5,652 | 249 | elem 14 |
| `core_only` (no packages) | 4,057 | 1,980 | 1,826 | 0 | 9 | 0 | 139 | 3,646 | 145 | |
| `core_window` | 5,297 | 2,496 | 2,260 | 2 | 21 | 49 | 314 | 4,588 | 216 | |
| `basic_window` | 944 | 586 | 530 | 13 | 1 | 243 | 17 | 545 | 48 | elem 12 |
| `chart_window` | 931 | 608 | 551 | 10 | 1 | 194 | 17 | 597 | 32 | start 1 (bss fill) |
| `core_records` | 5,996 | 2,739 | 2,496 | 1 | 12 | 17 | 187 | 5,476 | 181 | |
| `basic_records` | 2,377 | 1,125 | 1,065 | 0 | 5 | 0 | 63 | 2,152 | 47 | |
| `chart_records` | 2,100 | 1,088 | 1,032 | 0 | 5 | 0 | 63 | 1,901 | 31 | |
| `core_side` | 5,278 | 2,491 | 2,272 | 0 | 26 | 0 | 404 | 4,555 | 181 | |
| `basic_side` | 1,126 | 662 | 604 | 15 | 2 | 284 | 44 | 649 | 46 | dylink.0 15 |
| `chart_side` | 1,074 | 669 | 605 | 12 | 2 | 235 | 44 | 664 | 30 | dylink.0 16 |
| `sdk_only` (the toy SDK alone) | 1,707 | 921 | 822 | 0 | 14 | 0 | 194 | 1,296 | 132 | |
| `basic_selfcontained` (basic with the SDK compiled in) | 2,068 | 1,139 | 1,046 | 0 | 3 | 0 | 54 | 1,724 | 176 | |

- **What a package pays for the window linkage** is its import section: the names of the SDK functions it calls,
  `env.sdk_text_size` and so on, about 16 B each. Short import names (`import_name` attributes) would cut it further.
- **PIC code is 19% larger.** `basic_side`'s 649 B of code against `basic_window`'s 545 B: every static address
  becomes `global.get __memory_base` plus an add.
- **The record shim** (`records/shim_records.c`) is 1.3–1.6 KB of code in every package. It reimplements the SDK
  over the inbox and outbox.
- **The core's records dispatcher** adds 1.9 KB over `core_only`.

### Loaders (bytes)

| loader | raw | gzip -9 | brotli 11 | minified brotli 11 |
|---|---|---|---|---|
| `loader_monolith.js` | 249 | 167 | 126 | 108 |
| `loader_window.js` | 686 | 314 | 253 | **220** |
| `loader_records.js` (copies both ways, clamps lengths) | 1,230 | 495 | 433 | 361 |
| `loader_side.js` (reads `dylink.0`, grows the table, applies relocations) | 1,578 | 693 | 596 | 483 |

### Load and instantiate (median ms)

| source | linkage | core compile | core instantiate | basic compile | basic instantiate | chart compile | chart instantiate | `createSurface` → both registered |
|---|---|---|---|---|---|---|---|---|
| node, cold process | window | 0.25 | 0.25 | 0.22 | 0.07 | 0.26 | 0.03 | 0.37 |
| node, cold process | records | 0.23 | 0.14 | 0.21 | 0.16 | 0.34 | 0.07 | 0.50 |
| node, cold process | side | 0.25 | 0.09 | 0.21 | 0.17 | 0.35 | 0.04 | 0.48 |
| Chrome, network (fresh profile) | window | 0.79 | 0.23 | 0.97 | 0.06 | 1.06 | 0.02 | 1.17 |
| Chrome, network | records | 0.74 | 0.13 | 0.99 | 0.14 | 1.07 | 0.04 | 1.19 |
| Chrome, network | side | 0.67 | 0.09 | 0.88 | 0.19 | 1.03 | 0.03 | 1.12 |
| Chrome, HTTP cache (immutable, `transferSize` 0) | window | 0.40 | 0.16 | 0.43 | 0.02 | 0.43 | 0.01 | 0.49 |
| Chrome, HTTP cache | records | 0.43 | 0.05 | 0.50 | 0.05 | 0.52 | 0.03 | 0.59 |
| Chrome, HTTP cache | side | 0.37 | 0.06 | 0.46 | 0.05 | 0.48 | 0.02 | 0.55 |
| Chrome, Cache Storage | window | 0.69 | 0.17 | 0.38 | 0.02 | 0.44 | 0.01 | 0.48 |
| Chrome, Cache Storage | records | 0.65 | 0.06 | 0.43 | 0.06 | 0.54 | 0.03 | 0.59 |
| Chrome, Cache Storage | side | 0.68 | 0.06 | 0.35 | 0.05 | 0.43 | 0.02 | 0.48 |

The page measures with `performance.now()` while cross-origin isolated (5 µs steps). "Compile" runs from the fetch
call to the resolved `compileStreaming`; the two packages compile in parallel. The first frame, with 52 placeholders,
is drawn 0.02–0.17 ms after `createSurface` (median 0.08 ms in Chrome), before either package arrives.

### Frame cost (median µs per frame, 3,000 frames after 3,000 warm-up frames)

| runtime | monolith | window | records | side | native static | native dlopen |
|---|---|---|---|---|---|---|
| node 22 | 19.20 | 20.97 (+1.77) | 45.85 (+26.65) | 21.47 (+2.26) | | |
| Chrome 159 | 11.12 | 14.20 (+3.08) | 30.39 (+19.27) | 14.33 (+3.21) | | |
| x86-64, clang -O2 | | | | | 6.93 | 8.63 (+1.70) |

- **Per component.** The window linkage costs about 15 ns per package component per frame in Chrome (measure plus
  paint). 2,000 visible package components would add about 30 µs, 0.2% of a 60 Hz frame.
- **Real components do more work per call** than these toys, so the relative overhead shrinks.
- **The records linkage moves 42 KB per frame** for 196 components. Its cost is the copies and the per-batch JS
  calls, not the checks.

## The component SDK

Packages call the core for everything shared and never pass pointers. Every argument is an integer, a node handle
or a packed point or size (16 bits each). That one rule makes the same header work in all three linkages and
natively:
- (a) and (c) call the core directly;
- (b) answers the same calls from records, using `records/shim_records.c`;
- native static and `dlopen` call it directly.

The spike's surface (`sdk/jui_sdk.h`) is 13 functions plus one descriptor:

| group | spike functions | what 1.0 adds (estimate) |
|---|---|---|
| tree and data-model reads | `sdk_child_count`, `sdk_child`, `sdk_number(node, slot)`, `sdk_data_count`, `sdk_data_value` | typed property reads (bool, enum, string handle), bound text cells (`sdk_data_text`), data-model writes from inputs |
| layout primitives | `sdk_child_size`, `sdk_place(child, point, size)` | measure with constraints (max width, for wrapping), flex and grid helpers in the core so packages do not each implement them, scroll offsets and clips |
| text | `sdk_text_size(node, slot, style)`, `sdk_text_draw(node, slot, point, style)` | wrapped lines, ellipsis, caret and selection geometry for inputs |
| draw emit | `sdk_rect(point, size, box)` | icons by id, polylines and arcs for charts, clip push/pop |
| theme tokens | `sdk_token(token)`; box styles by id | state variants (hover, pressed, disabled, focus), density |
| focus and accessibility | `sdk_focus(node, point, size)`, `sdk_a11y(node, role, slot)` | states (checked, expanded, selected), value text, live regions |
| package entry | `SdkPackage { abi_hash, catalog_hash, component_count, components[] { measure, paint } }` | `event(node, input record)` per component, `sdk_action(node, name)`, per-node state words owned by the core (so snapshots and replay see them) |

**What importing saves.**
- **The toy.** `basic` with the SDK imported is 944 B raw and 530 B brotli. The same code with the toy SDK compiled
  in is 2,068 B raw and 1,046 B brotli: twice the size.
- **The real SDK.** It carries the text stack: stb_truetype at 9.2 KiB gz ([text-sizes.md](text-sizes.md)), a
  break table, icons and both themes. A package that could not import would duplicate at least 10–15 KiB gz each.
  That is also why (b) cannot be "self-contained packages": the core has to measure text for them.

**Rules that came out of building it.**
1. **No pointer in the SDK.** Strings stay in the core; a package names them by node and slot.
2. **Packages keep scratch only.** Long-lived per-node state belongs in core-owned slots, so replay and snapshots
   cover it. `chart_bar_heights` is recomputed every frame, so replay stays exact.
3. **No package touches the shadow stack.** `basic_window` and `chart_window` contain no `global.get`/`global.set`
   of `__stack_pointer`, so a package's stack can stay tiny. The spike reserves 1 KiB per window.

## Memory accounting

| | does a package's pool count only when loaded? | numbers |
|---|---|---|
| monolith | no: everything is in the one module | 6 pages |
| (a) window | **the budget counts every window from the start**; resident memory counts only touched pages | 7 pages for core (384 KiB) + basic (8 KiB) + chart (16 KiB) + 1 KiB null guard. Untouched pages are never resident: in node a 16 MiB `WebAssembly.Memory` added 0 KiB of RSS until written, and writing 1 MiB added 1,024 KiB |
| (b) records | yes, but rounded up to 64 KiB pages | 1 page per package even for 2 KB of code; the pools inside (24 KiB inbox, 16 KiB outbox, stack) are the price of records |
| (c) side | no: the core reserves the arena | 4 slots × 16 KiB in the core's bss; a package larger than its slot is refused |
| native static | no: all in `.bss` | `libjui_static.so` 331,904 B `.bss` (core 327,808 + chart pool 4,096) |
| native dlopen | yes, plus loader overhead | chart `.bss` 4,112 only when loaded; ld.so allocated 9,600 heap bytes for two packages (glibc `mallinfo2`) |

For the window linkage, the honest budget number is linear memory with every window. That is what the generator
computes from one table, so it can fail the build when the sum passes `linear_memory_bytes`.

## What survives and what breaks

**Window linkage (a).**
- **Survives:** no malloc anywhere, one fixed memory, one fixed table, no relocation, no PIC, and `call_indirect`
  across modules.
  - The core calls a package's function pointer through the shared table. Function pointers are table indices
    valid in every module, and the signature check is structural.
  - Each package's bss is zeroed by its own start function (`memory.fill`), so loading a package again starts clean.
- **Breaks or needs care:**
  - **Stack placement.** wasm-ld's default `--stack-first` puts a package's stack at address 0, inside the core's
    window, even with `--global-base`. Every package must link with `--no-stack-first`.
  - **The stack is per module.** A non-PIC link cannot import the core's `__stack_pointer`, so each package
    defines its own stack in its window. Scalar SDK packages leave it unused.
  - **Window overflow.** In the first build of this spike the core's data and stack reached address 345,392, but
    its window ended at 328,704. Its stack ran into the chart window, and the digests still matched by luck. The build now checks the top of
    every window module's stack against its window (`tools/check_windows.mjs`) and fails.
  - **No isolation.** A package bug can write over the core. The core checks the descriptor's address against the
    package's memory window and every function index against its table window. Packages are first-party, built in
    the same CI run and loaded by content hash.
  - **A window table change rebuilds every package after it.** That is fine for a monorepo release, and it rules
    out third-party packages.

**Records linkage (b).**
- **Survives:** static memory per module and full isolation.
- **Breaks:**
  - The SDK cannot pass anything by reference. The core has to precompute every answer a package might need: 6
    text sizes per node (2 slots × 3 styles), every child size and every data value. That is a protocol per question.
  - Container layout needs a round trip per tree level and package: 6 exchanges per frame here. Constraint-passing
    layout would double that.
  - Hit tests, text editing and virtualised lists asking for row heights become extra protocol.
  - The `memory` minimum of one 64 KiB page per package hurts the 1 MiB budget.

**Side modules (c).**
- **Survives:** static data, since the package lands in a core-owned arena slot. The SDK is still imported directly.
- **Breaks:**
  - The table must be growable (`--growable-table`) and grows at every load, a host-side allocation that never
    shrinks.
  - Data relocations run at load (`__wasm_apply_data_relocs`).
  - `--experimental-pic` is still flagged experimental in wasm-ld.

**Toolchain note.** wasm-ld 22.1.2 segfaulted (`ElemSection::writeBody`) on one link here: core + SDK + basic with
only `basic_package` exported (`basic_selfcontained.wasm`). Adding `--export-table` avoids it. Production rules
always import or export the table anyway.

## Loading rule

1. **Manifest.** The release build writes `manifest.json` (`tools/site.mjs`). It maps each catalog id to a package
   name and slot, a catalog hash and a content-hashed URL (`chart_window.466d0fb7f3b8.wasm`), and records the SDK's
   ABI hash. Hashed files are served `Cache-Control: public, max-age=31536000, immutable`; the manifest itself is
   not cached.
   - The client advertises exactly the manifest's catalog ids in A2UI's `supportedCatalogIds`.
2. **Prefetch.** When a surface record names catalogs, the render worker starts `compileStreaming(fetch(url))` for
   every catalog not loaded yet. That covers `createSurface`'s catalog and any `@catalogId` first seen on a
   component.
   - Simple, which knows its screens, may preload a package before the surface exists (the till: `pos` at boot).
3. **Placeholder.** Until a package registers, its nodes measure as a fixed placeholder box and draw a skeleton
   rect. Their children are not laid out. Accessibility should mark them busy (not built here).
   - The first frame of this spike shows 52 placeholders (48 Rows, 4 charts) and is replaced on the next frame
     after registration.
4. **Checks at registration** (`core_register`). Each is measured with a deliberately wrong build:
   - the ABI hash: FNV-1a of `jui_sdk.h` + `records.h`; a chart built against a changed header is refused (2);
   - the catalog hash: catalog id plus its component names in order; basic offered for the chart slot is refused
     (3 in records and side);
   - the descriptor and component array inside the package's memory window, and every function index inside its
     table window; basic linked for the basic window but offered for the chart slot is refused (4).
5. **Failure.** A package that fails to fetch, compile or check leaves its placeholders and reports an error
   record. The surface stays usable.

**The protocol binary** needs per catalog only its validation table: component names, required properties and
property types.
- The protocol spike's catalog struct already holds just names and required properties. The generic validator code
  is shared by every catalog.
- A catalog table is data of about 1 KB per catalog (estimate). All JUI catalogs together come to a few KB.
- **Splitting the protocol binary per catalog is not worth it.** Ship the tables inside the protocol binary, or as a
  data blob next to each package in the same manifest if third-party catalogs arrive.

## Native

The same `packages/basic.c` and `packages/chart.c` link into the core or into `.so` files, unchanged:
- **static:** `loader_static.c` registers `basic_package()` and `chart_package()`;
- **dlopen:** `loader_dlopen.c` uses `dlopen` + `dlsym("<name>_package")` + `core_register`. The executable exports
  only `sdk_*` (`--export-dynamic-symbol`), and each package exports only its entry (version script).

| x86-64 Linux, -O2 | µs per frame | load both packages | loader heap bytes | digest |
|---|---|---|---|---|
| static | 6.93 | 2.0 µs | 0 | 2095197044 |
| dlopen | 8.63 (+24%) | 86.9 µs | 9,600 | 2095197044 |

| `-Os`, stripped | x86-64 loaded sections | x86-64 file | arm64 Android loaded sections | arm64 file | arm64 gzip -9 |
|---|---|---|---|---|---|
| `libjui_core_only.so` (no packages) | 8,750 | 18,512 | 9,192 | 11,816 | 5,925 |
| `libjui_static.so` (core + both packages) | **11,205** | 18,592 | **11,471** | 14,080 | 7,160 |
| `libjui_core.so` (exports the SDK) | 9,729 | 18,560 | 10,211 | 12,824 | 6,318 |
| `libjui_basic.so` | 3,706 | 14,416 | 3,514 | 5,936 | 2,312 |
| `libjui_chart.so` | 3,143 | 14,392 | 2,877 | 5,440 | 2,146 |
| **dlopen total** | **16,578** (+5,373) | 47,368 | **16,602** (+5,131) | 24,200 | 10,776 |

- **Static linking adds 2.5 KB** of loaded sections for both packages. As `.so` files they add 7.8 KB:
  - each `.so` carries ELF headers, a dynamic section, `.dynsym`/`.dynstr` (500–670 B), relocations and unwind
    tables;
  - the core grows by 1 KB to export the SDK.
- **x86-64 files are page padded** (14 KB for 3.7 KB of content).
- **Android `.so` files use 16 KiB alignment** (`-z max-page-size=16384`, which NDK r29 and Play require). Each one
  maps at least two 16 KiB pages, and the RW page is private dirty: **at least 16 KiB of RSS per package**, before
  APK zip alignment padding.
- **Why one would pick each:**
  - **Static:** zero loader allocations, LTO across core and packages, direct calls, and one `libjui.so` for the APK
    rule (#37). Package choice moves to build time: a till build links basic + pos + overlays, a back-office build
    adds nav, table and chart.
  - **dlopen:** only for plug-ins shipped apart from the app, such as a Linux desktop install that adds a catalog
    later.
- **On Android, `dlopen` has no on-demand download story** short of Play Feature Delivery (Java, split APKs). The
  whole JUI APK target is ≤500 KB, so it buys nothing.
- **Android was built but not run.** It was built with NDK r29's clang 21 for `aarch64-linux-android28`, the build
  lane's API level, with `-z max-page-size=16384`. No device or emulator was used, so it has no Android frame or
  load times. On Android the packages need `DT_NEEDED libjui_core.so`, because `System.loadLibrary` loads the app's
  library `RTLD_LOCAL`. The build does that.

## Recommendation

### Linkage

| platform | linkage | why |
|---|---|---|
| web | **(a) fixed windows from one table** | smallest (≈130 B per package, 220 B loader), as fast as (c), every static rule holds, no experimental flags |
| web, later, if third-party catalogs must load | (c) side modules into core-owned arena slots | no build-time window, still direct SDK calls |
| untrusted code | (b) records in a separate memory, or a separate worker | isolation is the only thing it buys |
| Linux, Android | **static, packages chosen per app at build time** | no loader allocations, no per-`.so` pages, 24% faster calls |

`basic`, meaning A2UI's Basic catalog, is needed by every surface, so **link `basic` statically into the core**. It
keeps the package interface and descriptor, so moving it out later is a build flag. The window costs nothing at
run time for a package that is always there, and it saves one request on the critical path.

### The 1.0 inventory as packages (estimates)

The sizes are estimates, not measurements. They are scaled from the lead's monolith estimate for 1.0 (130–230 KB gz)
and from the component counts per plan milestone. The toy measured the overhead per package (≈130 B brotli, one
request), not the size of real components.

| package | catalog id (example) | components | gz estimate | window estimate | needed by |
|---|---|---|---|---|---|
| **core + basic** (one file) | A2UI Basic | records, tables, layout, text (stb), themes, icons, a11y, display list; Text, Row, Column, List, Card, Divider, Button, TextField, CheckBox, Icon, Image, Tabs, Modal, ChoicePicker, Slider, DateTimeInput | 60–110 KB | the rest of 1 MiB | every surface |
| `nav` | `jui/nav/v1` | NavHost, NavBar, NavigationRail, Drawer, Breadcrumb, Steps | 5–10 KB | 16 KiB | back office |
| `overlay` | `jui/overlay/v1` | Dialog, Sheet, Popover, Tooltip, Toast, Menu | 6–12 KB | 32 KiB | most screens; prefetch after first frame |
| `table` | `jui/table/v1` | DataGrid (sort, filter, virtual rows, fixed header, resize, pin, select, paging, inline edit, CSV), Descriptions, Statistic | 25–45 KB | 64 KiB | back-office lists |
| `chart` | `jui/chart/v1` | line, bar, area, pie/donut, scatter, heatmap, KPI + sparkline | 20–35 KB | 32 KiB | dashboards |
| `form` | `jui/form/v1` | Select, AutoComplete, date range, money input, Form layouts | 12–22 KB | 32 KiB | back-office edit screens |
| `display` | `jui/display/v1` | Calendar, Tree, Timeline, QRCode | 12–20 KB | 32 KiB | reservations, tickets |
| `pos` | `jui/pos/v1` | keypad, product tile grid, cart lines | 6–12 KB | 16 KiB | till |
| `vega` (0.7, optional) | VegaChart | Vega-Lite subset | 30–60 KB | 64 KiB | third-party agents |

**What a screen downloads:**
- **till:** core + basic + pos + overlay ≈ 72–134 KB;
- **back-office dashboard:** core + basic, then nav, table and chart as the surface names them ≈ 116–212 KB in
  total. The first frame needs only core + basic, so the 150 KiB budget holds for what blocks the first paint.

### Budgets for `budgets.json`

The shape keeps today's wasm32 target for core + basic and adds one entry per package. The numbers are the upper
ends of the estimates above, rounded. They are proposals: this pull request does not change `budgets.json`.

```json
"wasm32": {
  "artefact": "//platform/web:jui",
  "budgets": { "owned_ram_bytes": 1048576, "linear_memory_bytes": 1048576, "gz_bytes": 153600 },
  "packages": {
    "nav":     { "artefact": "//packages/nav:wasm",     "gz_bytes": 12288, "window_bytes": 16384 },
    "overlay": { "artefact": "//packages/overlay:wasm", "gz_bytes": 14336, "window_bytes": 32768 },
    "table":   { "artefact": "//packages/table:wasm",   "gz_bytes": 49152, "window_bytes": 65536 },
    "chart":   { "artefact": "//packages/chart:wasm",   "gz_bytes": 40960, "window_bytes": 32768 },
    "form":    { "artefact": "//packages/form:wasm",    "gz_bytes": 24576, "window_bytes": 32768 },
    "display": { "artefact": "//packages/display:wasm", "gz_bytes": 22528, "window_bytes": 32768 },
    "pos":     { "artefact": "//packages/pos:wasm",     "gz_bytes": 14336, "window_bytes": 16384 }
  }
}
```

Rules:
- **gz.** `gz_bytes` of the main artefact counts core + basic + the JS driver and loader.
- **Linear memory.** `linear_memory_bytes` counts the whole window table: core window, every package window and
  the null guard. The window generator fails the build past it.
- **Windows.** The windows above sum to 224 KiB. J14 puts the protocol binary in the same 1 MiB, and the protocol
  spike's state alone is 496 KB. The render core's window is what is left, and #10 and #94 must size their tables
  to fit it.
- **Native.** Android and Linux keep one artefact each, because the packages are linked in. Each app flavour gets
  its own measured artefact (`//platform/android:jui_till`, `jui_backoffice`).

## Tickets this creates or changes

This spike edits no issue. Proposed changes:

**New:**
1. **Component SDK v1** (0.1, core): `jui_sdk.h`, scalar and handle-based, with the ABI hash generated from the
   header, and the package descriptor. Every component ticket depends on it.
2. **Package windows** (0.3, build): one table generates the link flags and `windows.h`. The build fails on window
   overflow or when the total passes `linear_memory_bytes`. The table base goes per package.
3. **Buck2 rule `c_wasm_package`** (0.3, build): imported memory and table, `--no-stack-first`, window flags, an
   export list of one entry. The release step writes the content-hashed files and `manifest.json`.
4. **Web package loader** (0.3, platform:web): manifest, prefetch on surface records, `supportedCatalogIds` from
   the manifest, ABI/catalog/window checks, errors. It runs in the render worker of #92.
5. **Placeholder** (0.3, core): skeleton measure and draw for nodes of a catalog not yet loaded, and the busy state
   in the semantics tree (#45).
6. **Per-package budgets** (0.3, build): `budgets.json` `packages` entries, and `tools/budget` measures each
   package's gz and window.
7. **Native package selection** (0.2, build): static linking of packages, an app flavour lists its packages, one
   measured artefact per flavour.
8. **Catalog tables as data** (0.1, protocol): validation tables per catalog id generated from the catalog schema
   and shipped inside the protocol binary (#94).

**Changed:**
- **#10** (catalog registry): the registry maps catalog id → package slot and holds descriptors, with
  placeholders for slots not loaded yet.
- **#15** (layout): package containers measure through the SDK. The toy's bottom-up pass must gain constraints
  (max width for wrapping) in the SDK.
- **#17, #28, #29, #30** (Basic components): written against the SDK as the `basic` package, linked into the core.
- **#39–#43** (nav and overlays), **#48–#55** (table), **#56–#61** (chart), **#63–#69** (form, display, POS),
  **#75** (Vega): each catalog becomes a package with its own window and budget. Their benchmarks (#55, #79)
  include the boundary.
- **#24, #95, #92/#98** (web driver, render binary, workers): the render worker creates the shared memory and table,
  instantiates the core, then the packages. Records (#93) stay between the protocol and render binaries. Nothing
  between the core and its packages needs them.
- **#37** (APK ≤500 KB): one statically linked `libjui.so` per flavour, no package `.so` files.
- **#82** (freeze v1 catalog ids): freeze the catalog id → package mapping and the manifest format with them.
- **0.1 exit test** in `plan.md`: "≤150 KB gz wasm" means core + basic + JS, and packages have their own budgets.

## How the spike is built

```
spikes/packages/
  sdk/jui_sdk.h              the component SDK and package descriptor (the ABI hash covers it)
  packages/basic.c, chart.c  the two toy packages, written only against jui_sdk.h
  core/                      core.c (node table, scene, passes), sdk.c (SDK, display list, digest),
                             dispatch_direct.c (descriptors, function pointers) or dispatch_records.c (records),
                             bounds_open.c / bounds_window.c / bounds_side.c (where a descriptor may live)
  records/                   records.h (batch, entry, reply) and shim_records.c (the SDK over records)
  native/                    bench_main.c, loader_static.c, loader_dlopen.c, heap_glibc.c, heap_bionic.c
  web/                       loader_{monolith,window,records,side}.js, scenario.js (shared by node and Chrome),
                             bench.js + index.html (Chrome page)
  windows.tsv, catalogs.tsv  the one window table and the catalog list
  tools/                     generate.mjs (ABI and catalog hashes, windows.h, link flags), check_windows.mjs,
                             site.mjs (content hashes, manifest), node_bench.mjs, chrome_run.mjs, sizes.mjs, report.mjs
```

- **Frame order.** The core lays out bottom-up by tree level, then paints top-down. Within a level it handles its
  own nodes first, then each package's nodes in index order, so direct calls and record batches emit identical
  display lists.
- **Digest.** It is FNV-1a over the quads, the focus list and the semantics list.
- **Chrome runs.** Each run uses a fresh profile. Per linkage it makes three navigations:
  - network (and then storing the responses in Cache Storage);
  - HTTP cache, with `transferSize` 0 confirmed per file;
  - Cache Storage.
- **Toy simplifications.** Text is fixed-advance with one quad per glyph. Measure gets no constraints. Hit testing,
  input and IME are out of scope.

## Not measured, and why

- **Real network latency.** Every fetch is from localhost. On a real link each package adds a request; prefetch at
  `createSurface` overlaps it with core work, but a cold package costs at least one round trip after the surface
  is known. Simple can preload.
- **Resident memory inside Chrome.** Browsers do not attribute it per page. Residency was checked in node only.
- **Android times.** No device or emulator; the arm64 builds are size-only.
- **Firefox and Safari.** Not runnable headless here. Nothing used is browser-specific beyond `compileStreaming`,
  Cache Storage and imported `Memory`/`Table`, which all three ship.
- **Real components.** The package size table above is an estimate scaled from the plan, not measured.

## GPU safety record

- The pages never touch `navigator.gpu`: this spike measures wasm linkage, not rendering. Chrome still ran with the
  render spike's flags:
  - `--use-webgpu-adapter=swiftshader --use-vulkan=swiftshader --use-angle=swiftshader --enable-unsafe-swiftshader`;
  - headless, with a fresh throwaway `--user-data-dir` per run under the cache directory;
  - `VK_DRIVER_FILES` and `VK_ICD_FILENAMES` pinned to lavapipe, and `LIBGL_ALWAYS_SOFTWARE=1`.
- The runner refuses to start without the pin.
- No GPU was used by any native build.

## Reproduce

```bash
export JUI_PACKAGES_CACHE=/path/on/a/big/disk/jui-packages
JUI_NDK=/path/to/android-ndk-r29 TERSER=/path/to/terser RUNS=5 spikes/packages/run.sh
```

- **Optional inputs.** `JUI_NDK` adds the Android builds. `JUI_NDK_HOST_LIBS` names a directory holding
  `libxml2.so.2` when the host lacks it, because the NDK's `ld.lld` links against it. `TERSER` adds the minified
  loader sizes.
- **Output.** Everything lands in `$JUI_PACKAGES_CACHE/results/`. `report.md` holds every table above, with the raw
  JSON lines next to it.
- **Run time.** A full run takes under 20 s.
