# Binary records (format 0)

*Ticket #93 · plan §3, decision J14 · source of truth: [`records/records.tsv`](../records/records.tsv) · owner: protocol lane*

The protocol binary, the render binary, the platform glue and Simple's server talk only through binary records. A record is a
fixed C struct followed by a variable tail. The receiver checks a record in O(1) and then reads it as its struct without parsing.

## Where it comes from

One table, `records/records.tsv`, lists every cap, enum, error code, bytecode op, record kind and field.
`tools/records/gen.sh` turns it, with the hand-written parts in `records/records.h.in`, into:

- `records/records.h`: the one public header, with the structs, enums and functions below;
- `records/src/layouts.c`: the per-kind layout table that `records_check` reads, the op shapes, the error code names, a
  `_Static_assert` per struct that the compiler's size matches the generator's, and `records_layout_hash`;
- `platform/web/js/records_layout.js`: the layout of what the web page writes (`hello` and the platform's input kinds),
  as an ES module that ships with the page, so it is kept small. It exports `layoutHash` (a BigInt), `layoutVersion`,
  `headerBytes`, `alignment`, one `enum_<group>` object per enum group the page uses (not `value`, `surface`, `property`, `named`, `accessibility`, `live`), and `kind`, `sizes` and `fields[kind]` for those
  kinds. `fields[kind]` lists `[offset, type]` per field in table order. `platform/web/js/main.js` writes records
  through it and hand-writes no offset or number; `tools/records/tests/web_records_test.mjs` checks every field against
  the table.

Never edit the generated files: change the table or the template and run `tools/records/gen.sh`.
`tools/records/tests/gen_test.sh` (CI, job `gate`) fails when they are stale.

**The layout hash.** It is the first 64 bits of the SHA-256 of two things: the canonical layout text and the template. The
canonical text holds every kind, every field with its type and offset, and every cap, enum, code and op. Renaming, retyping or
moving a field changes the hash, and so does changing a cap or the template. The test checks each of these.

## Framing

- **Alignment.** A stream is a sequence of records, each starting at a multiple of 8 bytes from an 8-aligned buffer. Use
  `uint64_t` storage, or a wasm data area.
- **Length.** It is a multiple of 8, at least the kind's struct size and at most `records_cap_record_bytes` (64 KiB).
- **Header** (`RecordsHeader`, 16 bytes):
  - `length`: the whole record, struct and tail and padding;
  - `kind`: one of `records_kind_*`, a full `uint32_t`;
  - `sequence`: the writer's running number;
  - `cause`: the `sequence` of the record from the other side that caused this one (an action names its input record), or 0.
- **Spans** (`RecordsSpan {offset, length}`). A span is a byte range of the record's own tail: UTF-8 text, a child list or a
  program. `offset` counts from the start of the record. An empty span is `{0, 0}`. Text is not NUL-terminated.
- **Indexes** (`index:CAP` fields) are `uint32_t` slots below a cap. `option:CAP` fields may also be `RECORDS_NONE`.
- **No pointers, no unions, no floats but `double` values.** Records can cross processes later (spike #92, "native note").

## The receiver check

`uint32_t records_check(const uint8_t *bytes, uint32_t available)` returns the record's length, or 0 to refuse it. Its work does
not depend on the record's size: at most `records_cap_field` (8) spans and 8 indexes per kind, read from the generated table.

It checks that:

- the header fits in `available`;
- the kind is known;
- the length is a multiple of 8, at least the struct size, at most `available` and at most 64 KiB;
- a kind with no span has no tail;
- every span is empty or lies inside the record's tail;
- every index is below its cap (an option field may be `RECORDS_NONE`).

After a non-zero return the receiver reads the record as its struct. The gate forbids casts from bytes to structs, so it does
this through `const void *`:

```c
uint32_t length = records_check(inbox + offset, used - offset);
if (length == 0) { /* refuse the batch */ }
const void *view = inbox + offset;
const RecordsHeader *header = view;
if (header->kind == records_kind_component) {
    const RecordsComponent *component = view;
    const uint8_t *id = records_span_bytes(header, component->component_id);   /* component->component_id.length bytes */
}
```

Arrays inside a tail are checked when they are read, also in O(1) per element:

- `records_child(children, position, &component)` reads one entry of a child list. It returns false past `count`, past the
  span, or for an index not below `records_cap_component`.
- `records_program_check(program, length, constant_only)` checks a program once, in O(ops) with at most 256 ops (below).
  After it passes, `records_program_op` reads op by op.

**Copy, then check.** Records arrive in a buffer the other side can still write: a SAB ring, or later shared memory between
processes. The receiver copies them into private memory first and checks them there. A check followed by a second read from
shared memory is a double fetch.

**Between threads.** `records/ring` is the single-producer, single-consumer ring of one process: caller storage of a
power-of-two size, `head` and `tail` on their own 64-byte lines. The writer publishes a whole batch with one release store, or
nothing. The reader copies into its private buffer first, checks there with `records_check` and takes whole records only; bytes
that fail the check are dropped and counted.

**Reading in place.** `records_ring_peek(ring, &length)` returns a pointer into the ring's storage to the longest run of whole
records from the read position up to the end of the storage, and `records_ring_consume(ring, length)` releases them (at most
what is readable). The writer does not pad: a record that crosses the end of the storage is never returned by `peek`, which then
returns `NULL` with `length` 0, as it does for an empty ring and for bytes that fail the check. On `NULL` with bytes still
readable the reader calls `records_ring_read`, which copies across the wrap and drops broken bytes; the next `peek` starts at
the storage's start again. Each record is taken once, by `consume` after `peek` or by `records_ring_read`, and `consume` takes a
prefix of what `peek` returned. Peeked bytes are checked once, by `peek` itself with `records_check` on every record it returns:
the reader reads each record as its struct straight away and never checks or re-reads it from the ring a second time. This is
sound only for the native ring, whose writer is a trusted thread of the same process that never touches the bytes between the
read position and `head` until `consume` releases them; there the check is defence in depth against a writer bug, not a guard
against a hostile writer. A ring in memory another process can write is read with `records_ring_read` only (copy, then check).
The run starts 8-aligned when the storage is (only whole records go through a records ring; `records_ring_read_bytes` is for
byte rings such as JSON).

`protocol/thread` runs a `Protocol` between four rings: JSON in, records out, action records in, JSON out. On Linux,
`platform/linux/transport` ([transport.md](transport.md)) runs a `Protocol` on the window's own thread instead, fed from the
agent's socket.

**Fuzzing.** Three `c_fuzz` targets, each built with ASan + UBSan as the gate builds them (`toolchains//:linux_fuzz`) and seeded
from the `tests/corpus/` of its package:

- `records/tests/records_fuzz.c` walks every record the check accepts. It reads every span, every child entry and every program
  operand, and traps if a reference leaves its record or program. ASan catches any read outside the input.
- `protocol/tests/protocol_fuzz.c` feeds the input to two protocols, whole and in random chunks of 1 to 97 bytes, and traps unless
  both write the same records and the same JSON, every record checks and walks, and no feed stalls.
- `conformance/tests/fold_fuzz.c` folds into the conformance model (`conformance/tests/model`), the reference fold of the records.
  An input that starts with `{` or `[` goes through a protocol first, and the model must take every record the protocol writes,
  as `conformance/run.sh` requires; any other input is a raw record stream, which the model checks record by record
  (`records_check`) before it folds, as the core does.

Findings: 2026-12-19 (#77), `[` then NUL gave "A message must be a JSON object" fed byte by byte and "Malformed JSON" fed whole. At
the end of every chunk the tokenizer returns `json_event_none`, and an open batch took that for its next message; the same event
cleared a deferred call's scan for `functionCallId`, so a chunk that ended right after that key lost the id of the answer.
`handle_event` drops the event now (test `rpc/chunks_never_split_a_batch`, seeds `batch-nul.jsonl` and `deferred.jsonl`).
Earlier runs: 2026-12-18, `records_fuzz` 40.5 million runs in 150 s; 2026-12-19, with `action.digest`, 24.2 million runs in 90 s.
After the fix, 2026-12-19, 55 minutes each with 2 workers: `records_fuzz` 575 million runs (174,000 per s), `protocol_fuzz` 22.6
million (6,800 per s), `fold_fuzz` 18.3 million (5,500 per s); no finding.

In CI, the job `fuzz` runs `.github/ci/fuzz.sh`: each target's run as the gate defines it (`gate/docs/fuzz.md`), a replay of every
corpus file, then 200,000 runs at `-seed=1` (the merge tier) under a hang guard of 600 s. A crash, or a run cut short by the guard,
fails the job, and the reproducer is the artifact `fuzz-reproducers`. The three take about 30 s on one machine. `records_test`
also mutates every byte of a sample stream of 13 kinds to 7 values (7,672 walks), and `program_test` does the same for a program,
in release and under ASan + UBSan.

The long campaign (#77 is done after 24 h without a finding) runs on a workstation: `tools/records/fuzz.sh OUT SECONDS WORKERS`
(BUCK2 names the Buck2 client) builds the three binaries and fuzzes them at once, each for SECONDS in libFuzzer's fork mode with
WORKERS processes, inputs up to 16 KB, 2 GB of RSS and 10 s per input. For example `tools/records/fuzz.sh ../fuzz 86400 2`.
OUT must be on a large disk: each target's grown corpus stays in `OUT/<target>/corpus`, and the next campaign resumes from it.
Crashes go to `OUT/<target>/crashes`, and the first ten are minimised into `OUT/<target>/minimised`. The script prints runs, exec/s
and crashes per target and exits 1 on any crash. A finding is fixed at its root; its minimised input joins the corpus of its
target, where CI replays it, and a test named after the behaviour holds it.

## The handshake

Each side opens a channel with a `hello` record: `layout_hash = records_layout_hash`, `version = records_format` and its
`role` (`records_role_protocol`, `render`, `platform` or `server`). A side whose `records_hello_matches(hello)` is false
refuses the channel and sends nothing else. Both binaries must come from the same table.

## Kinds

Direction: **P** protocol (or Simple's server) to render, **R** render to protocol, **I** platform to render, **any** either
way. All indexes are slots that the writer assigns: the protocol interns surface ids and component ids into slots and reuses a
slot only after its surface is deleted. A catalog takes a slot when a message first names it (a surface's `catalogId`, a component's or
a call's `@catalogId`), in order of first use, whatever the platform registered: so a platform may register more catalogs than
`records_cap_catalog` (16), and only the catalogs one connection names count against that cap; the 17th distinct id is refused
with `VALIDATION_FAILED` ([limits.md](limits.md#the-caps)). `type` (a component type) and `key` (a property) are the slots of the catalog's
validation tables (#111), or `RECORDS_NONE` when the catalog does not declare them (relaxed mode); `type_name` and `key_name`
always carry the names.

| kind | dir | fields after the header | meaning |
|---|---|---|---|
| `hello` (1) | any | `layout_hash`, `version`, `role` | opens a channel |
| `commit` (2) | P | `message`, `flags` | end of one A2UI message: everything before it is one atomic step; render may draw after it |
| `catalog` (3) | P | `catalog` slot, `type_count`, `catalog_hash`, spans `catalog_id`, `size_hints`, `functions` | names a catalog slot before first use; render prefetches its package. `catalog_hash` is the hash of the catalog's tables, for every catalog the first 8 bytes of the SHA-256 of its schema file ([below](#catalog-tables)); 0 means unknown: a catalog the protocol knows only by its id, without tables, or tables generated without a schema file. `size_hints`, empty unless the catalog declares one, is `type_count` pairs of `uint16_t` width and height in dp, one per type index: the size of that type's loading placeholder until its package registers, from the component's `metadata.extensions.juiSizeHint` (`tools/packages/catalog.sh json`); 0 is no hint for that side. `functions` names the catalog's functions that render runs itself, in a package ([sdk.md](sdk.md#package-entry), package functions): each name in UTF-8 followed by one 0 byte (`navigate\0back\0`), empty when there are none; a span whose last byte is not 0 makes the record malformed. A call to a listed function is local even before the package registers (no `agent_call`); a call to a function neither listed nor declared by the bound package goes to the agent |
| `surface_create` (4) | P | `surface`, `catalog`, `flags` (`records_surface_send_data_model`), spans `surface_id`, `catalog_id` | a new surface with its default catalog |
| `surface_delete` (5) | P | `surface` | drop the surface, its components and its data model |
| `component` (6) | P | `surface`, `component`, `catalog`, `type`, `property_count`, `flags`, spans `component_id`, `type_name` | (re)defines a component: clears its old properties and children. `property_count` `property` records and its `children` records follow before the `commit` |
| `property` (7) | P | `surface`, `component`, `key`, `value`, `flags` (`records_property_action`), `number`, spans `key_name`, `text` | one property; `value` says where the value is (below). `key` is the property's slot in its catalog's tables: for a catalog with a package layout (the JUI packages, `tools/packages/catalog.sh`) the layout's slot, `weight` 7; otherwise its position in the schema's property list; `RECORDS_NONE` when the catalog does not declare it. In a catalog with a package layout a literal enumeration value goes as a number, its index in the property's enumeration plus one ([packages.md](packages.md#catalogs)); other catalogs (Basic) keep the name; a key from 248 on is not a slot but a reserved key: 248–251 are the [accessibility attributes](#accessibility-attributes) |
| `children` (8) | P | `surface`, `component`, `key`, `template` (option), `count`, `flags`, spans `key_name`, `list`, `path` | one Child-typed location ([below](#child-locations)); `key` as for `property`, the slot of the location's top-level property, so `RECORDS_NONE` in a catalog with a package layout (which gives Child-typed properties no slot): `count` child slots in `list` (`uint32_t` each), or a template: `template` component repeated over the list at data path `path` (then `count` is 0) |
| `data_write` (9) | P | `surface`, `value`, `flags`, `number`, spans `path`, `text` | sets the value at a JSON Pointer `path` (empty path: the root). With `flags` 1, which only the core writes, for its own undo, the value goes into the list before the item at `path`, and the items from there on move down by one (#2124) |
| `data_delete` (10) | P | `surface`, `flags`, span `path` | removes the value at `path`; the last item of a list goes with its place, so the list gets shorter. With `flags` 1, which only the core writes, the items behind it in the list move up by one (#2124) |
| `action` (11) | R | `surface`, `component`, `input`, `flags`, `time`, span `payload`, `digest`, `seen` | the user triggered `component`'s action; `payload` is the evaluated action as a constant program; `time` is Unix ms from the `frame` record; `digest` is the 64-bit digest of the display list the user saw, or 0 for none (#16); `input` and the header's `cause` name the input record; `seen` is the `sequence` of the last record of a P kind that render had applied (a `hello`, an `error` or a `function_result`, which others write too, does not count), and the protocol refuses an action older than the last deletion of its surface slot ([below](#an-action-of-a-page-that-is-gone)) |
| `error` (12) | any | `code`, `surface` (option), `component` (option), spans `path`, `message` | an A2UI error; `records_code_names[code]` is its wire name. Towards the core `ACT_LOST` says that an act of the person may not have arrived ([transport.md](transport.md)); with a `cause` it is the number of the `action` record that was certainly not sent, because its page was deleted, and the core may press again on the page that stands ([sdk.md](sdk.md#package-entry)); any other code, that a message for `surface` was refused for room, so the page shows that something is missing, and code 0 takes that back ([limits.md](limits.md)) |
| `pointer` (13) | I | `time`, `phase`, `pointer`, `pos_x`, `pos_y`, `delta_x`, `delta_y`, `buttons`, `modifiers` | pointer input; positions and scroll deltas in 1/64 device pixel; a move with a `delta_y` is a place that the web driver made up for the time of a frame, between two touches: the list follows it, but the [iOS release speed](gestures.md#how-an-ios-list-scrolls) does not count it; `buttons`: 1 primary, 2 secondary, and `records_button_touch` (256) when a finger made the event. Without that bit it is a mouse or a pen (older recordings too). The web host takes it from `pointerType`, Android from the tool type; Linux has no touch input. `pointer` tells fingers apart: 0 for one that comes down alone, another number for each that joins it; the core follows the first one only ([gestures.md](gestures.md#a-second-finger)) |
| `key` (14) | I | `time`, `phase`, `code`, `modifiers`, `flags` | a key; `code` is the logical key: the Unicode scalar of a printable key, or `records_key_named_base` (0x110000) plus a `records_named_*` index ([named keys](#named-keys)) |
| `text` (15) | I | `time`, `phase` (`records_text_*`, below), `cursor_start`, `cursor_end`, span `text` | IME text |
| `viewport` (16) | I | `time`, `width`, `height`, `scale`, `device` | size in device pixels; `scale` is device pixels per CSS pixel × 1024; `device` is bits: `window` (2) when the surface fills the window (Android and Linux windows always; web: the top document and a canvas as wide as it, or `startJui`'s `page`), so that the core keeps a space beside the page (#1376), `browser` (4) when something else can take the focus after the last control, so that Tab does not go round (web, unless `startJui` has `tabGoesRound`; #1645), and `phone` (1) when the host is a phone (web: a coarse primary pointer and a screen under 600 CSS px on its short side; Android: smallest screen width under 600 dp); on a phone the core floors `control_height` at 44 px, so every hit area sized from it reaches 44 px in any density |
| `frame` (17) | I | `time`, `wall`, `frame` | a frame tick: monotonic µs and wall-clock Unix ms; the only source of time (replay) |
| `preferences` (18) | I | `time`, `scheme` (`records_scheme_*`), `contrast`, `motion`, `text_scale` (percent), `scroll` (`records_scroll_android` 0, `records_scroll_ios` 1, `records_scroll_desktop` 2: the host's scroll physics; the web host sends ios on iPhone and iPad, desktop when the primary pointer is fine, else android; the Linux host sends desktop) | the user's display preferences, at start and on every change (docs/theme.md) |
| `a11y_action` (19) | I | `time`, `node`, `action` (`records_a11y_*`, [below](#accessibility-actions)), `argument` | a screen reader's action on an accessibility node (docs/web-driver.md) |
| `route` (24) | I | `time`, span `route` | the way back to an earlier route of the app (web `popstate`, Android back over the routes the app pushed): the core hands the text to the node that last called `sdk_route_changed`, as `sdk_event_route` with the text in the scratch (docs/sdk.md, Host calls) |
| `function_call` (20) | P | `surface` (option), spans `call_id`, `program` | the agent's `callRendererFunction`: run the call `program` (a program whose last op is `call`; `@path` reads the data model of `surface`, or an empty model when `surface` is `RECORDS_NONE`) and answer with one `function_result` carrying the same `call_id` ([below](#renderer-function-calls)) |
| `function_result` (21) | any | `code`, spans `call_id`, `value`, `message` | an answer: R, render's answer to a `function_call`; P, the answer to an `agent_call` (the agent's `agentFunctionResponse`, or the protocol's refusal), with the header's `cause` set to the `agent_call`'s sequence. `code` 0 and `value` the result as a constant program, or `code` a `records_code_*` (not 0) and `message` its text |
| `surface_metadata` (22) | P | `surface`, span `metadata` | the `metadata` object of `createSurface` as a constant program; follows the `surface_create` before the `commit`. The core keeps the bytes in the row arena of its tables, under one arena handle per surface past the row handles (`jui_surface_metadata`), until `surface_delete` |
| `agent_call` (23) | R | `surface`, `flags` (`records_agent_activated`), spans `call_id`, `program` | render asks the agent for a function: `program` is the evaluated `args` object as constants followed by one `call` op (its `count` the catalog slot, `RECORDS_NO_CATALOG` for the surface's default; its `index` the function slot or `RECORDS_NONE`); `call_id` is render's own id, unique among its pending calls; the header's `cause` is what `seen` is in an `action`. Answered by exactly one `function_result` (P) with the same `call_id` ([below](#agent-function-calls)) |
| `log_append` (25) | P | `surface`, `component`, `count`, `flags` (`records_log_clear`), `dropped`, span `lines` | lines for the log of `component` ([log-view.md](log-view.md)): `count` lines, each UTF-8 followed by one 0 byte. With `records_log_clear` the log is emptied first. `dropped` is added to the log's dropped count (0 from the protocol). A span whose last byte is not 0, or that holds another number of lines than `count`, is malformed; a new log past `jui_log_cap` is refused |
| `open_url` (26) | R | span `url` | the user activated an action (a click or tap that ends on it, or Enter or Space; a text change, an arrow key or the repeats of a held key are not activation, and a repeat on a link is ignored without an `error` record) whose evaluated `openUrl` call has a URL the core accepts: `https://`, a host, then nothing, `:port` (up to 65535), `/`, `?` or `#`; no control, blank, format or backslash character, valid UTF-8, at most 2,048 bytes. The host is labels of `A-Z a-z 0-9 -` joined by single dots (1 to 63 bytes each, 253 in all, no `-` at either end); one that ends in a number must be four decimal parts. An international name comes as `xn--` (its Punycode is not checked here: the browser refuses a broken one and the frame goes on). Render asks the host to open exactly `url`; the protocol drops the record. A refused `openUrl` in an action becomes an `error` record (`EXPRESSION_ERROR`) instead. The web and Linux open it; Android does not open links yet |
| `answered` (27) | P | `input` | the agent's answer to an action is there, whether it changed the page or not: `input` is the number of the input record that made the action (the `input` of its `action` record). Comes after the records of the messages before it, in its own committed message. The core keeps the newest `input` (`jui_engine_answered`, 0 before the first; numbers go on past 4,294,967,295 as `sequence` does) and draws nothing |

### Accessibility actions

`a11y_action.action` is one of `records_a11y_*`, the semantic actions of the platforms' accessibility APIs (Android's
`AccessibilityNodeInfo` actions, iOS's `UIAccessibility` actions, the web's ARIA mirror). The core handles each as it handles the
pointer or key input with the same effect, on `node`.

| action | value | what it does | `argument` |
|---|---|---|---|
| `focus` | 1 | moves the input focus to the node | 0 |
| `activate` | 2 | the node's primary action: a click, a toggle | 0 |
| `set_value` | 3 | sets the node's value | as before ([web-driver.md](web-driver.md)) |
| `increment` | 4 | steps an adjustable node (slider, stepper) up | the number of steps; 0 means 1 |
| `decrement` | 5 | steps an adjustable node down | the number of steps; 0 means 1 |
| `dismiss` | 6 | closes a dismissable node (dialog, popup, menu): what Escape does | 0 |
| `scroll_forward` | 7 | scrolls a scrollable node one page forward in reading order (down, or toward the end) | the number of pages; 0 means 1 |
| `scroll_backward` | 8 | scrolls one page backward (up, or toward the start) | the number of pages; 0 means 1 |
| `long_press` | 9 | the node's secondary action: what a long press or a context click does | 0 |

A `0` in the last column is reserved: the writer sends 0, the receiver ignores it. An action a node does not support is ignored.

How the core handles them (`core/engine/src/access.c`, #959), one scenario per action in `scenarios/basic/a11y_*.jsonl`:

- `node` is the node's identity, made of the components and items on the way from the page to it. It stays the same while data, scroll position or
  window change, and after a replay from a snapshot; two Lists that share a template component give different ones. An identity that is not on screen any more is ignored.
- No action goes by a point on the screen, so a node that is covered or scrolled out of view is reached itself. The nearest target is the
  node or the one around it: a Text inside a Button stands for the Button.
- Below an open modal nothing answers, to no action. A disabled or hidden node refuses every action that acts on a target.
- `activate` presses and releases the node. On a node that holds several parts or a value (`group`, `radiogroup`, `tablist`, `slider`, `img`,
  `status`, `alert`) it moves the focus there, because a press in the middle would choose whatever lies there; when the focus is there
  already, it sends Enter, which takes the part that the arrow keys have chosen.
- `focus`, and every action that needs the focus, scrolls the node into view and selects a field's text, as Tab does.
- `increment` and `decrement` send Right and Left to a node of role `slider`, and nothing to others; `argument` counts up to 100.
- `scroll_forward` and `scroll_backward` move the scroll container at or around the node; `argument` counts up to 100 pages. A component that tells rows
  (`sdk_a11y_row`: DataGrid, LogView) moves by the rows told, not by the rows in view: the last two rows told stay, so whoever reads on misses none (#1677).
  The cursor stays while it is in view, the selection always. The flags `sdk_a11y_reads_on` and `sdk_a11y_reads_back` on the container say where more is to come;
  on Android they give the node the scroll actions, by which TalkBack goes on past the last row.
- `set_value` selects the field's whole value, and the `text` commit that follows replaces it. With `argument` 0 the value is cleared.

### Child locations

A Child-typed location is a place in a component that the catalog's schema types as a component id (`ComponentId`, `Child`) or a
list of them (`ChildList`, an array of component ids): Card's and Button's `child`, Modal's `trigger` and `content`, Row's
`children`, and also places inside a property, such as the `child` of each item of Tabs' `tabs`. The protocol writes:

- one `children` record per Child-typed location that holds a component id (or a child list, or a template), in JSON order, among
  the component's other records where its property stands;
- `key_name`: the location's JSON Pointer relative to the component, without the leading `/`: `child`, `trigger`, `children`,
  `tabs/0/child`, `tabs/1/child`. A location inside a property names one component (`count` 1);
- `key`: the catalog slot of the top-level property (`tabs` for `tabs/1/child`), or `RECORDS_NONE` when the catalog does not
  declare it (relaxed mode: `child` and `children` only, by name);
- a top-level property that is only component ids (`child`, `trigger`, `children`) is sent as its `children` record and not as a
  `property`. A property that holds more than component ids is still sent as its `property` record, with the ids still inside its
  value (Tabs' `tabs` keeps its titles and its `child` ids), followed by one `children` record per location inside it.
  A `children` array is streamed: each id is interned and appended to the open `children` record as it is read, so a static
  child list is not bound by the 256 ops of a compiled value. If the array turns out to hold anything but strings, the protocol
  rebuilds the ids read so far into a program and the array is sent as a `property`, as before.
  The protocol bounds one location's ids only by `components`, `childReferences` and `messageRecordBytes`
  ([limits.md](limits.md)); the scaling suite streams 4,000. The render core keeps all of a component's
  locations in one field it merges in a buffer of `jui_payload_bytes` (8,224): a 9-byte head plus 4 bytes per id, so about
  2,045 ids for a component with one location, fewer when it has several. Past that the core refuses the whole `children`
  record (`jui_apply_full`) and keeps the location's previous list; it never truncates. The gap is known: the protocol does not
  apply the core's smaller cap, so a list between the two caps passes the protocol and is refused by the core.

**Topology comes from the `children` records.** The core, like the protocol's own topology, orphan and composition checks, takes
a component's edges from its `children` records only, never by reading ids out of a property value: a property value is for
drawing (a tab's title), its `children` records are the tree. An error about one edge (a dangling reference in strict mode, a
child the container does not allow) has the location's path: `/components/0/tabs/1/child`.

The catalog tables list each component type's Child-typed locations as data, written by `tools/catalog/gen.sh` from the schema:
property-relative pointer patterns with `*` for an array index (`tabs/*/child`), each with its kind and its top-level property's
slot. The protocol matches every string inside a property's value against them; no code knows a component type.

### Accessibility attributes

A component's `@accessibility` (A2UI's `AccessibilityAttributes`; also the legacy bare `accessibility` of a type whose schema
does not declare a property of that name) is sent as up to four more `property` records of the component, one per attribute it
holds, among its other records where `@accessibility` stands in the JSON. Their `key` is a reserved key, never a catalog slot:

| attribute | `key` | `key_name` | `value` |
|---|---|---|---|
| `label` | `records_accessibility_label` (248) | `@accessibility/label` | `string`, or `program` for a binding or a call |
| `description` | `records_accessibility_description` (249) | `@accessibility/description` | `string`, or `program` for a binding or a call |
| `live` | `records_accessibility_live` (250) | `@accessibility/live` | `number`: `records_live_off` (0), `records_live_polite` (1) or `records_live_assertive` (2) |
| `hidden` | `records_accessibility_hidden` (251) | `@accessibility/hidden` | `boolean`, or `program` for a binding or a call |

- **No collision.** A catalog slot is below 248: `tools/catalog/gen.sh` refuses a property or argument list of more than 248
  entries, the protocol sends a table slot from 248 on as `RECORDS_NONE`, and a package layout has at most 7 slots. Keys 252–254
  stay reserved for later envelope attributes; 255 is `catalog_slot_none`. A reader tells an attribute by its `key` alone.
- **Values.** A program is compiled like any dynamic property: its root op is `path` (a binding, relative inside a template
  item), `call` (checked against the catalogs as anywhere else, `formatString` templates compiled) or `index`. `label` and
  `description` evaluate to a string, `hidden` to a boolean (a call that returns a validation result counts as its `valid`).
  `live` is never dynamic.
- **Absent attributes** have no record: no `label` (the core infers the name from the component's visible text), no
  `description`, `live` off, `hidden` false. An `@accessibility` of `{}` sends nothing.
- **Updates.** `property_count` counts the attribute records, and a `component` record clears them with the component's other
  properties, so a component that `updateComponents` sends again carries exactly the attributes of its new definition: different
  ones replace the old, none clears them.
- **Refusals** (`VALIDATION_FAILED`; the whole message is refused): `@accessibility` not an object (path
  `/components/N/@accessibility`), a key other than the four (`additionalProperties: false`; `.../@accessibility/KEY`), the same
  attribute twice, both `@accessibility` and the legacy bare key (`.../accessibility`, "Duplicate component property"), a
  `label` or `description` that is not a string, a binding or a call, a `hidden` that is not a boolean, a binding or a call, and
  a `live` other than the three strings (`.../@accessibility/live`). A call inside is refused as any call is (unknown function
  in strict mode, arguments that do not fit, `.../@accessibility/label/args/ARG`). Strict and relaxed mode check the same:
  the schema is closed.

**What the core does.** In its property step, a `key` from 248 to 251 is an attribute of the component row, not a catalog
slot: keep it per component (a plain value, or the program to evaluate in the node's data context, like any dynamic property,
re-evaluated when its data changes), and clear it when the next `component` record for the slot arrives. `core/a11y` then maps
it onto the node: `label` replaces the inferred name (the specification's "explicit attributes MUST override inferred
defaults"), `description` is the node's description, `live` its live-region politeness, and `hidden` true leaves the node and
its whole subtree out of the accessibility tree. A record with key 252–254 is ignored.

Why property records and not a new kind: the attributes are component properties with the same value forms (literal or
program), so the core reads them through the path it already has for properties and their bindings, `component` already
clears them on an update, and the format adds two enum groups and no struct.

`time` in input records is the platform's monotonic clock in µs. These units are format 0's choice: the render and platform
lanes may need others, and changing them adds a kind rather than reinterpreting a field.

### Values

`property.value` and `data_write.value` are one of `records_value_*`:

| value | where it is |
|---|---|
| `null` | nothing |
| `boolean` | `number` is 0 or 1 |
| `number` | `number` |
| `string` | `text`, UTF-8 |
| `object`, `array` | `data_write` only: an empty object or array replaces the value at `path`; its members follow as more writes to deeper paths, in the same message. An `array` with `number` N > 0 has the declared length N ([windowing.md](windowing.md)) |
| `program` | `text` is a program (below): anything bound to data, computed, or structured |

The protocol sends a property as a plain value when it is a literal string, number or boolean. One literal string changes kind:
in a catalog with a package layout (the JUI packages, [packages.md](packages.md#catalogs)) a literal value of an enumeration
property goes as `number`, its index in the property's enumeration plus one (the first value is 1; 0 is left for absent), with no
`text`. Basic, and every catalog without a package layout, keeps the name as `string`. A bound or computed enumeration value stays a
program. A property becomes a program when it is any of these:

- a `{"@path": ...}` binding;
- a `{"@call": ...}` call;
- a list or object literal;
- an action.

`flags` carries `records_property_action` for action properties: the core evaluates those when the user acts, not when it draws.

**Action programs.** An A2UI `action` is `{"event": {"name", "context"?, "userMessage"?}}` or `{"functionCall": {...}}`. The
protocol unwraps the first form: the property's program is the event object itself, `{name, context?, userMessage?}` with
bindings still in it, and `flags` also carries `records_property_event`. Its blob is the same as that of the event object
written as a plain value: nothing of the wrapper is left in it. Evaluated when the user acts, it is the action record's payload
(below) as it is, so neither the core nor a platform unwraps anything. Every other action value is compiled as written and has
no `records_property_event`: the `functionCall` form is the object `{"functionCall": <call>}`, its call compiled to a `call`
op like any other (`{"functionCall": {"@call": "openUrl", "args": {"url": "x"}}}` is `string functionCall`, the args object,
`call openUrl`, `object 1`). So is anything else an action may hold: an event that is not an object literal
(`{"event": {"@path": "/e"}}`), a wrapper with more keys. A reader tells the forms apart by `records_property_event` alone.

**The action payload.** `action.payload` is a constant program. It evaluates to an object with these keys:

- `name`: a string;
- `context`: an object, with every binding resolved;
- `userMessage`: a string, only when the action has one.

The protocol adds `surfaceId`, `sourceComponentId` and `timestamp` from the record's slots and `time`, then writes the A2UI
`action` message. A `digest` other than 0 goes into the action's `metadata` (see [JUI extensions](#jui-extensions)).

A host that calls `protocol_press_session(protocol, number)` once at the start of a session, with a random 64-bit number other than 0,
has every action numbered from then on: `metadata.extensions` carries `org_simplesoftware_jui_press` with `"0123456789abcdef-7"`, the
session as 16 lowercase hex digits, a minus, and the action record's `input` in decimal without leading zeros. **This form is fixed**:
agents read it, and give it back in [`juiAnswered`](#jui-extensions). The number only makes a press unique; it never gives a right, and an agent must not take it as a sign of who sent the action. It
comes from the system's random source: `crypto.getRandomValues` on the web, `getrandom` on Linux; Android gives none yet. 0 is no number:
without a random source the host gives 0 or does not call, and the actions go without.

`input` is the record that made the action: for a press the pointer record that lifts, for a long press the one that shows the finger
still there, for a key and an act of a screen reader their own. A new connection keeps the number, `protocol_open` clears it, and without
a number the bytes are the same as without the extension.

A host may attach its own dispatch metadata (A2UI v1.0 `action.metadata`, renderer_to_agent.json) to the action an input causes:
`protocol_action_metadata(protocol, cause, bytes, length)` takes the JSON `{"extensions": {...}}` before the host passes the
`action` record on, and holds it for the next `action` record only, which carries it when its header's `cause` equals `cause`
(the input record's `sequence`). The keys of `extensions` must be UAX #31 identifiers other than `org_simplesoftware_jui_digest` and
`org_simplesoftware_jui_press`; the object holds nothing else, and its minified extensions take at most 512 bytes
(`protocol_action_metadata_cap`). Anything else returns `VALIDATION_FAILED` and holds nothing, so the host dispatches the action without
metadata or not at all; empty bytes clear it. The extensions follow the digest and the press in `metadata.extensions`.

**Text phases.** All offsets are UTF-8 bytes of the focused field's text.

| Phase | `cursor_start`, `cursor_end` | `text` |
|---|---|---|
| `commit` (1) | the caret within `text` (normally its end) | the committed text |
| `preedit` (2) | the selection inside the preedit text | the preedit (composing) text; empty ends composition |
| `delete_surrounding` (3) | bytes to delete before the selection, bytes to delete after it | empty |
| `selection` (4) | the new selection's start and end in the field | empty |
| `compose_region` (5) | start and end of the existing text that becomes the composing region | empty |

### An action of a page that is gone

Render names a page by its surface slot and a component by its slot, and a new page takes the slots of a deleted one. So the protocol
keeps, for each surface slot, the `sequence` that follows its last deletion. An `action` whose `seen` is older was made on the page
before; so was an `agent_call` or an `error` whose header's `cause`, the same number, is older. None of them makes a line, also when the
slot is empty, and the records behind it are taken as usual. An `agent_call` is [refused](#agent-function-calls), as its surface is not
active. For each such `action` the core also gets one `error` record `ACT_LOST` whose `cause` is the number of that `action` record (the first eight that wait;
further ones share one without a number), and for an `agent_call` with `records_agent_activated` one without a number, at once or when the
message that is half read ends. An `error` is dropped quietly: no person waits for it.

The numbers have 32 bits and go round after 2^32 records. When the counter comes round to the number kept for a slot (0 for a slot never
deleted), an action on its way at that moment is told as lost although its page stands. None goes to a wrong page.

## Named keys

A key without a printable character has `code` = `records_key_named_base` (0x110000) + its index in the table below, the
`records_named_*` constants (C) and `enum_named` (the web glue's generated layout). Indices never change; new keys go at the end,
below `records_cap_named_key` (256). The web glue maps a DOM `KeyboardEvent.key` to its row by writing the name in snake case
(`ArrowLeft` → `arrow_left`, `F12` → `f12`).

| Index | Name | | Index | Name | | Index | Name |
|---|---|---|---|---|---|---|---|
| 0 | `enter` | | 11 | `page_up` | | 22 | `f3` |
| 1 | `backspace` | | 12 | `page_down` | | 23 | `f4` |
| 2 | `delete` | | 13 | `insert` | | 24 | `f5` |
| 3 | `tab` | | 14 | `caps_lock` | | 25 | `f6` |
| 4 | `escape` | | 15 | `shift` | | 26 | `f7` |
| 5 | `arrow_left` | | 16 | `control` | | 27 | `f8` |
| 6 | `arrow_right` | | 17 | `alt` | | 28 | `f9` |
| 7 | `arrow_up` | | 18 | `meta` | | 29 | `f10` |
| 8 | `arrow_down` | | 19 | `context_menu` | | 30 | `f11` |
| 9 | `home` | | 20 | `f1` | | 31 | `f12` |
| 10 | `end` | | 21 | `f2` | |  |  |

## Programs: the bytecode

A program is a self-contained blob: the core can copy it out of the record and keep it. Its layout:

- `RecordsProgram {op_count, pool_bytes}`, two 16-bit numbers, 4 bytes;
- `op_count` ops of 8 bytes each: the code and the catalog slot of a `call` (255: none) in a byte each, then three 16-bit numbers: `count` (of a
  `call` its function slot, of a `component` its slot; 65,535: none), `offset` and `length`;
- a constant pool of `pool_bytes` bytes. In the programs of the protocol (`records_program_share`) equal texts and numbers
  stand in it once; the core, which writes few and short ones, keeps them as they come (`records_program_finish`).

Op `offset`s count from the start of the blob and point into the pool. `records_program_op` (checked) and `records_op_read` (of a program that
`records_program_check` has passed) read an op into a `RecordsOp {code, count, index,
offset, length}`, `records_op_pack` writes one; numbers are read with `memcpy`. The blob has no alignment. A program has at most
`records_cap_program_ops` ops and holds at most `records_program_values` values at once (`records_program_held`, checked by the protocol).

It is a stack machine. Every op pushes exactly one value. A checked program leaves exactly one value: the result.

| op | pops | operand | pushes |
|---|---|---|---|
| `null`, `true`, `false` | 0 | — | that constant |
| `number` | 0 | `offset` → a `double` in the pool (`length` 8) | the number |
| `string` | 0 | `offset`, `length` → UTF-8 in the pool | the string |
| `list` | `count` | — | a list of the popped values, in push order |
| `object` | 2 × `count` | — | an object: pairs pushed as key (a string), value, ... in order; a later key wins |
| `path` | 0 | `offset`, `length` → the path text | the data-model value at the path, resolved in the current data context: a path starting with `/` is absolute, otherwise relative to the template item; a missing value is `null` |
| `call` | 1 (the args object) | `offset`, `length` → the function name; `count` = catalog slot or `RECORDS_NO_CATALOG`; `index` = function slot in that catalog or `RECORDS_NONE` (not in a known catalog: an agent function) | the function's result |
| `index` | 1 (the offset, a number) | — | the `@index` system function: the 0-based index of the current template item plus the offset |
| `component` | 0 | `index` = a component slot | a reference to a component (for structured properties such as tab items) |
| `concat` | `count` | — | the popped values turned into strings and joined in push order: the compiled form of a `formatString` template |

`records_program_check(program, length, constant_only)` refuses:

- an unknown op;
- an operand outside the pool;
- a call with a catalog or function slot past its cap;
- a component slot past its cap;
- a stack underflow;
- more than 256 ops;
- a pool over 16 KiB;
- an end with other than one value.

With `constant_only` it also refuses `path`, `call`, `index`, `component` and `concat`. That is the form of an action payload: a
value tree.

**Templates.** Core's `formatString` returns its `value` argument as it is, so the protocol compiles the `${...}` template of a
`formatString` call's literal `value` into ops (`protocol/src/template.c`), with the grammar of the reference expression
parsers. Literal text becomes `string`, `\${` the text `${`, a `${path}` (absolute or relative) `path`, a quoted string,
number, `true`, `false` or `null` its constant, and a call `name(arg: value, ...)` an `object` of its named arguments and a
`call`. A call inside a template has no `catalogId` of its own: it gets the catalog slot of the enclosing `formatString` call
and its function slot there, and it is checked like any other call. `${@index()}` and `${@index(offset: n)}` become `index`.
The parts are joined by one `concat`; a template that is one literal stays a `string`. Templates nest at most 100 levels
(`templateDepth` of `docs/limits.md`, the reference parsers' depth); a malformed template is refused with `VALIDATION_FAILED`
at the path of `value`, with the reference parser's message, since the protocol checks it as it validates the message.
Identifiers follow UAX #31 as Python's `str.isidentifier` does: a path takes XID_Continue code points and `/ . -`, a
function or argument name starts with XID_Start or `_` and goes on with XID_Continue (`protocol/src/xid_table.c`,
packed from Unicode 15.0.0 `DerivedCoreProperties.txt` properties `XID_Start` and `XID_Continue` under UAX #31 as
Python's `str.isidentifier` sees `U+0080..U+10FFFF`, surrogates excluded: 1037 runs of class 1 and 2 stored LSB-first
as a class bit, order-1 Exp-Golomb gap from the previous run's end, and order-2 Exp-Golomb length less one; the
removed generator `tools/records/gen_xid.py` stays in history at commit `f8211de8e`); a number literal past the double range is refused as out of range.

**Who does what.** The protocol lane writes the compiler: A2UI values and `${...}` templates go in, programs come out (#13, #94).
The core lane writes the interpreter and the functions. Each side reads the other's work only through this table and this page.
Evaluation errors, a recursion limit for instance, go back as `error` records with the A2UI code.

**Writing programs.** `RecordsProgramWriter` is caller storage of about 21 KiB, fine for a static. The calls:

1. `records_program_reset`;
2. `records_program_emit(code, count, index)`, `records_program_text(code, text, length)` (for `string`, `path` and `call`),
   `records_program_number`, and `records_program_resolve(catalog, function)` (fills in the call just emitted);
3. `records_program_finish(out, capacity)`, which returns the blob's length, or 0 after any overflow.

## Catalog tables

The slots in `type`, `key` and a call's `index` point into the catalog's validation tables, `ProtocolCatalog` of
`protocol/catalogs/catalogs.h`: per component type its properties (name, value kind, enum values, required), whether its schema
is closed and checkable, its allowed parents and children, its [Child-typed locations](#child-locations); per function its
arguments, return kind and callers; and the catalog's `hash`. The hash is the first 8 bytes, read as a big-endian `uint64_t`, of
the SHA-256 of the catalog's JSON Schema file, its bytes as read; the `catalog` record carries it. The basic catalog's is
`0x4d625000da803693`. A property's
slot (`CatalogProperty.slot`, the `key` of its records) is kept apart from its index in the tables, the position the validator uses.
For a catalog with a package layout (`tools/packages/catalog.sh json`, [packages.md](packages.md#catalogs)) the slot is the layout's:
the place among the properties without `component`, `weight` and the Child-typed ones, `weight` 7, the Child-typed ones none
(`catalog_slot_none`, sent as `RECORDS_NONE`). Otherwise (Basic, which the core resolves by name, and the conformance suites' catalogs)
it is the position in the type's list. A function's slot is its position in the catalog's list, an argument's its position.
An argument's JSON Schema `default` is kept as minified JSON in the strings, offset plus one in `ProtocolCatalog.defaults`, one
entry per property row (0: none; the table is NULL when no argument has one). An object argument whose members declare defaults
links them as member rows after all argument rows (`first`, `count` of its row; kind `any`); a default deeper than an argument's
members stops `gen.sh`. A `callAgentFunction` carries its arguments with these defaults applied (a2ui_protocol.md, Agent function
calls: `args` with the schema's defaults applied): a missing argument with a default gets it, and an argument given as an object
gets its missing members' defaults; an argument's own object default carries its members' defaults too.
A component definition's `metadata` (`{"extensions": {...}}`, A2UI v1.0 catalog_definition.json) is kept the same way, minified
JSON offset plus one per type in `ProtocolCatalog.type_metadata` (NULL when no component has one); nothing in JUI reads it yet but
the conformance runner, as an SDK's loaded catalog exposes it.
A component property that is an object, or an array whose `items` are objects, links the members of that object schema (`$ref`
and `allOf` resolved) as member rows after the type's own rows: `first`, `count` of the owning row, which carries
`catalog_property_members`, and `catalog_property_closed` when the object schema has `additionalProperties` or
`unevaluatedProperties` false. A member row has its name, kind, enumeration values and `catalog_property_required`, slot none.
JUI checks one level: a member whose own object schema has a required member, is closed or has a bound stops `gen.sh`.
The `minimum`, `maximum`, `exclusiveMinimum` and `exclusiveMaximum` of a property or member row (`$ref` and `allOf` resolved, the
tightest kept) go to the sparse `ProtocolCatalog.bounds`, `CatalogBound {row, flags, minimum, maximum}` (`flags` of
`catalog_bound_*`), `bound_count` rows in row order; NULL and 0 when no row has one. The protocol refuses with `VALIDATION_FAILED`
a literal number outside its row's bounds (path the property, or `/property/item/member`), an object or array item missing a
required member (path `.../member`), a member a closed object does not declare, a member value of the wrong kind, and an array
item that is not an object; bindings and calls in place of the object, or of an item, are not checked. A string's `pattern`
is not kept.
The enumeration values of a property are listed in schema order; in a catalog with a package layout that order numbers them
(index plus one, [above](#values)).
Slots are below 248, the first [reserved key](#accessibility-attributes). `tools/catalog/gen.sh` writes
the tables from a catalog's JSON Schema with jq (`gen.jq`); `tools/catalog/tests/gen_test.sh` fails when
the committed file is stale. `gen.sh` loads a v1.0 catalog only if it keeps the
catalog load rules of A2UI v1.0 (UAX #31 names for components, properties, functions, arguments and extension keys; metadata
holding only `extensions`; `requiresUserActivation` only on `rendererOnly` functions; no `$ref` outside the file but to
`common_types.json`), and leaves out the entries an `anyComponent` or `anyFunction` union does not list. In messages the
protocol holds a call's function name and argument names to the same identifier rule (`VALIDATION_FAILED`, in a
`callRendererFunction` `INVALID_FUNCTION_CALL`), as it does component ids and extension keys; a byte past ASCII counts as an
identifier character (no Unicode tables). The protocol registers the basic catalog by default (`protocol_config_default`, relaxed mode). A
host adds catalogs after `protocol_open` with `protocol_add_catalogs(protocol, catalogs, count)` (A2UI's `addCatalog`): `catalogs`
is the whole new list in caller storage, the held list first and unchanged, the added tables after it. It returns 0, or
`records_code_catalog_error` and changes nothing when the list does not extend the held one, an added id is already held or
repeats, a message is half read, or no catalog was configured (a protocol without catalogs checks none). Registering is not taking
a slot: the slots the connection already assigned stay as they are, an added catalog takes the next slot when a message first
names it, and the list may be longer than `records_cap_catalog`, which caps the catalogs one connection names. An added catalog
is usable from the next message on, by every surface whose protocol version it has.

The JUI package catalogs have tables too, generated the same way from `catalogs/<name>/catalog.json`: `protocol/catalogs/nav.c`,
`overlay.c` and `table.c`, with the package layout, each its own library (`//protocol/catalogs:nav`, `:overlay`, `:table`), each with the SHA-256 hash of
its file (nav `0x765eb70eb1d6c3de`, overlay `0x317f7ddf0d776f49`, table `0x06f812174c9923e0`). They are not defaults: a platform
links the ones it can render. `//protocol/catalogs:known` (`protocol/catalogs/known.h`) lists every generated table,
`protocol_catalog_known[]` and `protocol_catalog_known_count` (basic first), and finds one by id, `protocol_catalog_find(catalog_id)`
(NULL for an id without a table). The web protocol wasm registers every known catalog at `proto_start` ([transport.md](transport.md#web));
Native apps register each catalog they link (`packages_protocol`): Basic with its table, every other catalog as an open catalog
(no table, hash 0), so the core refuses to bind a linked package until `platform/native/packages` takes its table from
`protocol_catalog_find` (platform lane). A surface or `@catalogId` naming a catalog that is not
registered is refused with `CATALOG_NOT_FOUND`. A call without its own `catalogId` resolves against the surface's default catalog
in either key order of `createSurface`: when `components` comes before `catalogId`, or there is no `catalogId`, the protocol
compiles the components first and resolves and checks their unresolved calls when the message ends (`protocol/src/late.c`),
with the same codes ("Surface has no default catalogId" when there is none) at the path of the property that holds the call
(`/components/N/KEY`, plus `/args/ARG` for an argument of a call at the property's root). Without an a2ui checkout, `tools/catalog/tests/gen_test.sh` checks every
`catalogs/*/catalog.json` against its table and `known.c` (the CI `gate` job); with one it checks `basic.c` too (the `conformance` job).
The catalog lane may regenerate these generated tables (the `<name>.c` files and the `known.c` listing) in the same pull request
that edits a schema, with `tools/catalog/gen.sh catalogs/<name>/catalog.json protocol/catalogs/<name>.c <name>
<(tools/packages/catalog.sh json catalogs/<name>/catalog.json)`; the generator stays the protocol lane's, and a new catalog's
library (`protocol/catalogs/BUCK`) and declaration (`catalogs.h`) are added by the protocol lane. `gen_test.sh` prints that command
when a table is stale, and checks each package's slots against `packages/<name>/src/catalog.h`.
Table bytes (strings, names, types, properties, functions, locations, defaults, metadata, bounds, as `gen.sh` prints them): basic 3,227,
nav 1,391, overlay 1,373, table 1,136; on wasm32 the libraries own 3,485 (with the Basic extension listing), 1,514, 1,500 and 1,285
bytes (`catalog_<name>_wasm32` in `budgets.json`).

`protocol/catalogs/basic.c` is generated from `catalogs/basic/v1/catalog.json` of the A2UI repository (Copyright Google LLC,
Apache License 2.0) at commit `1dec625a065ee1054d797fc96984462e84e77a51`, the commit of `conformance/a2ui.version`. It holds
the names, kinds and enum values of that schema as data, not its text. `gen.sh` adds JUI's Basic extensions from `tools/catalog/basic_extensions.json`
(Text `juiVerbatim`, `juiTone` and `juiStrong`, TextField `readOnly` and `maxLength`, Button `juiShortcut`, `juiBusy`, `juiBusyOnPress` and `juiTone`, Icon `juiTone`, Column `juiRows`, List `juiSelection`, `juiSelectionMode` and `juiRows`,
Column `juiShown`, [catalogs/basic.md](catalogs/basic.md)) after each type's own properties, so their slots follow the upstream ones; the hash
stays the upstream file's. JUI's own functions come from `tools/catalog/basic_functions.json` the same way. Every name stands in `catalogs/names.tsv`:
`tools/catalog/names.sh check` fails when a component, property or function is gone or has another type and `catalogs/breaks.tsv` does not say so. Their schemas follow what the core reads: `readOnly` a DynamicBoolean, `maxLength` a DynamicNumber,
`juiShortcut` a DynamicString (the core evaluates it each frame), `juiSelection` a DataBinding only (the List writes the
selection to that path, so a literal or a call is refused: the value kind `binding` takes nothing but a `path` program;
a DataBinding as one branch of a union stays `dynamic_value`), `juiSelectionMode` the static enum `"single"` | `"multiple"`
(default single; the core maps a literal enum value only). Strict mode accepts them on their own component type only. `gen.sh`
also writes their names as JSON text, `protocol_catalog_basic_extensions`, which the capabilities advertise
([JUI extensions](#jui-extensions)).

### Renderer function calls

`callRendererFunction` is the one agent message that asks for an answer. The protocol checks the call against the catalogs
(`catalogId` is required at the top level, the function must exist and allow the agent as caller, the arguments must fit its
schema, nested calls as anywhere else) and against the surfaces (`surfaceId`, when given, must name an active surface). A call
that passes becomes one `function_call` record and a `commit`; render runs it and sends one `function_result` back, and
`protocol_receive` turns that into the wire answer:

- `code` 0: `{"version":"1.0","rendererFunctionResponse":{"functionCallId":ID,"value":V}}`;
- otherwise: `{"version":"1.0","rendererFunctionResponse":{"functionCallId":ID,"error":{"code":C,"message":M}}}`.

A `function_result` with a code past `records_code_count`, a `call_id` over the id cap or a `value` that is not a constant
program is refused (`refused` counts it, nothing is written). The protocol answers on its own, with no record, when it can
decide: an unknown function, a function the agent may not call (`rendererOnly`), arguments that do not fit, an `@index` call
or a `surfaceId` that names no active surface give `rendererFunctionResponse` with an `error`. A message that is malformed
(no `functionCallId`, no `callFunction`, `callFunction` not an object or not a call, no `catalogId`) gives an `error`
message correlated by `functionCallId` instead of `surfaceId` (`"surfaceId":""` when even the id is missing). In both forms
catalog, schema and lookup failures carry `INVALID_FUNCTION_CALL`, a call past a depth cap `EXECUTION_ERROR`.

### Agent function calls

`agent_call` (40 bytes: header 16, `surface` at 16, `flags` at 20, span `call_id` at 24, span `program` at 32) is render's
request for a function the agent implements. `flags` has one bit, `records_agent_activated` (1): the call comes from an action a
user started, so a function that `requiresUserActivation` may run. `protocol_receive` checks it, writes the `callAgentFunction` line and keeps the
call in a fixed pending table of `pendingAgentCalls` entries ([limits.md](limits.md)):

    {"version":"1.0","callAgentFunction":{"surfaceId":S,"functionCallId":ID,"callFunction":{"@call":F,"catalogId":C,"args":A}}}

where `C` is the resolved catalog id (the call's own, else the surface's default). The checks follow the routing rules of the
specification. Each refusal is a `function_result` (P) with a code and a message, in its own committed batch, and nothing is
sent:

| refusal | code |
|---|---|
| `surface` names no active surface, or the call was made on a page that [is gone](#an-action-of-a-page-that-is-gone) | `EXPRESSION_ERROR` |
| an `@` system function | `EXPRESSION_ERROR` |
| the catalog slot names no registered catalog, or the surface has none | `CATALOG_ERROR` |
| the catalog declares the function without the renderer as a caller (`agentOnly`): "Function 'F' is agentOnly and cannot be called by the renderer" | `EXPRESSION_ERROR` |
| the catalog declares the function with `requiresUserActivation` and `flags` lacks `records_agent_activated`: "Function 'F' requires user activation" | `EXPRESSION_ERROR` |
| the arguments do not fit the declared function's schema (unknown key of a closed schema, a wrong type, a missing required key): "Validation failed for function 'F': " and the reason | `EXPRESSION_ERROR` |
| `call_id` is already pending | `EXPRESSION_ERROR` |
| the pending table is full | `EXPRESSION_ERROR` ("Too many pending agent function calls") |
| the line does not fit an empty JSON outbox | `EXPRESSION_ERROR` |

A function the catalog does not declare is sent. A record that is malformed (no `call_id`, a `call_id` over the id cap, a
program that is not constant arguments followed by one `call`) is refused (`refused` counts it) and gets no answer. When the
JSON outbox already holds lines and the request does not fit, or a refusal cannot be written now (a message is open or the record
outbox is full), `protocol_receive` returns the offset of the `agent_call` so the host retries it after draining.

`agentFunctionResponse` from the agent ends the call: with `value` it becomes a `function_result` with `code` 0 and the value as
a constant program (its keys are plain data: `@call`, `@path` and the reserved keys are not interpreted); with
`error: {code, message}` it becomes `code` `EXPRESSION_ERROR`, the code the specification gives routed failures, and the
agent's `message` verbatim. The `function_result` and a `commit` form one message. A response whose `functionCallId` is not
pending (unknown, already answered, or dropped) is ignored without an error, as the specification asks. A response without
`functionCallId`, with both or neither of `value` and `error`, or with an `error` lacking a string `code` and `message`, is a
`VALIDATION_FAILED` error and the call stays pending. `deleteSurface` and `protocol_close_surfaces` drop the surface's pending
calls; render treats its own calls on that surface as cancelled. The specification defines no timeout, so the protocol keeps a
call until one of these happens.

Render's side is `jui_eval_route` in `core/eval` (`core/eval/eval.h`). It evaluates a value under the specification's routing
rules. A call to a function the surface's catalog implements locally runs locally: a core function, or a package function
(`JuiRoute.names`: the `functions` of the slot's `catalog` record and the functions of the package bound to the slot; only an
action runs a package function, so a binding that calls one fails with "Function not found"). A system function (`@`) never routes, and an
unknown one is an `EXPRESSION_ERROR`. Inside a `formatString` template part, a function that is not local, or that fails,
becomes an empty string, and the failure is noted once. Any other call becomes an `agent_call`. Its arguments are evaluated
first: a pending or failed argument makes the whole call wait or fail without sending anything. Calls made from bindings and
checks share one entry per surface, catalog, function name and argument value, with key order ignored. They keep its answer
until the data model of the surface changes, and a new binding retries a failed one. Calls made from actions get a scope of
their own (`jui_eval_route_scope`): they are never shared or cached, they carry `records_agent_activated`, and
`jui_eval_route_release` frees them. `jui_eval_route_send` writes the waiting calls in the order they were made, with the ids
`r1`, `r2` and so on. `jui_eval_route_settle` takes the `function_result`. A failed answer is queued once for an
`EXPRESSION_ERROR` (`jui_eval_route_error`), and the value stays failed until it is retried. `deleteSurface` forgets the
surface's calls (`jui_eval_route_forget`). The table holds `jui_route_call_cap` calls: when it is full, the oldest answered
entry is reused, and if none is answered the new call fails. `jui_eval_rpc` answers a `function_call` against the surface's
data model, or against an empty model when the call names no surface. Tests: `core/eval/tests/route_test.c` and the
conformance runner's `agent_function_routing` suite (`conformance/tests/runner/route*.c`).

### Renderer data model on renderer-to-agent messages

While an active surface has `sendDataModel`, every line `protocol_receive` writes for the agent (`action`, `error`,
`rendererFunctionResponse`, `callAgentFunction`) is wrapped with the transport metadata the specification defines
(`renderer_data_model.json`):

    {"message":<the A2UI message>,"metadata":{"a2uiRendererDataModel":{"version":"1.0","surfaces":{S:MODEL,...}}}}

The specification gives that shape in its "Renderer data model" section (`specification/v1_0/docs/a2ui_protocol.md`): "When
`sendDataModel` is enabled for a surface, the renderer includes the `a2uiRendererDataModel` object in the transport metadata,
following the `renderer_data_model.json` schema". That schema requires `version` (the constant `"1.0"`) and `surfaces`, a map
from surface id to that surface's data model as a JSON object, and allows no other member.

`surfaces` holds the data model of every active surface with `sendDataModel`, as `protocol_data_model` writes it. The wrapper
is what the transport sends as the message and its metadata (A2A `message.metadata`). Lines `protocol_feed` writes (errors
about the agent's own messages and the protocol's own `rendererFunctionResponse` refusals) are not wrapped: they keep a fixed
4 KiB reserve. A wrapped line that does not fit the 48 KiB JSON outbox is refused like any line that does not fit.

### Batches and topology allowances

Besides one message per JSON document, `protocol_feed` takes the two batch forms of A2UI v1.0: a JSON array of messages
(`agent_to_renderer_list.json`) and an object whose only key is `messages` holding that array
(`agent_to_renderer_list_wrapper.json`). Each element is one message with its own `commit` or its own error: a failed element
is rolled back alone and the next element still runs. An element that is not an object fails with "A message must be a JSON
object"; a `messages` value that is not an array fails with "messages must be an array of messages".

`Protocol.allowed` relaxes the topology checks of strict mode, as a renderer's validation config does: the bits
`protocol_allow_orphans` (a component no path from the root reaches), `protocol_allow_dangling` (a child reference to an id
that does not exist) and `protocol_allow_missing_root` (a surface with components but no `root`). `protocol_open` sets none in
strict mode and all of them in relaxed mode; the host may change the field between messages. `protocol_allow_cycles` (a child
reference to a component's own ancestor, or to itself) is in neither: a host that sets it relies on the render core, which draws
the repeated child as a hidden stand-in and reports `CYCLIC_REFERENCE` ([Core diagnostics](#core-diagnostics)).

## Writing records

`RecordsWriter` writes into an 8-aligned buffer. The calls:

1. `records_writer_open(buffer, capacity, first_sequence)`;
2. `records_writer_start(kind, cause)` returns the zeroed struct with its header filled in;
3. `records_writer_tail(bytes, length)` appends to the tail, 8-aligned, and returns the span;
4. `records_writer_finish` pads the record and sets its length.

A record that does not fit is rolled back. `failed` then stays set until the writer is opened again, so a batch writer can stop and
retry later (backpressure).

### Told, not refused

A property that the component's catalog does not have is left out, and the message is taken (#1582). The agent gets one
`VALIDATION_FAILED` for the component, at the property's path: `f (TextField): "placeholdr" is unknown; one of label, value, ...;
left out`. It is said once for the property's name and the component's type, however many components have it and however often they
are sent, until a surface is created. Where something else is wrong with the component too, or the schema is closed, or in strict
mode, the message is refused and nothing says "left out". The error is written while the message is read, so it also stands when a
later component refuses the message.

A type that JUI does not draw yet (a catalog and a name in `protocol/src/undrawn.c`) is taken as well, and the agent gets one
`VALIDATION_FAILED` for its first component, at that component's path: `s (StepMap): this type is not drawn yet; only its words and what is
inside it are shown` (#1700). It is said once for the type, until a surface is created.

In the same way the agent hears of a `weight` that counts for nothing (#1732): `wide: "weight" counts only directly in a Row or
Column`, at the component's path, when a message is taken after which a List, a Card or another component of the basic catalog that
gives no room by weight holds `wide`. It is said once for the component's name, until a surface is created. A component that nothing
holds is not judged, nor one in a component of a package or of an unknown type.

### Core refusals

The protocol validates a message against its own caps; the render core holds smaller ones in places (a component's child
locations, about 2,045 ids, see [Child locations](#child-locations)), so a record the protocol sent can still be refused by
the core. The host then writes an `error` record back into `protocol_receive`, and the agent gets an A2UI `error` message:
`records_refusal(writer, record, length, code)` (`records/refusal.h`, library `//records:refusal`) writes `code`
(`VALIDATION_FAILED` today), the refused record's `surface` and `component` where its kind has them, `cause` set to its
`sequence`, and the message "The renderer refused a KIND record" with the kind's name in `records.tsv`. Only records the
protocol sends get one (a refused input record of the platform stays the host's). The native driver writes it into its error
queue, which `driver_outgoing` hands on before the actions; the web core (`jui_web_accept`) writes it into the engine outbox the
render worker sends to the protocol worker. Each host also logs the first refusal: Linux on standard error, the web render
worker with `console.warn` (it still posts `rejected` to the page), Android with each refusal (`android_note`).

### Core diagnostics

While it builds a frame the render core reports these states of the component tree as `error` records in the engine outbox, `cause`
set to the last protocol record applied, `surface` the component's surface and `component` its slot:

| Code | Value | When | What the core draws |
|---|---|---|---|
| `UNKNOWN_COMPONENT_TYPE` | 15 | a component whose catalog has no such type: the basic catalog does not know its type name, or another catalog's package has registered and has no component for its `type` (none, or past the package's count); until the package registers, the component is a loading placeholder and is not reported | nothing: no layout space (a `weight` gives it none), nothing painted, no accessibility entry, no focus; a loading placeholder that turns out unknown loses its box in that frame |
| `CYCLIC_REFERENCE` | 16 | a child that is already an ancestor in the same data context (`component` is the repeated component) | that child as a stand-in: hidden, no height, not expanded |
| `EXPRESSION_ERROR` | 7 | a `regex` whose pattern the core does not support: a lookbehind, a backreference, repeats that overlap, too long (#1582). On the web only once the late file with the regular expressions is there | the component as if the call were not there: a check with it is off |

Each is reported once per component and code: a bit in the component's row, cleared when a `component` record defines it again. A
record that does not fit the outbox is tried again on the next frame. The message is English text for the log; the protocol maps
the record to an A2UI `error` message with the surface's id and, where it has one, the component's.

## JUI extensions

Everything JUI adds to A2UI v1.0 is an extension with one key, `org_simplesoftware_jui_<name>`: the owner's reversed domain
joined with underscores, a UAX #31 identifier as A2UI asks of third-party extensions (no dots; `a2ui_` is reserved). The same key
is used wherever the extension shows:

- in the renderer capabilities (`protocol_capabilities`, [limits.md](limits.md)) it is a root key next to `"1.0"` (the root object
  is open, `"1.0"` is closed); its value is the extension's parameters, `{}` when it has none;
- in `action.metadata.extensions` of an action going to the agent it carries the extension's value for that action;
- an agent sends an extension's own message fields only to a renderer that advertises its key.

| Key | Capabilities | Agent to renderer | Renderer to agent |
|---|---|---|---|
| `org_simplesoftware_jui_limits` | the caps of [limits.md](limits.md), name to number | — | — |
| `org_simplesoftware_jui_window` | `{}` | `updateDataModel` may carry `"juiWindow": {"offset": O, "length": N}` (below) | — |
| `org_simplesoftware_jui_log` | `{}` | the message `juiAppendLog` (below) | — |
| `org_simplesoftware_jui_answered` | `{}` | the message `juiAnswered` (below) | — |
| `org_simplesoftware_jui_digest` | not advertised | — | `action.metadata.extensions.org_simplesoftware_jui_digest`: the action record's `digest` as 16 lowercase hex digits, only when it is not 0 |
| `org_simplesoftware_jui_press` | not advertised | — | `action.metadata.extensions.org_simplesoftware_jui_press`: the session and the number of the input record, `"0123456789abcdef-7"`, only when the host gave a session number ([above](#kinds)) |
| `org_simplesoftware_jui_basic` | each Basic component's JUI extension properties, `{"Text": ["juiVerbatim", "juiTone", "juiStrong"], "TextField": ["readOnly", "maxLength", "disabled"], "Button": ["juiShortcut", "juiBusy", "juiBusyOnPress", "juiTone"], "Icon": ["juiTone"], "Column": ["juiRows"], "List": ["juiSelection", "juiSelectionMode", "juiRows"], "CheckBox": ["disabled"], "ChoicePicker": ["disabled"], "Slider": ["disabled"], "DateTimeInput": ["disabled"]}`; only when the configuration holds the protocol's own basic table (`protocol_catalog_basic`) | those properties on those components ([Catalog tables](#catalog-tables)), in strict mode too | — |

**Windows** ([windowing.md](windowing.md)). `updateDataModel` with `"juiWindow": {"offset": O, "length": N}` becomes, in one
committed message, one `data_write {value: array, number: N}` at `path`, then the items of `value` at `path/(O + i)` as usual.
The protocol accepts `juiWindow` in strict mode too. It refuses with `VALIDATION_FAILED`: N not an integer from 1 to
16,777,216 (`windowLength` of [limits.md](limits.md); path `/juiWindow/length`), O not an integer ≥ 0 (`/juiWindow/offset`),
`value` not an array or O + its length over N (`/value`). In the protocol's own copy of the data model the array holds the
window's items only: a later write at an index below O is refused with `DATA_ERROR` ("List index is before the window"), an
index up to N − 1 is accepted (not only up to `listIndex`), and `protocol_data_model` writes the array as the window's items.

**Logs** ([log-view.md](log-view.md)). `{"version": "1.0", "juiAppendLog": {"surfaceId", "componentId", "lines", "clear"}}`
becomes, in one committed message, one `log_append` record, or several when the lines pass one record; the protocol accepts it in strict mode too. It refuses with
`VALIDATION_FAILED`: `componentId` missing or not a string (`/componentId`), `lines` missing or not an array of strings
(`/lines`, or `/lines/N` for item N), a line holding a line break or U+0000 (`/lines/N`), `clear` not a boolean
(`/clear`), and lines past one message ("Lines exceed what one message holds", `/lines`); a surface that is not active is an
`INTEGRITY_ERROR`.

**Answers.** `{"version": "1.0", "juiAnswered": {"press": "0123456789abcdef-7"}}` says that the answer to that press is complete, also when
nothing on the screen changed. `press` is the text that came with the action, given back as it was. The agent sends the message after
the changes that belong to the answer, in the same batch or later. It becomes, in one committed message, one `answered` record; the
protocol accepts it in strict mode too, and it belongs to no surface.

- A number of another session, one of a press that this session has not sent yet, and any number when the session has none are dropped
  without an error and without a record: such an answer is late or meant for another page.
- `press` missing or in another form than the [fixed one](#kinds) (another length or capital letters in the session, a leading zero, more than
  4,294,967,295) is refused with `VALIDATION_FAILED` (`/press`).
- **When to send it.** The number in an action is the sign that this client understands `juiAnswered`. An agent that does not read the
  capabilities sends the message only on a connection whose own action carried a number. An older client without the message gives no number,
  and would refuse the message with an error line.
- An agent that never sends it: everything works as before.

## Changing the format

- **Additive only:**
  - new kinds go at the end;
  - new enum values and caps go at the end of their group;
  - a new field goes in a new kind, not into an old struct. Every struct change moves the hash, and binaries built from
    different tables then refuse each other at `hello`.
  - While `format` is 0 (before the first release), a field may also be appended at the end of an existing kind. The hash
    moves and every binary is rebuilt from the same table.
- **`format`** goes up only for a change that is not additive.
- **Review.** The table and this page change in the same pull request.
