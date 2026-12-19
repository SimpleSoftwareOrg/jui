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
- the **catalog hash** is the one definition of [records.md](records.md#catalog-tables): the first 8 bytes, big-endian, of the SHA-256
  of the catalog's JSON Schema file as read (`catalog.sh hash`, `0x765eb70eb1d6c3de` for nav). The protocol's generated tables carry it
  and put it in the `catalog` record; the package descriptor carries its low 32 bits (`<name>_catalog_hash`); the core binds a package
  only to a catalog whose hash has the same low word, so a package built for another version of the schema is never bound.

The protocol's validation tables of each catalog are generated from `catalogs/<name>/catalog.json` with this layout's slots
([records.md](records.md#catalog-tables)): `python3 -I tools/catalog/gen.py catalogs/<name>/catalog.json protocol/catalogs/<name>.c
<name> <(tools/packages/catalog.sh json catalogs/<name>/catalog.json)`. A pull request of the catalog lane that edits a schema
regenerates them with that command (the `<name>.c` file, and the `&protocol_catalog_<name>` entry of `protocol/catalogs/known.c`);
that covers generated output only, the generator stays the protocol lane's. `tools/catalog/tests/gen_test.sh` (CI `gate` job) fails
on a stale table and prints the command.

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
| core | - | 1024..1030144 | 1029120 | 1..257 | 32768 |
| nav | 0 | 1030144..1032192 | 2048 | 257..289 | 1024 |
| overlay | 1 | 1032192..1034240 | 2048 | 289..321 | 1024 |
| table | 2 | 1034240..1036288 | 2048 | 321..353 | 1024 |
| form | 3 | 1036288..1038336 | 2048 | 353..385 | 1024 |
| display | 4 | 1038336..1042432 | 4096 | 385..417 | 1024 |
| pos | 5 | 1042432..1044480 | 2048 | 417..449 | 1024 |
| chart | 6 | 1044480..1046528 | 2048 | 449..481 | 1024 |
| edit | 7 | 1046528..1048576 | 2048 | 481..513 | 1024 |
| total | | 0..1048576 | 1048576 of 1048576 (0 free) | 513 slots | |

The plan's window estimates (nav 16 KiB, overlay 32, table 64, form 32, display 32, pos 16: 192 KiB) do not fit beside the core in
1 MiB. Measured, a package is code plus about 150 bytes of constants: nav, overlay, table, form, pos, chart and edit each use 1.1 to 1.2
KiB of their window (a 1 KiB stack and the data), so their windows are 2 KiB; display uses 3.3 KiB (the QR encoder's codeword buffers and
symbol), so its window is 4 KiB. The eight take 18 KiB and leave the core 1,029,120 bytes: 996,352 after its 32 KiB stack, against
899,913 bytes it owns on wasm32 today (96,439 to spare). A package that grows past its window fails its link; widening a window takes the bytes from the core's row.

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
 "catalogs": {"io.github.simplesoftwareorg.jui.nav.v1": {"package": "nav", "slot": 0, "hash": "0x765eb70eb1d6c3de"}},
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
| nav | 1,630 | 12,288 | 1,168 | 2,048 |
| overlay | 2,184 | 14,336 | 1,200 | 2,048 |
| table | 2,701 | 49,152 | 1,168 | 2,048 |
| form | 3,624 | 24,576 | 1,232 | 2,048 |
| display | 5,514 | 22,528 | 3,328 | 4,096 |
| pos | 2,154 | 14,336 | 1,136 | 2,048 |
| edit | 799 | 6,144 | 1,120 | 2,048 |

## Not done yet

- `//catalogs/core:wasm` links the core into its window (`window_module(window = "core", closure = True)`), importing the shared memory and
  table, and exports the `jui_web_*` functions and every SDK function (`tools/sdk/check.sh` fails when one is missing). The page
  loads it (budget target `wasm32`) against the memory and table of the manifest's layout. The window module is
  71,786 B gz against 66,173 for `c_wasm`: with an imported memory wasm-ld writes `.bss` as zero bytes (1.1 MB raw). Dropping that
  segment after the link, with a start function that zero-fills the bss, would remove the difference.
- The protocol's generated tables for the package catalogs (#39) send each catalog's SHA-256 hash in its `catalog` record, the
  same hash `catalog.sh` derives, so the core binds nav, overlay, table, form and display to their packages over the real path.

## Package scenarios

The scenario runner registers native packages (`tools/scenario/src/packages.c`), so what a package draws without its stubs runs as
`scenarios/packages/<name>.jsonl`. Scenarios that need a stubbed SDK call wait in `catalogs/<name>/scenarios/`; moving them under
`scenarios/packages/` turns them on (their goldens are written then, with `UPDATE=1`). Each package's stubs for SDK calls that do not
exist yet are in one file, `packages/<name>/src/sdk_next.c`, each named after the call it stands for (see the catalog's spec).
