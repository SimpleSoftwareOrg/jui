# Native transport

*Ticket #25 (native side) · owner: protocol lane · source: [`platform/linux/transport`](../platform/linux/transport)*

`//platform/linux/transport:transport` connects a native window to a local A2UI agent. It reads the agent's JSONL over HTTP
streaming or a WebSocket, feeds it into a `Protocol` ([protocol.h](../protocol/protocol.h)), hands the committed records to the
caller, and turns the render core's `action` and `error` records back into A2UI JSON for the agent. It is single-threaded and never
blocks but for name resolution (below), so the window drives it from its own `poll` loop next to the Wayland socket. The web side of
#25 is the protocol worker ([web-driver.md](web-driver.md)).

## URLs

| URL | What |
|---|---|
| `http://host[:port]/path` | stream: `GET path` with `Accept: application/jsonl`; the response body is the agent's JSONL |
| `ws://host[:port]/path` | stream and actions over one WebSocket (RFC 6455): one text message per A2UI message |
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

`TransportConfig`: `stream_url`, `action_url` (NULL or empty for none; ignored for `ws://`), `protocol` (the `ProtocolConfig`),
`retry_first_microseconds` (default 250 ms), `retry_cap_microseconds` (default 8 s), `open_timeout_microseconds` (default 5 s,
from the connect to the end of the response head).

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
  The transport waits `retry_first`, doubling per failure in a row up to `retry_cap` (the count restarts once a connection opens), and
  connects again.
- **A message cut by a disconnect never reaches the render core**: records are exposed only per committed message, and the partial
  input is dropped (`protocol_discard`).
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

## Wire details and limits

- **HTTP/1.1**: the response head must fit in 4 KiB; `Transfer-Encoding` other than `chunked` is refused; chunk-size lines (with
  extensions) up to 256 bytes; trailers are read and ignored. `GET` and `POST` send `Connection: close`.
- **Two sources, one protocol**: the stream and an action response feed the same `Protocol`. A source that leaves a message
  half-read keeps the protocol until that message ends; the other waits. Action `POST`s go one at a time, in order.
- **WebSocket**: a random 16-byte key from `getrandom`, the accept checked, client frames masked with random keys, text and
  continuation frames fed as they arrive (a message boundary is a line boundary: a newline is fed after a message that does not end
  with one), ping answered with pong, pongs ignored, a close answered. Refused: binary frames, masked server frames, reserved bits,
  control frames over 125 bytes or fragmented, a message over 1 MiB. Text is not checked for UTF-8 here: the protocol's tokenizer
  checks it. No extensions, no subprotocol.

## Tools and tests

`a2ui_fetch URL [ACTIONS_URL]` (`//platform/linux/transport:a2ui_fetch`) connects, steps until the stream ends (or three failures
in a row), and prints one line per record: sequence, kind and key fields. Against the demo agent
(`node demo/agent/server.mjs --port 8040`), `a2ui_fetch http://127.0.0.1:8040/till.jsonl` prints 92 records in three messages
and ends cleanly; `gallery.jsonl` gives 543.

`transport_test` runs a scripted loopback server (127.0.0.1, port 0) in the test's own thread and drives `transport_step` with
explicit times, so nothing depends on sleeping: the RFC 6455 sample key, URLs, `Content-Length`, chunked with chunk edges inside a
JSON line and inside a UTF-8 sequence (and extensions and trailers), close-delimited, non-2xx and a refused transfer coding with the
backoff, WebSocket fragments around a ping and a 16-bit length, close 1000, refused frames and a bad accept, a disconnect inside a
message followed by a reconnect (no partial records, the `surface_delete` batch, then the new session), backpressure on a 4 MB
stream while nothing drains, an action round trip over HTTP and over a WebSocket, the open timeout and the capped backoff, and a
refused connection. The protocol's own tests cover `protocol_idle`, `protocol_discard` and `protocol_close_surfaces`.
