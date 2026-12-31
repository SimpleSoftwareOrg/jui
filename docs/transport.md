# Native transport

*Ticket #25 (native side) · owner: protocol lane · source: [`platform/linux/transport`](../platform/linux/transport)*

`//platform/linux/transport:transport` connects a native window to a local A2UI agent. It reads the agent's JSONL over HTTP
streaming or a WebSocket, feeds it into a `Protocol` ([protocol.h](../protocol/protocol.h)), hands the committed records to the
caller, and turns the render core's `action` and `error` records back into A2UI JSON for the agent. It is single-threaded and never
blocks but for name resolution (below), so the window drives it from its own `poll` loop next to the Wayland socket. The web side of
#25 is [`platform/web/protocol/transport.js`](../platform/web/protocol/transport.js) in the protocol worker ([Web](#web), below).

## URLs

| URL | What |
|---|---|
| `http://host[:port]/path` | stream: `GET path` with `Accept: application/jsonl`; the response body is the agent's JSONL |
| `ws://host[:port]/path` | stream and actions over one WebSocket (RFC 6455): one text message per A2UI message |
| `unix:PATH` | stream and actions over one `AF_UNIX` stream socket at absolute `PATH` (at most 107 bytes): JSONL in both directions |
| `http://host[:port]/path` as the action URL | HTTP only: one `POST` per action line, `Content-Type: application/json`, on its own short-lived connection; the response body is JSONL and is fed into the same protocol |

The port defaults to 80; `host` is a name, an IPv4 address or `[IPv6]`. **No TLS in this version**: `https://` and `wss://` are
refused by `transport_open`. Names are resolved with `getaddrinfo` at every connection attempt; that call blocks, which is fine for
the local agents this is for (an IP address or `localhost` resolves at once). Over HTTP without an action URL, action and error JSON
is dropped and counted.

## API

The caller owns all storage: one `Transport` (651,576 bytes on x86-64: the `Protocol` is 578,480 of it, each of the two connections
16 KiB in and 18 KiB out). Times are a monotonic clock in microseconds that the caller passes in, so tests and replays choose them.

| Call | Does |
|---|---|
| `transport_open(transport, config)` | parses the URLs and opens the protocol; false for a URL it cannot use. Nothing connects before the first step |
| `transport_step(transport, now)` | all the work: connect, handshake, read into the protocol, write pending JSON, time out, reconnect when due. Call it on every pass of the loop (after `poll`, and after draining records) |
| `transport_descriptors(transport, fds, capacity)` | fills up to `transport_poll_count` (2) `struct pollfd`: the stream and an action `POST` in flight |
| `transport_wake_at(transport)` | the `now` of the next timer (reconnect, connect timeout), or `UINT64_MAX` |
| `transport_records(transport, &length)`, `transport_records_drained(transport, length)` | committed records for the render core, whole messages only, and how many bytes the caller took |
| `transport_send(transport, records, length)` | action and error records from the render core (`protocol_receive`); returns the bytes taken; the JSON goes out in the next steps |
| `transport_status(transport)` | `state` (`waiting`, `connecting`, `open`, `ended`), last `error` (`transport_error_name`), `http_status`, `failures` in a row, `sessions`, `actions_sent`, `actions_failed`, `lines_dropped`, `retry_at` |
| `transport_close(transport)` | closes the sockets |
| `transport_websocket_accept(key, accept)` | the `Sec-WebSocket-Accept` of a 24-byte key (SHA-1 and base64), for servers and tests |

`TransportConfig`: `stream_url`, `action_url` (NULL or empty for none; ignored for `ws://` and `unix:`), `protocol` (the `ProtocolConfig`),
`retry_first_microseconds` (default 250 ms), `retry_cap_microseconds` (default 8 s), `open_timeout_microseconds` (default 5 s,
from the connect to the end of the response head, or to the connect completing for `unix:`).

