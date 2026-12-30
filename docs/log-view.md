# Log view: a growing log without the data model

*Ticket #603 (epic #553) · implemented by #604, #605, #606, #607, #608, #609 · decided before any of their code*

A running process writes lines for as long as it runs. JUI shows them in one component, `LogView`, without sending them
through the data model or redrawing them all each frame:

- the data model has 2,048 nodes in a 32 KiB arena ([limits.md](limits.md)), so a log written as a list that the server
  rewrites would hit both caps at about a hundred lines and send everything again on each update;
- all text drawn in a frame shares `jui_frame_text_bytes` (8 KiB).

The model is the DataGrid ([windowing.md](windowing.md)): keep the rows somewhere bounded and draw only the ones in
view.

## Where the lines live

The render **core** keeps the lines, in a pool of its own (`core/log/`, `JuiLogs` in the engine, beside the tables
and the data model).

| Where else | Why not |
|---|---|
| A package window | A package keeps scratch only ([sdk.md](sdk.md) rule 3), a package window is 1 KiB, and snapshots and replay cover only core state. |
| The data model | It costs a node and arena bytes per line, and a rewrite per update. |

Each log is two rings:

- a text ring of `jui_log_text_bytes`, holding each line's UTF-8 bytes back to back;
- a line ring of `jui_log_line_cap` entries, each holding a line's start and length (8 bytes).

A line never wraps around the end of the text ring: when it does not fit before the end, it starts at 0.

