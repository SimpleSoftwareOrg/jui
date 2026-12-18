# Limits draft (protocol layer)

Seeds the later `docs/limits.md`. Every place where A2UI v1.0 leaves a size, count or depth open, the cap
the protocol spike (`spikes/protocol/`) chose, and what a message that crosses it gets back. All caps are
compile-time constants in `spikes/protocol/src/jui_limits.h`; each can be overridden with `-D` at build time
(the small-cap fuzz build does exactly that). Nothing is allocated at run time: the whole protocol state is
one static struct of 496,136 bytes on x86-64.

A refused message is rolled back as a whole: no table changes, the error is reported with the spec's own
code, and the next message is parsed normally. No cap is ever handled by a crash, an assert or by silently
truncating data that the agent sent.

## Wire level (tokenizer)

| What the spec leaves open | Cap | Error code | Notes |
|---|---|---|---|
| JSON nesting depth of one message | 128 levels | `RECURSION_LIMIT_EXCEEDED` | The spec's own structural limit is a component tree depth of 50 and an expression depth of 100; 128 JSON levels covers both plus the envelope. |
| Length of one JSON string (after unescaping) | 8,192 bytes | `VALIDATION_FAILED` | Tokenizer memory is this buffer plus a depth bitset: 8,272 bytes. Long text belongs in the data model, which has the same per-string cap. |
| Length of one JSON number literal | 64 bytes | `VALIDATION_FAILED` | |
| Message size | none | – | Streaming: memory is O(depth + longest string), never O(message). Only the tables below bound what a message may create. |
| Invalid UTF-8, lone surrogates, control characters, bad escapes, trailing garbage | – | `VALIDATION_FAILED` | Parsing resynchronises at the next newline (JSON Lines framing). |

## Identifiers and component tables

| What the spec leaves open | Cap | Error code | Notes |
|---|---|---|---|
| Length of a surface id, component id, component type, catalog id or property name | 255 bytes | `VALIDATION_FAILED` | All are interned once ("atoms"); a component row stores 2-byte atom handles. |
| Distinct interned strings alive at once | 4,096 (hash table 8,192 slots) | `VALIDATION_FAILED` | |
| Bytes of interned strings alive at once | 64 KiB | `VALIDATION_FAILED` | Separate arena from property values; compacted when full. |
| Surfaces alive at once | 16 | `VALIDATION_FAILED` | |
| Components alive at once, all surfaces together | 2,048 (index 4,096 slots) | `VALIDATION_FAILED` | Fixed row: 18 bytes of struct-of-arrays columns + 4 bytes of index = 22 bytes. |
| Properties alive at once (keys other than `id`, `component`, `@catalogId`) | 8,192 | `VALIDATION_FAILED` | 8 bytes each: owner, key atom, arena offset. |
| Child references (`child`, `children`, template `componentId`) | 8,192 | `VALIDATION_FAILED` | 5 bytes each. |
| Bytes of property values (kept as minified JSON) | 128 KiB | `VALIDATION_FAILED` | Shared with data-model strings; compacted when more than three quarters is in use. |
| Catalogs known to the renderer | 8 | – (configuration) | A component naming an unknown catalog gets `CATALOG_NOT_FOUND`. |
| Path in an error report | 256 bytes | – | Longer paths are truncated in the report only. |

Measured with components from the basic catalog examples, a component costs 130–145 bytes all in (row,
index, properties, edges, value text and its share of interned strings). At that density the component cap
(2,048) and the 128 KiB value arena run out at about the same point (around 110 KiB of property text), which
is the intended balance; 2,048 such components use about 270 KiB of the 473 KiB of tables.

## Data model

| What the spec leaves open | Cap | Error code | Notes |
|---|---|---|---|
| Data-model nodes alive at once, all surfaces together (objects, arrays, scalars) | 4,096 | `DATA_ERROR` | 19 bytes each. A whole-value replacement needs room for the old and the new value at once (the old one is freed only on commit), so one surface can replace at most about half the cap in one message. |
| List index on write | 4,095 | `DATA_ERROR` | The reference implementations cap at 10,000; ours is bounded by the node cap because a sparse write pads with nulls. The suite case `test_data_model_rejects_excessive_list_index` (writes index 10,000) is a known failure for this reason. |
| Length of a data path (`path` of `updateDataModel`) | 512 bytes, 128 segments | `DATA_ERROR` | |
| Object member lookup | – | – | Linear in the number of members; no extra memory. A per-object index is a later option if profiles show it. |
| Bytes of data-model strings and keys | shared 128 KiB value arena | `DATA_ERROR` | |
| Component tree depth | 50 below the root (or below the first component walked, without strict mode) | `RECURSION_LIMIT_EXCEEDED` | //protocol checks the surface as it would be after each `createSurface` or `updateComponents`, before applying it: self references and cycles always, a missing root, dangling references and unreachable components in strict mode, and the catalog's `allowedParents` and `allowedChildren` (`UNALLOWED_PARENT`, `UNALLOWED_CHILD`). |
| JSON nesting of one message | 50 levels below the envelope | `RECURSION_LIMIT_EXCEEDED` | As the reference processor counts it: every object and array, the message object at level 0. |

## Not yet enforced by the spike

| Spec limit | Why not yet |
|---|---|
| Expression depth 100 | Expressions are stored, not evaluated, by the protocol layer. |
| UAX #31 identifiers | Checked for ASCII letters, digits and `_`; non-ASCII bytes are accepted as identifier characters. A full UAX #31 table is a later item. |
