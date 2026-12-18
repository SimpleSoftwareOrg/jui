# JUI (Just UI): product plan draft for discussion

*2026-12-18 · owner accepted all recommendations the same day (J2: public repo, ELv2); J14–J20 and the measured numbers added after the 0.0 spikes · research report: [research-2026-12-18.md](research-2026-12-18.md) · earlier UI work: Simple branch `ui-plan`*

## 1. What JUI is

A UI library in C that renders **A2UI v1.0** (stable since Nov 2026) and adds what A2UI leaves out, as JUI-owned
catalogs: navigation, data tables, charts, rich inputs, theming. Static memory, Vulkan written under SC rules,
WebGPU from wasm on the web. Proven first over the A2UI path with JUI's own demo agent, scenario harness and gallery (J20); Simple (back office and till) integrates later.

## 2. What is possible and what is not

| Possible | Not possible, or not as stated |
|---|---|
| ≤1 MB **library-owned** CPU RAM, fixed pools (render spike: ~7 KiB state + 25 KiB code; protocol tables 485 KiB, to be tuned) | ≤1 MB **process** RAM: measured after the first 1080p frame: 58 MiB RSS on radv, 91 MiB on lavapipe, almost all driver |
| ≤1 MB on disk: web driver ~3 KB gz (measured), render core est. 55–110 KB gz at 0.1; text path 24.7 KiB br for Bulgarian + ASCII incl. the font (measured) | Complex scripts + CJK with shipped fonts inside 1 MB |
| All of A2UI v1.0 without forking; extensions as catalogs | Adding Table/navigation to the official Basic catalog (Google refused) |
| Vulkan under SC rules + Khronos SC emulation in CI | A real Vulkan SC driver on AMD, Intel, Mesa or Android (only NVIDIA ships one) |
| Everything created at startup | ...on Android: surface and swapchain die on pause/rotate, must be re-creatable |
| Shaders compiled offline (SPIR-V) for Vulkan | ...on the web: browsers compile WGSL at run time |
| C-only core on all platforms | No Java on Android: IME and accessibility need a small Java View |
| Full replay from logged inputs | Identical pixels across GPUs (compare display-list digests instead) |
| WebGPU in Chrome/Edge/Safari 26/Firefox Win+Mac | WebGPU in most Linux browsers (~15% working) → WebGL2 fallback later |

## 3. Architecture

Two binaries (owner decision J14, 2026-12-18). The **protocol binary** is the only code that touches JSON and
untrusted input. The **render binary** never parses: it reads fixed C structs straight out of the buffers it is
handed. They talk through binary event records over shared-memory rings.

```mermaid
flowchart LR
    ring1[(Ring: records in)]
    ring2[(Ring: action records out)]
    agent[Third-party A2UI agent] -- A2UI JSON --> proto
    simple[Simple server] -- binary records, no JSON --> ring1
    subgraph P[Protocol binary: wasm worker / native thread]
      proto[Streaming JSON tokenizer, id interning, validation, caps] --> ring1
      ring2 --> ser[Actions → A2UI JSON]
    end
    ser -- A2UI JSON --> agent
    ring1 --> tables
    subgraph R[Render binary: wasm worker with OffscreenCanvas / native thread]
      tables[(Component table + data model + binding index)] --> layout[Integer layout] --> dl[Display list, rebuilt per frame]
      layout --> hit[Hit test + focus]
      hit --> ring2
    end
    main[Main thread / platform: input, IME, clipboard, a11y DOM] -- input records --> hit
    R -- a11y + IME state --> main
    dl --> vk[Vulkan: Linux, Android]
    dl --> wg[WebGPU]
    dl -.-> cpu[CPU rasteriser: golden + fallback]
```

- **Records:** Simple's event header (length, kind, sequence, cause) + a fixed C struct + a variable tail for
  strings (offset and length into the tail). Both binaries are built from one generated header; the channel opens
  with a layout hash, and a mismatch is refused, as Simple's hashed catalogs do.
- **Trusted cast, checked bounds:** the receiver casts the buffer without parsing, but still checks in O(1) per
  record that the length fits, the kind is known, every offset and length stays inside the record and every index
  is below its cap. That is a few compares, and it keeps a bug in one binary from becoming memory corruption in
  the other.