```c
static Transport transport;
TransportConfig config = {.stream_url = "http://127.0.0.1:8040/till.jsonl", .action_url = "http://127.0.0.1:8040/till/actions"};
transport_open(&transport, &config);
for (;;) {
    struct pollfd fds[1 + transport_poll_count] = {{wayland_fd(window), POLLIN, 0}};
    uint32_t count = 1 + transport_descriptors(&transport, fds + 1, transport_poll_count);
    poll(fds, count, timeout_until(transport_wake_at(&transport)));
    transport_step(&transport, now_microseconds());
    uint32_t length = 0;
    const uint8_t *records = transport_records(&transport, &length);
    transport_records_drained(&transport, core_accept(records, length));
    transport_send(&transport, core_actions, core_actions_length);
}
```

## Sessions and reconnecting

- A **clean end** is not an error: the HTTP body ends (its `Content-Length`, the last chunk, or the server closing a body without
  either) or the server sends a WebSocket close with code 1000 or no code. The state becomes `ended`, the surfaces stay, and HTTP
  actions keep going to the action URL. A final line without a newline is still a message.
- **Anything else is a disconnect**: a connect or socket error, EOF inside a counted or chunked body or a frame, a non-2xx status
  (101 for a WebSocket), a malformed head or chunk, a failed handshake, a bad frame, a close with another code, or the open timeout.
  The transport waits `retry_first`, doubling per failure in a row up to `retry_cap` (the count restarts once the session's first
  bytes arrive, with or without a reset pending; opening a connection alone does not restart it, so a stream that stays quiet and is
  cut is not tried again at `retry_first`), and connects again.
- **A message cut by a disconnect never reaches the render core**: records are exposed only per committed message, and the partial
  input is dropped (`protocol_discard`, which also ends a batch the cut message was in, so the next session starts outside it).
- **A new connection is a new A2UI session.** At the disconnect the transport emits `surface_delete` for every open surface of the
  old session as one committed batch (`protocol_close_surfaces`), drops the JSON still queued for the old agent, and aborts an action
  `POST` in flight. The batch comes before any record of the new session, so a re-sent `createSurface` never collides. If the record
  outbox has no room for the batch, the transport waits for the caller to drain and does not connect before it is out. Catalog slots
  stay announced.

## Backpressure

The protocol refuses input while more than `protocol_record_reserve_bytes` (16 KiB) of committed records wait to be drained, or while
its JSON outbox has no room for an error line. The transport then keeps the unread bytes, stops reading the socket (no `POLLIN` in
`transport_descriptors`), and TCP stops the agent. After the caller drains, the next step goes on where it stopped; nothing is lost.
The window should drain every frame; each step takes at most 8 reads of 16 KiB per connection.

