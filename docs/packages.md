# Component packages: windows, build and release

*Tickets #113, #114, #117 · plan §3 "Component packages", decisions J18 and J19 · spike: [spikes/packages.md](spikes/packages.md)*

Every JUI catalog but Basic ships as a package: one C library under `packages/<name>/`, written against the component SDK
([sdk.md](sdk.md)), and its catalog under `catalogs/<name>/`. Natively an app links the packages it needs statically. On the web each
package is its own `.wasm`, loaded into a fixed window of the render worker's one linear memory (the web loader, `createPackageLoader` in `platform/web/js/render_host.js`).

> **Changed for everybody who serves the web core (#265): ship `regex.<hash>.wasm` too.** It lies beside the packages in the release and is
> listed in its `manifest.json`. It holds the regular expressions of the core, about 6.6 KB with gzip, and also an app without packages
> needs it. If it is missing, checks with a pattern are no longer judged on the page: every value passes, buttons act, and only the agent
> judges. The page then says so: a line in the console and a message to `onMessage`, `{ type: 'package', catalog: 'regex', loaded: false, reason }`.

## The regular expressions as a late file

The web core has no regular expressions of its own. When a frame first judges a check with a `regex` call, the core asks for the file by the
name `regex`, as it asks for a package by its catalog id ([web-driver.md](web-driver.md#package-loader-115)). A page without a pattern never
loads it. Android and Linux have it built in.

- **Until it is there, a pattern passes:** nothing is red, a button acts at once, and the agent judges what it gets, as it must anyway. The
  same holds for ever when the file does not come. So there is no state in which a button could stay shut.
- **When it comes** the page is drawn anew with the true verdicts. On a slow line that is about one round trip after the fields stand.
- **After that** a judgement costs what it always did: the same code in the same memory.
- **A recording says when it came:** bit 30 of the mask in a package entry (`jui_eval_no_regex`) means "not there yet", and a replay holds the
  expressions back until then. Recordings from before have 0 there and are played with them from the start.
- **Check what you serve:** `tools/packages/release_check.sh DIR` fails when a file of the manifest is missing in the release or is not the
  one whose hash the manifest names. The site build and the web tests run it.
- The module is `//catalogs/regex:wasm`, a `window_module` with `part = True`: it has a window but no catalog, so it stands in `catalogs` of the
  manifest under its own name, without a hash, and not in `supportedCatalogIds`. Its limit is `package_regex` in `budgets.json`.

| Path | What |
|---|---|
| `catalogs/<name>/catalog.json` | the catalog: an A2UI v1.0 catalog document with a JUI catalog id (`io.github.simplesoftwareorg.jui.<name>.v1`) |
| `catalogs/<name>/BUCK` | `:wasm`, the package's web module (`window_module`) |
| `catalogs/windows.tsv` | the one window table |
| `catalogs/unexported.txt` | the SDK functions the web core does not export, because no package calls them |
| `catalogs/hover.tsv` | what every part of every component does under the mouse; a new component needs its rows ([scenarios.md](scenarios.md#hover)) |
| `catalogs/motion.tsv` | what moves when a component changes its state, and for how long; a new component needs its rows ([scenarios.md](scenarios.md#motion)) |
| `tools/scenario/gestures.tsv` | what a slide, a swipe, a hold, a double tap and Enter do with a component; a new component needs a place in a row for each ([gestures.md](gestures.md)) |
| `catalogs/BUCK` | `:release`, the content-hashed modules and `manifest.json` (`package_release`) |
| `packages/shared/` | no package: what several packages link, such as the words of `tone` and `sign` ([catalogs/work.md](catalogs/work.md)) |
| `packages/<name>/` | the package library: `<name>.h` declares `<name>_package()`, the descriptor; `src/catalog.h` is generated |
| `tools/packages/` | the generators, the link and its window check, the release step, their tests |

`catalogs/` holds no C and is not graded; `packages/` is graded like every library.

## Catalogs

`tools/packages/catalog.sh` reads a catalog document the way the binary records need it:

- a component's **type index** is its place in `components`;
- a property's **slot** is its place among the component's properties, leaving out `component`, `weight` (slot 7 of every component),
  and the child references (`child`, `children` and every property of type `Child` or `ChildList`), which become children records in
  that order. The first 7 take slots 0 to 6, the next 8 take slots 8 to 15 (slot 7 stays `weight`), so at most 15 per component;
- an enumeration value reads as its index plus one through `sdk_number` (0: absent). The values stand in the property's `enum`, also behind
  a `$ref` into the catalog's `$defs` and in a branch of `anyOf`: a word that may also be bound, and then arrives as text;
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
`tools/packages/check.sh` (CI, job `gate`) fails past it and when a generated file is stale. The shared memory is as many 64 KiB pages
as the windows need; what is left below 1 MiB is the **free pool**.

| window | slot | memory | bytes | table | stack |
|---|---|---|---|---|---|
| core | - | 1024..1005568 | 1004544 | 1..257 | 32768 |
| nav | 0 | 1005568..1006592 | 1024 | 257..289 | 256 |
| overlay | 1 | 1006592..1007616 | 1024 | 289..321 | 256 |
| table | 2 | 1007616..1012736 | 5120 | 321..353 | 256 |
| form | 3 | 1012736..1013760 | 1024 | 353..385 | 256 |
| display | 4 | 1013760..1016832 | 3072 | 385..417 | 256 |
| pos | 5 | 1016832..1017856 | 1024 | 417..449 | 256 |
| chart | 6 | 1017856..1018880 | 1024 | 449..481 | 384 |
| edit | 7 | 1018880..1019904 | 1024 | 481..513 | 256 |
| log | 8 | 1019904..1020928 | 1024 | 513..545 | 256 |
| dock | 9 | 1020928..1022976 | 2048 | 545..577 | 256 |
| regex | 10 | 1022976..1036288 | 13312 | 577..581 | 256 |
| work | 11 | 1036288..1037312 | 1024 | 581..613 | 256 |
| code | 12 | 1037312..1038336 | 1024 | 613..645 | 256 |
| track | 13 | 1038336..1039360 | 1024 | 645..677 | 256 |
| mark | 14 | 1039360..1040384 | 1024 | 677..709 | 256 |
| total | | 0..1040384 | 1040384 of 1048576 (8192 free) | 709 slots | |

### Sizing: measured use, headroom and the free pool

A window holds the module's data and then its stack (wasm-ld places the stack after the data). The stack a package reserves is sized
from the deepest stack its own code can reach: `tools/packages/stack.awk` reads the module's disassembly, takes each function's frame
(what its `__stack_pointer` prologues take; one it cannot read fails the link) and follows the direct calls; an SDK call runs on the core's stack. Packages keep almost everything in
wasm locals: the deepest is 208 bytes (table's sort edit), so a package reserves 256; the chart's is 368, a pie with its
tooltip (#1785), and it reserves 384. The link checks it
(`tools/packages/link.sh` with the pinned `llvm-objdump` and `llvm-nm`): a package whose deepest stack passes its `stack_bytes`, or
that calls through the table (its depth would be unknown), fails to link. Measured on 2026-12-19 with the SDK text reading, the core evaluator and the DataGrid's view (`tools/packages/headroom.sh`):

| window | bytes | data | stack reserved | stack deepest | used | headroom |
|---|---:|---:|---:|---:|---:|---:|
| core | 967,680 | 868,304 | 32,768 | 2,832+ | 901,072 | 66,608 |
| nav | 1,024 | 240 | 256 | 0 | 496 | 528 |
| overlay | 1,024 | 176 | 256 | 0 | 432 | 592 |
| table | 5,120 | 3,824 | 256 | 208 | 4,080 | 1,040 |
| form | 1,024 | 208 | 256 | 128 | 464 | 560 |
| display | 3,072 | 2,304 | 256 | 32 | 2,560 | 512 |
| pos | 1,024 | 112 | 256 | 0 | 368 | 656 |
| chart | 1,024 | 320 | 384 | 368 | 704 | 320 |
| edit | 1,024 | 96 | 256 | 0 | 352 | 672 |
| dock | 2,048 | 1,536 | 256 | 176 | 1,792 | 256 |
| work (stubs) | 1,024 | 176 | 256 | 0 | 432 | 592 |
| code (stubs) | 1,024 | 64 | 256 | 0 | 320 | 704 |
| track (stubs) | 1,024 | 80 | 256 | 0 | 336 | 688 |
| mark (stubs) | 1,024 | 80 | 256 | 0 | 336 | 688 |
| free pool | 65,536 | | | | | |

The core's deepest stack counts its direct calls only (`+`: it calls the components through the table), so it keeps its 32 KiB. Rules:

- A package window is its data and its 256-byte stack rounded up to whole KiB with at least 512 bytes to spare. Table has 5 KiB: its
  view of up to 256 rows (the row order and an 8-byte sort key per row, 2.5 KiB) and its buffers for the sort, filter and cell texts.
- Each package has a window of its own because a page keeps every package that it has loaded, and any two can stand on one page: panels of a dock
  show `work`, `code`, `track` and `mark` side by side. Those four have 1 KiB each, what the first rule gives their stubs; a part that needs
  more takes it from the pool with its own pull request.
- The window of `regex` (13 KiB: its workspace for one judgement is 11 KiB) came out of the core's, where that workspace lay before (#265).
- The core window took 20 KiB from the pool when the core evaluator (#323) and the SDK text reading (#259) left it 46 KiB. The headroom
  of 64 KiB it had then is used up; it took 24 KiB more for text fields of 4 KiB (#611), wrapping rows (#1127) and a press that waits (#1284).
- A new package, or a window that must grow, takes its bytes from the free pool: add or change its row, keep the order (a package's
  slot is its row's place), and the windows after it move. The core grows the same way. The pool is not memory of its own: the
  shared memory is 16 whole pages (1 MiB), as it was before the core took those 24 KiB.
- The core has 16 package slots (`jui_core_package_slots`, the protocol's catalog cap `records_cap_catalog`; `MAX_SLOTS` here), 15 of
  them taken, one by `regex`. Of the 16 catalogs 15 are taken too, one by Basic: one package more has a place in both. A slot costs
  8 bytes of read-only data (its window in `jui_core_windows`); an unused slot has an empty window and refuses a descriptor (`bounds`).
  A new package adds its row and takes its window from the free pool as above.
- CI prints `tools/packages/headroom.sh` for every window module (job `build wasm32`, step summary) and fails when a module does not
  fit its window or its stack its reserve; `budgets.json` holds each package's window (`window_bytes`, `window_used_bytes`).

## Build

`window_module` (`tools/packages/package.bzl`) compiles the package library for wasm32 through the gate's transition and links the
archives of its `deps` only (the library, and `//packages/shared:shared` where it uses it), with the gate's string functions, through `tools/packages/link.sh`:

- `--import-memory --import-table`, the whole shared memory as minimum and maximum, `--global-base` and `--table-base` of the window,
  the window's stack size. wasm-ld 19 puts the stack right after the data, so the module's top is its initial stack pointer;
- `--extra-features=bulk-memory`: with an imported memory wasm-ld writes `.bss` into the module as zero bytes (900 KB for the core);
  with this feature it writes a start function that zeroes `.bss` with `memory.fill` instead, at every instantiation, so a module may
  also be instantiated again in a memory that was used before (`tools/packages/tests/zeroed.mjs`);
- `--compress-relocations`: the linker writes calls, addresses and global numbers short instead of padded to five bytes. The instructions
  stay the same, the core is 3 KB gz smaller;
- a second pass over the linked module, by `wasm-opt` of [binaryen](https://github.com/WebAssembly/binaryen) (Apache License 2.0), before every check
  that follows: see [The second pass](#the-second-pass);
- the package library depends on `//core/frame` natively (where the SDK is defined); the window module leaves the SDK undefined, so it
  becomes the module's imports. Every function import must be an SDK function by its generated two-letter wasm32 release name
  ([`catalogs/sdk_short.tsv`](../catalogs/sdk_short.tsv), from [`tools/sdk/short.sh`](../tools/sdk/short.sh)) that the web core exports:
  one of `catalogs/unexported.txt` fails the link, which says which two lines to change;
- `tools/packages/window.awk` then reads the module: imported memory of the right size, data and stack inside the window, functions
  inside the table window. Anything outside fails the build, naming the overflow in bytes. The stack check above follows.
  `tools/packages/tests/link_test.sh` links a package whose pool is larger than its window and one whose stack frame is deeper than its
  stack, and checks that both fail.

### The second pass

`wasm-opt` reads the linked module and writes a smaller one that does the same: about 4.5 KB gz less in the core and 2 to 6 % less in the larger packages (#2056).

- **What ships is what is checked.** `link.sh` puts the result in the place of the linked file, so the window, the stack, the sizes of `budgets.json`, the
  work of `tools/work` and the page tests all read the file of after the pass. Only two things are compared with the linked file: the
  imports and exports with their types (`tools/packages/interface.awk`), and the size. A module that would be larger stays as it was linked.
- **The options** stand in `link.sh` with the reason for each. They keep the stack as deep as it was, and the work a little below what it was.
- **The features** are those that the module's `target_features` section names, that is, what it was compiled for.
- **The tool** is pinned by version and SHA-256 in `tools/packages/wasm_opt.sh`. The build downloads it once for each output folder, 122 MB. A machine without a network
  puts the program at `gate/toolchains/prefetched/jui-tools/binaryen-<version>/bin/wasm-opt`; it is held to its SHA-256 too. Without either the web modules do not build.
- **To leave it out**, set `_SECOND_PASS = False` in `tools/packages/package.bzl`. The limits in `budgets.json` count on the pass.
- **A package of your own** needs nothing. If you link it with `window_module`, it gets the pass. If you link it in another way, it works beside a core with the
  pass, as a package with the pass works beside a core without: the imports, the exports, the catalog hash and the places in memory and table are the same.
- If a package fails here with a stack that is too deep, although no function of it has a large frame: the pass may put a small function into its only
  caller, and the frames of both then count together. Raise its `stack_bytes`, or keep the function apart.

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
| nav | 2,088 | 12,288 | 496 | 1,024 |
| overlay | 3,229 | 14,336 | 432 | 1,024 |
| table | 7,170 | 49,152 | 4,080 | 5,120 |
| form | 3,677 | 24,576 | 464 | 1,024 |
| display | 5,579 | 22,528 | 2,560 | 3,072 |
| pos | 2,127 | 14,336 | 368 | 1,024 |
| chart | 4,723 | 40,960 | 432 | 1,024 |
| edit | 798 | 6,144 | 352 | 1,024 |
| dock | 6,656 | 6,656 | 1,792 | 2,048 |
| work (stubs) | 484 | 14,336 | 432 | 1,024 |
| code (stubs) | 354 | 8,192 | 320 | 1,024 |
| track (stubs) | 375 | 10,240 | 336 | 1,024 |
| mark (stubs) | 451 | 4,096 | 336 | 1,024 |

## Not done yet

- `//catalogs/core:wasm` links the core into its window (`window_module(window = "core", closure = True)`), importing the shared memory and
  table, and exports the `jui_web_*` functions and every SDK function that is not in `catalogs/unexported.txt` (`tools/sdk/check.sh` fails when one is in neither or in both). The page
  loads it (budget target `wasm32`) against the memory and table of the manifest's layout.
- The protocol's generated tables for the package catalogs (#39) send each catalog's SHA-256 hash in its `catalog` record, the
  same hash `catalog.sh` derives, so the core binds each package catalog to its package over the real path.

## Package scenarios

The scenario runner registers native packages (`tools/scenario/src/packages.c`), so what a package draws without its stubs runs as
`scenarios/packages/<name>.jsonl`. Scenarios that need a stubbed SDK call wait in `catalogs/<name>/scenarios/`; moving them under
`scenarios/packages/` turns them on (their goldens are written then, with `UPDATE=1`). Each package's stubs for SDK calls that do not
exist yet are in one file, `packages/<name>/src/sdk_next.c`, each named after the call it stands for (see the catalog's spec).
