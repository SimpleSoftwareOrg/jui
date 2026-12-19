# Component packages: windows, build and release

*Tickets #113, #114, #117 · plan §3 "Component packages", decisions J18 and J19 · spike: [spikes/packages.md](spikes/packages.md)*

Every JUI catalog but Basic ships as a package: one C library under `packages/<name>/`, written against the component SDK
([sdk.md](sdk.md)), and its catalog under `catalogs/<name>/`. Natively an app links the packages it needs statically. On the web each
package is its own `.wasm`, loaded into a fixed window of the render worker's one linear memory (the web loader, `platform/web/js/packages.js`).

| Path | What |
|---|---|
| `catalogs/<name>/catalog.json` | the catalog: an A2UI v1.0 catalog document with a JUI catalog id (`io.github.simplesoftwareorg.jui.<name>.v1`) |
| `catalogs/<name>/BUCK` | `:wasm`, the package's web module (`window_module`) |
| `catalogs/windows.tsv` | the one window table |
| `catalogs/BUCK` | `:release`, the content-hashed modules and `manifest.json` (`package_release`) |
| `packages/<name>/` | the package library: `<name>.h` declares `<name>_package()`, the descriptor; `src/catalog.h` is generated |
| `tools/packages/` | the generators, the link and its window check, the release step, their tests |

`catalogs/` holds no C and is not graded; `packages/` is graded like every library.

## Catalogs

`tools/packages/catalog.sh` reads a catalog document the way the binary records need it:

- a component's **type index** is its place in `components`;
- a property's **slot** is its place among the component's properties, leaving out `component`, `weight` (slot 7 of every component),
  and the child references (`child`, `children` and every property of type `Child` or `ChildList`), which become children records in
  that order. At most 7 slots per component;
- an enumeration value reads as its index plus one through `sdk_number` (0: absent);
- the **catalog hash** is the CRC-32 (`cksum`) of that layout (the id, then each component with its slots), cut to 31 bits. The package
  descriptor carries it; the protocol puts it in the `catalog` record; the core binds a package only to a catalog with the same hash, so a
  renamed or reordered property can never reach a package built for the old layout.

`catalog.sh header catalogs/<name>/catalog.json <name>` writes `packages/<name>/src/catalog.h` (kinds, slots, enumeration values,
the hash); `catalog.sh json` gives the same model as JSON for the protocol's validation tables and the scenario compiler.

## Windows

`catalogs/windows.tsv` lists, in order, `core` and then one row per package: its memory bytes (data, static pools and its stack), its
function table slots and its stack bytes. `tools/packages/windows.sh` lays them out after a 1 KiB null guard and the table's null
entry, each window after the one before. Its modes give the link flags of one window, the JSON layout for the manifest, a report, and
`core/src/windows.c`, the table `jui_core_windows` that `jui_web_package_register` checks a descriptor against. A package's slot
(`jui_web_package_register(slot, descriptor)`) is its row's place among the packages.

The windows together must fit the render binary's linear memory budget (`budgets.json`, `wasm32`, `linear_memory_bytes`, 1 MiB by J19);
`tools/packages/check.sh` (CI, job `gate`) fails past it and when a generated file is stale. Adding a package therefore takes its window
from the core's.

| window | slot | memory | bytes | table | stack |
|---|---|---|---|---|---|
| core | - | 1024..1036288 | 1035264 | 1..257 | 32768 |
| nav | 0 | 1036288..1040384 | 4096 | 257..289 | 1024 |
| overlay | 1 | 1040384..1044480 | 4096 | 289..321 | 1024 |
| table | 2 | 1044480..1048576 | 4096 | 321..353 | 1024 |
| total | | 0..1048576 | 1048576 of 1048576 | 353 slots | |

The plan's window estimates (nav 16 KiB, overlay 32, table 64, form 32, display 32, pos 16: 192 KiB) do not fit beside the core in
1 MiB. Measured, a package is code plus about 150 bytes of constants: nav, overlay and table each use 1.2 KiB of their window (a 1 KiB
stack and the data), so every package window is 4 KiB. Six of them take 24 KiB and leave the core 1,022,976 bytes: 990,208 after its
32 KiB stack, against 987,651 bytes it owns on wasm32 today (2,557 to spare). A package that grows past its window fails its link; widening a window takes the bytes from the core's row.

## Build

