import assert from 'node:assert/strict';
import { until } from './browser.mjs';
import { readFileSync } from 'node:fs';
import { keyCode, openLink } from '../js/main.js';
import { a11yKind, kind, RecordBatch, recordLength, textPhase, wholePrefix } from '../js/main.js';
import { actionForKey, again, decodeUpdate, flag, setAway } from '../js/main.js';
import { glNotices, withoutWorkerPreloads } from './browser.mjs';
import { fontGapFailures } from './font_gap.mjs';
import { coreFault, coreOf } from './live/core_file.mjs';
import { ownTimers, time, turn } from './own_timers.mjs';

const batch = new RecordBatch(1024);
batch.pointer(5, 1, 2, -3, 4, 0, 0, 1, 8);
batch.key(6, 1, 97, 2, 0);
batch.text(7, textPhase.commit, 1, 1, 'hé');
batch.viewport(8, 640, 400, 200);
batch.frame(9, 10, 11);
batch.hello(3);
const bytes = batch.take();
const view = new DataView(bytes.buffer);

assert.equal(bytes.length, 56 + 40 + 56 + 40 + 40 + 32);
assert.equal(view.getUint16(4, true), kind.pointer);
assert.equal(view.getBigUint64(16, true), 5n);
assert.equal(view.getInt32(32, true), -3);
assert.equal(view.getUint32(56 + 28, true), 97);
const text = 96;
assert.equal(recordLength(bytes, text), 56);
assert.equal(view.getUint32(text + 40, true), 48);
assert.equal(view.getUint32(text + 44, true), 3);
assert.equal(new TextDecoder().decode(bytes.subarray(text + 48, text + 51)), 'hé');
assert.equal(view.getUint32(152 + 24, true), 640);

assert.equal(wholePrefix(bytes, bytes.length), bytes.length);
assert.equal(wholePrefix(bytes, bytes.length - 1), bytes.length - 32);
assert.equal(wholePrefix(bytes, 15), 0);
assert.equal(wholePrefix(bytes, 56), 56);
assert.equal(wholePrefix(bytes, 55), 0);

assert.equal(keyCode('a'), 97);
assert.equal(keyCode('é'), 233);
assert.equal(keyCode('Enter'), 0x110000);
assert.equal(keyCode('Dead'), 0);
assert.equal(keyCode('ArrowLeft'), 0x110000 + 5);
const nativeKeys = readFileSync(new URL('../../native/keys/keys.h', import.meta.url), 'utf8');
const nativeNames = [...nativeKeys.matchAll(/^ {4}platform_key_(\w+),$/gm)].map((match) => match[1]);
const camel = (name) => name.replace(/(^|_)(\w)/g, (_, gap, letter) => letter.toUpperCase());
const webNames = { Left: 'ArrowLeft', Right: 'ArrowRight', Up: 'ArrowUp', Down: 'ArrowDown', F1: 'F1' };
nativeNames.forEach((name, index) => assert.equal(keyCode(webNames[camel(name)] ?? camel(name)), 0x110000 + index, name));
assert.equal(nativeNames.length, 21);
assert.equal(keyCode('F12'), 0x110000 + 31);

const small = new RecordBatch(60);
assert.equal(small.pointer(0, 1, 0, 0, 0, 0, 0, 0, 0), true);
assert.equal(small.pointer(0, 1, 0, 0, 0, 0, 0, 0, 0), false);
assert.equal(small.length, 56);
console.log('ok   records, keys and whole-record prefix');

const preferences = new RecordBatch(64);
assert.equal(preferences.preferences(12, 1, 1, 1, 200, 1), true);
const prefBytes = preferences.take();
const prefView = new DataView(prefBytes.buffer);
assert.equal(prefBytes.length, 48);
assert.equal(prefView.getUint16(4, true), kind.preferences);
assert.deepEqual([24, 28, 32, 36, 40].map((at) => prefView.getUint32(at, true)), [1, 1, 1, 200, 1]);

function encodeNodes(nodes) {
  const text = new TextEncoder();
  const parts = nodes.map((node) => {
    const name = text.encode(node.name);
    const value = text.encode(node.value || '');
    const description = text.encode(node.description || '');
    const position = node.position || [];
    const start = (12 + position.length) * 4;
    const bytes = new Uint8Array(start + Math.ceil((name.length + value.length + description.length) / 4) * 4);
    const view = new DataView(bytes.buffer);
    [node.id, node.parent, node.order, node.role, node.flags, ...node.rect, name.length, value.length, description.length, ...position].forEach((word, index) => view.setInt32(index * 4, word, true));
    bytes.set(name, start);
    bytes.set(value, start + name.length);
    bytes.set(description, start + name.length + value.length);
    return bytes;
  });
  const out = new Uint8Array(4 + parts.reduce((sum, part) => sum + part.length, 0));
  new DataView(out.buffer).setUint32(0, nodes.length, true);
  parts.reduce((at, part) => { out.set(part, at); return at + part.length; }, 4);
  return out;
}

const decoded = decodeUpdate(encodeNodes([
  { id: 1, parent: 0, order: 0, role: 3, flags: 0, rect: [0, 0, 100, 50], name: 'Demo' },
  { id: 2, parent: 1, order: 1, role: 6, flags: flag.focusable | flag.required, rect: [5, -6, 7, 8], name: 'Mail', value: 'a@b.c', description: 'For the receipt' },
  { id: 3, parent: 1, order: 2, role: 2, flags: 0, rect: [0, 0, 1, 1], name: 'Pay' },
]));
assert.equal(decoded.length, 3);
assert.deepEqual([decoded[1].description, decoded[2].id, decoded[2].name, decoded[2].description], ['For the receipt', 3, 'Pay', '']);
assert.deepEqual([decoded[0].id, decoded[0].role, decoded[0].name, decoded[0].value], [1, 3, 'Demo', '']);
assert.deepEqual([decoded[1].parent, decoded[1].flags, decoded[1].rect, decoded[1].name, decoded[1].value], [1, flag.focusable | flag.required, [5, -6, 7, 8], 'Mail', 'a@b.c']);
assert.equal(flag.current, 262144);
console.log('ok   accessibility update decoding');

