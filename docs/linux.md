# Linux driver

*Ticket #23 · decisions J11, J14 · transport: [transport.md](transport.md)*

`jui-linux` is a Wayland window that opens an A2UI session with an agent and draws the render core's frames. It is built by
[`platform/linux/build.sh`](../platform/linux/build.sh) outside Buck2 (the gate has no Vulkan headers yet, #596), from the same sources
the Buck2 libraries below build and test.

| Part | Where | Does |
|---|---|---|
| window | `platform/linux/wayland` (Buck2, tested) | its own Wayland wire client (no libwayland): xdg-shell, fractional scale, pointer, keyboard through libxkbcommon.so.0, loaded at run time by `wayland/open/xkb_open.c` (compose for dead keys), IME through text-input-v3, the clipboard through the data device |
| input | `platform/linux/input` (Buck2, tested) | Wayland input to platform records: positions in 1/64 device pixel below the title bar, keys as logical codes (the Unicode scalar of a printable key, or `records_key_named_base` plus the index in the named-key table of `platform/native/keys`), presses and releases of the left and right buttons (held bits cleared when the pointer leaves), typed text and IME preedit as `text` records, the viewport without the title bar |
| client | `platform/linux/client` (Buck2, tested against a loopback agent) | the session: `platform/linux/transport` and the protocol in, the render core (`platform/native/driver`) in the middle, action records out. The driver also tells the core that a button is still down (a `move` record at the same place) when a long press or a scrollbar's hold is due and all input before it has gone in (#1125): `driver_wake_at` includes that time, and a host that uses the core without the driver sends the record itself, else a long press comes only at the release |
| access | `platform/linux/access` (Buck2, tested) | the accessibility tree the core's semantic updates describe; the IME cursor follows the focused text box, and the test script finds nodes by name. Its 32 KiB text store shortens or drops kept descriptions (whole letters only, longest first, without setting `clipped` or refusing the update) when a node, name or value needs room |
| atspi | `platform/linux/atspi` (Buck2, tested; live in `smoke.sh` with `JUI_ATSPI_CHECK=1`) | screen readers (#71): its own D-Bus wire client (no libdbus, static buffers: a 16 KiB inbox, a 32 KiB message) asks the session bus for the accessibility bus, embeds the application in the AT-SPI registry and serves the access tree lazily, as GTK 4 does: `Accessible` (role, name, description, state, children in paint order, index, parent), `Component` (extents in logical window pixels, the object at a point), `Action` (`click` on a focusable node sends `a11y_action` `activate` for the node itself to the core and answers false when it cannot be reached or is missing), `Text` (`GetText` on text boxes), `EditableText` (`SetTextContents`, `InsertText` and `DeleteText` become committed input text, refusing read-only and disabled fields and never reading a password's value; one request at a time: text is typed only once the field has the focus and is given up after one second otherwise; text of 2 KiB or more, and edits of a value the tree holds shortened (clipped or dropped), are refused) and `Properties`; it sends `StateChanged:focused` when the focus moves, `ChildrenChanged` when nodes come and go and `PropertyChange:accessible-name` and `PropertyChange:accessible-description` for focused and live nodes. Roles map to AT-SPI's (a button is `push button`, a text box `entry`, or `text` when multi-line); a button, link, tab or menu item without a name takes its first named child's; a grid row or cell, list option or tree item carries its position as object attributes (`rowindex`, `colindex`, `posinset`, `setsize`, `level`, with the counts) and the active descendant has the `active` state. `NO_AT_BRIDGE=1` turns it off |
| app | `platform/linux/app` | decorations (title bar, minimise, maximise, close, resize edges) drawn by the CPU rasteriser with their own small atlas; the content through Vulkan on lavapipe or the CPU rasteriser |
| native | `platform/native` | shared with Android: the driver around the core, the package list of the app (Basic) |

## Running it

```sh
platform/linux/build.sh                                    # JUI_RENDER_CACHE names the output directory
gate/tools/buck2 build --config-file .github/ci/local.buckconfig //platform/linux:jui-replay   # the replayer alone (build.sh copies it)
node demo/agent/server.mjs --port 8040 &
$JUI_RENDER_CACHE/linux/jui-linux                          # the gallery of the agent on 127.0.0.1:8040
$JUI_RENDER_CACHE/linux/jui-linux --agent http://127.0.0.1:8040/till.jsonl --actions http://127.0.0.1:8040/till/actions --theme material
```

Options: `--agent URL` (the A2UI stream), `--actions URL` (where actions are posted), `--connect unix:PATH` (connect stream and actions
over one Unix-domain socket; must start with `unix:` and cannot be combined with `--agent` or `--actions`, with no actions URL;
`--replay-upload URL` is kept, and the replay ring goes there over HTTP), `--exit-on-disconnect` (exit on connection failure, disconnect or clean end instead of reconnecting),
`--fonts DIR` (the font chunks, default `fonts/` beside the binary, where `build.sh` copies them), `--theme ant|material|work`, `--dark`,
`--frames N`, `--shot FILE.ppm`, `--script FILE`, `--replay-upload URL|none` (where the replay ring goes, below; default `none`: the
ring can hold what the user typed, so it is sent nowhere unless a URL is named), `--timing FILE.json`, `--title TEXT` (1 to 32 bytes of UTF-8 without control characters: the
text in the title bar, the window's name for the desktop and for assistive tools; without it "JUI — Linux" and "JUI"). The title bar holds
18 different small letters (`a` to `r`) or 11 capitals (`A` to `K`); a title with more different letters than it can hold stops the start with a line that says so.
`JUI_RASTER=cpu` draws with the CPU rasteriser, `JUI_VALIDATE=1` turns on the Khronos validation layer. The Vulkan loader is pinned to
lavapipe unless `VK_DRIVER_FILES` is set.

The argument parsing and exit-code decision live in `//platform/linux/launch`, and `jui-linux`'s `main.c` calls them.

| Code | Meaning | When it happens |
|---|---|---|
| 0 | ok | window closed by the user, `SIGTERM`, `SIGINT` (Ctrl-C) or `SIGHUP` (exits 0 within one second, except that a code already decided before the signal — `2`, `5`, `3`, `4`, or `1` — is kept, including when the 800 ms backstop timer ends the process; an option that had not finished at the signal, such as `--frames` not reached or `--script` not done, is not a decided code; skips any replay upload not yet started, printing `jui: replay upload skipped (SIGTERM)`, `(SIGINT)` or `(SIGHUP)` to stderr when one was configured; a `SIGINT` or `SIGHUP` that was already ignored when the app started, as under `nohup` or in a background job of a script, stays ignored), clean stream end (`http://` or `ws://` with `--exit-on-disconnect`), or a test run that passed |
| 1 | check failed | a test option check failed (`--frames` not reached, `--script` failed or not done, missing title glyphs, validation messages, `--timing` not written, or replay upload failed) |
| 2 | bad arguments | an option or argument was refused, or the stream URL was refused by the transport at start |
| 3 | cannot connect | with `--exit-on-disconnect`, no session opened yet (`sessions == 0`) and at least one failure occurred (`failures >= 1`) |
| 4 | disconnected | with `--exit-on-disconnect`, a session had opened (`sessions >= 1`) and the transport returned to `waiting` or `connecting` |
| 5 | setup failed | Wayland or font setup failed (a Vulkan failure falls back to the CPU rasteriser, reported on stderr) |

Precedence (first match wins): `2` (bad arguments or refused URL), then `5` (setup failed), then `3` or `4` (connection watch), then `1` (test check failed). `SIGTERM`, `SIGINT` and `SIGHUP` exit `0`, except that a code already decided before the signal is kept (ranked by that same precedence); an option that had not finished at the signal (`--frames` not reached, `--script` not done) is not a decided code. Otherwise `0`.

Without `--exit-on-disconnect`, when the transport is `waiting` after a failure with a future retry time, the window draws a host-drawn `"Disconnected, retrying every N s"` bar directly below the title bar (`N` rounded up from the backoff interval via `client_retry_interval_seconds`, redrawn only when the phase or rounded interval changes). While `connecting` after a failure (or once the retry time has passed), the bar says `"Disconnected, connecting..."`, never `"retrying every 0 s"`. The bar shares the single 128-texel chrome glyph atlas and instance list within a paint only while shown: the title bar is rasterised and drawn, the atlas is reset, and the bar is rasterised and drawn with zero missing glyphs. With no bar, the title bar paint is unchanged and cached title glyphs are not rasterised again. While disconnected the wait stays bounded (`app_status_wait`, 10 ms to 1 s) so a retry time already in the past cannot spin the loop at full CPU. `platform/linux/disconnect.sh` case (j) is the live check that the bar is drawn while down, the kept content stays below it, and the first frame after reconnect clears the bar.

There is no second frame copy or held-instances buffer. The transport holds the old session's `surface_delete` batch in its own fixed storage from the drop until the new session's first byte is about to be fed, without writing it through the record outbox while down; `client_step` drains normally at all times, so the core keeps the last session's surfaces under the bar through redraws, resizes, exposes, and even a large last message that filled the outbox when the drop happened. While a delete is pending or held (the connection down, or the new transport open but before its first message byte), non-viewport/non-preferences input and outgoing actions are dropped so the kept content cannot act. When an action `POST` fails (or is cut by a disconnect before its answer begins), a line waits at a disconnect, or a line is thrown away after the clean end of a stream, the transport calls `protocol_act_lost` once the protocol is idle and the page says "The last step may be lost" ([limits.md](limits.md#what-is-lost-is-said)). At the new session's first byte, with the protocol idle and no message open, the transport checks the outbox for room, appends the held `surface_delete` batch as its own committed message without moving bytes a message is being parsed from, and then feeds the byte, on every URL scheme including `unix:`. Every new session thus starts clean (even when it reuses a previous surface id) and committed records remain intact across messages split over reads. The old content stays after the new transport opens and until that first byte arrives; a drop during the first message before it commits discards the partial input, while the delete already appended has taken effect, and the bar returns while waiting. On `SIGTERM` or exit, `client_close` resets the transport cleanly with any held batch dropped with it.

The accessibility status node (role `status bar`, polite-live, placed at `app_title_pixels` from the top) carries only the state (`"Disconnected"` or `"Connecting"`), with no countdown. It is applied to `AccessTree` when the state changes (never on every frame or countdown tick), re-applied once if an accessibility reset clears it while disconnected, re-applied with new extents when the window resizes while disconnected, and removed when the connection opens.

Fonts are the theme family's per-script chunks and the icon font, mapped read-only from the font directory and handed to the core
(J17). The text atlas is 512 texels square: on Vulkan its texels live in the GPU image and glyph tiles go up as they are made; the CPU
rasteriser keeps them in memory.

## The test script

`--script FILE` drives the window as a user would, through the same input path as the compositor's events. One command per line:

| Command | |
|---|---|
| `wait PREFIX` | until a node whose name starts with `PREFIX` is in the accessibility tree |
| `tap NAME` | until the node named `NAME` could be pressed at one place for 250 ms (the core refuses a press on what changed less than 200 ms before, [sdk.md](sdk.md)) and the last change is drawn, then pointer move, press and release at its centre |
| `answered` | until the agent took the last tap's action, its answer was applied and a frame drew it |
| `type TEXT` | committed text, as from the keyboard or an IME |
| `key [Control+]NAME` | `Tab`, `Return`, `BackSpace`, `Left`, `Right`, `Up`, `Down`, `Home`, `End`, `Delete`, `Escape`, `space` or a letter `a`-`z`, with Control held when prefixed |
| `value NAME = [TEXT]` | until the node named `NAME` has the value `TEXT` (empty when left out) |
| `pasteable` | until the compositor offers text on the clipboard and no copy of the window's is still on its way |
| `shot [FILE]` | saves the next settled frame (default `--shot`) |
| `upload` | uploads the replay ring now (fails the script when the agent does not take it) |

A command that waits gives up after 30 s; the run then prints the tree and exits 1. A `tap` says why at its own line: `NAME` is not there,
or is there but disabled, covered (by a dialog, a popover or another control), scrolled out of view, not a control or never at rest
(`platform/linux/app/src/reach.c`). While a script runs, the compositor's own pointer and
key events are dropped, so a seat's stray pointer cannot race the script.

## Clipboard

The core asks for the clipboard with `jui_request_copy` (copy or cut: the text is in the engine's clip) and `jui_request_paste`. After each
frame the window takes those requests (`driver_requests`, `driver_clip`). Copy offers the clip as `text/plain;charset=utf-8` and the
usual X names through a `wl_data_source` set as the selection; the compositor's `send` is answered by writing the clip into its pipe.
The process ignores `SIGPIPE` (#642; every socket write already uses `MSG_NOSIGNAL`), so a paste whose reader closes its end early ends
that write and nothing else.
Paste asks the current selection offer for UTF-8 text through a pipe, read without blocking from the event loop; the text goes to the
core as committed IME text, in pieces of at most 768 bytes cut between characters. A paste while the window's own copy is still on its
way to the compositor pastes the clip directly. At most 1 KiB each way (the core's editor holds 1 KiB).

## Opening links (#614)

An action activated by the user whose evaluated `openUrl` call has an `https://` URL the core accepts makes the engine emit an
`open_url` record (`docs/records.md`). Any other scheme, or an `openUrl` call without user activation, never emits `open_url`; a refused
`openUrl` in an action sends an `EXPRESSION_ERROR` `error` record to the server instead. `platform/linux/client` strips `open_url`
records out of the render outbox before they can reach the protocol and holds up to two links (`client_link`, `client_link_taken`; a
third while two wait is dropped with a line on stderr).

`jui-linux` passes queued links to `portal_drain` (`platform/linux/atspi/portal.h`), which shares `atspi`'s D-Bus wire client
(`bus.c`, `dbus.c`) and send buffer (`atspi_buffer()`). On the first link it connects non-blockingly to `DBUS_SESSION_BUS_ADDRESS`,
subscribes to `org.freedesktop.portal.Request.Response`, and calls `org.freedesktop.portal.OpenURI.OpenURI` (`ssa{sv}`) on
`org.freedesktop.portal.Desktop` at `/org/freedesktop/portal/desktop` with an empty parent window, the URL verbatim, and a
`handle_token` option. Non-`https://` links are also refused in `portal.c` before connecting or calling. A missing or closing session
bus, a portal error reply, or no reply within 10 s drops the link and logs one line on stderr without echoing the URL and without
blocking or stopping the app; once the portal returns a request handle, a confirmation dialog may stay open without timing out.
`platform/linux/atspi/tests/portal_test.c` checks the call, refusals and timeouts against a fake D-Bus peer;
`platform/linux/client/tests/client_test.c` checks queuing and refused-scheme error reporting against a loopback agent.

## When a frame is due (#1100)

The driver answers it for every native host, so that no host invents a sleep of its own. After each turn of its loop a host asks
`driver_next_at(can_show)`: a time that has come means another frame now, a later one means sleep until then or until input arrives, and
`UINT64_MAX` means sleep until input. A turn takes the input, runs `driver_begin` and `driver_frame`, and paints only if `driver_still()`
says that the picture would change; accessibility, the keyboard and the outbox are followed in every turn. A painted frame is paced by the
display. After one that was not painted the driver itself asks for 8 ms, so a glide that has not moved a whole pixel does not spin. A host
that cannot show a frame (no window, no frame callback yet) says so with `can_show` and sleeps through whatever only needs the screen.

## Replay (#26)

The driver (`platform/native/driver:driver`) keeps the core's replay ring (`core/replay`, [scenarios.md](scenarios.md#replay-logs)):
every record it applies, a snapshot after each surface or action boundary, every frame's digest, and the digests of the font chunks in the
order they were handed. With `--replay-upload URL` the window uploads the ring (`jui_replay_export`, header plus at most 64 KiB) there with
an HTTP POST at the end of the session and on request: `SIGUSR1`, or the test script's `upload`; without it nothing is sent. The demo agent takes it at `POST /<screen>/replay` and, with
`--replays DIR`, keeps it as `DIR/<screen>-<n>.log` next to the session's messages so far, `DIR/<screen>-<n>.jsonl`.

`jui-replay --replay LOG --session FILE.jsonl [--theme ...] [--dark] [--fonts DIR]` (the Buck2 target `//platform/linux:jui-replay`; `build.sh` builds it and copies it beside `jui-linux`) replays
without a window: `platform/native/replay` runs
the messages through the protocol (the same sequences the session had), applies the ring's input records and the protocol records of each
message it names, lays out a frame for each frame entry and compares the digest. A ring that dropped its oldest entries replays from its
newest whole snapshot. It prints `jui: replay same after N frames` and exits 0, or names the first frame whose digest differs and exits 1.
After something was typed into an obscured field the ring has stand-ins ([scenarios.md](scenarios.md#replay-logs)): when a frame after that differs, it plays on, says
`differs after a secret` and exits 3;
a log of another build (records layout hash xor SDK ABI hash, and a log profile other than the default,
[log-view.md](log-view.md)) is refused.

### A recording from a phone

The Android app has no recorder: `//platform/android:jui` links `platform/native/driver:plain`, which leaves out the ring's code, its 68 KB of
memory and its work in every frame. To take a recording, install `//platform/android:jui_recording_apk`, start
`node platform/android/serve.mjs --replays DIR`, run `adb shell setprop debug.jui.replay 1` and open the app. The ring goes to `POST /<screen>/replay`
when the session ends, which `adb shell cmd uimode night yes` brings about (an app that is only left goes on). Then
`jui-replay --theme material --fonts tools/fonts/chunks --replay DIR/<screen>-1.log --session DIR/<screen>-1.jsonl` plays it. With the
property set, the app without a recorder says so in logcat. On Android the letters come after the first frames; the ring starts anew with each
font that arrives (`jui_replay_restart`), as the player has them all from its first frame. `platform/android/tests/replay.sh` checks all of
this on the nightly emulator.

## System font fallback (#106)

After each frame that differs from the one before (`driver_text_new`), jui-linux scans the frame's text for codepoints that no font chunk covers. A text outside the view is not in the frame ([limits.md](limits.md#frame-text)), so its codepoints count once it is scrolled in. For the first one it asks fontconfig
(`libfontconfig.so.1`, opened at run time by `app/src/fontconfig.c`; the face checks are [`platform/linux/fallback`](../platform/linux/fallback)) for a face that has it, skips
collections, colour fonts and faces whose glyph stb-style outlines cannot read (CFF and CFF2), and hands the face to the core as the
theme's fallback file (`jui_font_noto_fallback` for Ant, `jui_font_roboto_fallback` for Material). One system face per session, like
Android's `AFontMatcher`; other codepoints it lacks stay tofu, and each decision is logged (`jui: font fallback FILE for U+XXXX, not
replayable` or `jui: font fallback tofu for U+XXXX`). The driver notes a fallback face in the replay ring's last font slot
(`driver_font_system_slot`), and `jui-replay` reports such a ring as not replayable instead of replaying it.

## CI

`platform/linux/smoke.sh` runs [`gallery.script`](../platform/linux/gallery.script) against the demo agent on Weston's X11 backend in
Xvfb (the headless backend has no seat, so no clipboard), once on Vulkan (lavapipe, validation layer) and once on the CPU rasteriser.
The script cuts a field's text to the clipboard and pastes it back twice. Both runs must finish the script, cut once and paste twice
through the compositor, the agent must log both Primary actions,
the runs must end on the same display-list digest and the two frames must agree within 8 steps per channel. Each run uploads its ring
to the agent, and `jui-replay` must reproduce every recorded digest of it.

## Budget

`platform/linux/budget.sh` (CI, job `vulkan`) measures jui-linux as the two sides of J19, as on Android: `budgets.json` target
`jui_linux` is the render side (the window, the driver around the render core, the core, render and text), `jui_linux_protocol` the
protocol side (`platform/linux/client` with the transport's buffers, the protocol and its catalogs, the app's package list), the protocol
side against 1 MiB and the render side against 1 MiB and 16 KiB (the log view's 10 KiB pool, #605). Owned RAM is the data and bss of the
binary (system libraries are linked dynamically, so everything counted is JUI's); `build.sh` compiles every source to its own object under
`obj/` and links with a link map, which names the library each symbol comes from. The Vulkan path keeps the text atlas in the GPU image
(`client_atlas(NULL)`, the GPU atlas form); the CPU rasteriser's 512-texel atlas (`cpu_texels`, 1 MiB) is counted only in the render side's
CPU-fallback line (2 MiB and 16 KiB). The script prints every pool of 4 KiB or more.

Measured 2026-12-29 with the property bytes at 60 KiB and programs of 768 steps (#2434): render side 1,053,647 B, protocol side 994,880 B. The
engine grew by 30,008 B; 24,576 B of that came back from the Wayland read buffer, now 8 KiB: a server sends messages of at most 4 KiB, so it
holds two of them, and a burst takes more than one read.

Measured 2026-12-19 after the driver went to parts of 256 instances (#241): render side 878,123 B (CPU fallback 1,926,699 B), protocol side
782,992 B. The render side is the driver (571,696 B: the core's engine, drawing, accessibility mirror, glyph table, the 64 KiB replay ring,
256 render instances; a frame of more instances is drawn in parts), the app (130,216 B: the accessibility tree with a 32 KiB shared text
pool, input, decorations), the decorations' own 128-texel atlas (64 KiB) and the Wayland window (58,864 B). The title bar fits in that atlas: each run reports `title glyphs missing` and fails unless it is 0.

## Stub server on a Unix socket

```sh
node tools/stub/server.mjs "$XDG_RUNTIME_DIR/jui-skeleton.sock"
$JUI_RENDER_CACHE/linux/jui-linux --connect "unix:$XDG_RUNTIME_DIR/jui-skeleton.sock"
```

The socket's directory must be private to the user. The window shows `Count: 0` and an `Add` button; each click increments the counter by one.
With `--exit-on-disconnect` the app exits 4 when the stub closes the connection; `--close-after N` makes the stub close the connection at the
first `add` after N, which `platform/linux/skeleton.sh` uses in CI.

## Not covered here

- Orca itself: the AT-SPI tree is read and clicked through libatspi in CI (the same library Orca uses), but listening to Orca read the
  multi-page flow needs a person at a desktop with Orca.

- GNOME (mutter) and KWin: only Weston (CI) and COSMIC were tried. They need a person at those desktops.
- A protected field with a real input method: the window sends purpose password with the hints hidden text and sensitive data (`wayland_text_secret`, tested on the bytes), what an input method does with it was not seen.
- Starting the input method anew when the core ends a composition (`wayland_text_composes`, tested on the bytes): what a real compositor and input method do with the repeated `enable` and `commit` was not seen.
- Bulgarian and dead-key input by hand: the xkbcommon compose path and text-input-v3 are built, and committed Cyrillic text is tested,
  but a real keyboard layout and IME need a person.
  With Control or Super held, a key beyond Latin (above U+00FF) that is not a named key maps to the Latin letter at its physical key position (`platform/linux/input/src/keys.c`).
- Real GPUs: frames go through shm (right for lavapipe); `VK_KHR_wayland_surface` or dmabuf needs hardware.