`window_module` (`tools/packages/package.bzl`) compiles the package library for wasm32 through the gate's transition and links the
archive of that library only, with the gate's string functions, through `tools/packages/link.sh`:

- `--import-memory --import-table`, the whole shared memory as minimum and maximum, `--global-base` and `--table-base` of the window,
  the window's stack size. wasm-ld 19 puts the stack right after the data, so the module's top is its initial stack pointer;
- the package library depends on `//core/frame` natively (where the SDK is defined); the window module leaves the SDK undefined, so it
  becomes the module's imports. Every function import must be an SDK function (`env.sdk_*`);
- `tools/packages/window.awk` then reads the module: imported memory of the right size, data and stack inside the window, functions
  inside the table window. Anything outside fails the build, naming the overflow in bytes. `tools/packages/tests/link_test.sh` links a
  package whose pool is larger than its window and checks that it fails.

The same rule can link the core itself (`window = "core"`), once the core imports the shared memory (see "Not done yet").

## Release

`package_release` copies each package module to `<name>.<12 hex of its SHA-256>.wasm` (served immutable) and writes `manifest.json`
(never cached), the format the web loader reads:

```json
{"layout": {"memoryBytes": 1048576, "memoryPages": 16, "tableSlots": 289, "windows": [...]},
 "supportedCatalogIds": ["https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json", "io.github.simplesoftwareorg.jui.nav.v1"],
 "catalogs": {"io.github.simplesoftwareorg.jui.nav.v1": {"package": "nav", "slot": 0, "hash": 62211560}},
 "packages": {"nav": "nav.<hash>.wasm"}, "sha256": {"nav": "<full digest>"}}
```

`supportedCatalogIds` is what the client advertises to an agent: Basic, in the core, and every package of the release. The web page
(`platform/web/demo.js`) reads the release at `catalogs/manifest.json` next to it unless `?packages=` names another manifest (an empty
value turns packages off), and the protocol worker sends the A2UI v1.0 `a2uiRendererCapabilities` object,
`{"1.0": {"supportedCatalogIds": [...]}}`, as a query parameter of that name on the stream request and on every action POST (see
[web-driver.md](web-driver.md)).

## Budgets

Each package is a target of `budgets.json` (`package_<name>`) with `"window": "<name>"`. `tools/budget/measure.sh` reports, besides the
sizes, `window_bytes` (its row in the table) and `window_used_bytes` (data and stack). The core's `total_gz_bytes` (core + Basic + JS)
stays the 0.1 exit number; packages are budgeted apart.

| package | gz | budget gz | window used | window |
|---|---:|---:|---:|---:|
| nav | 1,632 | 12,288 | 1,152 | 4,096 |
| overlay | 2,183 | 14,336 | 1,184 | 4,096 |
| table | 2,686 | 49,152 | 1,152 | 4,096 |

## Not done yet

- The core still links with its own memory (`//platform/web:jui`, the gate's `c_wasm`, 16 pages). For packages to load into it, the
  core must import the shared memory and table and stay inside its window: link it with `window_module(window = "core", exports = [...])`.
  Tried locally with `window_module(window = "core", closure = True, deps = ["//core:core"], exports = [the jui_web_* and sdk_*
  functions])`: it links, data end at 988,176 and stack top at 1,020,944 (the window then ended at 1,040,384; now 1,036,288), 26 table slots of 256; stripped
  53,341 B gz against 51,648 for today's `c_wasm` core. The difference is `.bss`, which an imported memory makes wasm-ld write as
  zero bytes (1.1 MB raw); a start function that zero-fills the bss (bulk memory) would remove it.
- The core calls a registered package's `measure` and `paint` (#161), not yet its `constrain` and `event`, and resolves type and
  property names only for Basic; the protocol puts 0 in `catalog_hash`. Until those land, package components arriving by name draw
  as placeholders, and package controls take no input.

## Package scenarios

The scenario runner registers native packages (`tools/scenario/src/packages.c`), so what a package draws without its stubs runs as
`scenarios/packages/<name>.jsonl`. Scenarios that need a stubbed SDK call wait in `catalogs/<name>/scenarios/`; moving them under
`scenarios/packages/` turns them on (their goldens are written then, with `UPDATE=1`). Each package's stubs for SDK calls that do not
exist yet are in one file, `packages/<name>/src/sdk_next.c`, each named after the call it stands for (see the catalog's spec).