const rows = decodeUpdate(encodeNodes([
  { id: 7, parent: 1, order: 3, role: 28, flags: flag.positioned | flag.active, rect: [0, 20, 100, 20], name: 'Latte', position: [5, 100, 0, 3, 0] },
  { id: 8, parent: 7, order: 4, role: 35, flags: flag.positioned, rect: [0, 20, 50, 20], name: 'Beans', position: [2, 9, 0, 0, 2] },
  { id: 9, parent: 1, order: 5, role: 2, flags: 0, rect: [0, 0, 1, 1], name: 'Pay' },
]));
assert.deepEqual(rows.map(({ id, name, position }) => [id, name, position]), [[7, 'Latte', [5, 100, 0, 3, 0]], [8, 'Beans', [2, 9, 0, 0, 2]], [9, 'Pay', []]]);
assert.deepEqual([flag.active, flag.positioned], [1048576, 2097152]);
console.log('ok   row entries: five position words before the texts');

const valued = new RecordBatch(256);
assert.ok(valued.setValue(12, 7, 'Жо'));
const valueBytes = valued.take();
const valueView = new DataView(valueBytes.buffer);
const actionLength = recordLength(valueBytes, 0);
assert.equal(valueView.getUint16(4, true), kind.a11y_action);
assert.deepEqual([valueView.getUint32(24, true), valueView.getUint32(28, true), valueView.getUint32(32, true)], [7, a11yKind.set_value, 4]);
assert.equal(valueView.getUint16(actionLength + 4, true), kind.text);
assert.equal(new TextDecoder().decode(valueBytes.subarray(valueBytes.length - 8, valueBytes.length - 4)), 'Жо');
console.log('ok   set_value: the a11y action carries the byte length, the text commit follows');

assert.equal(actionForKey(23, 'ArrowUp'), a11yKind.increment);
assert.equal(actionForKey(23, 'ArrowLeft'), a11yKind.decrement);
assert.equal(actionForKey(23, 'ArrowUp', flag.focusable), a11yKind.increment);
assert.equal(actionForKey(23, 'ArrowLeft', flag.focusable), a11yKind.decrement);
assert.equal(actionForKey(2, 'ArrowUp'), 0);
assert.equal(actionForKey(12, 'Escape'), a11yKind.dismiss);
assert.equal(actionForKey(12, 'Escape', flag.focusable), a11yKind.dismiss);
assert.equal(actionForKey(7, 'PageDown'), a11yKind.scroll_forward);
assert.equal(actionForKey(7, 'PageUp'), a11yKind.scroll_backward);
assert.equal(actionForKey(1, 'PageDown'), a11yKind.scroll_forward);
assert.equal(actionForKey(8, 'PageUp'), a11yKind.scroll_backward);
assert.equal(actionForKey(27, 'PageDown', flag.focusable), 0);
assert.equal(actionForKey(27, 'PageUp', flag.focusable), 0);
assert.equal(actionForKey(2, 'PageDown', flag.focusable), 0);
assert.equal(actionForKey(2, 'PageUp', flag.focusable | flag.disabled), 0);
console.log('ok   mirror keys to accessibility actions');

const tolerated = [
  'error: GL_INVALID_OPERATION: invalid mailbox name.',
  'error: GL_INVALID_OPERATION: texture is not a shared image',
  'error: GL_INVALID_OPERATION: glCopySubTextureCHROMIUM: The destination level of the destination texture must be defined.',
  'error: GL_INVALID_OPERATION: texture is not a shared image',
];
tolerated.forEach((line) => assert.ok(glNotices.test(line), line));
assert.equal(glNotices.test('error: GL_INVALID_OPERATION: glDrawArrays: Attempt to access out of range vertices.'), false);
assert.equal(glNotices.test('error: [Invalid Texture] WebGPU validation failed'), false);
console.log('ok   WebGL2 console notices tolerate only Chrome\'s shared-image lines');

const mono = { chunks: ['mono-latin'] };
const chunk = (name) => `${name}-0123456789ab.ttf`;
const shipped = ['sans-latin', 'sans-greek', 'mono-latin'].map(chunk);
const served = (...names) => ({ families: { sans: names.map((name, index) => index) }, files: names.map(chunk) });
assert.deepEqual(fontGapFailures(shipped, served('sans-latin', 'sans-greek'), mono), []);
assert.deepEqual(fontGapFailures(shipped, served('sans-latin'), mono), ['the web page loads no sans-greek, and font_gap.mjs does not name it']);
assert.deepEqual(fontGapFailures(shipped, { ...served('sans-latin', 'sans-greek'), families: { sans: [0] } }, mono), ['the web page loads no sans-greek, and font_gap.mjs does not name it']);
assert.deepEqual(fontGapFailures(shipped, served('sans-latin', 'sans-greek', 'mono-latin'), mono), ['the web page loads mono-latin now: remove it from font_gap.mjs']);
assert.deepEqual(fontGapFailures(shipped.slice(0, 2), served('sans-latin', 'sans-greek'), mono), ['font_gap.mjs names mono-latin, which is not shipped']);
console.log('ok   only the named font gap is excused, and a stale one fails');