- **Channel:** single-producer single-consumer rings in a SharedArrayBuffer on the web (needs COOP/COEP headers),
  falling back to transferred ArrayBuffers; plain shared memory between threads on native.
- **Where the disk saving comes from:** the render binary carries no JSON code. Simple speaks binary records
  directly, so a Simple client never downloads the protocol binary; only third-party agents need it, loaded lazily.
- **Budget per binary (J19):** the render binary (core + loaded package windows) ≤1 MiB owned RAM; the protocol
  binary ≤1 MiB on its own and only loaded for third-party agents, so a Simple client stays under 1 MiB in total.

### Component packages (J18)

The render binary is a core plus component packages, one per JUI catalog, fetched only when a surface needs them
(spike #108).

```mermaid
flowchart LR
    cs[createSurface names catalogs] --> pf[Prefetch packages by catalog id]
    subgraph W[Render worker: one WebAssembly.Memory]
      core[Core + Basic catalog<br/>SDK: tree, data, layout, text, draw, theme, focus, a11y]
      nav[nav window]
      tbl[table window]
      cht[chart window]
    end
    pf --> tbl
    pf --> cht
    core <-- direct calls, ~1.2 ns --> tbl
    core <-- direct calls --> cht
```

- **Web:** one shared linear memory; each package gets a fixed window assigned at build time from one table, so
  there is no relocation and no allocation, and the build fails if any window overflows. Packages import the
  core's SDK (13 integer/handle functions today) instead of carrying their own layout, text or drawing code; a
  package costs ~130 B beyond its own code, the loader ~220 B.
- **Loading:** a release manifest maps catalog id → package, catalog hash and content-hashed URL. The render worker
  prefetches when `createSurface` (or any `@catalogId`) names a catalog; nodes draw as placeholders until the
  package registers; registration checks the ABI hash, the catalog hash and that every index stays in its window.
  A failed package leaves placeholders and a usable surface.
- **Native:** the same C package interface, linked statically: one library per app (till, back office) with the
  packages it needs. dlopen only if a package ever ships apart from the app.
- **Basic** is linked into the core; the protocol binary keeps all catalogs' validation tables as data (~1 KB each).
- **Trade-off accepted:** a bug in a package can corrupt the core's memory (private memories would prevent it at
  ~5× the call cost); packages are first-party and graded by the same gate.

| Package | Est. gz | Window | Budget gz |
|---|---:|---:|---:|
| core + basic | 60–110 KB | rest of 1 MiB | 150 KiB (with JS) |
| nav | 5–10 KB | 16 KiB | 12 KiB |
| overlay | 6–12 KB | 32 KiB | 14 KiB |
| table | 25–45 KB | 64 KiB | 48 KiB |
| chart | 20–35 KB | 32 KiB | 40 KiB |
| form | 12–22 KB | 32 KiB | 24 KiB |
| display | 12–20 KB | 32 KiB | 22 KiB |
| pos | 6–12 KB | 16 KiB | 14 KiB |
| protocol binary | 25–60 KB | own 1 MiB | 60 KiB |

Fonts are separate cached chunks outside these budgets (J17).

- **Core = one pure fold:** `apply(state, message or input) → state`, in place on static arenas. Fuzz and CBMC target.
- **Renderer:** instanced quads (rects, rounded rects, borders, glyphs, icons) from one WGSL source;
  naga → SPIR-V offline for Vulkan; WGSL as-is for WebGPU.
