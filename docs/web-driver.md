# Web driver

*Ticket #24 · decisions J14, J18 · measurements: [spikes/workers.md](spikes/workers.md), [spikes/wasm-webgpu.md](spikes/wasm-webgpu.md)*

The driver is hand-written JavaScript in [`platform/web/js`](../platform/web/js) (about 11 KiB gz as it is written, no bundler, no framework)
around the freestanding wasm core. The core never sees the DOM; the DOM never sees a component.

## Parties

| Party | Files | Does |
|---|---|---|
| main thread | `main.js` (records and the channels, input, the hidden textarea and accessibility helpers), `text_input.js` (what a keyboard does in the textarea; loaded after the first picture), `a11y.js` (the accessibility mirror; loaded after the first picture) | creates the workers, hands the canvas over, turns DOM events into platform records, owns the hidden textarea |
| render worker | `render_host.js` (also the worker entry, WebGPU included) | owns the OffscreenCanvas and WebGPU, instantiates the core, runs the frame loop, uploads the display list |
| protocol worker | `render_host.js` again, started with a `protocol` message, and `transport.js`; on a page without a protocol `record_stream.js` instead | the only party that touches JSON: streams a source into binary records, turns action records back out |

`render_host.js` is the whole render side and runs either in the worker or, when the worker cannot use WebGPU, on the main thread with
the same code (`render_host` gets `post` and `raf` from its host). `debug.js` (stats and pixel readback for tests) is loaded only on
request and does not ship. Both workers run the one module `render_host.js`, which imports the records and channels from `main.js`;
`main.js` imports the generated `records_layout.js`. Every shipped file is gzipped on its own, so fewer files cost
fewer bytes (the JS that a WebGPU page waits for is held to 19,380 B gz): `tools/web/minify.sh` puts that one into `main.js`, and it is not
shipped as a file. **A host loads `js/main.js` and takes everything from there.** It must not import or preload `js/records_layout.js`:
after `minify.sh` it does not exist, and a copy beside it would be a second module with a state of its own. What a page needs of it,
`main.js` exports (`kind`, `keyCode`, `textPhase` and the other names). A host that ships the source files without `minify.sh` ships all of
them, and its page finds that one one round of the network later.