// A file of the start: tried again after a pause, not while the page is hidden or offline, and not when the error ends it.
{
  const timers = ownTimers();
  timers.install();
  const begin = (name, attempt) => {
    const it = {};
    again(name, attempt).then((got) => { it.end = got; }, (error) => { it.end = error.message; });
    return it;
  };
  // Goes from timer to timer until the end is there, or no timer is left.
  const through = async (it) => {
    for (await turn(); it.end === undefined && timers.next();) await turn();
    return it.end;
  };
  const outcome = (name, attempt) => through(begin(name, attempt));
  let asked = 0;
  assert.equal(await outcome('one', async () => { if (++asked < 3) throw Error('no'); return 'come'; }), 'come');
  assert.equal(asked, 3);
  assert.equal(await outcome('two', async () => { asked += 1; throw Object.assign(Error(404), { reason: 'fetch' }); }), 'two: 404');
  assert.equal(asked, 4);
  assert.equal(await outcome('three', async () => { asked += 1; throw Error(503); }), 'three: 503');
  assert.equal(asked, 9);
  assert.equal(await outcome('four', () => new Promise(() => {})), 'four: no answer');
  assert.equal(await outcome('late', (tried) => (tried ? new Promise(() => {}) : new Promise((done) => { timers.after(15000, () => done('late')); }))), 'late');
  setAway(true);
  const five = begin('five', async () => { if (++asked === 10) throw Error('no'); return 'come'; });
  assert.equal(await through(five), undefined);
  assert.equal(asked, 10);
  setAway(false);
  assert.equal(await through(five), 'come');
  timers.restore();
  console.log('ok   a file of the start is tried again, and rests while the page is hidden or offline');
}

// A message the core writes during a frame leaves in that frame, without further input.
globalThis.self = { document: {} }; // the host is a worker's module too: it listens for messages only where there is no document
const { sourcesOf, splitOpenUrls, uploadReplay, wake } = await import('../js/render_host.js');
const silent = () => sourcesOf({ recordsReader: { drain: () => 0 }, inputReader: { drain: () => 0 }, capacity: 64 });
let written = 0;
const sent = [];
const memory = new WebAssembly.Memory({ initial: 1 });
new Uint8Array(memory.buffer, 64, 2).set([7, 9]);
const nothing = () => {};
wake({
  memory,
  scheduled: false, clockShift: 0, framesRun: 0, inboxUsed: 0, capacity: 64, inbox: new Uint8Array(64), recordSources: silent(),
  frameBatch: { frame: nothing, take: () => new Uint8Array(0) },
  exports: {
    jui_web_inbox: () => 128,
    jui_web_frame: () => { written = 2; return 0; },
    jui_web_commands_take: () => 0,
    jui_web_outbox: () => 64,
    jui_web_outbox_take: () => { const length = written; written = 0; return length; },
  },
  actionWriter: (bytes) => sent.push([...bytes]),
  raf: (callback) => callback(),
  recordsReader: { arm: nothing },
  inputReader: { arm: nothing },
});
assert.deepEqual(sent, [[7, 9]]);

// Frames of one page, each a moment after the one before by a clock of the test's own: what the browser gives with a frame, as milliseconds from the clock at that moment.
const stamped = [];
const clocked = [];
const walls = [];
const stampPage = {
  memory,
  scheduled: false, clockShift: 500, framesRun: 0, framedAt: 0, inboxUsed: 0, capacity: 64, inbox: new Uint8Array(64), recordSources: silent(),
  frameBatch: { frame: (at, wall) => { stamped.push((at - 500) / 1000); walls.push(wall - time.origin); }, take: () => new Uint8Array(0) },
  exports: { jui_web_inbox: () => 128, jui_web_frame: () => 0, jui_web_commands_take: () => 0, jui_web_outbox_take: () => 0 },
  recordsReader: { arm: nothing },
  inputReader: { arm: nothing },
};
const none = Infinity; // a frame taken without the browser's
const stampTimers = ownTimers();
stampTimers.install();
for (const off of [-5, none, -4, 4000, -300, -2]) {
  time.now += off === -300 ? 400 : 4; // a time that is old, yet after the last frame
  stampPage.raf = (callback) => { clocked.push(time.now); callback(off === none ? 0 : clocked.at(-1) + off); };
  wake(stampPage);
}
stampTimers.restore();
const byClock = (at) => Math.abs(stamped[at] - clocked[at]) < 0.01;
assert.ok(Math.abs(stamped[0] - clocked[0] + 5) < 0.01, 'a frame goes by the time the browser gives it');
assert.ok(byClock(1), 'a frame without a time goes by the clock');
assert.ok(byClock(2), 'a time from before the last frame gives way to the clock (the picture would be the last one again)');
assert.ok(byClock(3) && byClock(4), 'a time far off gives way to the clock');
assert.ok(Math.abs(stamped[5] - clocked[5] + 2) < 0.01, 'the next good time is taken again');
assert.ok(walls.every((wall, at) => Math.abs(wall - stamped[at]) < 1), 'the wall time of a frame and its clock are of one moment');

const { run: debugRun } = await import('../js/debug.js');

// What the debug page puts around a frame hands on what the frame came with: the browser's stamp, or the message of a frame taken without it.
const wrapped = async (wrap, given) => {
  const got = [];
  const state = { framesRun: 0, drawnCount: 0, scheduled: true, exports: {}, frameBatch: { frame: nothing }, raf: (callback) => callback(given) };
  await wrap(state);
  state.raf((stamp) => got.push(stamp));
  if (state.still) await debugRun(state, { command: 'still', on: false });
  return got;
};
const message = { type: 'raf' };
const holdStill = (state) => {
  const held = debugRun(state, { command: 'still', on: true });
  state.raf(nothing);
  return held;
};
for (const given of [12.5, message]) {
  assert.deepEqual(await wrapped((state) => debugRun(state, { command: 'trace' }), given), [given], 'a traced frame');
  assert.deepEqual(await wrapped(holdStill, given), [given], 'a frame that was held');
}
const { now: realNow } = performance;
const pinned = (state) => debugRun(state, { command: 'clock', at: 7, origin: 0 });
assert.deepEqual([await wrapped(pinned, 12.5), await wrapped(pinned, message)], [[0], [message]], 'a pinned clock takes the stamp away and leaves the message');
performance.now = realNow;

