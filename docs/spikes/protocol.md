# Spike: A2UI v1.0 protocol layer (tickets #7 and #8)

Code: `spikes/protocol/`. The study code was removed from the tree; it stays in the history at commit `aafecce93`. One script reproduces every number below:

```sh
JUI_PROTOCOL_CACHE=/some/scratch/dir FUZZ_SECONDS=300 spikes/protocol/run_all.sh
```

It clones [a2ui-project/a2ui](https://github.com/a2ui-project/a2ui) at the pinned commit
`1dec625a065ee1054d797fc96984462e84e77a51` (2026-12-17) into the scratch directory, generates the
benchmark messages from the basic catalog examples, builds everything with plain `make`, and runs the
chunk-boundary test (plain and under ASan + UBSan), the benchmark, the conformance runner and, when
`FUZZ_SECONDS` is set, both fuzz targets. Nothing from the a2ui repository is committed here; see
[Attribution](#attribution).

Machine for the numbers: AMD Ryzen 9 7950X, Linux x86-64, clang 22.1.2, `-O2`, one thread.

## What was built

- **Tokenizer** (`src/json_tokenizer.c`): a push (SAX) JSON tokenizer. Bytes arrive in chunks of any size,
  split anywhere, including inside a UTF-8 sequence, an escape or a number. It validates UTF-8, `\u`
  escapes with surrogate pairs and the full number grammar. Its memory is one string buffer (8 KiB) and a
  depth bitset: 8,272 bytes, O(max depth + longest string), never O(message). Framing is JSON Lines; after a
  syntax error it resynchronises at the next newline.
- **Builder** (`src/builder.c`, `src/commit.c`): consumes tokenizer events and writes the four
  server-to-client messages (`createSurface`, `updateComponents`, `updateDataModel`, `deleteSurface`)
  straight into the tables, with no intermediate document. Everything a message writes is staged and
  committed only when the message ends; an error anywhere rolls the whole message back. A message that
  fails a check still has to be read to its end, so the builder is muted (not stopped) on the first error.
- **Tables** (`src/jui_store.h`): one static struct, no allocation.
  - component table, struct of arrays: surface, flags, id, type, catalog, first property, property count,
    first edge, edge count, free-list link: **18 bytes per row**, plus 4 bytes of open-addressing index
    keyed by (surface, id): **22 bytes per component row**. Target was 128.
  - property store: 8 bytes per property (owner row, key atom, value offset); values kept as minified JSON
    in a block arena, so the renderer can resolve bindings later without the message.
  - edge store for `child`, `children` and template `componentId`: 5 bytes per reference.
  - interned strings ("atoms") for every id, type, catalog id and property name, with reference counts
    and their own 64 KiB arena.
  - data model as a node table (19 bytes per node) with keys and string values in the value arena.
  - both arenas are compacted in place when full (each block knows its owner), so long sessions that keep
    replacing components do not leak space.
- **Checks** wired so far: envelope shape and version, exactly one message kind, unknown fields (strict
  mode rejects, relaxed mode skips), reserved `@` keys, component id identifiers, duplicate ids in one
  message, `Surface` sent as a component, catalog lookup (`CATALOG_NOT_FOUND`), unknown component types and
  missing required properties against the catalog, surface lifecycle (`INTEGRITY_ERROR` for a second
  `createSurface` or an update to an inactive surface), JSON Pointer syntax, data-model path rules (forbidden
  segments, list indexes, writes through primitives) and every cap.

## Memory

| | bytes |
|---|---|
| whole protocol state, static | 496,136 |
| of which tokenizer | 8,272 |
| of which builder (frames, paths, staging) | 3,144 |
| of which tables and arenas | 484,704 |

Peak memory does not depend on message size: it is the static struct above. The table below shows how much
of it each benchmark message actually uses at its peak (rows times row size plus arena high water) and the
deepest nesting and longest string it contains. Process RSS of the benchmark, including libc and a 1 MiB
input buffer, is 2.4 MiB.

| message | bytes | components | data nodes | table bytes in use at peak | max depth | longest string |
|---|---|---|---|---|---|---|
| components_1k | 1,249 | 14 | 1 | 2,046 | 7 | 19 |
| components_16k | 15,232 | 158 | 1 | 20,495 | 15 | 75 |
| components_64k | 63,559 | 635 | 1 | 83,380 | 15 | 155 |
| data_1k | 974 | 0 | 38 | 1,955 | 6 | 79 |
| data_16k | 16,347 | 0 | 665 | 34,124 | 6 | 128 |
| data_64k | 65,339 | 0 | 2,690 | 137,228 | 6 | 128 |

All in, a component from the basic catalog examples costs 130–145 bytes (row, index, properties, edges,
value text and its share of atoms).

## Throughput

Each benchmark file is a `createSurface` followed by one message of the given size, built from the basic
catalog examples at the pinned commit (`tools/gen_messages.py`): `components_*` is an `updateComponents`
with the examples' components (ids made unique), `data_*` an `updateDataModel` with their data models.
Each measurement parses about 256 MB; numbers vary by about 10% between runs. "Whole" feeds every message in one call after recreating the surface;
"replace in place" sends the same message again to a live surface, so every component or the whole data
model is replaced.

| message | bytes | MB/s whole | MB/s 4 KiB chunks | MB/s 1-byte chunks | MB/s replace in place |
|---|---|---|---|---|---|
| components_1k | 1,249 | 212 | 208 | 120 | 263 |
| components_16k | 15,232 | 234 | 238 | 126 | 249 |
| components_64k | 63,559 | 223 | 218 | 105 | 235 |
| data_1k | 974 | 308 | 285 | 152 | 427 |
| data_16k | 16,347 | 378 | 389 | 161 | 380 |
| data_64k | 65,339 | 265 | 232 | 102 | refused (see below) |

Replacing the 64 KB data model in place is refused with `DATA_ERROR` "Data model node cap reached": the
old model (2,689 nodes) is freed only when the new one commits, so both must fit in the 4,096-node table at
once. That is the price of all-or-nothing messages; the cap is in `docs/limits.md`.

## Chunk-boundary property test

`test/chunk_test.c` parses every benchmark file once in one piece, then again split at **every** byte
offset (two chunks), in 1-byte chunks and in 64 random chunkings, and requires the reported results and the
**whole store struct** (byte for byte) to be identical every time, plus a table invariant check after every
run. Result: all 7 files (236,311 bytes, 139 messages, 236,304 split points) pass, 0 mismatches, both
in the plain build and under ASan + UBSan.

## Fuzzing

`fuzz/fuzz_protocol.c` (libFuzzer + ASan + UBSan). The first input byte picks strict or relaxed mode and
whether a small catalog set (basic component names with required properties, plus a second catalog) is
configured, so catalog checks are fuzzed too; the rest is fed once whole and once in pseudo-random chunks of 1–64 bytes. Every result must carry a known
code, the table invariants (`jui_check_store`: arena blocks, owners, free lists, index slots, reference
counts, node links) must hold after every message, and the whole and chunked runs must end with identical
results and identical store bytes. A second build of the same harness uses tiny caps (depth 16, string 64
bytes, 2 surfaces, 8 components, 16 properties, 32 data nodes, 512-byte arena and so on) so that every
cap-overflow path is reached constantly. Seeds: the benchmark messages and every message in the
conformance suite, each with and without catalogs (870 files); dictionary in `fuzz/a2ui.dict`.

These rounds ran before the fuzzing budget was cut to about 10 minutes in total; `run_all.sh` now
defaults to no fuzzing and `FUZZ_SECONDS=300` (5 minutes per target) fits the new budget. Three rounds,
each target with `-fork=2 -rss_limit_mb=2048`; round 2 was stopped early to add the catalog
variants to the harness, round 3 ran with them:

| round | target | wall time | executions | crashes / timeouts / OOMs | edges covered |
|---|---|---|---|---|---|
| 1 | default caps | 30 min | 7,013,816 | 0 / 0 / 0 | 976 |
| 1 | tiny caps | 30 min | 25,001,428 | 0 / 0 / 0 | 1,096 |
| 2 | default caps | 9.6 min | 2,004,619 | 0 / 0 / 0 | 997 |
| 2 | tiny caps | 9.6 min | 7,772,241 | 0 / 0 / 0 | 1,096 |
| 3 (with catalogs) | default caps | 30 min | 5,729,189 | 0 / 0 / 0 | 1,028 |
| 3 (with catalogs) | tiny caps | 30 min | 23,144,339 | 0 / 0 / 0 | 1,141 |
| **total** | | **70 min per target, 4.7 CPU hours** | **70,664,632** | **0 / 0 / 0** | |

Each execution parses its input twice (whole and chunked), so about 141 million parses, with no sanitizer
report, no invariant violation and no difference between whole and chunked runs.

Two bugs were found before fuzzing, by a test that feeds the same large message hundreds of times with the
invariant check after each, and both are fixed: interning a child id while a property value was being
captured into the same arena interleaved two blocks, which compaction then corrupted (atoms now have their
own arena, and the value arena refuses a second open block); and property and edge compaction moved entries
one by one instead of as each component's contiguous run.

## Conformance runner

`conformance/gen_cases.py` reads the suite's YAML at build time and writes C tables
(`build/conformance/cases.c`); YAML is never parsed at run time. `conformance/rut.h` is the narrow
renderer-under-test interface (open a session with a catalog set and strict flag, process one message,
read a surface's existence, `sendDataModel`, components and a data value). `conformance/rut_jui.c` wires
the spike in; `conformance/runner.c` runs the cases and prints per-suite counts. `make conformance`
fails if a case fails that is not in `conformance/baseline.txt`, if a baseline case now passes (remove
it), or, with `--previous-baseline <file>` (for CI: the baseline on the target branch), if the baseline
gained an entry. So the baseline can only shrink.

How cases are judged:

- errors: the category must map to the returned code (ValidationError to `VALIDATION_FAILED`,
  `UNALLOWED_*`, `INVALID_RESERVED_KEY` and the function codes; CatalogError to `CATALOG_*`;
  IntegrityError to `INTEGRITY_ERROR` or `RECURSION_LIMIT_EXCEEDED`; RecursionError to
  `RECURSION_LIMIT_EXCEEDED`; DataError to `DATA_ERROR`); `code`, `surfaceId` and `path`, where given, must
  match exactly. Message texts are not compared: they are SDK wording, and the reference harness itself
  only matches them loosely.
- state: surface existence, `sendDataModel`, the data model and each listed component's properties are
  compared as JSON (object order ignored); a listed component set must match in count.
- `data_model` cases run through real `createSurface` / `updateDataModel` messages; observer notifications
  are derived by comparing each watched path's value before and after a step. An absent value and `null`
  are treated alike, as in the reference harness.
- catalogs are built the way the reference harness builds them: the basic catalog at the pinned commit
  (component names and required properties), inline catalogs from the case, and the basic component set
  for any other catalog id a case's messages name.

Results at the pinned commit:

| suite | pass | fail (baseline) | not implemented | other protocol version |
|---|---|---|---|---|
| validator_v1_0 | 19 | 31 | 0 | 0 |
| message_processor_v1_0 | 43 | 31 | 9 | 1 |
| data_model | 51 | 1 | 0 | 0 |
| data_model_pointers | 7 | 0 | 0 | 0 |
| data_deletion | 7 | 0 | 0 | 0 |
| error_responses | 10 | 13 | 0 | 1 |
| reserved_keys | 8 | 2 | 0 | 0 |
| composition_constraints | 3 | 7 | 0 | 0 |
| multi_catalog | 0 | 2 | 6 | 0 |
| add_catalog, validation_result | 0 | 0 | 11 | 0 |
| expressions, functions, index_function | 0 | 0 | 265 | 10 |
| actions, accessibility, adapter_conformance, agent_function_routing, agent_to_renderer, catalog, common_types, data_context, message_processor_scaling, node_resolution, rpc_functions, url_security_policy | 0 | 0 | 279 | 51 |
| **total (868 cases)** | **148** | **87** | **570** | **63** |

"Not implemented" covers actions the protocol layer cannot answer (rendering, node resolution, actions,
functions, expressions, RPC, catalog tooling) and steps that add catalogs at run time or override the
validation config. "Other protocol version" are v0.8 / v0.9 cases.

What the 87 baseline failures are:

- **topology and composition (34)**: cycles, self references, dangling and orphaned components, missing
  root, tree depth 50, `UNALLOWED_PARENT` / `UNALLOWED_CHILD`, atomic rollback of a batch that creates a
  cycle. The spike stores the edges but has no topology pass yet.
- **function calls (26)**: `@call` objects are stored as values, not checked against the catalogs'
  function lists (unknown function, wrong or missing catalog, argument schema, agent-only functions).
- **catalog resolution (13)**: components naming their catalog with the legacy bare `catalogId`, surfaces
  without a default catalog, catalogs of another protocol version, unknown catalog ids on `createSurface`
  when a case registers that id only implicitly.
- **other (14)**: schema-level property checks (types, closed schemas, `@checks` on non-checkable
  components), `metadata` extension-key rules on `updateComponents`, batch arrays of messages, the 10,000
  list index (ours is 4,095, see the limits draft), `@@` escapes (the spike stores them escaped on purpose,
  so a later binding resolver can still tell a literal from a binding; the suite compares the unescaped
  value), and duplicate ids in one message, where the two suites disagree: `validator_v1_0` expects a
  ValidationError, `message_processor_v1_0` an IntegrityError; the spike returns `INTEGRITY_ERROR`.

## Not done, and why

- **CI wiring for the runner** (#8): the build system and CI belong to the build lane. The make target,
  the baseline file and the shrink check (`--previous-baseline`) are ready to be called from CI.
- **Topology, function-call and schema-level checks**: listed above; they are renderer validation work
  that sits on top of these tables and is tracked by the baseline.
- **UAX #31**: identifiers are checked for ASCII; non-ASCII bytes are accepted. Needs a property table.
- **Client-to-server messages** (`callRendererFunction`, `agentFunctionResponse` and errors going back):
  recognised in the envelope but not processed.

## Attribution

The benchmark messages, fuzz seeds and conformance tables are generated at build time from the A2UI
repository (Copyright Google LLC, Apache License 2.0) at commit
`1dec625a065ee1054d797fc96984462e84e77a51`. None of those files are committed. `conformance/baseline.txt`
lists only suite and case names.