A log belongs to one component of one surface (the protocol's surface and component slots). The caps are
compile-time constants in `core/log/log.h`. #597 moves them into the build profile with the other caps:

| Cap | Default profile (phone, till, web, `jui_linux`) | `desktop` profile (`JUI_PROFILE=desktop`, #597) |
|---|---:|---:|
| `jui_log_cap`: logs at once | 1 | 4 |
| `jui_log_text_bytes`: text per log | 8,192 | 262,144 |
| `jui_log_line_cap`: lines per log | 256 | 8,192 |
| `jui_log_line_bytes`: bytes per line | 256 | 1,024 |
| owned RAM | 10,272 | 1,310,848 |

Why the default is small:

- `jui_linux` had 18,752 bytes of owned RAM left in December 2026.
- On the web the core window keeps 64 KiB of headroom, so it grows by 10 KiB from the package free pool
  ([packages.md](packages.md)).

A factory screen that needs more runs the desktop build (`JUI_PROFILE=desktop platform/linux/build.sh`,
output under `$JUI_RENDER_CACHE/linux-desktop/`). The caps stay build parameters in `core/log/log.h`;
other builds keep the defaults unchanged.

## The append

**The extension.** `org_simplesoftware_jui_log` ([records.md](records.md#jui-extensions)). The renderer advertises
it as `"org_simplesoftware_jui_log": {}`. The protocol binary does not link the render core, so the caps are not in
the capabilities: [limits.md](limits.md) lists them per build. An agent sends the message below only to a renderer that
advertises the key.

**The message.** It has its own message key, because it changes no data-model value:

```json
{"version": "1.0", "juiAppendLog": {"surfaceId": "run", "componentId": "output", "lines": ["$ make", "cc -c main.c"], "clear": false}}
```

| Field | Type | Meaning |
|---|---|---|
| `surfaceId` | string, required | a surface the agent created |
| `componentId` | string, required | the LogView's id; the log is kept even before the component is defined |
| `lines` | array of strings, required | whole lines, oldest first, with no line break in them; `[]` is allowed |
| `clear` | boolean, default `false` | empty the log (and its dropped count) before these lines and forget where the user had scrolled: a new run in the same view |

The server splits the output into lines; it holds a partial last line until its line break or the end of the run.

**The record.** The protocol turns the message into one `log_append` record (kind 25, protocol to render) before its
`commit`. Lines past one record (`records_cap_record_bytes`, 32 KiB with the record's 48 bytes) go into further records of the same message.
Lines past one message (`messageRecordBytes`, [limits.md](limits.md)) are refused with `VALIDATION_FAILED` "Lines exceed what one message holds"
at `/lines`, so the server sends a longer batch as several messages:

- `surface` and `component`: the slots;
- `count`: lines in this record;
- `flags`: `records_log_clear` when `clear` is true, in the first record only;
- `dropped`: 0 from the protocol;
- span `lines`: each line's UTF-8 bytes followed by one 0 byte.

Simple's server may write the record itself, as it writes other records. The core refuses a record whose `lines` does
not end in a 0 byte or holds a number of lines other than `count`.

## What is kept and what is dropped

The client keeps the newest lines that fit both rings of the log. An append evicts the oldest lines until the new line
fits, and adds each one it evicts to the log's `dropped` count, which saturates at 4,294,967,295.

Nothing evicted comes back: the server keeps the whole output (Simple stores it as blob chunks) and serves it some
other way (a download, a later issue).

A line is stored as sent, with three changes:

- every control character but line breaks and NUL (`\t`, ESC and the rest below U+0020, and U+007F) becomes a space,
  so ANSI escape codes show as text (colours are out of scope);
- a line longer than `jui_log_line_bytes` is cut on a code point boundary and ends in "…" (U+2026);
- an empty line stays an empty row.

A surface's logs go with the surface. A `component` record that defines the component again keeps its log.

## Drawing

- **One row per line, never wrapped.** The row height is the text style's line height. In a monospaced style every
  column lines up (`sdk_style_code`, #604, the default). A line wider than the view is cut at its edge, and
  the whole log moves sideways (`sdk_text_slid`, #1470). How far it is moved, in px, is in the view's mark (`sdk_mark`).
- **Diff lines.** With `diff` true, the first byte of a line picks its style: `+` draws in `sdk_style_added` (the
  success colour, `colorSuccessText`) and `-` in `sdk_style_removed` (the error colour, `colorErrorText`), both in the
  monospaced face at the body size; every other line and an empty line keep `sdk_style_code`. The sign stays in the
  drawn text and in the accessible line. With `font` `body`, every line keeps `sdk_style_body` and one colour even when
  `diff` is true. The two colours reach 4.5:1 on the view's background in every theme and mode.
- **Only the rows in view are drawn**, and only as many as the frame has text room for. The frame's text is 8,192
  bytes; the view takes at most 6,144 of them (`log_text_most`) and leaves the rest to its neighbours.
  - A row takes the bytes of its line, also when it is cut: what is drawn is the whole line, as in its accessible text.
  - When the text limit, not the area, ends the rows and more lines follow, the row directly below the last line reads
    "N more lines below" as accessible text, in the style of the notice at the top; its bytes count in the 6,144.
    At the end of the log, and when the area is full, there is no such row. A page is the rows that are drawn:
    Page Down, Page Up, Home, End and the wheel reach every line. No row is refused, so none is missing without a sign.
- **What the package sees.** `sdk_log_count(node)` gives the lines kept for the node's log, `sdk_log_dropped(node)`
  the lines evicted, and `sdk_log_line(node, index)` a reference to line `index`, from 0 for the oldest kept. A
  reference works in every call that takes a text slot. No line is copied into the package.
- **Position.** The view keeps its first visible line in its state word (`sdk_state`) as an absolute number: dropped
  plus index. Evictions then do not move what the user is reading. The top bit of the word says whether the view
  follows the tail.

## Many appends, one frame

Applying a record changes state only; the frame is built when the host asks for the next one, once, however many
records came in between. A `log_append` therefore stores its lines, marks its `LogView` dirty and returns; 1,000 appends
between two frames cost one build of the next frame, as one append does. A process that prints 1,000 lines a second
costs one frame per display frame, and the transport's backpressure (16 KiB of waiting records,
[transport.md](transport.md)) bounds how much waits.

Appending never takes memory: the lines go into the log's two rings, which are part of the engine, and the oldest
lines go first. For tests, `jui_log_counts` (`core/log/log.h`) gives a log's counters:

| Counter | Meaning |
|---|---|
| `kept` | lines held now |
| `appended` | lines stored since the log was taken or cleared (saturating) |
| `evicted` | lines this client evicted since then (saturating); `dropped` adds the server's own count to it |
| `used_bytes` | text bytes the kept lines take (an empty line takes 1); never above `jui_log_text_bytes` |

The engine counts its frame builds in `builds`; `core/engine/tests/log_test.c` checks that 1,000 appends and one frame
make one build, and `core/log/tests/log_test.c` that 1,000,000 lines use the same bytes as 1,000.

## Past each cap

| Cap | What happens | Shown | Error to the server |
|---|---|---|---|
| lines or text bytes of a log | the oldest lines are evicted | the first row reads "N earlier lines dropped" | no |
| `maxLines` of the view (below the core's cap) | the view shows the newest `maxLines`; the rest count as dropped in that row | as above | no |
| `jui_log_line_bytes` | the line is cut and ends in "…" | the "…" | no |
| `jui_log_cap` logs | the `log_append` for a new log is refused like any core refusal | nothing new | yes: `VALIDATION_FAILED` "The renderer refused a log_append record" ([records.md](records.md#core-refusals)), since the agent passed the documented number of logs |
| a malformed append: a field missing or of the wrong type, a line with `\n`, `\r` or `\u0000` | the protocol refuses the message | nothing | yes: `VALIDATION_FAILED` with the field's path inside the message (`/lines/3`, as `updateDataModel` reports `/juiWindow/length`) |
| a surface that is not active | the protocol refuses the message, as it does `updateDataModel` | nothing | yes: `INTEGRITY_ERROR` "Surface is not active; send createSurface first" |

## The component

`LogView`, the only component of a new catalog `log`: `io.github.simplesoftwareorg.jui.log.v1`, in `catalogs/log/`
and `packages/log/`, with a 1 KiB window. It is a catalog of its own so that factory components do not change the
hash of `display`.

| Property | Type | Default | Meaning |
|---|---|---|---|
| `label` | DynamicString | none | the accessible name ("Build output") |
| `followTail` | boolean | `true` | whether the view starts at the end and follows new lines |
| `maxLines` | integer | 0: the core's cap | show at most this many of the newest lines |
| `font` | `"code"` or `"body"` | `"code"` | the text style of the lines |
| `diff` | boolean | `false` | draw lines starting with `+` in the success colour and lines starting with `-` in the error colour, keeping the sign in the text; only in the `code` face (`font` `body` keeps one body style) |

**Behaviour:**

- **Diff.** `scenarios/packages/log_diff.jsonl` shows added, removed, plain and empty lines in both themes and both
  modes. With `font` `body` and `diff` true every line keeps the body face and one colour.
- **Following.** While following, the last line stays in view. Scrolling up (wheel, drag, Up, Page Up, Home) stops
  following, and the view keeps its place while lines arrive. Scrolling to the end, End, or the "Jump to end" control
  (shown only while not following, and only when the log has lines) starts it again.
- **Keys and accessibility.** The view is one Tab stop. It is announced with role `log` (`sdk_role_log`), which
  platforms map to their log region (`aria` role `log` on the web). The visible rows are list items with their 1-based
  position among the kept lines.

## Replay and snapshots

**Replay.** `log_append` is a protocol record although its kind number is above the input kinds: it moves the core's
protocol sequence, and the replay ring notes it with its message like every protocol record, so replay applies it again
and gives the same frames. The replay ring's build id includes the log profile (adding `0` for the default caps so
recordings from default builds stay readable); `jui-replay` is built with the default caps and refuses recordings from
the desktop build as `another build (the log profile may differ)`.

**Snapshots.** A snapshot holds no log, as it holds no components. A restart takes the protocol records up to the
snapshot's sequence from the agent's session ([scenarios.md](scenarios.md)), and the logs fold again from their
`log_append` records. The desktop pools (1.3 MB) therefore never need room in the 64 KiB ring, and a long stream needs
no extra snapshots.

**What a restarted client shows.** Until those records arrive, the `LogView` is empty: no rows, no "earlier lines
dropped" row and no "Jump to end". When the session no longer holds
the appends (a new session, or one that dropped them), the view stays empty until the server sends lines again. On
reconnect the server should send the newest lines it wants shown in one `juiAppendLog` with `clear: true` (at most one
record, 64 KiB); the dropped count then starts again from 0.

## Issues

| Issue | What |
|---|---|
| #604 | the monospaced face and `sdk_style_code` |
| #605 | `core/log`, the `log_append` record and its message, the SDK calls, the `log` catalog and package, `LogView`, its scenarios |
| #606 | coalescing: many appends between two frames cost one frame |
| #607 | selecting and copying lines |
| #608 | the 10,000-line scenario and budget |
| #609 | the Stop button's busy state |
| #1031 | coloured added and removed lines in a `LogView` (`diff`, `sdk_style_added`, `sdk_style_removed`, the success and error text tokens) |

This note is merged before any of them starts, except #604, which needs nothing from it.