- **Text (J15, J17):** MSDF at every size, built on the client from font outlines (stb_truetype parser + JUI's C
  generator, byte-identical to LUI's fontc). Nothing precomputed ships: metrics and kerning come from the font, a
  ~256 KiB GPU atlas holds only the glyphs on screen. A first screen costs ~21–33 ms of generation, spread over
  frames and done in the render worker. Built with `-ffp-contract=off` so native and wasm produce the same bytes.
  Latin + Cyrillic + Greek need no shaper.
- **Fonts (J17):** Noto Sans (Ant) and Roboto (Material), served same-origin as per-script chunks (Latin 14 KiB,
  Cyrillic 15 KiB brotli) at content-hashed immutable URLs, preloaded with the wasm, other scripts on demand;
  cached on disk natively. Browser `fillText` (web) and system fonts (Android, Linux) are fallbacks only, logged as
  not replayable. The replay log header names every face by SHA-256. User-uploaded fonts come after 1.0.
- **Limits:** fixed caps per table, refused with A2UI's own error codes, advertised under a JUI extension key.

### Event sourcing on the client: log inputs, recompute the rest

- The earlier UI plan stored the display list as events: 21–35 MB/day, 2 fsyncs per frame. Too much for a client.
- A2UI puts every decision on the agent side, so Simple's server log already holds everything except raw input.
- The client keeps a 64 KB input ring (~20 KB/h till, ~85 KB/h back office, estimates) plus a periodic snapshot;
  every `action` carries a digest of the screen the user saw. Replay = server log + input ring → same state.
- Kept: pure modules, time and input only as records, integer layout, full replay. Given up: durable client log
  (it is a ring), per-frame group commit; replay needs the identical build (hash in the log header).

## 4. Themes

| Theme | Use | Status |
|---|---|---|
| **Ant Design** (light, dark, compact) | back office: 32 px controls, dense tables and forms | 1.0, fully maintained |
| **Material 3** (touch, comfortable, compact) | till and touch: 48 dp targets, rail, FAB | 1.0, fully maintained |
| Carbon or a Fluent-like set | optional third, tokens only, no own draw code | after 1.0 or never |
| Atlassian, Polaris, Salesforce, Apple, GOV.UK | — | licences block shipping |

How: DTCG 2025.10 token files → build-time resolver (Ant seed algorithms, Material HCT) → `static const` C tables,
~1–2.5 KB per theme mode. One component set; a few per-theme "skins" (Material ripple and floating label, Ant
table header). Icons: 150–300 curated glyphs compiled to path data. Liquid-glass style effects excluded.

## 5. Versions (= GitHub milestones)

Each version has one exit test. Sizes and RAM are measured in CI from 0.1 onward and may never grow without a
recorded decision.

| Version | Scope | Exit test |
|---|---|---|
| **0.0 Spikes** | compiled sizes of the text stack (stb_truetype, trimmed FreeType, kb_text_shape, SheenBidi); RAM of a minimal Vulkan app on lavapipe (real GPU only with your OK); naga/Tint WGSL round trip; wasm + WebGPU hello with no Emscripten | numbers replace the estimates in §2 |
| **0.1 MVP** | A2UI v1.0 parser into fixed tables; createSurface, updateComponents, updateDataModel, deleteSurface, action; Text, Row, Column, List (templates), Card, Divider, Button, TextField, CheckBox, Icon; Ant light + dark; Linux Wayland + Vulkan and web WebGPU; input ring + action digest + CI replay | A2UI conformance (validator, message processor, data model) green; ≤1 MiB owned RAM and core + basic + JS ≤150 KiB gz in CI; one Simple till screen driven by an agent |
| **0.2 Android + Material** | full Basic catalog, functions and checks, both RPC directions; Material 3 theme + densities; Android NativeActivity + Vulkan + Java IME view | full conformance suite; APK ≤500 KB; theme switch changes no component |
| **0.3 Navigation** | JUI `nav` catalog (NavHost, NavBar, Rail, Drawer, Breadcrumb, Steps, route + back stack in the data model); Dialog, Sheet, Popover, Tooltip, Toast, Menu; web and Android accessibility | multi-page back-office flow usable by keyboard and TalkBack |
| **0.4 Data table** | JUI `table` catalog: sort, filter, virtualisation, fixed header, resize, pin, select, paging, inline edit, CSV; Descriptions, Statistic | 100k rows scroll at frame rate, RAM flat in row count |
| **0.5 Charts** | JUI `chart` catalog: line, bar, area, pie/donut, KPI + sparkline, scatter, heatmap | dashboard from the demo agent |
| **0.6 Forms + POS** | Select, AutoComplete, date range, money input, Form layouts, Calendar, Tree, Timeline, QRCode, POS kit (keypad, product tiles, cart) | a full till flow from the demo agent runs on all platforms (Simple's till later) |
| **0.7 Reach** | Linux AT-SPI; CLDR number/date/plural tables; WebGL2 fallback; optional VegaChart subset | a back-office flow from the demo agent runs on all platforms; Linux Chrome without WebGPU works |
| **0.8 Hardening** | fuzzing, CBMC proofs on fold/binding/layout/hit, perf budgets, WCAG 2.1 AA audit of consumer flows | no open crash or replay-divergence bugs |
| **1.0** | ~45–55 components, 2 themes, 3 platforms, declared limits, stable `v1` catalog ids, the UI-library basics of §5a | size, RAM and conformance gates hold for one release cycle |

### 5a. UI-library basics (added 2026-12-18, J20)

A2UI says what to show; a UI library still owes the user how it behaves. These run alongside the catalogs:

| Version | Basics |
|---|---|
| 0.1 | A2UI scenario harness (messages + input script → actions, data model, digests, goldens) natively and in headless Chrome; component gallery from the demo agent |
| 0.2 | text editing (caret, selection, word/line navigation, clipboard, composition); undo/redo stack for local edits; interaction states (hover, pressed, focus-visible, disabled, read-only, loading, error); scrolling |
| 0.3 | selection model for collections; keyboard shortcuts and command routing; text scale, high contrast, reduced motion; context menus and long press |
| 0.4 | drag and drop reordering with a keyboard alternative |
| 0.5 | motion: transitions driven by tokens, replayable from input time |
| 0.6 | responsive layout: breakpoints and density per window size |

Accessibility runs through every version (0.1 focus order, 0.3 web/Android trees, 0.7 AT-SPI, 0.8 audit).

Mac/iOS later: portability flag on, MoltenVK-safe features only, WGSL source (naga → MSL), window code behind a seam.

## 6. Decisions (accepted by the owner 2026-12-18)

| # | Question | Decision |
|---|---|---|
| J1 | What does "≤1 MB RAM" count? | library-owned CPU memory; GPU buffers (~1–2 MB) and driver reported separately |
| J2 | Repo, org and licence | new public repo `SimpleSoftwareOrg/jui`, Elastic License 2.0 like Simple |
| J3 | Build and gate | Buck2 like Simple, graded by c-rigor-gate from the first commit |
| J4 | Scripts for 1.0 | Latin, Cyrillic, Greek; complex scripts as a later build option |
| J5 | Web text | ship our own font (deterministic replay) over browser `fillText`; refined by J17 |
| J6 | Themes | Ant first (0.1), Material second (0.2), no third before 1.0 |
| J7 | Earlier `ui-plan` in Simple | JUI supersedes it; reuse its WGSL shaders, SC stack and Rust reference; drop "stored display list" (UR5) |
| J8 | Client log | input ring + digest per action; ring uploads on crash or on request |
| J9 | Charts | own simple `chart` catalog first, VegaChart subset later |
| J10 | Android | min API 29 (system fonts), hand-written Java view for IME + a11y |
| J11 | Linux windowing | Wayland only; X11 only if a real device needs it |
| J12 | Upstream | ~~file the limits proposal and table catalog with Google~~ superseded by J20: nothing external for now |
| J13 | Real-GPU measurements in 0.0 | yes (approved 2026-12-18), small, lavapipe first |
| J14 | Parser placement (owner, 2026-12-18) | two binaries: protocol (JSON ⇄ binary records) and render (binary records only), worker-to-worker on the web, threads on native; trusted struct cast with O(1) bounds checks |
| J15 | Text rendering (owner, 2026-12-18) | MSDF only, at all sizes, generated on the client from font outlines (spike #103); accepted: softer 12–16 px text and ~2 frames of first-screen generation |
| J16 | LUI code (owner, 2026-12-18) | LUI-derived code may come into JUI under ELv2: WGSL rounded rect/coverage/shadow, the CPU raster design, the replay digest |
| J17 | Fonts (owner, 2026-12-18) | Noto Sans for Ant, Roboto for Material; same-origin per-script chunks, cached; system and browser fonts as logged fallbacks; uploads after 1.0 |
| J18 | Component packages (owner, 2026-12-18) | one package per catalog; web: fixed windows in one shared memory, prefetched on createSurface, placeholders until loaded; native: static linking per app; Basic in the core |
| J19 | RAM budget (owner, 2026-12-18) | ≤1 MiB owned RAM per binary: render (core + package windows) and protocol separately |
| J20 | Focus (owner, 2026-12-18) | prove JUI over the A2UI path with its own demo agent, scenarios and gallery; Simple integration moves to a later milestone; no upstream proposals or other external work for now; add the UI-library basics of §5a |