**Short property names (`platform/web/js/own_names.txt`).** When minifying (not `--readable`), `tools/web/minify.sh` shortens only the
property names in `own_names.txt` of the folder it minifies. Only `platform/web/js` has one: a folder without it (`site/`, `demo/agent/`, a
host's own files) keeps every name. Each line is a name and its short name, so a name is the same in every file and in every
release: a page that is open while a new release goes online loads that release's `tile.js` or `signs.js` beside its own `main.js`. A pair
therefore stays as it is while the name is in use. A new name takes a short name that is not in the list and not a field in
`platform/web/js` (the test says so if it is). A name may go on the list only when nothing outside `platform/web/js` can observe it: not a browser interface or style
property (`web_test.mjs` checks `Object.getOwnPropertyNames` over `window`, the prototypes and `document.body.style`), not a member of an
object passed to a browser call, not a field of a message, option or answer named in this document, not a field of an object that others hand
to an export of `main.js` (the editor's `element` for `createA11y`), not a member of a class that `main.js` exports (`RecordBatch`), not a manifest key, not a wasm export, and not a name read by a string literal or `in` check (`tools/web/tests/minify_test.sh` enforces strings, `in`, code spans in this
document, unused names, short names given twice and short names that are already a field). When a frequent internal field clashes with an external name, rename the internal
field in `platform/web/js` and add the new name to the list.

**`js/text_input.js` comes after the first picture (#1997).** Nobody types before there is a picture, so the page does not wait for it
(1.6 KB gz, held to its own line). Serve it beside `main.js`; no preload line names it. The focus does not wait for the file: a tap focuses
the hidden field inside the tap itself, which is what an iPhone needs to open its keyboard. Until the file is there, letters of a keyboard
that names them (a desk's) go to the core as they do from the canvas, and so does a paste. What a soft keyboard or an input method composes
into the field before then is dropped, when the file comes and takes over with the text the core has.

**WebGPU and WebGL2 in a worker are probed before the canvas is handed over.** `startJui` starts the render worker, asks it to probe
(`probe`): first WebGPU (`navigator.gpu.requestAdapter()`), then, unless `config.webgl === false`, WebGL2 on an `OffscreenCanvas` (released
right away). On success it calls `transferControlToOffscreen()` and renders in the worker (with `gl.js` when WebGPU is absent); otherwise
it terminates the worker and renders on the main thread (a canvas cannot be handed over once a context exists). `docs/spikes/workers.md`
records `OffscreenCanvas` WebGL2 in Firefox 105+ and Chrome on Linux; Safari 26 worker WebGL2 is probed at runtime and has not been verified
on a device here. If WebGPU is lost in the worker and can no longer be opened, `followDevice` falls back to `gl.js` on a fresh canvas in
the worker before giving up.

**Without WebGPU the driver falls back to WebGL2 (#73).** `render_host` asks WebGPU for an adapter; when there is none (Linux Chrome
without WebGPU, older browsers) it imports `gl.js`, which has the same functions over a WebGL2 context: one program of
`platform/web/gl/quad.glsl` (naga's GLSL ES 3.00 of `render/shaders/quad.wgsl`, made by `platform/web/gl/build.sh`, checked current in
CI), instanced quads from the same 88-byte instances, the same atlas texture, premultiplied blending. The GLSL is fetched next to the
shader URL (`quad.glsl` beside `quad.wgsl`). The context keeps the default alpha, so until the first frame the canvas shows the page
behind it, as an unpresented WebGPU canvas does, and not the opaque black of an `alpha: false` context (#668); every frame clears to an
opaque colour, so a drawn frame looks the same. `gl.js` is fetched only on that path, so it is not part of the WebGPU path's JS budget; it
has its own line, `webgl2`, ≤6,144 B gz. `config.webgl === false` turns the fallback off. Neither backend found is an `error` message.
CI runs the real core's gallery and every live scenario a second time with WebGPU off (`JUI_WEBGL=1`): the digests equal native and the
gallery's last frame is within 2 of the CPU golden, as on WebGPU.

## A lost device

The browser may take the graphics device at any time (#1370): its graphics process ends, the machine sleeps, a phone needs the memory
while the tab is in the background. `followDevice` in `render_host.js` waits for `device.lost` (WebGPU) or `webglcontextlost`, asks for a
new device, makes the pipeline anew and calls `jui_web_device_returned`. The core then sends every letter and draws the next frame; pictures
are fetched again, from the browser's cache where it has them. Text, focus, caret, the place in a list and an open menu are the core's and
stay.

**A press on a blank page counts for nothing (#1414).** From 200 ms after the loss (the time a person needs to see it, as in #1284) until the
first picture on the new device, the core takes no pointer that comes down, with its moves and its up, and no key, unless a text field has the
focus. In a field typing goes on, but Enter only as a line break, never as "send". These records do not reach the replay ring either. What a
screen reader activates still counts: its nodes are there and say what they are.

- **The page's canvas stays where it is** and keeps the input, the focus, the cursor and its place among the readers' nodes. With WebGPU in
  a worker the picture is afterwards on a second canvas that lies exactly over it (CSS anchors, `pointer-events: none`): when its graphics
  process has ended, Chrome 159 shows nothing more of a canvas that a worker draws on, whatever is drawn. A host that reads the pixels of
  its canvas element gets an empty picture from then on. What a host sets on its canvas later or for looks alone (opacity, a transform,
  rounded corners) the second canvas does not have: put it on an element around the canvas. The worker's animation frames then come from the page.
- **A frame that does not come.** The worker asks for one animation frame at a time. When the browser does not give it within 40 ms (seen on phones,
  above two frames at 60 Hz and one at 30 Hz), the page answers at once while it is visible instead of waiting for its own frame as well, so a tap or
  a lost frame during a drag or glide never waits for two timeouts. Subsequent frames while the worker's own stay away go through the page's frame
  loop until the worker's own come again; before, such a page stood still for good (#1700). `packages_asked_test.mjs` loses the first and the second
  frame on purpose; `frame_lost_test.mjs` loses both the worker's and the page's frames.
  A browser also holds its frames back because the graphics chip is behind. So a frame taken without the worker's own waits until the chip has done
  those before it, for 500 ms at most: at 40 ms a frame a slow chip got more than it could draw, and the page went on for seconds after the last input.
  The page's own frames (all of them on the main thread, and a worker's after a loss or after the first missed frame) are taken without the browser
  after 40 ms too; out of sight no timer waits, the wait starts again when the page is shown, and a frame that comes late does nothing (#1980,
  `device_lost_test.mjs`).
- **In Safari the page's frames are the worker's.** There a worker's own animation frames are a timer of 15 ms from its last one, not tied to the
  screen (WebKit, `WorkerAnimationController`): of 60 pictures a second every tenth is never shown, and a glide makes a double step there. So the
  worker asks the page for each frame, before it draws the one it has, and the page answers on its own next frame with the stamp. While nothing
  moves nobody asks. The stamps are whole milliseconds: the worker goes on by even steps of a screen and follows them slowly. A page that is busy
  for 40 ms does not stop the drawing: the worker goes by its own frames until the page answers again. In Low Power Mode Safari gives the page half the
  frames and the worker as many as ever: after eleven steps in a row of 25 ms or more the worker goes by its own, until eleven shorter ones came. The
  page knows Safari by a system font that only Apple's engine has (`font: -apple-system-body`), as for the workers that stay awake. Other browsers
  are as before. `frame_lost_test.mjs` counts all this on a screen of its own.
- **There the finger and the glide live on one line of time.** Each frame shows the page as it was 12 ms before the frame began (`behind` in `render_host.js`):
  the newest touch is about as old by then, so the lines are no further behind the finger than before. The core gets the touches up to that time and, between
  two of them, the finger's place on the straight line at that very time; what is later waits for the next frame. That place stands where the later touch does
  among what the person did: a key before it stays before it. So the steps are as even as the finger,
  whatever the beat in which the browser hears it, and the glide begins with the step that it goes on with. Nothing is reckoned beyond the last touch:
  the core would take it for a touch, and the glide would have another speed. Touches stand before the frame's time among the records, or a press would
  catch a glide that the same frame has already moved on. A finger that is still within 16 pixels (5 points at 3x, 8 at 2x) of where it came down waits for nothing: a tap is
  answered by the frame that hears it. Now and then the page is given its frame just before a touch that
  was due for it: while a finger is down every frame waits a millisecond, so a lift is answered that much later. The frame that brings the press
  does not wait. `sharp_scroll_test.mjs` counts, for messages and for shared memory.
- **Tries.** At once, then after 1, 2, 4 and 8 s, and sooner when WebGL2 says `webglcontextrestored`. A device that lasts a minute starts
  the count anew. After that the host gets `{type: 'error', error: 'graphics: lost'}` once, and nothing goes on until the page comes to the
  front again (or `online`), or the person taps anywhere on the page: then the tries begin anew. The host
  has `lost: true` in that message and can say so; the demo site does (`site/site.js`).
- Seen in headless Chrome 159 on SwiftShader (`tests/device_lost_test.mjs`). Not tried: Safari, Firefox, a real graphics card, and
  a browser that has WebGPU in workers but no CSS anchors (Firefox before 147): the second canvas would lie in the wrong place there.

## Channel

Three one-way links carry binary records and nothing else: input (main to render), records (protocol to render), actions (render to
protocol). Each is a SharedArrayBuffer ring when the page is cross-origin isolated (`canShare()`), else a MessagePort with pooled,
transferred ArrayBuffers. A port is slower than the worker's own messages by a millisecond or two: a page's frame came before the touches that the page had
heard by then, and each was drawn a frame late. So input goes the frame's way, as a message to the render worker, once its port has brought
the first buffers back: a worker that only starts would draw its first picture before it takes its messages, without the size of the page
(`tests/sharp_scroll_test.mjs`). Both sides sit behind the same `openWriter(end).send(bytes)` and `openReader(end).drain(target)`/`arm(callback)`.
Nothing blocks: readers use `Atomics.waitAsync`, and what does not fit into a full channel waits in its writer's line (`inLine`), in its order,
until the reader has made room: input, records and actions alike, none is dropped (`tests/full_channel_test.mjs`). Records are drained once per frame; a reader
keeps a partial record until the rest arrives and hands the core whole records only.

## Instantiation order (J18)

`render_host.startRender`: compile the core (streaming), and fetch the release manifest (`layout`, else `packages`; the page defaults both
to `catalogs/manifest.json`) and the font manifest with the theme family's chunks, all in parallel with the adapter request; the shader
as soon as the backend is known (#668: these used to wait for each other, one round trip after another) -> `createWindows` (`render_host.js`: one `WebAssembly.Memory` of the
manifest's `memoryPages` and one function `Table` of its `tableSlots`) -> instantiate the core against them -> packages into their windows
of the same memory on demand. The core the page loads is `//catalogs/core:wasm` (or `//catalogs/core:recording`, [below](#replay-ring-upload-26)), linked into the `core` window of that memory
([packages.md](packages.md)); `//platform/web:jui` (the gate's `c_wasm` with its own memory) is no longer served. A core with its own
memory (the test stub) is instantiated without imports and gets no packages.

## Preload lines

A browser finds the driver's modules one after the other: the page's script, the modules that imports, then the workers' script. Each step
is a round of the network before the first frame. A page that embeds JUI names them in its HTML, and they are asked for together (paths as
the page sees them):

```html
<link rel="modulepreload" href="js/main.js">
<link rel="modulepreload" href="js/render_host.js">
<link rel="modulepreload" href="js/transport.js">
```

No line names the wasm, the manifest, the font list or the shader, though the workers ask for them late too. WebKit loads a preloaded
file a second time when it is asked for while it is still coming, by the page or by a worker, which on a phone's network is nearly always
(measured in Playwright's WebKit with an ordinary profile: `protocol.wasm`, 54 KB compressed, came twice in 4 loads of 4). Modules are not doubled. A line
for `protocol.wasm` would take one more round away on WebGPU; it waits for a way that costs WebKit nothing.

`text_input.js`, `a11y.js`, `gl.js`, `signs.js`, `start_line.js`, `pictures.js`, `tile.js`, `replay.js`, `felt.js` and `faces.js` are not named: every page asks for the first two only after its first
picture; of the others a page on WebGPU does not load the first, a page without an emoji not the
second, a page that starts not the third, a page without an `Image` not the fourth, a canvas that fills the window not the fifth, a page that records nothing not the sixth, a page that does not measure not the seventh, a page on which no finger edits a field not the last. A page without a
protocol names `js/record_stream.js` in place of `js/transport.js`. The font files are asked for after `fonts.json`, and no frame is drawn while a
font is pending, so they are part of the last round. WebKit warns in the console that a line for a module of the workers alone was not used,
although the workers take the file from the cache; the test page of the scenarios, which fails on any warning, has no lines, and `busy_test.mjs`, which plays the plain page in WebKit, leaves out that one warning for those two files. `platform/web/tests/loading_test.mjs` counts the rounds up to the first frame and
holds their number.

## A canvas inside a longer page (#1738)

A canvas that does not fill the window's width (or `startJui(canvas, { page: false })`) shares the wheel and the finger with the page around it. JUI takes a turn of the wheel or a swipe when something under it can still
move that way; else it is the page's. After each frame the core says which directions are closed (`jui_engine_ways`, sent with the `cursor`
command): under a mouse or a finger for that point, every scroller from the inside out, a `sdk_drag_area` open to the left and right for a
finger; without either for the whole canvas; nothing is closed while JUI drags something, nor before the first `viewport` record. The parts behind a dialog do not count.

`main.js` loads `js/tile.js` with the first closed direction. It sets the canvas's `touch-action` to `manipulation`, so a pinch over the
canvas zooms the page, and decides at the first event of a turn of the wheel or at the first `touchmove` of a swipe, for all of it. The page
gets only what something around the canvas can scroll on that axis: the document, or a box with `overflow` `auto` or `scroll`, whose content is
longer than itself. It is asked each time, since pages grow. A box that only cuts off does not count, nor does a page that is locked by
`overflow: hidden` on its body. Else JUI keeps the gesture, as on a page of its own: a button lets go when the finger slides off it.

Three numbers are ours. The first two follow how Chrome seems to group a turn; none of them is measured:

- 200 ms without a wheel event begin a new turn.
- So does a pointer that has itself moved more than 10 CSS px from where the turn began. A page that slides under a resting pointer does not.
- For 100 ms at a new place the core's word is still about the old one, and JUI keeps a turn that begins then. One turn too many for JUI is the
  better mistake: the other one moves the page under the pointer.

What follows from it:

- A list that comes to its end keeps the rest of the turn, a touchpad's run-out too. The next one moves the page.
- A turn that began beside the canvas stays the page's when the canvas comes under the pointer. An event that cannot be cancelled any more
  never reaches the core: the browser already scrolls with it.
- A swipe across is the page's only when nothing can move up or down either, since a thumb begins in an arc.
- What the core said is one frame old. A list that has just come to its end may keep one turn too many.

In an `<iframe>` JUI cannot see whether the outer page scrolls (#1808), least of all one of another origin. The framed page can say so:
`startJui(canvas, { outerScrolls: true })`. Then the page gets every gesture JUI has no use for, and the browser hands it on to the outer page, since the frame has
nothing to scroll. Without it such a frame keeps every gesture for JUI; a frame that is itself longer scrolls, and at its end the browser hands the turn on. Say it
only where the outer page does scroll, or a button there loses the finger that slides, for nothing.

All of it ends with `stop()`: a stopped canvas leaves the wheel to the page. Until the file is there, and when it does not come, JUI keeps every gesture. Then the browser's own line in the console names the file.
While a row of a `juiRows` container has the focus, the arrows up and down, Home and End move between the rows instead ([Rows](catalogs/basic.md#rows)).
A scroll key (Page Up, Page Down, Space, Home, End, the arrows up and down) is JUI's as long as something takes it or moves with it: a list, a
slider also at its end, a button. One that moved nothing moves the page (#1756): the core tells it as a bit of the clipboard request, and the nearest box
around the canvas that scrolls moves at once by a line or a page. A page around an `<iframe>` gets no keys. `platform/web/tests/tile_test.mjs` plays all of it, and
`inside_test.mjs` the same rule over four different pages: one turn, swipe or key changes what JUI shows or moves the page, never both.

## The keyboard of a phone (#1848)

Chrome on Android and Safari on iOS lay the on-screen keyboard over the page. The window and the layout keep their size; only `visualViewport` gets shorter, and
the browser may move the page up inside it (`offsetTop`). A canvas that is the page (`page`, as for the wheel above) then takes the part of its place that can
still be seen: `main.js` sets `max-height` and `translate` in the canvas's `style`, the core gets the smaller window as from any other change of size, brings the
field into view and lets the page scroll to its last button. When the keyboard goes, and with `stop()`, both are empty again, so a site gives a canvas values of its own for the two in its style sheet.

- A page with `interactive-widget=resizes-content` in its viewport tag gets a smaller window from Chrome itself, and nothing is covered. Safari does not know that word.
- A zoom by two fingers shortens `visualViewport` too, but `height * scale` stays: that is no keyboard. While the page is zoomed a keyboard moves nothing.
- Where the page around the canvas can scroll by as much as the keyboard covers, the canvas keeps its size: the browser scrolls the page to the field, as in any other page.
- In an `<iframe>` nothing tells of the keyboard of the outer page.

`platform/web/tests/above_keyboard_test.mjs` plays it with a `visualViewport` of its own, since a headless browser has no keyboard.

## A file that does not come

Everything the driver loads itself is asked for up to five times, with 0.5, 1, 2 and 4 s between the tries (`again` in `main.js`, `load` in
`render_host.js`, #1253): the core, the protocol, both manifests, the shader, the fonts, the packages, `transport.js` or `record_stream.js`, `gl.js`, `signs.js`, `pictures.js`, `faces.js`, `text_input.js`, `a11y.js` and the script of
the two workers. A try ends after 10 s **without a new byte**, so a file that comes slowly is never cut off. A worker's script and an
imported module do not say how far they are: a slow one goes on while another is asked for, and the first that comes is taken. Each try asks
for a script by another name (`render_host.js?1`), because Chrome lets a request for the same one wait for the one that hangs. A second try goes
past the browser's cache, which can keep a refusal (`force-cache` served a 503 of the
package four times). 400 to 499 end it at once, except 408 and 429; so do a wrong checksum and a package that does not compile. While the
page is hidden or offline no further try begins (`setAway`), and after the last one nothing runs any more.

What the page can live without (the list of the fonts, a font, a package, a picture, `pictures.js`, `signs.js`, `tile.js`, `faces.js`, `text_input.js`, `a11y.js`) is asked for again when the person comes back to the page or the
network does (`whenBack`): up to five times more for each return, until it comes. In between nothing is asked for. A file that is gone (404), or a package that
is broken, is not: its answer ends it for good. A script tells no status, so one that is gone is asked for five times at each return. What a start cannot do without ends the start, and
the page says so (below).

Then the host is told: `onMessage(source, { type: 'error', error })`, whose text names the file, from both workers, and for `text_input.js` and `a11y.js` from the page (source `render`, after each round of tries); when a worker's script never
comes `startJui` rejects with that text; a package keeps its own message (`type: 'package'`, `reason: 'fetch'`); `signs.js` also posts `{ type: 'signs', state: 'failed' }` (below, Signs in colour). `main.js` and what it imports are the host's to load.

> **Changed for everybody who serves the web driver (#1997): serve `js/text_input.js` too.** `minify.sh` writes it beside `main.js`, where it
> was inside it before. Without it a soft keyboard types nothing, and the host gets an `error` that names it.

> **Changed for everybody who serves the web driver (#265): serve `js/pictures.js` too.** It lies beside `main.js` and decodes the pictures
> (657 bytes with gzip). If it is missing, the places of all pictures stay empty and the host gets one `error` that names it; the rest of the
> page works. When the person comes back to the page it is asked for again. `tools/packages/release_check.sh CATALOGS JS` says whether every
> script that another one loads is there.

> **Changed for everybody who serves the web driver (#290): serve `js/faces.js` too.** It lies beside `main.js` and makes the fonts of the
> hidden textarea on a page on which a finger edits a field (551 bytes with gzip). If it is missing, a long press can select the word beside the
> one under the finger, and the host gets one `error` that names it; the rest of the page works.

An error that ends the start has `start: true`. One that costs only a part does not have it: without `fonts.json` the page is drawn, with
replacement signs. A shader that does not compile ends the start on both drivers; WebGPU reports it only to those who ask, so the driver asks.
`{ type: 'drawn' }` comes from the render side once, after the first picture.

## A page that does not start

While there is no picture, the person sees a line of text where the canvas is (#1545), with a button that loads the page again:

- "This page could not start. Reload it." at once when the start fails (`start: true`), and small the name of the file that is missing, without
  its address;
- "This page is still loading." after 10 s without a picture, however slow or silent the network is. What has come so far is kept. The line goes by
  itself when the page starts, and changes to the first one when the start fails after all;
- never after the first picture, and never because the agent is slow: a page that is ready and has nothing to show yet has started.

The line is an alert for a screen reader, can be selected, and has the colours of the page's `color-scheme`, or the person's own in forced
colours. The words are in `main.js`. The look, the button and the file's name are in `js/start_line.js`, which is loaded only then; when it does
not come either, the words stand there alone.

**A host with words of its own** sets `startLine: false` and listens for `start: true` and `drawn` in `onMessage`. When `main.js` itself does not
come, nothing of this runs: that case is the host's. The demo site shows one way: a few lines of script in the page itself, with the `error` event
of its module and a timer (`site/index.html`).

**Fonts.** The page waits for a font (or for `fonts.json`) for two tries, 21 s when nothing answers. Then it is drawn without, with replacement
signs, and `{ type: 'fonts' }` names the font as `late`; when it comes after all it is handed in, the page is drawn again and a second message has
its status. A session that began without all its fonts cannot be replayed exactly, because the replay has them from the first frame. The ring's
header therefore names only the fonts that were there before the first record, and `ring_check` and `jui-replay` say "fonts came late or not at all, the
replay is not exact" (`jui_replay_fonts_late`).

`tests/start_files_test.mjs` spoils each file: refused once, late, in drops, never answered, not there, and refused five times until the person comes back.
`tests/packages_asked_test.mjs` opens pages without one of the packages `work`, `code`, `track` and `mark`: no byte of it is asked for (#1700).

## ABI between the driver and the core

The core module exports (all integers):

| Export | |
|---|---|
| `jui_web_start()` | once, after instantiation: creates the pipeline and atlas through the imports |
| `jui_web_inbox()`, `jui_web_inbox_capacity()` | where the driver copies whole records |
| `jui_web_accept(length)` | applies the records; the count, with bit 31 set when one was refused, and with bit 30 when the core stopped after a record that sent an action while others wait: the driver takes the outbox and calls again with the same length, before it writes to the inbox, so every action has the whole outbox (16 KiB) for itself (#1450) |
| `jui_web_device_lost(time_ms)` | the graphics device is gone since `time_ms` on the clock of the input records ("A lost device"): what is pressed from 200 ms later on is not taken |
| `jui_web_device_returned()` | the driver has a new one: the core forgets which letters and pictures were on the old one, the next `jui_web_frame` sends them and draws, and from then on presses count again |
| `jui_web_redraw()` | the browser cleared the canvas (its size changed): the next `jui_web_frame` draws, whatever caused it |
| `jui_web_frame()` | one frame (after moves that change nothing it draws nothing and answers 0, below); bit 0: the display list was drawn, bit 1: call again next frame (animation due now), bit 2: call again now, in this animation frame (the next draw part, or the next slab of glyph tiles) |
| `jui_web_wake_ms()` | milliseconds until the engine's next wake-up (a `sdk_wake_after` or a scrollbar that is about to fade), rounded up, or 0 when none or due now: the driver arms a timer for it instead of calling every animation frame while one is pending |
| `jui_web_answered()` | the number of the newest press the agent has answered (`juiAnswered`), 0 before the first; the answer alone draws a frame, too |
| `jui_web_outbox()`, `jui_web_outbox_take()` | action records the core wrote: address, and the length (the take clears it) |

**What a frame hands to the core, and in what order** (`collect` in `render_host.js`):

1. the person's pointer records that stand before their first other record: they meant the picture that was on the screen (#1283)
2. the agent's messages, each only when its `commit` is there. A message of more than 32 KiB comes in parts, and the core would draw the first
   ones (#1263). Until the rest is in, everything else goes on over the last whole page. When 250 ms pass without a new part, what is there is
   handed over as it is
3. the rest of the person's records, so a key lands in the newest text and nobody's own order changes

It imports only `env.memory` and `env.__indirect_function_table` (the shared windows). Everything the core asks of the host goes into a command buffer in its own memory (`platform/web/host`, a plain C
library, so it builds and is tested on every platform; a `__attribute__((import_name))` would not compile outside wasm). The driver takes
the buffer after `start`, `accept` and `frame` (`jui_web_commands()`, `jui_web_commands_take()`: fixed rows of five words, operation first,
pointers into the core's memory valid until the core runs again):

| Operation | Words |
|---|---|
| `pipeline` | WGSL source pointer and length; the stub sends its own shader. The real core sends none and does not embed its shader (decided 2026-12-19): the WGSL ships as a content-hashed static asset next to the wasm, like the font chunks, the page passes `shader` (its URL) and the driver makes the pipeline from it before `jui_web_start` |
| `atlas`, `viewport` | glyph atlas texels, width, height (`rgba8unorm`; texels 0: create the texture zeroed, the real core does only that); four floats: size and inverse size |
| `atlas_tile` (op 11) | texels pointer, `left \| top << 16`, `width \| height << 16`: one glyph tile, rows packed (`bytesPerRow = width * 4`), written with `queue.writeTexture` at (left, top) |
| `sign` (op 17) | pointer and length of the new signs, one after the other: place, length (one byte each), two bytes of nothing, UTF-8; length 0: load `signs.js` (below, Signs in colour) |
| `picture` (op 12) | URL pointer, `length \| fit << 17 \| box width << 20` (box width capped at 4,095), number, `width \| height << 16`: the worker decodes the picture for that size into a texture of its own ([images.md](images.md)); then it calls the core's `jui_web_image_ready(number, loaded)` if exported. URL pointer 0: forget the picture with this number |
| `draw` | instances pointer, count, clear colour `R \| G << 8 \| B << 16 \| A << 24`: `count` instances of 88 bytes (five float32x4, two unorm8x4; the render lane's `render_instance`) |
| `ime_area` | x, y, width, height in device pixels: the hidden textarea follows it so the IME window opens there. The real core sends it with `selection` after a frame in which the focused text editor's state changed (#126), and then `jui_web_edit_state()` (below) has the whole state |
| `selection` | pointer and length of the selected UTF-8 text (empty for a masked field). The browser asks for clipboard text synchronously, so the main thread keeps the latest selection for `copy` and `cut`; it is not used while a key, text or cut's Delete record sent by the page is past the `seen` sequence of the last `ime` message, and a new `ime` message whose edit state changed clears it until its `selection` message arrives |
| `cursor` | the mouse cursor (`JuiCursor`: 0 none, so the browser's default, 1 `pointer`, 2 `text`, 3 `col-resize`), plus `jui_core_cursor_gliding` (256) while a list glides or springs back (#1098), sent only when it changes, so once when a glide begins and once when it ends, plus the closed directions of a canvas inside a longer page (from `jui_core_cursor_closed_shift` on: 1024 up, 2048 down, 4096 left, 8192 right; [below](#a-canvas-inside-a-longer-page-1738)): the core derives the cursor after each frame from the role of the target under the pointer (`jui_engine_cursor`, #868), and no component declares it |
| `log` | debug text |

`jui_web_edit_state()` is the address of fifteen words, valid until the core runs again: the focused text editor's text (address and
byte length, both 0 with no editor and length 0 when masked), selection start (the anchor) and end (the caret) and composing region
start and end in bytes of that text, the caret box in device pixels (x, y, width, height), the `sdk_editor_*` flags, a number that
changes with the text, how far the caret is from where the text begins (across and down) and the size of the letters, these three in
CSS pixels. An IME that
asks for the surrounding text, a platform autocorrect or an accessibility tree reads it there.

A core may also export `jui_web_digest(part)` (0 and 1: the two halves of the display-list digest) for the scenario runner.

### Glyph atlas (GPU form)

The real core keeps no CPU copy of the atlas (text/atlas's GPU form): `atlas` once creates a zeroed 512 × 512 `rgba8unorm` texture, and each
glyph the core generates goes up as an `atlas_tile` from a 16 KiB upload slab in the core's memory (`jui_core_upload_bytes`), valid until the
next `jui_web_frame`. A call uploads what fits in the slab (three to nine tiles). A frame is never drawn with glyphs missing (#667): when
the display list wants glyphs the atlas does not have yet, `jui_web_frame` sends no draw but a slab of tiles and answers bit 2, "call
again now", until every glyph the frame shows is up, then draws it whole. The gallery's first screen is 109 tiles in about 20 calls of one
animation frame (about 75 ms on a desktop CPU, the frame's draw on SwiftShader is several times that); before, each of some 20 frames drew
the screen with holes, which on a software GPU took seconds. A glyph that cannot be placed (the atlas is full of the frame's own glyphs)
stops the wait: the frame draws without it and later frames keep generating, answering bit 1. `js/render_host.js` keeps one `rgba8unorm`
texture for the MSDF glyphs, and one more for each picture.

### Signs in colour (#106)

An emoji the page's fonts do not have is one sign, whatever it is made of: skin tone, U+FE0F, joins by U+200D, a pair of flag letters. The
core alone gives it its place, a square of 1.25 times the text size, so nothing moves whatever font draws it, and the caret and Backspace
take it in one step. The picture comes from the browser: the first emoji of a page makes the core ask for `signs.js` (`sign` with length 0),
which answers with `jui_web_signs_ready()`; from then on `sign` brings the new signs of a frame, each drawn with the system's `emoji` font on an
`OffscreenCanvas` and written into the atlas as 48 × 48 texels. Until then, and when the file does not come, a box stands in the place.
Once `signs.js` has loaded and can draw, the render side posts `{ type: 'signs', state: 'ready' }` to `onMessage` once for that renderer;
when its last try fails, it posts `{ type: 'signs', state: 'failed' }` (and tries again when the person comes back to the page, posting
the outcome of that round). A page without an emoji never asks for `signs.js` and gets no `signs` message; a renderer started anew
reports it again when it sees its first emoji.

The places are ten rows of ten below the letters, so signs never push letters out. `jui_web_signs_ready()` returns the new height of the
page, 1,022 rows; `signs.js` makes the taller page and copies the letters into it. This takes 1 MB of texture memory more, and only a page
with an emoji has it. A sign that was not on the last frame gives its place to a new one. When a hundred different signs stand on one page,
the next one is a box until one of them leaves.

A font without colours, or a system without an emoji font, draws the sign grey, or as the font's own box. A keycap (`1` + U+20E3) shows
its plain digit. `platform/web/tests/signs_test.mjs` holds all this in Chrome, on WebGPU and WebGL2. The native platforms draw the box.

### Fonts (J17)

Font files never go into the module. The driver fetches the theme's per-script chunks (content-hashed, same origin, cached) and hands each
one into the core's **font window**, a fixed region of the core's linear memory (`jui_core_font_window_bytes`, 160 KiB, counted in owned
RAM; it holds one family whole: regular and strong in Latin, Cyrillic and Greek, plus the icon font, 163.4 of 163.8 KB for Roboto, 142 KB for Noto Sans; `tools/fonts/tests/window_test.c` checks that both fit):

| Export | |
|---|---|
| `jui_web_font_window()`, `jui_web_font_window_bytes()` | the window: address and size |
| `jui_web_font_reserve(file, length)` | room for one chunk: the address to copy its `length` bytes to, or 0 (unknown file, already present, no room) |
| `jui_web_font_commit(file)` | after the copy: the core opens the face. 0 ok, 1 nothing reserved for `file`, 2 not a font the core can read |
| `jui_web_font_clear()` | empties the window and the glyph atlas, for a theme of the other family; the driver then hands the new chunks |

The driver does this in `js/render_host.js` when the page passes `fonts`, the URL of a manifest that `tools/fonts/web_fonts.sh OUT` writes
with the chunks (`files` in the core's file order, `families.noto` and `families.roboto` in hand-in order, `default`; `fontFamily`
picks one, else the theme's family). It starts right after `jui_web_start`, posts `{type: 'fonts', results}` and wakes a frame.
No frame is drawn before the fonts are handed in, have failed, or need a third try (above): a frame before them would lay text out without its faces, which the
replay ring cannot show, so a saved session would not replay from its first frame (#379).

**`signs.json`, for a server.** `web_fonts.sh` also writes which signs these fonts draw and how wide they are, as `signs-<hash>.json`
beside the manifest, which names it in `signs`: it belongs to that bundle only. The page never loads it. A server reads it to check a text
before it sends it (#1215).

```json
{"version": 1,
 "faces": [{"family": "noto", "weight": "regular", "unitsPerEm": 1000,
            "ranges": [{"first": 32, "advances": [260, 269]}], "maxKerning": [[65, 30]]}],
 "drawnAsSpace": [[9, 9]], "drawnAsNothing": [[0, 8]], "drawnOnlyAtBreaks": [[173, 173]]}
```

- `version` is the shape of the file. A reader that does not know it must refuse the file.
- `faces`: for each family of the manifest and each weight, `ranges` of code points that have a glyph: from `first` on, one advance for each,
  in `unitsPerEm` units. `maxKerning` lists `[code point, units]` for the signs that kerning can make wider as the left one of a pair.
  A line of `n` signs is at most `(sum of advances + maxKerning) * font size / unitsPerEm + n / 64` pixels wide (font size and width in the
  page's CSS pixels). The `n / 64` is rounding: the core counts in 64ths of a pixel and rounds each advance and each kerning step to the
  nearest one.
- `drawnAsSpace`, ranges `[first, last]`: without a glyph, drawn as blank as wide as a space. The tab is one of them.
- `drawnAsNothing`, ranges: drawn as nothing and take no room (the core's own list, and the controls). Do not refuse a text for them:
  U+000A, U+000B, U+000C, U+000D (with a following U+000A one break), U+0085, U+2028 and U+2029 break the line.
- `drawnOnlyAtBreaks`, ranges: signs of `ranges` that show only where a line breaks after them: the soft hyphen, U+00AD. Elsewhere it takes no room.
  At the end of a line it is a hyphen, and the line is as wide as with one.
- A code point in none of these is not drawn: the page shows U+FFFD for it (a mark that belongs to the sign before it shows nothing). The
  icon font and the monospaced face, which the page does not load (#883), are not listed.

**Known gap: the monospaced face (#883).** The page does not load the two Noto Sans Mono chunks (48 KB), because the window holds one family and
has no room for them. `sdk_style_code`, and with it a LogView, draws in the theme's regular face on the web. `tests/font_gap.mjs` names
exactly these two chunks. For the live scenarios the native runner leaves them out too (`JUI_WEB_FONT_GAP`), so the digests can be
compared. Any other chunk the page misses fails the live run, and so does the entry itself once the page loads the chunks.

**The space above and below a page (#1457).** A surface that fills the window and whose root is a `Column` also keeps `card_padding`
free above its first part and below its last one; the space scrolls with the content. Where the content fits the window without the
space below, that space gives way instead of making the page scroll. A first or last part that reaches the edges
(see below) has none on its side, so there is none above a NavBar at the top or under a DataGrid that ends a phone's page. A root
`List` has no such space yet.

**The space beside a page (#1376).** A surface that fills the window keeps `card_padding` free left and right of what is on the page;
scroll containers, the NavBar and the rail, overlays, and a DataGrid or LogView narrower than 600 px reach the edges. The driver takes a
surface for such a page when the document is the top one and the canvas is as wide as it. `startJui(canvas, { page: true | false })`
says it instead, for example for a page that fills an iframe.

**Theme family and density.** `startJui` takes `theme` (`ant`, the default, `material` or `work`) and `density` (`touch`, `comfortable`, the
default, or `compact`). Right after `jui_web_start` the driver calls `jui_web_theme(theme, density)` (the `theme/theme_axes.h` ids; 1
when the core took them, the colour scheme stays the one of the last `preferences` record), and hands in the family's fonts: Noto Sans
for Ant and `work`, Roboto for Material. Light and dark still follow `prefers-color-scheme` unless `scheme` fixes one (below). `scenarios/basic/theme_family.jsonl` checks it live
(Material, compact): a live scenario plays in the first entry of its `matrix` (default `ant-light-comfortable`).

`file` is the face's index: 0–2 Noto Sans regular Latin, Cyrillic, Greek; 3–5 Noto Sans semibold; 6–8 Roboto regular; 9–11 Roboto medium;
12 the icon font (`core/host/fonts.h`, the same order as `tools/fonts/chunks/faces.tsv`). Ant uses 0–5 and 12, Material 6–12. Hand Latin
first. The driver draws no frame before all chunks are handed in, so a script never shows as missing while its chunk loads. A sign that no
chunk has is drawn as U+FFFD ([sdk.md](sdk.md)); a frame after a commit lays out again. `jui_web_start` empties the window, so the driver hands the chunks after it. The replay log header records the
64-bit digest of each committed chunk in the order of commits (up to 8).

The driver writes the `frame` record (time, wall clock, counter) into the core's inbox once per frame, so a log of the inbox replays a run.
`platform/web/stub` is a small core that implements this ABI against the theme library; the tests run it. The real core replaces it by
building `//catalogs/core:wasm` with the same exports. `tests/core` replays the native runner's log of `scenarios/demo/gallery.jsonl` and `scenarios/demo/rows.jsonl` (body-size digits,
"Row 9") into the real core in Chrome on SwiftShader, up to the scenario's last golden: every frame digest equals the native one, and that
frame on WebGPU is within 2 of the CPU golden. `tests/idle_test.mjs` counts the drawn frames while the mouse moves. `tests/resize_test.mjs` grows the canvas right after the render worker is told to start and
before it is ready (a phone's address bar hiding just after load): the worker keeps the canvas from `start` and sizes it at once, and the picture
must equal the one grown after the worker is ready.

## Input records (main thread)

All records are the platform records of [`records/records.tsv`](../records/records.tsv): 16-byte header (length, kind, flags, sequence,
cause), fixed fields, text tail by span (offset from the record start), length a multiple of 8. `main.js` writes them; a change of the
table changes `main.js` and `tests/unit.mjs` with it. Encoded in microseconds of `event.timeStamp`.

- `main.js` keeps a cached bounding box of the canvas for pointer coordinates, `alignHost` and `placeEditor` instead of calling
  `getBoundingClientRect()` on every pointer move or coalesced event. It invalidates the cache on `document` capture `scroll`
  (leaving `window`'s `scroll` listener count unchanged), `window` `resize`, `ResizeObserver`, `visualViewport` changes, empty
  `a11y.apply` calls from `tile.js`, and `pointerdown`.
- **pointer** (`pointerdown`, `up`, `move`, `cancel`, `wheel`): positions and deltas in 1/64 device pixel (CSS pixels times
  `devicePixelRatio` times 64), `buttons` (plus 256 for `pointerType` `touch`) and modifiers as DOM, the pointer is captured while pressed; a `pointerdown` of the middle, Back or Forward button (`event.button` 1, 3 or 4) is dropped before capture or sending. `pointerleave` of a mouse or pen
  goes in as `cancel`, so its hover ends when it leaves the canvas (#867); that of a touch is dropped, a lifted finger leaves too.
  A busy page gets many of a finger's moves as one `pointermove`. The driver sends each of them (`getCoalescedEvents`) with its own time,
  since the core takes the speed of a flick from them (#1207, `tests/busy_page_test.mjs`). An event without merged moves goes once itself.
  A mouse's moves stay merged. A page that hangs while a finger moves at 240 Hz gets 240 records of 56 bytes a second; the ring holds
  1,170, and what does not fit waits in the driver's queue.
- **still down** (#1125): except by touch on the textarea (see Touch), 250 and 500 ms after a press that has not ended nor left its place (8 px) the page sends one more `move` at the pointer's last place with the
  page's time. Only this lets the core take a scrollbar's hold (100 ms) or a long press (500 ms) while nothing moves: the worker's clock runs on
  while a release waits behind a busy page, so the core never decides by it. A timer that comes more than 20 ms late shows that the page was
  busy: it waits 300 ms more, at most three times, so that a release that waited comes first. A host that feeds pointer records itself (`jui.inject`) sends this `move` too; without it a long press comes only at the release.
- **focus**: the hidden textarea is the focused element only while the core's focused node edits text (the edit state); otherwise
  the canvas has the focus and takes the keys itself (a printable key on it is also committed from the keydown, so a key typed right
  after Tab into a field is not lost). iOS opens the on-screen keyboard whenever a textarea takes focus inside a gesture, so a tap on a
  Button or a list item must not focus it. A press over an enabled text box of the accessibility tree focuses the textarea at once
  (inside the gesture, so the keyboard opens), unless the press came while the core said that a list glides (`cursor`): a finger that stops a glide
  types nowhere (#1098), however slowly the mirror's boxes arrive, and a field that streamed text pushes opens as any other; after that the edit state moves the focus between the canvas and the textarea. While
  nothing edits the textarea is also read-only. Chrome glides after a flick, for up to a second, even where its page cannot scroll, and the tap that
  ends this glide has no `mousedown`. So the canvas cancels each `touchmove` of a finger that has left its place (in a longer page `tile.js` does).
  Not in Safari on iOS, which does not glide so and gives up its own tap for a cancelled move: there the style has `webkitTouchCallout`, which WebKit
  builds for iOS only (`GestureEvent` is in Safari on a Mac too) (`tests/touch_field_test.mjs`). Read-only, disabled and unfocused editors count as not editing; a masked one edits.
  Every focus call passes `preventScroll`. While editing, the textarea's `inputMode` is `decimal` when the edit state's flags carry the
  number bit (8; the core's TextField does not set it yet) and `text` otherwise; `autocomplete`, `autocorrect` and `autocapitalize` are
  always off. While an obscured field is edited, an `<input type="password">` takes the textarea's place
  (#1225): only that keeps a phone's keyboard from showing the letters in its suggestions and learning them. Its `autocomplete` is
  `one-time-code`, because Chrome puts a saved password into a field with `off` by itself. It is made when the first obscured field is edited,
  has the same listeners, and is empty after each input, when it is left and when the page goes into the background; what is put into it
  while nobody edits it is thrown away (`tests/password_test.mjs`). A press says at once which field is next, but after a Tab only the core
  knows it, a frame later or more (#1916). So at a Tab `main.js` looks which control follows in the mirror, and if that is an obscured field,
  the password input takes the keys at once. It counts from the control that has the core's focus, and while a Tab waits for its answer from the one
  expected last; past the last control nothing follows, or the first one with `tabGoesRound`. Letters that are typed before the core's answer do not go into the textarea. `ime` answers from
  before the Tab are left alone, and the first one after it puts the element right where the mirror's order was not the core's. When the
  password input takes over, the textarea is emptied, so nothing typed in between stays there (`tests/tab_password_test.mjs`). In the rest of this text "the textarea" is the one of the two that edits. The live scenarios check all of this (below, the driver invariants).
- **key**: `keydown`/`keyup` of the hidden textarea or of the canvas, whichever has the focus. `code` is the logical key: the Unicode scalar of a printable key, else `0x110000` plus
  the index of a named key in `main.js` (Enter, Backspace, arrows, ...), the same table as `platform/native/keys/keys.h` (checked by `unit.mjs`). Printable keys also arrive as a **text** commit through the
  browser (so dead keys, layouts and soft keyboards work); every other key is cancelled so the page does not scroll or tab away.
- **Tab and the page around (#1645).** Tab does not go round in a browser. At the last control Tab, at the first Shift+Tab takes the focus from every control
  (`records_device_browser` tells the core so), and the canvas alone has the browser's focus: it is the stop between the page and the app. The next Tab in the same
  direction is the browser's and goes on to what stands beside the app, or to the browser's own bars; Tab the other way enters the app again. Whoever comes from the page
  lands on the canvas, and the next Tab brings the first control in sight, Shift+Tab the last. An open dialog keeps the focus inside. When the focused control goes away
  Tab enters the app, it does not leave it. While the core has not answered the Tab before, a Tab is the core's as well (#1924): on a slow page two quick
  Tabs from the canvas go to the second control and not out of the app, and at the end two go round once. After each key the render side answers
  with an `ime` message, also on a page without a field. This also holds before the mirror has a control, and on a page without one, where the
  first Tab after an answer goes on. It waits for 5 s at most, counted from the first Tab without an answer: a core that gives none in that time, or
  never starts, does not keep the keyboard, and the second Tab of two leaves the app whatever had the focus. `startJui(canvas, { tabGoesRound: true })`
  goes round for ever, for an app in a window of its own.
- **text**: `commit` (typed text, IME result, paste) and `preedit` (the composition so far, cursor start and end as UTF-8 byte
  offsets into it). IME: the textarea sits
  at `ime_area`; composition input events become preedit records; `compositionend` clears the preedit and commits. With each
  `ime_area` the render side reads `jui_web_edit_state()` and the textarea mirrors the focused editor: its text and selection
  (empty for a masked field), so an IME, a soft keyboard's autocorrect and the browser see the text around the caret.
  **The textarea leads** (#1199): what an input event leaves in it stays there, and the core gets the one piece that differs from the
  text before the event. Writing the old text back between two keys, as the driver once did, makes a phone's keyboard lose its place.
  - Letters typed at the caret or over the selection are a `commit`. Letters deleted beside a lone caret are a `delete_surrounding`, and a
    deleted selection is a Delete key. These count from the core's own caret, so they are right even in a text that the agent has just
    changed. A selection made in the textarea goes out as a `selection` record before the input that uses it, but not the one that
    an Android keyboard makes around the letters beside the caret just before it deletes them.
  - Everything else (a suggestion or a correction in the place of a word, a double space that becomes a full stop) names its piece by its
    place in the text: a `compose_region` record and a `commit`, which are one step to undo. When the agent changes the same text at
    that moment, the place can hold other letters than the ones the keyboard meant. It is held to the text and to whole letters.
  - Every `ime` message says with `seen` which input record the core had read when it was written. While that is older than the textarea's
    last edit, the message places the textarea and leaves its text alone. After a text or a key record the render side always answers
    once (the agent's records of a frame are read before the person's keys, so a key lands in the newest text), so what the core did not take (a letter beyond a field's length) goes away again. Leaving the textarea ends the wait.
  - An obscured field's textarea is empty after each input.

  Composition is the part between the text before and after its region: the selection at `compositionstart`, or, when an IME reopens the
  composition on an existing word (Android keyboards' `setComposingRegion`, #839), that word: `compositionstart`'s `data` where it meets
  the caret, else the span the first composition input changed. A region over existing text goes to the core as a `compose_region` record
  first, so the preedit and the commit replace the word instead of adding to it.
- **no frame twice** (#868, #1090): when all the records since the last frame are pointer records and the clock's `frame` records, or the core
  itself asked to be called again (a glide, a fading scrollbar, an accessibility update in several parts), `jui_web_frame` builds the frame as
  always and compares `jui_draw_digest` with that of the last frame it drew. When they are equal it sends no `draw`, no tile and no upload;
  a pending clipboard, save or route call still goes out, and it answers "again" only when it must be called again. Every other cause draws:
  any other record (a viewport of the same size too, the browser may have cleared the canvas), glyphs still missing, a theme, a font, an image
  or a package that came, a refused record, a draw that did not go out, `jui_web_redraw`. `jui_draw_digest` (`core/draw/draw.h`)
  is the frame digest and what the painter reads besides: viewport and scale, the theme's tokens, clips, scroll offsets and scrollbars. A new
  input of the painter goes into it; the `same_picture` rule ([scenarios.md](scenarios.md)) catches one that is left out.
  The digest is taken when the last part of a big frame has gone out, which is right only because `render_host.js` draws all parts in one
  loop and no input reaches the core between them; if that loop ever yields, take the digest before the first part.
- **wake-ups** (#655): a pending future wake-up (`sdk_wake_after`, the iOS scrollbar in the half second it stands still
  before it fades) does not answer "again" and does not draw on the clock's frame records before it is due.
  `jui_web_frame` looks again when the frame record's time reaches the engine's next wake-up
  (`jui_engine_wake_at`), and `jui_web_wake_ms` tells the driver how long to wait before its next frame; animations due now still answer
  "again" every animation frame.
- **viewport**: width, height in device pixels and scale (device pixels per CSS pixel × 1024), sent at start and on every resize
  (`ResizeObserver`). Setting the canvas's size clears it, so the render worker calls `jui_web_redraw` with it.
- **hello**: the layout hash handshake, role platform (the hash is a placeholder until the generated header lands).
- The browser's own (#1396): a wheel with Ctrl (the zoom, a touchpad's pinch), Ctrl/Cmd with `+`, `-`, `=`, `0` or `r`, and F5 are
  not cancelled and never reach the core, so a `juiShortcut` on them does nothing on the web. A letter typed with AltGr (Windows says
  Ctrl+Alt) is a typed letter. With Ctrl or Cmd (not AltGr), a single letter of another alphabet counts as the Latin letter of its key
  (`event.code`, such as `KeyC`), so both the browser's chords and the core's shortcuts work without switching the keyboard.
- Clipboard (#290): the browser's own `copy`, `cut` and `paste` events do the work, so Ctrl/Cmd + C, X, V (a hardware keyboard, an
  iPad's too) and a phone's edit menu take the same path, and those chords never reach the core as keys. While the textarea edits, the browser
  itself copies, cuts and pastes there, and the `input` event tells the core the piece that differs, as for a typed letter (#1199): a key
  that comes before the core's answer meets the new text. Otherwise, the driver makes a `paste` a text commit at the caret, and answers
  `copy` and `cut` with the selection last published by the core (not used while a non-modifier key, paste or cut's Delete record sent by the page is
  past the `seen` sequence of the last `ime` message, and cleared whenever an `ime` message reports a changed edit state until its `selection`
  message arrives, so held or late messages and a second quick `cut` leave clipboard and
  text alone), sending a Delete key record for a `cut` that copied something — except
  during a composition in the textarea, where it answers from the textarea's selection instead: `copy` writes it when not empty, `cut`
  writes it and sends Delete before any letter has changed, and once a letter has changed `cut` leaves the clipboard and text alone. In an
  obscured field, a password input, the browser neither copies nor cuts and leaves the clipboard as it is.
  A paste is one undo step (the core merges a
  commit into the typing step when it lands where typing goes on). The core's
  own clipboard requests (`jui_request_copy`, `jui_request_paste`: a menu or an SDK key, not the chords) come as `host_clipboard`
  (op 13: requests, the copied bytes) and are answered with `navigator.clipboard` where the browser allows it (a gesture, a focused
  page); the Linux driver answers the same requests through the Wayland data device.
- Compositions that change nothing (#1199): Gboard marks the word at the caret as its composition as soon as the caret stands there, and
  gives it up when the caret moves, both without an `input` event. Until a letter changes, such a composition sends nothing, and text and
  selection go both ways as without one. When the letters do change, the marked word (the `compositionupdate` before the first `input`)
  is the region that is replaced, and what is committed is what the textarea then holds there. `tests/same_text_test.mjs` plays event
  lists recorded from real keyboards, and some written by hand (`tests/keyboards/`), and compares the field, the textarea and the data
  after each group, once more with answers that come 500 ms late, and for the agent's writes with answers held back until the keys are in.
- Selection from the textarea: a selection made in the hidden textarea itself (a long press on iOS, Select All in the edit menu, the
  selection handles) goes to the core as a `selection` text record (anchor, caret in UTF-8 bytes) on `selectionchange`; the driver's
  own mirror writes restore the textarea's selection, so they send nothing. The browser sends that event later than it selects, so an answer
  that arrives in between first sends the new selection and is then too old to be shown (#1394).
- Touch (the last press came from a finger or a pen; before any press, `pointer: coarse`): while a field edits, the textarea spans the field's width (its accessibility box) on the caret's line,
  above the canvas, takes pointer events and draws nothing (transparent text, caret and background; 16 px text, so iOS does not zoom
  in on focus). The caret and the field's box come in two messages, and either one places the textarea again. It can come under the
  finger before that lifts, so its own `mousedown` takes the focus as the canvas's does (`tests/touch_field_test.mjs`,
  `tests/out_of_view_test.mjs`). Its
  `touch-action` is `none`, as the canvas's: otherwise the browser takes a drag that starts on it, sends `pointercancel`, and the page
  does not scroll (#677). A long press on the field's text line lands on a real editable element under the finger, which is what WebKit needs
  for its selection handles and the Copy / Cut / Paste / Select All menu. There the browser alone answers a long press (#290): 400 ms after
  a press that has not left its place, timed as the "still down" record is, the page sends the core a `cancel` in place of that record, so the core selects no
  word and writes nothing into the textarea, which would close the menu; the browser's word comes back through `selectionchange`
  (`tests/long_press_test.mjs`). The 24 px at the textarea's right edge stay the core's: the page's scrollbar may lie over the field there, and a
  finger that rests on it holds the bar. A field that is not edited yet has no textarea over it: the first long press into it selects the core's word. Taps there place the browser's caret, which the selection
  record passes on. The browser must find the word and the letter that are drawn under the finger, and put its selection handles
  beside them, so the textarea's letters lie under JUI's (`layText` in `text_input.js`, `tests/field_word_test.mjs`). The edit state
  says how far the caret is from the start of the text, across and down, and how large the letters are; the textarea's indent,
  padding (a field of several lines wraps at the same width), line height and scroll offset come from that. To scroll lays out the page at
  once, so it is done only when the line, the wrap or the fonts are others, or when the browser has scrolled by itself; with a mouse the
  offset is the browser's, which keeps its caret in view for an input method's window. The letters stay
  16 px because iOS zooms in on smaller ones, and it asks for the font size alone; `transform: scale()` makes the whole textarea as small
  as the drawn text. Its fonts are the core's own. When a finger edits a field for the first time, and never before or for a mouse, the page
  sends the renderer `{ type: 'faces' }`. That loads `faces.js`, which copies the regular chunks out of the core's memory, adds the three
  tables that they leave out and a browser asks for (`OS/2`, `name`, `post`), and answers `{ type: 'faces', faces }` with the buffers
  transferred; a chunk that comes later follows in the same way. The page only makes each a `FontFace`. A renderer on the main thread does
  it after the field's first frame. Until they are there, or when `faces.js` does not come, the letters are the system's: the field is
  edited as always, and only the word under a finger can be a neighbour. A letter that JUI's fonts lack is as wide as the browser's, so the
  words after it on its line can be a little off. **Not cured:** in a field of several lines JUI breaks a line after a slash, in a link or in a
  range of numbers at other places than the browser. Behind such a break the two texts stand on different lines, and a long press there can
  select a wrong word (in one text with links at 15 of 23 places; at 21 to 22 before the letters lay under the drawn ones). With a mouse the
  textarea stays the caret's size, under the canvas. When the field is scrolled out below the canvas, the textarea stays at the lower
  edge and takes no pointer events (#1087). An overlay over the field (an option list, a menu, a toast: any accessibility box
  that overlaps the field and is neither its ancestor nor its descendant) turns the textarea's pointer events off, so a tap on the
  overlay reaches the canvas and the core; a tap on an overlay over a field likewise does not focus the textarea
  (`scenarios/packages/form_select_over.jsonl`: a Select's open list over a focused AutoComplete).
- `tests/clipboard_test.mjs` (Chrome, real core): type, select all, copy, paste at the caret, undo the paste in one step, cut, paste
  back, and copy a selection made in the textarea. `tests/clipboard_selection_test.mjs` holds the core's `selection` message back:
  copy takes the textarea's current selection, not the old one, cut puts the selected text on the clipboard before deleting it, an
  obscured field leaves the clipboard as it is and a cut there deletes nothing, a cut before `text_input.js` loads or a copy from a
  read-only field leaves clipboard and text alone when `selection` alone or both `ime` and `selection` are held back, and two quick cuts
  before `text_input.js` loads delete only the first selection. WebKit joins when #282 lands; the iPhone check is the
  owner's.

The accessibility DOM (parallel nodes, live region) comes with 0.3; the textarea is where it will start.

## Host calls (save, route)

The core's host requests (`jui_request_*`, drained once a frame in `core/src/edit.c`) become commands besides the clipboard's:
`save_begin` (kind, name), `save` (end flag, bytes) and `route` (push or replace, text). The render worker posts them to the main
thread. A save's chunks collect into one `Blob` of its MIME type (`text/csv`, `text/plain`, `application/json`,
`application/octet-stream`), downloaded under its name through an `<a download>` once the last chunk arrives. A route change is
`history.pushState` or `replaceState` with the route as the state and `#route` as the URL, and a route back `history.back()` (its
`popstate` is not sent back to the core); `popstate` sends the entry's route (the first entry's is empty) as a `route` record
(docs/records.md), which the core hands to the node that changed the route. The stub core's F2 (a two-chunk save) and F3 (a route push)
exercise both in `tests/web_test.mjs`.

## Isolation and hosting

Rings need `Cross-Origin-Opener-Policy: same-origin` and `Cross-Origin-Embedder-Policy: require-corp`; without them the page runs on
transfer with the same code and about 25 microseconds more per batch (spike #92). The wasm, the JS and the fonts must be same-origin
(or CORP-marked) for isolation to work.

## Tests

`platform/web/tests/run.sh` builds the stub, then runs `unit.mjs` (record layout, key codes, whole-record prefix), `live_unit.mjs` (the live player's excuses, fingers, bursts and the way back) and `web_test.mjs` in
headless Chrome on the SwiftShader adapter, never the machine's GPU (the page refuses any other adapter; `LVP_ICD` pins Vulkan to a CPU
driver when present). Three runs: transfer channel, ring channel (served with COOP/COEP), render on the main thread. They check the adapter,
pixels read back from the canvas (theme colours of the Ant light and dark tables, hover and pressed states), pointer, key, IME preedit and
commit, paste, copy and a record stream through the protocol worker, and that the console stays empty. CI runs `run.sh` in parts (`LIVE_PART`):
the live passes in shards dealt out by the length of each scenario (jobs `web`: by mouse and by touch together in `LIVE_PART=live` with `LIVE_SHARD=K/8`, WebGL2 `K/3`; the seconds in `live_seconds.tsv`, taken anew from the `time:` lines of a run when the shards drift apart), two browsers side by side that take from one list, `LIVE_BROWSERS=2`; WebGL2 plays a chosen set on a pull request and every scenario in the nightly, `LIVE_ALL=1`), by the clock of the test `LIVE_PART=own` with `K/4`, the rest in the
jobs `web core tests`, `web page tests` and `web input tests`.
The last WebGL2 shard also plays three scenarios by touch in Chrome with the renderer on the page (`LIVE_RENDER_MAIN=1`), the path of a
browser that cannot draw in a worker, and with a player that lags when it lets the held clock go (`LIVE_LAG=1000`).
A wait of these tests follows the page: it gives up after 5 s only when the driver has sent nothing new (no frame, field or record),
and then says how many frames were drawn, where the focus is and the last console error. A red CI job uploads `failed-web-*` (7 days):
per failed live scenario the plan, its messages, the browser's ring (`session.bin`), the picture, the console and the failures.
Not covered, because it needs hardware or another browser: Safari 26, Firefox, a real IME on a phone, real GPUs.

A failing live scenario's line names the scenario, the input mode (mouse, touch or WebGL2) and the check: the last one started when it
failed, counted from 1, and the first failing one where that is another, or that it failed before the first check.

## Scenarios and the gallery

`platform/web/scenario.html` runs scenarios in the driver, in two forms.

- **A2UI scenarios, live** (`tests/scenario_live.mjs`, the files of [scenarios.md](scenarios.md)): the native runner plays the file first
  (ant-light-comfortable, the web core's default theme). The page (`scenario.html?plan=...`) starts the real core with the Ant fonts, and
  the test then plays the file through the driver as a user meets it: each run of A2UI messages is a JSONL stream the protocol worker
  reads (`{type: 'stream'}`) and the protocol wasm turns into records; input lines are DOM events that Chrome dispatches over CDP (mouse
  presses, moves and wheels with their modifiers, keys, typed text through `Input.insertText` while the textarea has focus and otherwise as key presses with text, as a
  hardware keyboard types into a control that takes digits without an editor (Keypad), IME composition through
  `Input.imeSetComposition`) to the canvas and the hidden textarea; a `tap` presses where the native runner pressed. At every `expect` the
  page must reach the native frame digest within 5 s, and the `action` messages the protocol wasm wrote since the last check must match
  the expected ones. Lines that no DOM event produces go in as platform records through `inject`: `ime` phases other than `preedit`
  (`delete_surrounding`, `selection`, `compose_region` come from Android IMEs), `leave` in the touch pass or with a
  button down (a pointer cancel; any other `leave` moves the mouse off the canvas), `preferences`, and the clipboard chords Ctrl/Meta + C, X, V (the scenarios expect the native runner's clipboard, which answers no paste). Input waits out the scenario's
  times in real time, so a double press stays a double press. `LIVE_TRACE=1` prints every step with the digest and the DOM pointer events,
  `LIVE_SHOT=LINE` saves a screenshot after that line. With `LIVE_CLOCK=test` (`live/own_time.mjs`) the page's clock, timers and frames are the test's: the time stands while anything is
  under way and goes on only in the scenario's own gaps, an answer that comes after its time is told and red unless `live/own_time.tsv` allows it, and a picture that no frame draws is red.
  `LIVE_LATE=MS`: each file of the page then comes that much later. `run.sh` plays every scenario under
  `scenarios/`; a package's scenarios load its packages from the release manifest as the core names their catalogs.
  A page about the mouse (`"pointer": "mouse"` in its header) is left out by touch.
  A scenario the web does not play yet says so in its header: `"notLive": {"PASSES": "#N reason"}`, PASSES `all` or some of `mouse`,
  `touch`, `webgl`, `webkit` (the names come from how the page is played, `live/excuse.mjs`: `touch` holds wherever a finger plays it, so on WebGL2 by touch, and in every pass for a page whose header says
  `"pointer": "touch"` or `"device": "phone"`; `mouse` is WebGPU by mouse). Such a scenario is played too, up to its first failing check, and must still fail; once it passes, it is red. A pass
  written `sometimes:PASS` names a difference that comes and goes: it may pass or fail, and the run counts which; a run that throws is red all the same, and a hang is red for
  such a scenario. A page that is hidden at a check or at the scenario's end counts as a hang
  (`the page went hidden at line N`). A scenario that has not
  ended after `LIVE_LIMIT` seconds (300) fails with the line it was at, and the next one gets a new browser. A scenario no
  line names that fails is played twice more in a new page: it is red when either of those fails; when both pass, the job summary names it
  (`sometimes: NAME, check N, ...`), its first failure is in the `failed` folder, and the job stays green. A hang is red at once. The nightly plays each scenario so named in the last day 20 times in that pass,
  without the retry, and is red if one run fails, or if the same wrong digest was named twice: that is a second state of the program
  (`platform/web/tests/flaky.sh`).

  **Touch pass** (#268). `run.sh` plays every live scenario twice on WebGPU: by mouse, then by touch (`LIVE_TOUCH=1`); WebGL2 runs all
  of them by mouse and `button`, `list`, `textfield`, `textedit` and `touch_keyboard` by touch. The touch pass sets a mobile viewport
  (`Emulation.setDeviceMetricsOverride` with `mobile: true`; `scenario.html` has a `width=device-width` viewport tag, so the layout
  viewport is the device's) and `Emulation.setTouchEmulationEnabled`, and turns `tap` and `pointer` lines into `Input.dispatchTouchEvent`
  (`touchStart`, `touchMove`, `touchEnd`, `touchCancel`; a release away from the last point moves there first; a `down` while a finger is down is a second finger, and a `move` or
  an `up` is that of the finger nearest to it, `live/fingers.mjs`), so Chrome sends touch
  pointer events and then the compatibility mouse events as a phone does. Lines a finger cannot make stay mouse events: moves with no
  button down (`hover` too), wheels, and presses with modifiers (shift + press). `scenarios/basic/touch_keyboard.jsonl` taps a Button, a
  CheckBox, a ChoicePicker option, a List item, a tab and a Slider, then a TextField (and types), then the Button again: the keyboard is
  up only while the TextField edits. With the driver from before #255 (a tap focused the textarea, never read-only) it fails on every
  step after the first tap.
- **WebKit pass** (#282, nightly). `platform/web/tests/webkit.sh` plays the same scenarios by touch in
  Playwright's WebKit, the closest headless stand-in for iOS Safari on Linux, from the official Playwright image pinned by digest
  (a WebKit server on the host network; `webkit.mjs` maps the live runner's DevTools calls to Playwright). WebKit there has no WebGPU,
  so the driver renders with WebGL2 on the main thread (`renderIn: 'auto'`); digests, the keyboard invariant, the textarea placement
  and the page-scroll check must hold as in Chrome. Each scenario gets a fresh mobile context with touch, and the screen size follows
  the Chrome pass (a resize keeps it). Playwright's WebKit only taps, so a scenario with a touch that moves, a mouse wheel or IME
  composition is skipped with that reason (`button`, `scrollbar`, `list`, `textedit_pointer`, `textedit_ime`, the gallery).

  **Driver invariants**, after every input step (once the page settles) and at every `expect`, in both passes (`focus()` of the page):
  - `keyboard(dom) == editing(core)`: `keyboard(dom)` is `document.activeElement` being a textarea, an input or a contenteditable element
    with `inputMode` other than `none` and not read-only; `editing(core)` is the last `ime` message carrying an edit state
    (`jui_web_edit_state()`, read-only and disabled editors excluded). The hidden textarea is the focused element exactly then, too.
  - While editing, the textarea is on the caret (`ime_area` in CSS pixels over the canvas, ±1 px; a zero-width caret is 1 px): the same
    top and height, and horizontally it holds the caret (with a mouse it is exactly the caret; on a coarse pointer it spans the field,
    #290). It lies inside `window.visualViewport`.
  - `window.scrollX` and `scrollY` never change from their first reading (focus changes pass `preventScroll`).
  - While editing, `inputMode` is `decimal` for a number field (flags bit 8) and `text` otherwise; a masked field (bit 1) has
    the password input with `autocomplete="one-time-code"`, any other the textarea with `off`.
- **Record scripts** (`tests/scenario_run.mjs`, `tests/scenarios/*.json`): the stub core with an input script replayed as records (the
  `time` of each entry is the record time), reported as `{digest, canvas: {hash}, actions, errors}` in `window.scenarioResult` and checked
  against `expect` (`actionCount`, `actions`, `digest`, `canvasHash`); `SCENARIOS="a.json b.json" tests/run.sh` picks them. Input entries:
  `{"time": us, "pointer": [phase, id, x, y, dx, dy, buttons, modifiers]}`, `"key": [phase, code, modifiers, flags]`,
  `"text": [phase, cursor_start, cursor_end, string]`, `"viewport": [width, height, scale]`, in the units of the records.

The debug digest (`jui.debug({command: 'digest'})`) prints the high word first, as the native runner does.

A host may post `{type: 'stream'}` to the protocol worker as soon as `startJui()` has resolved: the protocol worker starts the stream when its
wasm is there, and what it sends waits for the render side.

The gallery (#125) opens through `index.html?core=...&protocol=protocol.wasm&stream=<agent URL>&actions=<agent URL>`: the stream is the
agent's A2UI JSONL, and each action the render core sends is turned into A2UI `action` JSON by the protocol wasm and POSTed to `actions`;
the response body is fed back as more messages. When the page has a package release (`packages`, by default `catalogs/manifest.json`
beside the page), both requests carry the renderer's capabilities: the query parameter `a2uiRendererCapabilities` holds the A2UI v1.0
object `{"1.0": {"supportedCatalogIds": [...]}}` with the release's `supportedCatalogIds` (Basic and each package's catalog). With the
protocol wasm loaded, the rest of the object is the wasm's own `proto_capabilities()` line ([limits.md](limits.md#advertising-the-caps)):
the caps (`org_simplesoftware_jui_limits`), `org_simplesoftware_jui_window` and the Basic extension properties
(`org_simplesoftware_jui_basic`), so an agent sees the extensions the web page takes. A query
parameter rather than a header keeps the stream a simple cross-origin request (no preflight). The demo site ([`site/`](../site/build.sh)) runs the demo agent in the page and
hands each of its answers to the protocol worker as a `blob:` URL (`{type: 'stream', url, tag}`, one at a time, the next after `streamed`);
a query would break a `blob:` URL, so the site passes `packages` a copy of the manifest without `supportedCatalogIds` (nothing is
advertised), and the actions reach the page as `{type: 'action', json}` because the stream names no `actions` URL.

**The meter** (`?meter=1` on the demo site, [`site/meter.js`](../site/meter.js), #1089) shows on the device itself whether JUI rests. It
stands under the canvas, for the last second and since the start: frames drawn, those equal to the frame before (the same instances and
colour, no new texels), animation frames asked for and timers run; then the renderer, the thread it draws on, the time since the last
frame, and the processor time of the last 120 frames (median, mean, maximum; JavaScript and wasm, not the GPU). Safari rounds its clock to
whole milliseconds there, so read the mean. At rest every number of the last second is 0. The meter counts in the page and in both workers
by wrapping the browser's functions before the driver starts; the driver has no code for it, and without the parameter it is not loaded. It
refreshes once a second and leaves its own timer and the time of its comparing out.

## At rest (#1089)

A page that rests must cost nothing: no animation frame, no timer (but one in Safari, below), no message from one thread to another. Three places look at it, all with
the count of [`site/watch.js`](../site/watch.js), which wraps the browser's functions on the page and in both workers before the driver starts:

- `scenario_live.mjs`, after the last line of every live scenario;
- `tests/rest_test.mjs`, for the states that no scenario has: with a focused field, after a glide, in a hidden tab, hidden in the middle of
  a glide, shown again; with the renderer in its worker and on the page, with and without shared memory, on WebGPU and WebGL2;
- the meter (above), on a device.

`tests/rest.mjs` judges. First nothing may be outstanding: no animation frame, no timer and no frame that the graphics chip has yet to
finish, in any thread. That is read, not waited for, so it costs nothing on a fast page. Then a second look, 0.25 to 1 s later, must find
every count as it was: that finds what goes round without a timer, such as a message that is answered with another one. What was under
way may arrive once, such as an image that failed to load, so a look that finds a change is followed by up to three more. Two timers of the
page run once and are named there with their reason. A scenario whose core has a wake-up left (an Elapsed clock) may keep that one timer.
In a hidden tab the browser holds back animation frames, so one that waits there is no fault. `rest_test.mjs` also starts six loops of its
own, and each must be called busy for its reason.

Not judged: the browser's own work, an animation of the page around the canvas, the graphics chip, and iOS Safari itself.

### Kept awake in Safari

Safari 26.4 and later (WebKit 7624 to 7626, and its main branch on 1 January 2027; [WebKit bug 301665](https://bugs.webkit.org/show_bug.cgi?id=301665))
can hold a worker still for one second. A worker looks at the engine's own timers, such as those of its garbage collector, only when it goes
round its loop, and a few of them wake nobody. After a rest the first message makes it go round; if such a timer is then late by a second or more, the
worker waits for a second, and what the person just did with it. On an iPhone 20 of 99 answers after rests of 1.5 to 8 s came 1002 ms late, and none of 99
from a worker with an empty timer every 500 ms.

So there, and only there, both workers have a timer that does nothing while the page is in view: two rounds a second for each, where the late timers
run while they are late by half a second at most. It is 500 ms because that was proven, and because one round may come 500 ms late itself before it is too late.
Out of view it stands still. The message that says the page is in view again is the first round after that, so a second that is due then begins at
once. A tap within it waits for what is left of it: that cannot be closed from a page, since the phone stops the workers and not their clock.

`main.js` asks `CSS.supports('font:-apple-system-body')`. WebKit has that value in its builds for iOS, iPadOS and macOS only (Safari, a page from the home screen,
other browsers on an iPhone), and there only the workers have this loop. Other engines say no, and so does WebKit on Linux, which does have `GestureEvent`. In every other browser nothing changes. Take it out (`awake` in `main.js` and
`render_host.js`, this section and its states in `tests/rest_test.mjs`) when the oldest Safari in use no longer waits in `WorkerDedicatedRunLoop::runInMode`.

## Preferences and themes

`main.js` (`watchPreferences`) turns `prefers-color-scheme`, `prefers-contrast`, `forced-colors`, `prefers-reduced-motion` and the page's text size into a
`preferences` record (kind 18) at start and on every change; the theme tables, axes and slots are described in [theme.md](theme.md).
Passing `scheme: 'dark'` or `scheme: 'light'` to `startJui` fixes that scheme in every `preferences` record whatever the device reports;
contrast, motion and text size still follow the device, and any other value leaves the scheme to the device.

## Accessibility (#46)

The core pushes a semantic update to the host as the `host_a11y(bytes, length)` command (op 9); the render worker decodes it, skips
unchanged nodes, removes subtrees (keeping dialogs reparented out of buttons), computes whether the focused textbox is covered, and posts
`{ type: 'a11y', nodes, focused, covered }` to the page. `createA11y` in `js/a11y.js` (loaded after the first picture; serve `js/a11y.js` beside `js/main.js`) keeps a parallel DOM from it (and still accepts a
raw `Uint8Array` synchronously for direct tests; when what waited stands, `onMessage` gets one more `a11y` message with empty `nodes`, so a host that
waits for the elements looks for them on each `a11y` message), applying removals, focus changes, keyboard-critical updates (a pending Tab or a protected field) and dialogs/menus/menuitems immediately while deferring and coalescing non-urgent updates
in a `Map` while a finger is down or the page glides. Non-urgent updates drain in pieces of at most 2 ms (under a quarter of a 60 Hz frame)
via `setTimeout`, and a lookahead Tab or a non-gliding `mousedown` flushes pending updates first to keep the focus order of #1630, #1945 and
#1916. Every mirror event listener checks `entries.get(id)` before acting so a screen reader never acts on a control that is gone. The host sits in a fixed element over the canvas (the canvas and the IME textarea, whichever
has the focus, take the focused node's name as their label; the canvas is not `aria-hidden`, since it holds the focus while nothing edits). Update format, little endian, 32-bit words: `count`, then per node `id`, `parent`
(0 = root), `order`, `role`, `flags`, `x`, `y`, `width`, `height` (device pixels), `name_length`, `value_length`, `description_length`, then, only when `flags` has `sdk_a11y_positioned`
(a row entry, `sdk_a11y_row`), `row_index`, `row_count`, `column_index`, `column_count` and `level` (1-based, 0 = not given; `level` is a tree item's depth), then name,
value and description bytes padded to a word (the description is the component's `@accessibility` description; the mirror sets it as
`aria-description`). A node is created or changed by an update that carries it and removed by one with the `removed` flag; unchanged nodes are not sent (#45).
The box is what is seen of the component, cut by the scroll containers around it (#1448), so nothing scrolled away lies over what stands beside
its container. An entry wholly out of view stays in the tree with no size, at the edge behind which it lies. The web mirror and Android give such
a box 1 px, or a screen reader passes over it.
Each mirror element sits inside its parent's element, so its `left` and `top` are its rect less the parent's (CSS pixels); when a node
moves, its direct children are placed again. A node whose name comes from its content (button, link, heading, ...) gets that name as
text only while it has no child elements, so an update of a button never wipes its label. A group without a name, a value or a description
(a Row or Column that only holds others together) has no `role`: Chrome leaves the words inside a `role=group` out of the name of the button
around it. A list item that can take the focus carries its name as `aria-label`, since Chrome takes none from a list item's text; an alert
or a status that can (a toast) carries it as text, which is announced, and as `aria-label`. A value is in `aria-valuetext`, but Chrome says
that only for a slider and a progress bar: the value of a text field, a date field and a combobox is the element's text, and that of any
other role stands in its name, after a space ("Stay 24 to 27 December"). The live scenarios check at every `expect` that every mirror
element's box is its node's rect over the canvas (±1 CSS px), and `tests/live/names.mjs` asks Chrome itself, by `computedName`, whether
everything that can be pressed or focused has a name that holds all of its words.
A dialog whose parent is a button (the part `Modal`) stands beside the page and not inside the button's element: a button is named by the
words inside it, and it would be read with every word of its open dialog.
All roles are the SDK's `sdk_role_*`: 0 to 9 as before, 10 to 25 in the order of `js/main.js` (status, alert, dialog, tablist, tab, tabpanel, menu,
menuitem, navigation, heading, link, radio, switch, slider, progressbar, tooltip) 26 `date_time`, 27 `grid`, 28 `row`, 29 `cell`, 30 `columnheader`, 31 `combobox`, 32 `listbox`, 33 `option`, 34 `tree`, 35 `treeitem`. Flags: disabled, checked, mixed, expanded, selected, focused, focusable,
read-only, required, invalid, busy, hidden, removed, polite and assertive live region, `current` (`sdk_a11y_current`, aria-current: the
selected NavItem or step) and `multiline` (`sdk_a11y_multiline`, aria-multiline: a TextField of the `longText` variant; Android
`setMultiLine`), `active` (`sdk_a11y_active`: the active descendant of its focused ancestor, aria-activedescendant), `positioned` (five
position words follow, see above) and `protected` (`sdk_a11y_protected`: an obscured TextField; the value is empty; the mirror sets
`aria-roledescription="protected text"`, Android `setPassword`, Linux the AT-SPI role `password text`). `drawn_order` (`sdk_a11y_drawn_order`) is the core's own: the `order` words of the node's children already follow their drawn positions, so the hosts ignore it. `shortened` (`sdk_a11y_shortened`) is set by the core when a node's name, value, description or row text did not fit the frame's text store or one accessibility update, dropped or cut; the Linux host marks such a node as clipped and refuses `InsertText` and `DeleteText` on it, the web mirror does not make such a textbox editable (its text would be written back as the whole value) and hands its focus to the canvas, where the hidden textarea edits the whole value, Android ignores it. A read-only TextField carries
`read-only` (`aria-readonly`, the AT-SPI `read-only` state without `editable`, Android not editable). A row entry's parent is its row (a cell) or the node that drew it (a row).
The mirror maps the positions to ARIA: a `row`, `cell` or `columnheader` gets `aria-rowindex` and `aria-colindex` as given and its grid
`aria-colcount` and, from the entry of a row, `aria-rowcount` (so a windowed grid announces its full size), any other row entry (an `option`, a `treeitem`)
`aria-posinset` and `aria-setsize`, and every one `aria-level` when given; the nearest focusable ancestor of an `active` entry points at it
with `aria-activedescendant`, which is removed when that entry stops being active. Android maps the same words to `CollectionInfo`
(rows and columns on the nearest grid, list, listbox or tree) and `CollectionItemInfo` (0-based row and column, column headers as headings),
gives `expanded` nodes the expand or collapse action and sends a focus event for a new active entry. Linux serves them as AT-SPI object
attributes (`rowindex`, `rowcount`, `colindex`, `colcount` on table parts, `posinset` and `setsize` on other row entries, `level`) and an
`active` entry with the AT-SPI `active` state.

An element sits inside its parent's element, so the innermost one answers an event and stops it there: one click, one record (#959). A
click or focus on a mirror element (what a screen reader's "activate" sends) becomes the `a11y_action` record (kind 19: node, action,
argument; the actions are `records_a11y_*`, [docs/records.md](records.md#accessibility-actions)), so the core handles it as it handles a pointer
or key. The mirror also sends: `increment`/`decrement` for the arrow keys on a slider, `dismiss` for Escape on any node, `scroll_forward`/
`scroll_backward` for Page Down/Page Up on an element that cannot have the focus, on a grid that counts its rows and on a log (#1677; any other
control gets the key itself), `long_press` for a context click; the argument of these is 0 (one step, one page). Every other key
pressed on a mirror element goes to the core as from the canvas (#1630), but not the menu keys, which come as a context click, and in a text
box only Tab, Page Up and Page Down: the rest is the browser's, and `set_value` follows. After a key or a click on the mirror the browser's focus goes to the element
that the core's focus went to, without a `focus` action; when its element is gone, to the canvas. After a focus that assistive technology set
it stays there until the next key or click. While a `dialog` or `menuitem` (role 17, present while its menu is open) is in the mirror and
the browser has `CloseWatcher`, one watcher sends `dismiss` to the most recently opened one on a close request (such as Back on a phone)
without adding a history entry; with the focus in the app (canvas, textarea or mirror) Escape's `keydown` is prevented, elsewhere (such as
`body`) the watcher gets it, so one press closes one overlay either way.

**`set_value`** (3): `argument` is the length in UTF-8 bytes of the new value, and the very next record is a `text` record, phase `commit`,
whose text is exactly those bytes (cursor start and end at its end). The core moves the focus to `node`, replaces the node's whole value
with that text and leaves the caret at its end, as if the user had selected all and typed it. With length 0 the core clears the value at
once. When the node refuses (disabled, under an open modal, gone), the text record right after it is dropped, so that it never lands in
another field. A `set_value` without its text only moves the focus and selects the value. The mirror's text boxes are
`contenteditable="plaintext-only"`: what a screen reader types or pastes there goes to the core as `set_value` with the box's whole text
(`RecordBatch.setValue` writes the pair). Native drivers use the same pair for their platforms' set-value actions (Android
`ACTION_SET_TEXT`, AT-SPI `EditableText.SetTextContents`).

What is stubbed: the real core records only `(node, role, name)` per `sdk_a11y` call, with no state flags, rect, parent or value. Until #45 adds them
the stub core builds a four-node update (group, button, textbox, polite status) and answers the activate action with a counted status; the Chrome tests
read Chrome's accessibility tree (`Accessibility.getFullAXTree`) for the roles and names and the live-region text after the click. NVDA and VoiceOver
(the ticket's last box) cannot be run here: they need a person with those readers.

## Package loader (#115)

`js/render_host.js` holds the render worker's loader for component packages (J18, [spike](spikes/packages.md): window linkage). With `?packages=<manifest URL>` the
render worker reads the manifest, creates the shared `WebAssembly.Memory` and `Table` at the manifest's layout (`memoryPages`, `tableSlots`; the core
imports both) and instantiates the core against them. Manifest: `catalogs` (catalog id to `{ package, slot, hash }`), `packages` (package name to an
immutable content-hashed URL, `name.<12 hex of sha256>.wasm`, served `immutable`), optional `sha256` (full digest per package, checked before
compiling: `integrity`).

The first picture with something on it waits for the packages asked for before it, so that nothing moves when they come (#1664); an empty page drawn
before the first message does not count. The wait begins when that picture could be drawn. It ends when the last of them is registered or has
failed, and after 200 ms (`longestHold`) at the latest. Until then the accessibility tree, `{ type: 'drawn' }` and the records of the agent and the
person wait too. No later picture waits, nor does a page without packages; regular expressions, fonts and picture files hold nothing. Both waits
share one mark, `waits`: packages are asked for only in a frame, no frame runs while the fonts come, and fonts are asked for once, at the start. So
a package cannot end the wait for the fonts.

An agent that first says something ("One moment") and names a package later gets no wait: the picture moves when the package comes (#1847). A host that
knows which packages its agent names makes that shorter: as its page opens it fetches their files itself, by the addresses in the manifest's `packages`,
and the loader finds them in the browser's cache. The picture then still moves, but some 10 to 30 ms later instead of after the whole way over the
network. The loader's own `prefetch` is not for hosts: no option of `startJui()` reaches it.

When the core names a catalog (a `createSurface`, or an `@catalogId` in a component) it issues the `host_catalog(id, length)` command (op 10). The
loader fetches and compiles the package (`prefetch` can start every catalog of a surface at once), instantiates it against the core's exports and the
shared memory and table, and calls the core's exported `jui_web_package_register(slot, descriptor)`. The core does the checks that need its tables
and answers a status: 0 ok, 1 slot, 2 ABI hash, 3 catalog hash, 4 package descriptor outside the window, 5 a component or function without its code (whether an index lies in the package's part of the table is not checked).
The worker posts `{ type: 'package', catalog, loaded, reason, milliseconds }` for each outcome and wakes the frame loop. Any failure
(`unknown-catalog`, `fetch`, `compile`, `integrity`, `instantiate`, or the register status) leaves the slot unregistered, so the core draws
placeholders for those nodes and the surface stays usable; nothing throws into the frame loop. Each failure is also one line in the console.
Loads are memoised per catalog. Without `packages` the loader still works for one file, `regex`, the regular expressions of the core
([packages.md](packages.md#the-regular-expressions-as-a-late-file)): it takes it from the release whose manifest `layout` names.

Contract for the core lane: export `jui_web_package_register(slot, descriptor) -> status` (the spike's `core_register`), issue `host_catalog` per
catalog id of a surface, and keep drawing placeholders for slots that are not registered. The render host loads packages only into a core that imports its memory (`window_module` in [packages.md](packages.md)), which the page's
core does; a core with its own memory (the stub) runs without them. The package tests drive the spike's toy core; `web_test.mjs` checks that
the demo page's real core runs on the release layout's memory and table and commits its fonts.

Tests (`platform/web/tests/packages_test.mjs`, run by `run.sh` when `CLANG` names a wasm32-capable clang with lld beside it; CI uses the pinned
LLVM): `tests/packages/build.sh` builds the spike's toy core, its basic and chart packages and four deliberately wrong chart builds (another SDK
header, another component list, linked into the basic window, not wasm); a worker runs the loader and the toy core's frames. Checked: both packages
register and the frame digest equals the spike's `2095197044`, placeholders until loaded and none after; wrong ABI, wrong catalog hash and a build
outside its window are refused with `abi`, `catalog`, `bounds`; a 404, a non-wasm body and a tampered digest give `fetch`, `compile`, `integrity`;
in every failure the other package registers and a frame still draws (placeholders remain); an unknown catalog id is reported. Load time in headless
Chrome (SwiftShader, localhost, from the fetch to the register status): first run 1.4 to 2.8 ms per catalog, cached run (HTTP cache, immutable URL)
0.6 ms; both catalogs of a surface in about 3 to 8 ms of a whole trial including the core. The spike measured 0.4 to 1.2 ms for the same steps without
a worker round trip.

## Replay ring upload (#26)

A page records its session only when the host gives the option `replay`: the URL that takes the ring, or `'none'` to record and send
nothing. No URL is derived from `actions`.

**What a recording holds of the person.** Everything typed into an ordinary field, letter by letter, and everything the page showed. So treat a
recording as you treat the data of the page. Of a password (a TextField with `"variant": "obscured"`):

- What is typed, pasted or composed there is not recorded, only how many letters it had. This holds also when the page crashes meanwhile,
  and while the field shows its letters for a moment (a button "show password").
- The value in the stored state of the page is a stand-in of the same length, also when the agent sent it (#1072). The page itself goes on with
  the real value, and sends it, also after a lost graphics device.
- A field that becomes obscured only later empties the recording, which then begins anew.
- **Still held:** what a person types into a field that is never obscured, and copies of a password elsewhere: a message or a function's
  answer that quotes it ([scenarios.md](scenarios.md#a-password-in-the-log)).

**There are two core files**, built from the same sources (`core/BUCK`, `catalogs/core/BUCK`):

| | without `replay` | with `replay` |
|---|---|---|
| file | `jui.wasm` (`//catalogs/core:wasm`) | `jui.recording.wasm` (`//catalogs/core:recording`), about 3 KB larger with gzip |
| records | nothing | the replay ring and its snapshots (`jui_core_replay`, [scenarios.md](scenarios.md#replay-logs)), from the first record on |
| `uploadReplay()` | `{uploaded: false, reason: 'off'}` | sends the ring, or gives it |

- **What `replay` costs:** about 3 KB more to download and 64 KiB more memory on every page that sets it, so set it only where somebody
  reads the recordings.
- A host that never sets `replay` ships `jui.wasm` alone, as before.
- A host that sets it, also to `'none'`, ships `jui.recording.wasm` too. The option `recordingCore` names another place or name for it, as
  `core` does for `jui.wasm`; both are taken from the page's address. When the file is not there, the page does not start, and the host is
  told its name. It never goes on without a ring.

`jui.uploadReplay()` (and, with `keepalive`, the page's `pagehide`) asks the render side to read the ring and POST it, as
`jui_replay_export` writes it, to that URL. `jui.uploadReplay(false, '')` sends nothing and gives the bytes as `ring` (the demo site's
"Save session"). The demo agent keeps what `POST /<screen>/replay` brings with the session's messages. The answer is
`{type: 'replay', uploaded, reason, bytes}`. `reason` is `ok`, `http <status>` or `fetch` after a request, `kept` with the bytes in `ring`,
`url` when there is no URL to send to, `off` when the page records nothing. The driver reads the ring through two core exports,
`jui_web_replay_size()` and `jui_web_replay_export(offset)` (copies the next slice of the export into the inbox and returns its length);
only the recording core has them. A `keepalive` POST is limited to 64 KiB by browsers, so a full ring at `pagehide` may not leave;
`uploadReplay()` while the page lives always can. The code that sends stands in `js/replay.js`. Only a page with `replay` loads it, at its start,
as a page that is left can load nothing. When the file does not come, the page works, the host gets one `error` message, and
`uploadReplay()` asks for it anew: `reason` is `fetch` when it fails again.

CI: the live passes on WebGPU play the recording core. After each scenario (`tests/scenario_live.mjs`) the page uploads its ring to the test
server, and the ring must be whole, carry the same build and font digests as the native runner's log of the same scenario (so the native
replay can take it), end on the frame the page shows, and, when nothing was dropped, hold every frame digest the native checks reached. The
passes on WebGL2 and in WebKit, the page tests and the work count play `jui.wasm`; the nightly plays every scenario with it on WebGPU too.
A pass fails when the page turns out to have the other core, and names its file in its last lines. The gallery is played on both.

## How long a person waits

With the option `felt: true` the host hears once about each press that the agent has answered with [`juiAnswered`](records.md#jui-extensions):

`{ type: 'felt', input, down, up, reacted, taken, given, drawn }`

- `input`: the number of the press, the part of the action's `org_simplesoftware_jui_press` behind the minus.
- `down`, `up`: when the finger or the mouse button came down, and when the record came that made the action: the lift, for a long press the one that says the
  finger is still there. A key and an act of a screen reader have one time for both, but for a key that acts when it is let go.
- `reacted`: the first picture drawn after `down`, such as the ring of a Button. On a page where something moves by itself it can be that movement.
- `taken`: the frame that read the record of `up`. Long after `up`: the record, or the frame, came late.
- `given`: when the core's action went out to the protocol worker. What passes from then until the host hears of the action lies in that worker or in the
  messages to it and from it. So a delay that the host cannot explain has a place.
- `drawn`: the first picture that holds the whole answer. An answer that changes nothing has one too.

All times are in milliseconds on the clock of the other messages (`at`), the page's `performance.timeOrigin + performance.now()`. "Drawn" is when the
picture was given to the graphics device; the glass shows it one or two refreshes later, which no page can see. Pictures and letters whose files come later are not waited for.

- The page sends nothing: what becomes of the times is the host's business. They hold no name, no text and no place.
- An answer to a later press ends the wait for the ones before it, and at most eight wait at a time. A press that is never answered is never told.
- The code stands in `js/felt.js`, which only a page with the option loads, when it has started. A press before it has come is not told. When it does
  not come the page works the same, and no error is told. Its first error ends the measuring for this page with one line in the console: the action goes
  out, the frame goes on, and no more times are told. It asks for no frame: digests and the number of frames are those of a page without it.

`tests/felt_test.mjs` presses by mouse and by key with an answer 300 ms late, in a worker and on the page, and plants an error in each part of the file.