The answer to an action `POST` does not wait for that room (#1819), as no other `POST` starts before the answer is read: with about 270 actions
waiting the two would wait for each other for good. The transport sets `protocol.json.answering` while it feeds an answer. An error line that
finds no room then is left out, and once lines have gone out the agent hears one time: "Some errors were left out: too many lines wait to be
sent". No action is left out. The Android app does the same for all it feeds; the web takes every line out at once and has no such limit.

## Messages to the agent

Every line the render core's records turn into goes to the agent as it is: `action`, `error`, `rendererFunctionResponse` and
`callAgentFunction` ([records.md](records.md#agent-function-calls)). While a surface has `sendDataModel`, the protocol wraps that line
as `{"message": M, "metadata": {"a2uiRendererDataModel": ...}}` ([records.md](records.md#renderer-data-model-on-renderer-to-agent-messages)):
the A2A binding puts `metadata` in the A2A message's `metadata`, and a JSONL agent reads the wrapper as is. The transport does
not look inside the lines. An `agentFunctionResponse` comes back on the stream or in an action response like any other message.

## Wire details and limits

- **HTTP/1.1**: the response head must fit in 4 KiB; `Transfer-Encoding` other than `chunked` is refused; chunk-size lines (with
  extensions) up to 256 bytes; trailers are read and ignored. `GET` and `POST` send `Connection: close`.
- **Two sources, one protocol**: the stream and an action response feed the same `Protocol`. A source that leaves a message
  half-read keeps the protocol until that message ends; the other waits. Action `POST`s go one at a time, in order.
- **Number of the session**: `transport_number_presses`, called once after `transport_open`, takes 8 bytes from `getrandom`, so that every
  action carries the number of its press ([records.md](records.md#kinds)). False: there is no random number, and the actions go without.
- **WebSocket**: a random 16-byte key from `getrandom`, the accept checked, client frames masked with random keys, text and
  continuation frames fed as they arrive (a message boundary is a line boundary: a newline is fed after a message that does not end
  with one), ping answered with pong, pongs ignored, a close answered. Refused: binary frames, masked server frames, reserved bits,
  control frames over 125 bytes or fragmented, a message over 1 MiB. Text is not checked for UTF-8 here: the protocol's tokenizer
  checks it. No extensions, no subprotocol.
- **Unix-domain socket (`unix:PATH`)**:
  - `PATH` must be absolute (start with `/`) and at most 107 bytes (`transport_unix_path_max`, leaving room for the terminating zero
    in `sockaddr_un.sun_path`). Anything else after `unix:` (empty, relative, or 108 bytes or more) is refused by `transport_open`
    with error `transport_error_path` (`"path"`).
  - The client opens a non-blocking `AF_UNIX` `SOCK_STREAM` socket and connects to `PATH`. There is no name resolution, no handshake
    and no head: once connected, `state` becomes `open`, `sessions` increments, `failures` stays as it was until the session's first
    bytes arrive (with or without a reset pending) and `http_status` stays 0. The open
    timeout covers the connect call until the connection completes. A failed connect (missing file, refused, permission) is
    `transport_error_connect` with the usual backoff.
  - **Framing, server to client**: raw JSONL, the same as an `http://` stream body—one A2UI message per line, fed into the protocol
    as bytes arrive. Backpressure stops reading the socket while the protocol refuses input.
  - **Framing, client to server**: on the same connection, each JSON line the protocol produces (actions, errors and the other
    messages under [Messages to the agent](#messages-to-the-agent)) is written as is, one line ending in `\n`. `action_url` is ignored.
    While `state` is `ended`, lines are dropped and counted.
  - **End of a connection**: there is no close frame on a raw socket and no clean end over `unix:`. The server closing the connection
    (EOF) or any socket error is a disconnect, whether at a line boundary or inside a line: a cut line is discarded
    (`protocol_discard`), the `surface_delete` batch of the old session comes out, the backoff applies (`retry_first` doubling up to
    `retry_cap`), and the next connection is a new A2UI session. `transport_close` by the caller is the only way to stop.
  - **Access control**: the client does not check the server's identity. Access is controlled solely by the socket file's mode (and
    its directory's), which the server sets (for example `0600`).

## Tools and tests

`a2ui_fetch URL [ACTIONS_URL]` (`//platform/linux/transport:a2ui_fetch`) connects, steps until the stream ends (or three failures
in a row), and prints one line per record: sequence, kind and key fields. Against the demo agent
(`node demo/agent/server.mjs --port 8040`), `a2ui_fetch http://127.0.0.1:8040/till.jsonl` prints 92 records in three messages
and ends cleanly; `gallery.jsonl` gives 543. `a2ui_fetch unix:PATH` connects to a local Unix-domain socket (and prints the error name
if the URL is refused).

`transport_test` runs a scripted loopback server (127.0.0.1, port 0) and Unix-domain socket server (in a temporary directory under
`/tmp`, mode 0600) in the test's own thread and drives `transport_step` with explicit times, so nothing depends on sleeping: the RFC
6455 sample key, URLs (including valid, relative and over-long `unix:` paths), `Content-Length`, chunked with chunk edges inside a
JSON line and inside a UTF-8 sequence (and extensions and trailers), close-delimited, non-2xx and a refused transfer coding with the
backoff, WebSocket fragments around a ping and a 16-bit length, close 1000, refused frames and a bad accept, a disconnect inside a
message followed by a reconnect (no partial records, the `surface_delete` batch, then the new session) over HTTP and over `unix:`,
backpressure on a 4 MB stream while nothing drains, an action round trip over HTTP, WebSocket and `unix:`, the open timeout and the
capped backoff, and a refused connection over TCP and over `unix:`. The protocol's own tests cover `protocol_idle`,
`protocol_discard` and `protocol_close_surfaces`.

## Web

`platform/web/protocol/transport.js` is the same contract in the browser's protocol worker ([web-driver.md](web-driver.md)): an ES
module without dependencies around the protocol wasm (`//platform/web/protocol:protocol`). The browser does HTTP, WebSocket and TLS, so
`https://` and `wss://` work here.

```js
import { openTransport } from './transport.js';
const transport = openTransport({ stream, actions, exports, send, onStatus });
transport.sendActions(records);   // action and error records of the render core
transport.again();                // with `live`: a new session, from `signin` and `ended`
transport.close();
```

| Option | |
|---|---|
| `stream` | `http(s)://` (a `fetch` with `Accept: application/jsonl`, the body read as it streams) or `ws(s)://` (one text message per A2UI message; a message boundary is a line boundary) |
| `actions` | the `POST` URL over HTTP: one action JSON line per request (`Content-Type: application/json`), one request at a time, in order; the response body is JSONL fed into the same protocol. Over a WebSocket the lines go over the socket. Without it (HTTP) the lines are dropped and counted |
| `exports` | the protocol wasm's exports after `proto_start()` |
| `send(bytes)` | takes committed records, whole records of at most `sendLimit` bytes (32 KiB); false when the ring is full: the transport keeps them, tries again every `sendRetry` ms (4) and reads nothing meanwhile |
| `onStatus(event)` | `{type: 'state', state, error, failures, sessions, retryIn, actionsSent, actionsFailed, actionsLost, linesDropped}` on every change (`connecting`, `open`, `waiting`, `ended`, `closed`, with `live` also `signin`); `{type: 'error', json}` per error line the protocol wrote about the agent's input (that line also goes to the agent); `{type: 'actions', json}` with the JSON of each `sendActions` |
| `retryFirst`, `retryCap`, `openTimeout` | milliseconds: 250, 8000, 5000, as natively |
| `live` | true for a live page of a person on a server with many pages open ([below](#a-live-page)). Over HTTP only; `startJui`'s option `live` reaches it |

`proto_start()` opens the protocol with every catalog it has a table for (`protocol_catalog_known`, [records.md](records.md#catalog-tables)):
Basic and every JUI package under `catalogs/`, relaxed mode; each takes a catalog slot when a message first names it, so one connection
may use all fifteen of them (`records_cap_catalog` is 16). The page advertises the release's `supportedCatalogIds`
([web-driver.md](web-driver.md)), which are Basic and the packages of `catalogs/`, so the protocol type-checks every surface the page can
render and refuses (`CATALOG_NOT_FOUND`) only catalogs it has no table for; a package surface without its package loaded is accepted and
the core draws placeholders. `tools/catalog/tests/gen_test.sh` fails when a catalog under `catalogs/` has no table.

`transport.status()` is the last state. The glue exports the transport uses besides `proto_feed`, `proto_json_take` and `proto_actions`:

| Export | |
|---|---|
| `proto_restart()` | the session rule: drops the partial input and the JSON queued for the old agent, and queues one committed batch of `surface_delete` (and its `commit`) for every open surface. Returns the length of those records at `proto_outbox_address()` like `proto_feed`; 0 with `proto_idle()` false while the outbox has no room (call it again), 0 with `proto_idle()` true when no surface was open |
| `proto_act_lost()` | queues one message with an `error` record of code `ACT_LOST` for the core, between two messages of the agent only. Returns its length at `proto_outbox_address()`; 0 when a message is half-read or the outbox has no room |
| `proto_discard()` | drops the partial input of a source that ended or failed in the middle of a message |
| `proto_idle()` | 1 between messages: no partial input in the glue or the protocol, no restart pending |
| `proto_press_session(high, low)` | the number of the session in two halves of 32 bits; 0 is none ([records.md](records.md#kinds)). `startProtocol(exports)` of `transport.js` calls `proto_start()`, gives this number once, from the browser's random numbers, and returns the capabilities |
| `proto_capabilities()` | writes the renderer capabilities of `proto_start`'s configuration (`protocol_capabilities`, [limits.md](limits.md#advertising-the-caps): the catalog ids, `org_simplesoftware_jui_limits`, `_window` and `_basic`, JUI's Basic extension properties) as one JSON line at `proto_json_inbox_address()` and returns its length; read it before the next `proto_feed` |

How it holds the native contract:

- **No pending input left behind**: after every chunk (at most the 16 KiB JSON inbox), `proto_feed(0)` until it returns 0; the records of
  each call go to `send` before the next call, so the protocol never runs ahead of the ring.
- **Backpressure**: while `send` refuses, the transport awaits; it calls no `proto_feed` and reads no more of the response, so `fetch`'s
  stream and then TCP stop the agent. A browser `WebSocket` has no read backpressure: its messages queue in the worker until they are fed.
- **Two sources, one protocol**: the stream and an action response feed the same protocol; a source that leaves a message half-read
  (`proto_idle()` 0) keeps it until that message ends, the other waits. A source that ends inside a message is discarded.
- **Clean end** (the body ends, close 1000 or no code): state `ended`, no reconnect, the surfaces stay, HTTP actions keep going. A final
  line without a newline is still a message.
- **Disconnect** (a network error or the body cut, a non-2xx status, the open timeout, a binary message, any other close): the
  transport aborts the stream and any action `POST` in flight, drops the queued lines, calls `proto_restart()` and hands its batch to
  `send` (before any record of the new session), then waits `retryFirst` doubled per failure in a row up to `retryCap` (the count
  restarts once the session's first bytes arrive; opening a connection alone does not restart it, while a stream that opens and stays
  quiet still counts as `open`) and connects again.
  `close()` reconnects never and discards a half-read message.
- **A lost action** counts in `actionsLost`: a `POST` that failed or that the disconnect cut before its answer began, a line that still
  waited, and over a WebSocket an action after the clean end. A `POST` that was cut may have reached the agent. The transport then calls
  `proto_act_lost()` and hands its record to `send`, after the delete batch if there is one, and the page says "The last step may be lost"
  ([limits.md](limits.md#what-is-lost-is-said)). A line that a WebSocket took just before it was cut is not known to be lost. Without an
  action URL the page takes the actions itself, so none is lost.

Shipping: `transport.js` sits next to the protocol wasm's sources. The protocol worker imports it as `./transport.js`, so the page's
staging puts it in `js/` beside `render_host.js`, whose protocol worker imports it (`tools/web/minify.sh platform/web/protocol OUT/js`, or a copy). `budgets.json` counts it, minified and gzipped, in `protocol_wasm32` (`js_gz_bytes`):
12.9 KB as written, 6.1 KB minified, 2.8 KB with gzip -9.

Tests: `platform/web/protocol/tests/transport_test.mjs PROTOCOL_WASM [TRANSPORT_JS]` (Node 20.10 or later with
`--experimental-websocket`; CI runs it in the `build wasm32` job against the module it built) runs the real protocol wasm against a local
HTTP server and a minimal RFC 6455 server (handshake, unmasking, text, continuation, ping and close frames) on 127.0.0.1: odd chunks
cut inside UTF-8 sequences and fragments around a ping give the records of a one-shot feed; a final line without a newline; an error
line; a 1.5 MB stream while `send` refuses for 400 ms (whole records within `sendLimit`, nothing fed while refused, nothing lost); an
action round trip over HTTP (one `POST` per line, after the stream ended) and over a WebSocket; an action answer that waits for the
message the stream left half-read; a disconnect inside a message over HTTP and over a WebSocket (no partial records, the delete batch,
then the new session); the capped backoff (including five connections ending before their first byte over HTTP and over a WebSocket,
the count restarting on the first bytes, and a quiet stream staying `open`), `close`, and the open timeout; and for `live` the stream numbers, the refused sign-ins, `again()`,
actions without a stream, and that a page without it asks as before. `glue_test` covers the four exports and the package catalogs `proto_start` registers.

### A live page

Without `live` a page asks for its stream and sends its actions as above, and nothing here applies. With it:

- **Stream number.** Each connection makes 32 new hexadecimal digits with the browser's random numbers. They go as `stream=N` with the address
  of the stream and of every action of that connection; the address keeps its other words. After a cut the next connection has another number.
  What was in flight or waited at a cut is lost and told, never sent again under the new number. While the state is `connecting`, `waiting` or
  `signin` no action is sent.
- **A press on the old page that arrives late.** A drawing that stalls over a cut or `again()` takes the person's waiting pointer input
  before the agent's records, so its action, or its call of an agent function, can reach the transport after the old page was deleted. It is
  never sent, neither before the new page is built nor as an act on the page that now has that slot, and the core is told `ACT_LOST`
  with the number of the action ([records.md](records.md#an-action-of-a-page-that-is-gone)); it sends the press again if the page that stands has the same control with the same action. `actionsLost` does not count it. The same holds without `live` and on every host.
- **A record that has to wait.** The protocol cannot refuse a call while a message is half read, so it does not take that record, nor those
  behind it. They stay in the protocol's record inbox (32 KB) in their order and are offered again when a piece of the stream ends
  between two messages, when the stream ends, or with the next records of the core. What finds no room there is not kept, and the core is
  told `ACT_LOST`. The Linux and the Android host keep them too.
- **Sign-in.** An answer that asks for a sign-in gives the state `signin`: the stream and an action in flight are let go, what was not sent is
  lost and told, the page stays as it is, and nothing is tried again. `error` is `status 401`. Redirects are not followed
  (`fetch` with `redirect: 'manual'`): a browser then gives an answer of the type `opaqueredirect` without its number, so `error` is `status 0`;
  Node gives the answer itself, `status 302`. To its own origin the page sends `X-Requested-With: XMLHttpRequest` with every request, so that a
  sign-in proxy can answer 401 instead of its own page. A server of another origin must allow the page to read its 401 (CORS), or the browser
  shows it as a network error, which is a cut.
- **`again()`** starts anew from `signin` and `ended`: the surfaces of the old session are deleted, then one new connection opens. In any other
  state, and a second time, it does nothing. It is a call of the transport; the protocol worker takes no message for it yet.

What the page does, for each status and each kind of end:

| Answer | The stream | An action |
|---|---|---|
| 200 to 299 with a body | `open` | sent; the answer is fed |
| 200 without a byte | `open`, then `ended` | sent: a good answer |
| 204, 205 | a cut | lost: answer 200 without a byte instead. Without `live` this holds only where the browser gives such an answer no body; Chrome gives it an empty one and takes it like 200 |
| 401, 403, a redirect (301, 302, 303, 307, 308; not 300 or 304) | with `live` `signin`; without it a cut (a redirect is followed) | with `live` `signin`, and it is lost; without it lost (a redirect is followed) |
| any other status, no answer within `openTimeout`, a network error | a cut | lost; the stream stays |

| End of the stream | |
|---|---|
| the body ends as HTTP says (its `Content-Length`, the last chunk, HTTP/2's end of the stream) | `ended`, told to `onStatus` as `{type: 'state', state: 'ended', ...}` and to `startJui`'s `onMessage` as `{type: 'transport', state: 'ended', ...}`; no new connection. Actions keep going, with `live` under the number of the stream that ended |
| the connection breaks before that | a cut: `waiting`, then a new connection |
| a body with neither length nor chunks, closed by the server | `ended`: nobody can tell it from a cut, so a live server sends chunks |

An empty line in the stream or in an answer is harmless: no record, no error line. A server may send one to keep the connection open.