// The agent's text and a key that reach one frame: the agent's is read first, and the answer to the page says that the key was read.
const readerOf = (bytes) => ({ arm: nothing, drain: (into) => { const length = bytes.length; into.set(bytes); bytes = new Uint8Array(0); return length; } });
const [agent, person] = [new RecordBatch(4096), new RecordBatch(4096)];
const dataWrite = 9; // records_kind_data_write (records/records.h); the page's own layout has only what the page sends
agent.begin(dataWrite, 64);
agent.begin(kind.commit, 24);
for (const letter of 'xy') person.text(1, textPhase.commit, 1, 1, letter);
const posted = [];
let read = [];
const host = { memory, scheduled: false, clockShift: 0, framesRun: 0, inboxUsed: 0, capacity: 8192, inbox: new Uint8Array(8192), area: new Uint32Array([1, 2, 3, 4]), seenSeq: 0,
  frameBatch: { frame: nothing, take: () => new Uint8Array(0) }, recordsReader: readerOf(agent.take()), inputReader: readerOf(person.take()), post: (message) => posted.push(message),
  exports: { jui_web_inbox: () => 1024, jui_web_commands_take: () => 0, jui_web_outbox_take: () => 0, jui_web_frame: () => 0,
    jui_web_accept: (length) => {
      const bytes = new Uint8Array(memory.buffer, 1024, length).slice();
      for (let at = 0; at < length; at += recordLength(bytes, at)) read.push(new DataView(bytes.buffer).getUint32(at + 4, true));
      return read.length;
    } },
  raf: (callback) => callback() };
wake(Object.assign(host, { recordSources: sourcesOf(host) }));
assert.deepEqual(read, [dataWrite, kind.commit, kind.text, kind.text]);
assert.deepEqual(posted.map(({ type, seen }) => [type, seen]), [['ime', 2]]);
console.log('ok   what the agent and the person send in one frame is read the agent\'s first, and answered once');

// The fonts of the hidden textarea (js/faces.js): nothing at the start, when the page asks whole fonts from the core's memory, each buffer given
// away and not copied, and a chunk that comes later by itself. Strong chunks and icons are not among them.
{
  const { handFonts, sendFaces } = await import('../js/render_host.js');
  const { readdirSync, readFileSync } = await import('node:fs');
  const chunks = new URL('../../../tools/fonts/chunks/', import.meta.url);
  const chunk = (part) => new Uint8Array(readFileSync(new URL(readdirSync(chunks).find((name) => name.includes(part)), chunks)));
  const core = new WebAssembly.Memory({ initial: 8 });
  const told = [];
  let used = 1024;
  const state = { memory: core, scheduled: true, post: (message, moved) => told.push([message, moved]),
    exports: { jui_web_font_reserve: (file, length) => { const at = used; used += length + 7 & ~7; return at; }, jui_web_font_commit: () => 0 } };
  const ready = (file, part) => [file, null, Promise.resolve(chunk(part))];
  const hand = (...fontFiles) => handFonts(state, {}, { fontFiles, fontsLate: new Promise(() => {}) });
  const faces = async (count) => { while (told.length < count) await new Promise(setImmediate); return told.at(-1); };
  await hand(ready(0, 'sans-regular-latin'), ready(3, 'sans-semibold-latin'), ready(12, 'icons-material'), ready(1, 'sans-regular-cyrillic'));
  assert.equal(told.length, 0, 'a page whose fields nobody edits by a finger gets no fonts');
  sendFaces(state);
  const [message, moved] = await faces(1);
  assert.deepEqual([message.type, message.faces.length, moved.every((buffer, index) => buffer === message.faces[index])], ['faces', 2, true]);
  const original = chunk('sans-regular-latin');
  const tablesOf = (buffer, offset = 0) => { const view = new DataView(buffer, offset); return Array.from({ length: view.getUint16(4) }, (_, index) => [0, 8, 12].map((at) => view.getUint32(12 + index * 16 + at))); };
  const [before, after] = [tablesOf(original.buffer, original.byteOffset), tablesOf(message.faces[0])];
  const tags = after.map(([tag]) => tag);
  assert.deepEqual([after.length, tags], [before.length + 3, tags.toSorted((one, other) => one - other)], 'three tables more, in the order of their tags');
  assert.ok(after.every(([, at, length]) => at % 4 === 0 && at + length <= message.faces[0].byteLength));
  for (const [tag, at, length] of before) {
    const [, to, size] = after.find(([other]) => other === tag);
    assert.deepEqual(Buffer.from(message.faces[0], to, size), Buffer.from(original.subarray(at, at + length)));
  }
  await hand(ready(2, 'sans-regular-greek'));
  assert.equal((await faces(2))[0].faces.length, 1, 'a chunk that comes later follows, alone');
  console.log('ok   faces.js: whole fonts for a field that a finger edits, in the worker and only then');
}

// Each page names every module it will load in a modulepreload line (docs/web-driver.md, "Preload lines"): one left out is found only
// when the module that imports it has come, a round of the network later. render_host.js starts the workers, transport.js is theirs.
// The modules that tools/web/minify.sh puts into main.js are no files of their own on a page; nobody else may import one.
const parts = readFileSync(new URL('../../../tools/web/minify.sh', import.meta.url), 'utf8').match(/^parts="(.+)"$/m)[1].split(' ').map((name) => `js/${name}`);
const fromSite = (path) => (path.startsWith('agent/') ? `../../../demo/agent/${path.slice(6, -3)}.mjs` : path.startsWith('js/') ? `../${path}` : `../../../site/${path}`);
const staged = (path) => `../${path}`;
for (const [page, script, place] of [['../../../site/index.html', 'site.js', fromSite], ['../index.html', 'demo.js', staged]]) {
  const found = new Set(['js/render_host.js', 'js/transport.js']);
  const walk = (path) => {
    const source = readFileSync(new URL(place(path), import.meta.url), 'utf8');
    for (const [, name] of source.matchAll(/^(?:import|export) [^']*?from '(\.[^']+)';/gm)) {
      const next = new URL(name.replace(/\.mjs$/, '.js'), `file:///${path}`).pathname.slice(1);
      if (parts.includes(next)) {
        assert.ok(path === 'js/main.js', `${path} imports ${next}, which ships inside js/main.js`);
      } else if (!found.has(next)) {
        found.add(next);
        walk(next);
      }
    }
  };
  walk(script);
  const named = [...readFileSync(new URL(page, import.meta.url), 'utf8').matchAll(/<link rel="modulepreload" href="([^"]+)">/g)].map(([, href]) => href);
  assert.deepEqual(named.sort(), [...found].sort(), `the modulepreload lines of ${page.replaceAll('../', '')}`);
  // Modules only: WebKit loads a preloaded file of the other kind a second time when it is asked for while it is still coming
  // (protocol.wasm, 54 KB compressed, twice in 4 loads of 4).
  assert.doesNotMatch(readFileSync(new URL(page, import.meta.url), 'utf8'), /rel="preload"[^>]*as="fetch"/, `${page.replaceAll('../', '')} preloads no file for a fetch`);
}
console.log('ok   every page names the modules it loads in modulepreload lines');

// A live pass that gets the other core must fail (live/core_file.mjs): the answers are those of render_host.js, uploadReplay().
const [noRing, ringSent, noUrl] = [{ uploaded: false, reason: 'off' }, { uploaded: true, reason: 'ok' }, { uploaded: false, reason: 'url' }];
assert.equal(coreFault('plain', noRing), '');
assert.equal(coreFault('recording', ringSent), '');
assert.match(coreFault('plain', noUrl), /plays jui\.wasm, but the page's core has a replay ring/);
assert.match(coreFault('recording', noRing), /plays jui\.recording\.wasm, but the page's core records nothing/);
assert.equal(coreOf(undefined), 'plain');
assert.throws(() => coreOf('both'), /LIVE_CORE=both/);
const ringless = { exports: {} };
assert.deepEqual(await uploadReplay(ringless, 'http://127.0.0.1:1/ring'), { type: 'replay', uploaded: false, reason: 'off', bytes: 0, ring: null });
assert.equal((await uploadReplay({ exports: { jui_web_replay_size: () => 0 } }, null)).reason, 'url');
console.log('ok   a live pass with the other core fails, and a page that records nothing says so');
// The order in which the records of a frame reach the core. A reader gives at most 4096 bytes at once, like a small shared ring.
const inboxBytes = 1024;
function stageHost() {
  const timers = ownTimers();
  const ring = (waiting = new Uint8Array(0)) => ({
    arm: nothing,
    push: (bytes) => { waiting = Uint8Array.from([...waiting, ...bytes]); },
    drain: (into) => {
      const length = Math.min(waiting.length, into.length, 4096);
      into.set(waiting.subarray(0, length));
      waiting = waiting.slice(length);
      return length;
    },
  });
  const [records, input] = [ring(), ring()];
  let handed = [];
  const stage = { memory, scheduled: false, clockShift: 0, framesRun: 0, inboxUsed: 0, capacity: inboxBytes, seenSeq: 0, area: new Int32Array(4), recordsReader: records, inputReader: input,
    frameBatch: { frame: nothing, take: () => new Uint8Array(0) }, post: nothing, raf: (callback) => callback(),
    exports: { jui_web_inbox: () => 2048, jui_web_commands_take: () => 0, jui_web_outbox_take: () => 0, jui_web_frame: () => 0,
      jui_web_accept: (length) => {
        assert.ok(length <= inboxBytes);
        const [bytes, before] = [new Uint8Array(memory.buffer, 2048, length).slice(), handed.length];
        for (let at = 0; at < length; at += recordLength(bytes, at)) handed.push(new DataView(bytes.buffer).getUint32(at + 4, true));
        return handed.length - before;
      } } };
  stage.recordSources = sourcesOf(stage);
  const inTime = (act) => {
    timers.install();
    try { act(); } finally { timers.restore(); }
    const taken = handed;
    handed = [];
    return taken;
  };
  const frame = () => inTime(() => wake(stage));
  const later = (wait) => inTime(() => timers.run(wait));
  return { frame, later, agent: (bytes) => records.push(bytes), person: (bytes) => input.push(bytes) };
}

const wrote = (count, ended = true, size = 64) => {
  const batch = new RecordBatch(size * count + 64);
  for (let index = 0; index < count; index++) batch.begin(dataWrite, size);
  if (ended) batch.begin(kind.commit, 24);
  return batch.take();
};
const did = (...acts) => {
  const batch = new RecordBatch(1024);
  acts.forEach((act) => (act === kind.pointer ? batch.pointer(1, 1, 0, 5, 5, 0, 0, 1, 0) : batch.text(1, textPhase.commit, 1, 1, 'x')));
  return batch.take();
};
const { pointer: pressed, text: typed, commit: ended } = kind;

const halves = stageHost();
halves.agent(wrote(3, false));
assert.deepEqual(halves.frame(), []);
halves.person(did(pressed, typed));
assert.deepEqual(halves.frame(), [pressed, typed]);
halves.agent(wrote(2));
assert.deepEqual(halves.frame(), [...Array(5).fill(dataWrite), ended]);
halves.agent(Uint8Array.from([...wrote(1), ...wrote(2, false)]));
assert.deepEqual(halves.frame(), [dataWrite, ended]);
halves.agent(wrote(0));
assert.deepEqual(halves.frame(), [dataWrite, dataWrite, ended]);
console.log('ok   a message reaches the core whole, and the person goes on while one is open');

const long = stageHost();
long.agent(wrote(300, false));
assert.deepEqual(long.frame(), []);
long.agent(wrote(300));
assert.deepEqual(long.frame(), [...Array(600).fill(dataWrite), ended]);
long.agent(wrote(3, true, inboxBytes));
assert.deepEqual(long.frame(), [dataWrite, dataWrite, dataWrite, ended]);
console.log('ok   a message larger than the ring and than the inbox of the core arrives whole and in order');

const stopped = stageHost();
stopped.agent(wrote(2, false));
assert.deepEqual(stopped.frame(), []);
assert.deepEqual(stopped.later(249), []);
stopped.agent(wrote(1, false));
assert.deepEqual(stopped.frame(), []);
assert.deepEqual(stopped.later(249), []);
assert.deepEqual(stopped.later(2), [dataWrite, dataWrite, dataWrite]);
assert.deepEqual(stopped.later(1000), []);
console.log('ok   250 ms after its last part a message that does not end is handed over as it is');

const together = stageHost();
const inOneFrame = (...acts) => { together.agent(wrote(2)); together.person(did(...acts)); return together.frame(); };
assert.deepEqual(inOneFrame(pressed, pressed), [pressed, pressed, dataWrite, dataWrite, ended]);
assert.deepEqual(inOneFrame(typed, pressed), [dataWrite, dataWrite, ended, typed, pressed]);
assert.deepEqual(inOneFrame(pressed, typed, pressed), [pressed, dataWrite, dataWrite, ended, typed, pressed]);
console.log('ok   a press means the picture before the agent\'s records of its frame, and never overtakes what was typed before it');

// A wait follows a page that goes on working and gives up on one that stands still, saying what the page did.
const working = (answers) => {
  let asked = 0;
  return { events: [{ method: 'Log.entryAdded', params: { entry: { level: 'error', text: 'boom' } } }], send: async (method, { expression }) => {
    const value = expression === 'ready' ? ++asked > answers.after && 'x' : expression.startsWith('(async') ? 'frames drawn 3' : answers.progress(asked);
    return { result: { result: { value } } };
  } };
};
assert.equal(await until(working({ after: 24, progress: (asked) => asked }), 'ready', 500, 'a late page', 5000), 'x');
await assert.rejects(until(working({ after: Infinity, progress: () => 1 }), 'ready', 100, 'the field'),
  /timeout waiting for the field after \d+ ms: frames drawn 3, last console error: error: boom/);
// What answers without the browser, as a frame that is not there yet, must not keep the browser's own word from coming in.
let heard = false;
setImmediate(() => { heard = 'x'; });
assert.equal(await until({ events: [], send: async () => ({ result: { result: { value: heard } } }) }, 'ready', 100, 'a word of the browser'), 'x');
console.log('ok   a wait follows the page\'s progress, hears the browser meanwhile, and names what the page did when it gives up');

const opened = new RecordBatch(256);
assert.equal(opened.hello(3), true);
assert.equal(opened.spanned('open_url', [], 'https://example.org/open'), true);
const split = splitOpenUrls(opened.take());
assert.deepEqual(split.urls, ['https://example.org/open']);
assert.equal(split.rest.length, 32);
console.log('ok   open_url records leave the outbox for the host before the protocol');

// An outbox that holds no whole record goes to the protocol as it is: nothing is read past its end.
for (const length of [0, 1, 3, 15]) {
  const cut = Uint8Array.from({ length }, (_, at) => at + 1);
  assert.deepEqual(splitOpenUrls(cut), { urls: [], rest: cut });
}
const header = new RecordBatch(256);
assert.equal(header.hello(3), true);
const short = header.take().slice(0, 12);
assert.deepEqual(splitOpenUrls(short), { urls: [], rest: short });
console.log('ok   an outbox shorter than a record is left as it is');

// Bytes behind the last whole record stay with what goes to the protocol, also after a link was taken out.
const tail = new RecordBatch(256);
assert.equal(tail.spanned('open_url', [], 'https://example.org/open'), true);
assert.equal(tail.hello(3), true);
const trailed = Uint8Array.from([...tail.take(), 7, 9]);
const last = trailed.slice(trailed.length - 34);
assert.deepEqual([...splitOpenUrls(trailed).rest], [...last]);

// A browser that refuses to open a link: the frame's other records still leave, and the readers are armed again.
const both = new RecordBatch(256);
assert.equal(both.spanned('open_url', [], 'https://example.org/open'), true);
assert.equal(both.hello(3), true);
const frameOut = both.take().slice();
new Uint8Array(memory.buffer, 1024, frameOut.length).set(frameOut);
const left = [];
let armed = 0;
const warn = console.warn;
console.warn = () => {};
let pending = frameOut.length;
wake({
  memory,
  scheduled: false, clockShift: 0, framesRun: 0, inboxUsed: 0, capacity: 64, inbox: new Uint8Array(64), recordSources: silent(),
  frameBatch: { frame: nothing, take: () => new Uint8Array(0) },
  exports: {
    jui_web_inbox: () => 128,
    jui_web_frame: () => 0,
    jui_web_commands_take: () => 0,
    jui_web_outbox: () => 1024,
    jui_web_outbox_take: () => { const length = pending; pending = 0; return length; },
  },
  post: (message) => { if (message.type === 'open_url') openLink({ open: () => { throw new SyntaxError('no URL'); } }, message.url); },
  actionWriter: (bytes) => left.push(bytes.length),
  raf: (callback) => callback(),
  recordsReader: { arm: () => armed++ },
  inputReader: { arm: () => armed++ },
});
console.warn = warn;
assert.deepEqual(left, [32]);
assert.equal(armed, 2);
console.log('ok   a link the browser refuses to open costs the frame nothing');

const windows = [];
openLink({ open: (...words) => windows.push(words) }, 'https://example.org/open');
assert.deepEqual(windows, [['https://example.org/open', '_blank', 'noopener,noreferrer']]);
console.log('ok   a link opens in a new window that knows nothing of this one');

const preload = (file) => `warning: The resource http://127.0.0.1:1/plain/js/${file} was preloaded using link preload but not used within a few seconds from the window's load event.`;
const others = [preload('main.js'), preload('gl.js'), 'warning: transport.js is deprecated', preload('transport.js').replace('warning', 'error')];
assert.deepEqual(withoutWorkerPreloads([preload('render_host.js'), ...others, preload('transport.js')], true), others);
assert.deepEqual(withoutWorkerPreloads([preload('render_host.js')], false), [preload('render_host.js')]);
console.log('ok   only WebKit\'s unused preload of the two worker modules is left out of its console');

// The transport of a page without a protocol (record_stream.js): however the network cuts the records, they go on whole and in their order, in pieces of
// at most 32 KiB, and one that the full channel refuses is offered again. An action goes to the page as its record.
{
  const { openTransport } = await import('../js/record_stream.js');
  const streamTurns = 22; // 20 for the smallest pieces
  const source = new RecordBatch(131072);
  for (let index = 0; index < 900; index++) source.text(index, textPhase.commit, 1, 1, 'q'.repeat(index % 70));
  const all = source.take().slice();
  for (const cut of [1, 13, 4096, all.length]) {
    const [pieces, told] = [[], []];
    let refused = 0;
    globalThis.fetch = async () => new Response(new ReadableStream({ start(out) {
      for (let at = 0; at < all.length; at += cut) out.enqueue(all.slice(at, at + cut));
      out.close();
    } }));
    const send = (bytes) => { if (refused++ % 50 === 0) return false; pieces.push(bytes); return true; };
    const timers = ownTimers();
    timers.install();
    const transport = openTransport({ stream: 'records', send, onStatus: (status) => told.push(status) });
    for (let tries = 0; Buffer.concat(pieces).length < all.length && tries < streamTurns; tries++, timers.run(1)) await turn();
    timers.restore();
    assert.equal(Buffer.compare(Buffer.concat(pieces), Buffer.from(all)), 0, `cut at ${cut}`);
    for (const piece of pieces) {
      let end = 0;
      while (end < piece.length) end += recordLength(piece, end);
      assert.ok(end === piece.length && end <= 32768, `whole records at most, cut at ${cut}`);
    }
    transport.sendActions(new Uint8Array([1, 2]));
    assert.deepEqual(told.map(({ type, state, records }) => [type, state, records?.length]), [['state', 'ended', undefined], ['actions', undefined, 2]]);
  }
  console.log('ok   a stream of records goes on whole, however the network cuts it');
}

// One waiting line has one timer (#1449): while the channel is full it is asked once a turn, however many pushes wait.
{
  const { inLine } = await import('../js/main.js');
  const { setTimeout: real } = globalThis;
  const [timers, sent] = [[], []];
  let [open, asked] = [false, 0];
  globalThis.setTimeout = (callback) => timers.push(callback);
  try {
    const push = inLine({ send: (bytes) => { asked++; if (open) sent.push(bytes); return open; } });
    for (let index = 0; index < 10; index++) push(index);
    const again = () => { asked = 0; timers.splice(0).forEach((callback) => callback()); return asked; };
    assert.deepEqual([asked, again(), again()], [1, 1, 1]);
    open = true;
    again();
    push(10);
    assert.deepEqual([sent, timers.length], [[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10], 0]);
  } finally { globalThis.setTimeout = real; }
  console.log('ok   a full channel is asked once a turn, however many pushes wait');
}

// Both waiting loops (main.js input via inLine and record_stream.js records, formerly render_host.js flush) keep one timer chain while a
// shared ring is full, and deliver every queued record in order once the reader drains (#1091).
{
  const { inLine, link, openReader, openWriter } = await import('../js/main.js');
  const { openTransport } = await import('../js/record_stream.js');
  const pieces = Array.from({ length: 10 }, (_, index) => {
    const records = new RecordBatch(64);
    records.hello(index + 1);
    return records.take().slice();
  });
  const wanted = Buffer.concat(pieces);
  const { setTimeout: realTimeout, fetch: realFetch } = globalThis;
  const drainAll = (reader, timers, name) => {
    const chunks = [];
    const scratch = new Uint8Array(64);
    for (let turns = 0; turns < 20; turns++) {
      let read = reader.drain(scratch);
      while (read) { chunks.push(scratch.slice(0, read)); read = reader.drain(scratch); }
      if (!timers.length) break;
      assert.equal(timers.length, 1, `${name}: one timer while draining`);
      timers.splice(0).forEach((callback) => callback());
    }
    assert.equal(timers.length, 0, `${name}: no timer after draining`);
    assert.equal(Buffer.compare(Buffer.concat(chunks), wanted), 0, `${name}: all queued records arrive in order`);
  };
  for (const name of ['main.js input', 'record_stream.js records']) {
    const [writeEnd, readEnd] = link(true, 64);
    const writer = openWriter(writeEnd);
    const reader = openReader(readEnd);
    const timers = [];
    globalThis.setTimeout = (callback) => timers.push(callback);
    try {
      if (name === 'main.js input') {
        const push = inLine(writer);
        for (const piece of pieces) push(piece);
      } else {
        let ended = false;
        globalThis.fetch = async () => new Response(new ReadableStream({ start(out) {
          for (const piece of pieces) out.enqueue(piece);
          out.close();
        } }));
        openTransport({ stream: 'records', send: (bytes) => writer.send(bytes), onStatus: ({ state }) => { if (state === 'ended') ended = true; } });
        for (let waits = 0; !ended && waits < 100; waits++) await turn();
        assert.equal(ended, true, `${name}: stream ended`);
      }
      assert.equal(timers.length, 1, `${name}: one timer after filling ring`);
      for (let tick = 0; tick < 3; tick++) {
        timers.splice(0).forEach((callback) => callback());
        assert.equal(timers.length, 1, `${name}: one timer after tick ${tick + 1} while full`);
      }
      drainAll(reader, timers, name);
    } finally {
      globalThis.setTimeout = realTimeout;
      globalThis.fetch = realFetch;
    }
  }
  console.log('ok   both loops keep one timer chain while a shared ring is full and deliver in order');
}

// js/felt.js on records alone: what a browser's page meets seldom.
{
  const { open } = await import('../js/felt.js');
  const table = readFileSync(new URL('../../../records/records.tsv', import.meta.url), 'utf8');
  assert.match(table, /^kind\taction\t11\t/m, 'the number of the action record that felt.js names');
  const each = (source, see) => {
    const view = new DataView(source.sourceBuffer.buffer);
    for (let end = 0; end < source.used;) {
      const start = end;
      end += view.getUint32(start, true);
      see(view.getUint32(start + 4, true), view.getUint32(start + 8, true), end);
    }
  };
  const timers = ownTimers();
  timers.install();
  const page = () => {
    const told = [];
    let answered = 0;
    const state = { clockShift: 0, exports: { jui_web_answered: () => answered | 0 }, actionWriter: () => {}, post: (message) => told.push(message) };
    open(state, each);
    const { felt } = state;
    const person = (first, ...records) => {
      const own = new RecordBatch(4096);
      records.forEach(([name, ...values]) => own[name](...values));
      const sourceBuffer = own.take();
      const view = new DataView(sourceBuffer.buffer);
      for (let at = 0, sequence = first; at < sourceBuffer.length; at += view.getUint32(at, true)) view.setUint32(at + 8, sequence++, true);
      felt.hear({ sourceBuffer, used: sourceBuffer.length });
    };
    const acts = (input, is = 11) => {
      const bytes = new Uint8Array(80);
      const view = new DataView(bytes.buffer);
      [40, 12, 0, 1, 40, is, 1, input].forEach((value, index) => view.setUint32(index < 4 ? index * 4 : 24 + index * 4, value, true));
      state.actionWriter(bytes);
    };
    const answer = (input) => { answered = input; felt.drawn(); };
    return { told, felt, person, acts, answer };
  };
  const near = (value, wanted) => Math.abs(value - time.origin - wanted) < 0.01;
  const tap = (first, down, up) => [first, ['pointer', down * 1000, 1, 0, 0, 0], ['pointer', up * 1000, 2, 0, 0, 0]];

  const past = page();
  past.person(...tap(4294967295, 10, 20));
  past.felt.drawn();
  past.acts(0);
  past.person(...tap(1, 30, 40));
  past.acts(2);
  past.answer(4294967295);
  assert.equal(past.told.length, 0, 'an answer to the finger that came down is none to the press');
  past.answer(2);
  assert.deepEqual(past.told.map(({ input }) => input), [2], 'the numbers go on past the largest');
  assert.ok(near(past.told[0].down, 30) && near(past.told[0].up, 40));

  const nine = page();
  for (let press = 0; press < 9; press++) {
    nine.person(...tap(2 * press + 1, press, press));
    nine.acts(2 * press + 2);
  }
  nine.answer(2);
  nine.answer(4);
  nine.answer(18);
  nine.answer(18);
  assert.deepEqual(nine.told.map(({ input }) => input), [4, 18], 'eight presses wait, and each is told once');

  const other = page();
  other.person(1, ['key', 5000, 1, 32, 0, 0], ['key', 9000, 2, 32, 0, 0]);
  other.acts(2);
  other.answer(2);
  assert.ok(near(other.told[0].down, 5) && near(other.told[0].up, 9), 'a key that acts when it is let go');
  other.person(3, ['pointer', 20000, 1, 0, 0, 0], ['pointer', 21000, 3, 0, 0, 0], ['pointer', 270000, 3, 0, 0, 0]);
  other.acts(5);
  other.answer(5);
  assert.ok(near(other.told[1].down, 20) && near(other.told[1].up, 270), 'a long press');
  other.person(6, ['a11yAction', 300000, 4, 2, 0]);
  other.acts(6);
  other.answer(6);
  assert.ok(near(other.told[2].down, 300) && near(other.told[2].up, 300), 'an act of a screen reader');
  other.person(...tap(7, 400, 410));
  other.acts(8, 12);
  other.answer(8);
  other.acts(999);
  other.answer(999);
  assert.equal(other.told.length, 3, 'a record that is no action, and an action nobody pressed, are not told');

  // Each link has its own time: the frame that read the lift, not the one that read the finger, and the action's own way out, also when two wait.
  const links = page();
  const at = (moment, act) => { time.now = moment; act(); };
  at(1000, () => links.person(1, ['pointer', 990000, 1, 0, 0, 0]));
  at(1016, () => links.felt.drawn());
  at(2100, () => links.person(2, ['pointer', 1070000, 2, 0, 0, 0]));
  at(2104, () => links.acts(2));
  at(2110, () => links.person(...tap(3, 2105, 2108)));
  at(2150, () => links.acts(4));
  at(2300, () => links.answer(2));
  at(2400, () => links.answer(4));
  assert.deepEqual(links.told.map(({ down, up, reacted, taken, given, drawn }) => [down, up, reacted, taken, given, drawn].map((when) => Math.round(when - time.origin))),
    [[990, 1070, 1016, 2100, 2104, 2300], [2105, 2108, 2300, 2110, 2150, 2400]], 'where a tap waited');

  // Its first error ends it, wherever it comes: the action goes out as it was, nothing is thrown into the frame and one line is told.
  const { warn } = console;
  const lines = [];
  console.warn = (...line) => lines.push(line);
  try {
    const whole = new Uint8Array(16);
    const cut = new Uint8Array([200, 0, 0, 0, 11, 0]);
    for (const [name, bytes, spoil] of [
      ['hear', whole, (state) => { state.clockShift = 1n; }],
      ['sent', cut, () => {}],
      ['drawn', whole, (state) => { state.exports = null; }],
    ]) {
      const gone = [];
      const state = { clockShift: 0, exports: {}, actionWriter: (sent) => gone.push(sent), post: () => assert.fail('told') };
      const before = state.actionWriter;
      open(state, each);
      const own = new RecordBatch(256);
      own.pointer(1000, 1, 0, 0, 0);
      const sourceBuffer = own.take();
      lines.length = 0;
      spoil(state);
      for (let frame = 0; frame < 2; frame++) {
        state.felt?.hear({ sourceBuffer, used: sourceBuffer.length });
        state.actionWriter(bytes);
        state.felt?.drawn();
      }
      assert.deepEqual([gone.length, gone[0] === bytes, gone[1] === bytes, state.felt, state.actionWriter === before, lines.length], [2, true, true, null, true, 1], name);
    }
    const state = { clockShift: 0, exports: {}, actionWriter: () => {}, post() {} };
    open(state, each);
    lines.length = 0;
    const short = new Uint8Array(new Uint32Array([16, 24, 1, 0]).buffer);
    state.felt.hear({ sourceBuffer: short, used: short.length });
    state.actionWriter(new Uint8Array(16));
    assert.ok(state.felt && !lines.length, 'a record that is a header alone, and one without a length, are passed over');
  } finally {
    console.warn = warn;
    timers.restore();
  }
  console.log('ok   felt.js: numbers past the largest, eight presses at a time, where a tap waited, keys, long presses and screen readers');
}

await import('./picture_word_test.mjs');
