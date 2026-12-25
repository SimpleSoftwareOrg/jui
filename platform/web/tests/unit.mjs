import assert from 'node:assert/strict';
import { until } from './browser.mjs';
import { readFileSync } from 'node:fs';
import { keyCode, openLink } from '../js/main.js';
import { a11yKind, kind, RecordBatch, recordLength, textPhase, wholePrefix } from '../js/main.js';
import { actionForKey, again, decodeUpdate, flag, setAway } from '../js/main.js';
import { glNotices, withoutWorkerPreloads } from './browser.mjs';
import { fontGapFailures } from './font_gap.mjs';
import { coreFault, coreOf } from './live/core_file.mjs';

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
assert.equal(actionForKey(2, 'ArrowUp'), 0);
assert.equal(actionForKey(12, 'Escape'), a11yKind.dismiss);
assert.equal(actionForKey(7, 'PageDown'), a11yKind.scroll_forward);
assert.equal(actionForKey(7, 'PageUp'), a11yKind.scroll_backward);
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
  const { setTimeout: real } = globalThis;
  globalThis.setTimeout = (call, delay, ...given) => real(call, delay / 100, ...given);
  const outcome = (name, attempt) => again(name, attempt).catch((error) => error.message);
  let asked = 0;
  assert.equal(await outcome('one', async () => { if (++asked < 3) throw Error('no'); return 'come'; }), 'come');
  assert.equal(asked, 3);
  assert.equal(await outcome('two', async () => { asked += 1; throw Object.assign(Error(404), { reason: 'fetch' }); }), 'two: 404');
  assert.equal(asked, 4);
  assert.equal(await outcome('three', async () => { asked += 1; throw Error(503); }), 'three: 503');
  assert.equal(asked, 9);
  assert.equal(await outcome('four', () => new Promise(() => {})), 'four: no answer');
  assert.equal(await outcome('late', (tried) => (tried ? new Promise(() => {}) : new Promise((done) => setTimeout(done, 15000, 'late')))), 'late');
  setAway(true);
  const waiting = outcome('five', async () => { if (++asked === 10) throw Error('no'); return 'come'; });
  await new Promise((done) => real(done, 100));
  assert.equal(asked, 10);
  setAway(false);
  assert.equal(await waiting, 'come');
  globalThis.setTimeout = real;
  console.log('ok   a file of the start is tried again, and rests while the page is hidden or offline');
}

// A message the core writes during a frame leaves in that frame, without further input.
globalThis.self = { document: {} }; // the host is a worker's module too: it listens for messages only where there is no document
const { sourcesOf, splitOpenUrls, uploadReplay, wake } = await import('../js/render_host.js');
const silent = () => sourcesOf({ records: { drain: () => 0 }, input: { drain: () => 0 }, capacity: 64 });
let written = 0;
const sent = [];
const memory = new WebAssembly.Memory({ initial: 1 });
new Uint8Array(memory.buffer, 64, 2).set([7, 9]);
const nothing = () => {};
wake({
  memory,
  scheduled: false, shift: 0, frameCount: 0, inboxUsed: 0, capacity: 64, inbox: new Uint8Array(64), sources: silent(),
  frames: { frame: nothing, take: () => new Uint8Array(0) },
  exports: {
    jui_web_inbox: () => 128,
    jui_web_frame: () => { written = 2; return 0; },
    jui_web_commands_take: () => 0,
    jui_web_outbox: () => 64,
    jui_web_outbox_take: () => { const length = written; written = 0; return length; },
  },
  actions: (bytes) => sent.push([...bytes]),
  raf: (callback) => callback(),
  records: { arm: nothing },
  input: { arm: nothing },
});
assert.deepEqual(sent, [[7, 9]]);

// The agent's text and a key that reach one frame: the agent's is read first, and the answer to the page says that the key was read.
const readerOf = (bytes) => ({ arm: nothing, drain: (into) => { const length = bytes.length; into.set(bytes); bytes = new Uint8Array(0); return length; } });
const [agent, person] = [new RecordBatch(4096), new RecordBatch(4096)];
const dataWrite = 9; // records_kind_data_write (records/records.h); the page's own layout has only what the page sends
agent.begin(dataWrite, 64);
agent.begin(kind.commit, 24);
for (const letter of 'xy') person.text(1, textPhase.commit, 1, 1, letter);
const posted = [];
let read = [];
const host = { memory, scheduled: false, shift: 0, frameCount: 0, inboxUsed: 0, capacity: 8192, inbox: new Uint8Array(8192), area: new Uint32Array([1, 2, 3, 4]), seen: 0,
  frames: { frame: nothing, take: () => new Uint8Array(0) }, records: readerOf(agent.take()), input: readerOf(person.take()), post: (message) => posted.push(message),
  exports: { jui_web_inbox: () => 1024, jui_web_commands_take: () => 0, jui_web_outbox_take: () => 0, jui_web_frame: () => 0,
    jui_web_accept: (length) => {
      const bytes = new Uint8Array(memory.buffer, 1024, length).slice();
      for (let at = 0; at < length; at += recordLength(bytes, at)) read.push(new DataView(bytes.buffer).getUint32(at + 4, true));
      return read.length;
    } },
  raf: (callback) => callback() };
wake(Object.assign(host, { sources: sourcesOf(host) }));
assert.deepEqual(read, [dataWrite, kind.commit, kind.text, kind.text]);
assert.deepEqual(posted.map(({ type, seen }) => [type, seen]), [['ime', 2]]);
console.log('ok   what the agent and the person send in one frame is read the agent\'s first, and answered once');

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
  const clock = { now: performance.now(), timers: [] };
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
  const stage = { memory, scheduled: false, shift: 0, frameCount: 0, inboxUsed: 0, capacity: inboxBytes, seen: 0, area: new Int32Array(4), records, input,
    frames: { frame: nothing, take: () => new Uint8Array(0) }, post: nothing, raf: (callback) => callback(),
    exports: { jui_web_inbox: () => 2048, jui_web_commands_take: () => 0, jui_web_outbox_take: () => 0, jui_web_frame: () => 0,
      jui_web_accept: (length) => {
        assert.ok(length <= inboxBytes);
        const [bytes, before] = [new Uint8Array(memory.buffer, 2048, length).slice(), handed.length];
        for (let at = 0; at < length; at += recordLength(bytes, at)) handed.push(new DataView(bytes.buffer).getUint32(at + 4, true));
        return handed.length - before;
      } } };
  stage.sources = sourcesOf(stage);
  const inTime = (turn) => {
    const [realNow, realTimeout] = [performance.now, globalThis.setTimeout];
    performance.now = () => clock.now;
    globalThis.setTimeout = (callback, wait) => clock.timers.push({ callback, at: clock.now + wait });
    try { turn(); } finally { performance.now = realNow; globalThis.setTimeout = realTimeout; }
    const taken = handed;
    handed = [];
    return taken;
  };
  const frame = () => inTime(() => wake(stage));
  const later = (wait) => inTime(() => {
    clock.now += wait;
    const due = clock.timers.filter(({ at }) => at <= clock.now);
    clock.timers = clock.timers.filter(({ at }) => at > clock.now);
    due.forEach(({ callback }) => callback());
  });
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
await assert.rejects(until(working({ after: 1000, progress: () => 1 }), 'ready', 100, 'the field'),
  /timeout waiting for the field after \d+ ms: frames drawn 3, last console error: error: boom/);
console.log('ok   a wait follows the page\'s progress and names what the page did when it gives up');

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
  scheduled: false, shift: 0, frameCount: 0, inboxUsed: 0, capacity: 64, inbox: new Uint8Array(64), sources: silent(),
  frames: { frame: nothing, take: () => new Uint8Array(0) },
  exports: {
    jui_web_inbox: () => 128,
    jui_web_frame: () => 0,
    jui_web_commands_take: () => 0,
    jui_web_outbox: () => 1024,
    jui_web_outbox_take: () => { const length = pending; pending = 0; return length; },
  },
  post: (message) => { if (message.type === 'open_url') openLink({ open: () => { throw new SyntaxError('no URL'); } }, message.url); },
  actions: (bytes) => left.push(bytes.length),
  raf: (callback) => callback(),
  records: { arm: () => armed++ },
  input: { arm: () => armed++ },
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
    const transport = openTransport({ stream: 'records', send, onStatus: (status) => told.push(status) });
    for (let tries = 0; Buffer.concat(pieces).length < all.length && tries < 3000; tries++) await new Promise((done) => setTimeout(done, 1));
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
  const [real, timers, sent] = [globalThis.setTimeout, [], []];
  let [open, asked] = [false, 0];
  globalThis.setTimeout = (callback) => timers.push(callback);
  try {
    const push = inLine({ send: (bytes) => { asked++; if (open) sent.push(bytes); return open; } });
    for (let index = 0; index < 10; index++) push(index);
    const turn = () => { asked = 0; timers.splice(0).forEach((callback) => callback()); return asked; };
    assert.deepEqual([asked, turn(), turn()], [1, 1, 1]);
    open = true;
    turn();
    push(10);
    assert.deepEqual([sent, timers.length], [[0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10], 0]);
  } finally { globalThis.setTimeout = real; }
  console.log('ok   a full channel is asked once a turn, however many pushes wait');
}

// Per-instance render host state: concurrent startRender calls, pending partWait timers, and refusal warnings stay isolated.
{
  const [realFetch, realCompile, realInstantiate, realTimeout, realClear, realWarn] = [
    globalThis.fetch, WebAssembly.compileStreaming, WebAssembly.instantiate, globalThis.setTimeout, globalThis.clearTimeout, console.warn,
  ];
  const [realGpu, realTextureUsage, realBufferUsage] = [
    Object.getOwnPropertyDescriptor(globalThis, 'navigator'), globalThis.GPUTextureUsage, globalThis.GPUBufferUsage,
  ];
  try {
    // (a) waitingTimer and (b) refusalTold stay isolated across two hosts in one realm.
    let nextId = 1;
    const timers = new Map();
    globalThis.setTimeout = (callback, wait) => { const id = nextId++; timers.set(id, { callback, wait }); return id; };
    globalThis.clearTimeout = (id) => timers.delete(id);
    const warnings = [];
    console.warn = (...words) => warnings.push(words.join(' '));
    const hostFor = (agentBytes, acceptResult) => {
      let pending = agentBytes;
      const seen = [];
      const host = { memory, scheduled: false, shift: 0, frameCount: 0, inboxUsed: 0, capacity: 1024, seen: 0, area: new Int32Array(4),
        frames: { frame: nothing, take: () => new Uint8Array(0) }, post: nothing, raf: (callback) => callback(),
        records: { arm: nothing, drain: (into) => { const len = pending.length; into.set(pending); pending = new Uint8Array(0); return len; } },
        input: { arm: nothing, drain: () => 0 },
        exports: { jui_web_inbox: () => 2048, jui_web_commands_take: () => 0, jui_web_outbox_take: () => 0, jui_web_frame: () => 0,
          jui_web_accept: (length) => {
            const bytes = new Uint8Array(memory.buffer, 2048, length).slice();
            for (let at = 0; at < length; at += recordLength(bytes, at)) seen.push(new DataView(bytes.buffer).getUint32(at + 4, true));
            return acceptResult(seen.length);
          } } };
      return { host: Object.assign(host, { sources: sourcesOf(host) }), seen };
    };
    const waitingA = hostFor(wrote(2, false), (count) => count);
    const quietB = hostFor(new Uint8Array(0), (count) => count);
    wake(waitingA.host);
    const timerCountAfterA = timers.size;
    wake(quietB.host);
    assert.equal(timerCountAfterA, 1);
    assert.equal(timers.size, 1, 'another host frame cancelled instance A partWait timer');
    const refusingA = hostFor(wrote(1), () => 0x80000000 | 1);
    const refusingB = hostFor(wrote(1), () => 0x80000000 | 1);
    wake(refusingA.host);
    wake(refusingB.host);
    assert.equal(warnings.length, 2, `expected one refusal warning per host, got ${warnings.length}`);

    // (c) debug and (d) fault stay isolated across concurrent startRender calls.
    const emptyModule = new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0]));
    const fakeCanvas = () => ({ getContext: () => ({ configure: nothing, getCurrentTexture: () => ({ createView: () => ({}) }) }) });
    const fakeQueue = () => ({ writeTexture: nothing, writeBuffer: nothing, submit: nothing, onSubmittedWorkDone: () => Promise.resolve() });
    const makeDevice = (label, shaderResult) => {
      let lastError = null;
      return {
        lost: new Promise(() => {}),
        queue: fakeQueue(),
        createSampler: () => ({}),
        createBuffer: () => ({ size: 1024, destroy: nothing }),
        createTexture: () => ({ width: 1, height: 1, createView: () => ({}), destroy: nothing }),
        createBindGroup: () => ({}),
        createShaderModule: ({ code }) => ({ code }),
        createRenderPipeline: ({ vertex: { module } }) => { lastError = shaderResult(module.code, label); return { getBindGroupLayout: () => ({}) }; },
        pushErrorScope: nothing,
        popErrorScope: () => Promise.resolve(lastError),
        createCommandEncoder: () => ({ beginRenderPass: () => ({ setPipeline: nothing, setVertexBuffer: nothing, setBindGroup: nothing, draw: nothing, end: nothing }), finish: () => ({}) }),
      };
    };
    const deviceQueue = [];
    Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { gpu: {
      getPreferredCanvasFormat: () => 'rgba8unorm',
      requestAdapter: async () => ({ info: {}, requestDevice: async () => deviceQueue.shift() }),
    } } });
    globalThis.GPUTextureUsage = { RENDER_ATTACHMENT: 1, COPY_SRC: 2, TEXTURE_BINDING: 4, COPY_DST: 8 };
    globalThis.GPUBufferUsage = { UNIFORM: 1, COPY_DST: 2, VERTEX: 4 };
    globalThis.fetch = async (url) => new Response(String(url), { status: 200 });
    WebAssembly.compileStreaming = async () => emptyModule;
    const frames = { a: [], b: [], bad: [], good: [], revGood: [], revBad: [] };
    const makeExports = () => {
      let drew = false;
      return {
        memory,
        jui_web_inbox: () => 2048,
        jui_web_inbox_capacity: () => 1024,
        jui_web_start: nothing,
        jui_web_accept: () => 0,
        jui_web_commands_take: () => 0,
        jui_web_outbox_take: () => 0,
        jui_web_frame: () => { if (drew) return 0; drew = true; return 1; },
      };
    };
    const startPair = async (configs, shaderResults) => {
      const resolvers = [];
      let call = 0;
      WebAssembly.instantiate = () => {
        const index = call++;
        return new Promise((resolve) => { resolvers[index] = () => resolve({ exports: makeExports() }); if (index === 1) resolvers.forEach((go) => go()); });
      };
      deviceQueue.push(makeDevice('first', shaderResults[0]), makeDevice('second', shaderResults[1]));
      const port = () => ({ onmessage: null, postMessage: nothing });
      const mkMsg = (config) => ({ canvas: fakeCanvas(), config, records: port(), input: port(), actions: port() });
      const [firstKey, secondKey] = configs.map((config) => config.key);
      const first = startRender(mkMsg(configs[0]), (message) => frames[firstKey].push(message), (callback) => callback());
      await new Promise((resolve) => realTimeout(resolve, 0));
      const second = startRender(mkMsg(configs[1]), (message) => frames[secondKey].push(message), (callback) => callback());
      return Promise.allSettled([first, second]);
    };
    const { startRender } = await import('../js/render_host.js');
    // Pair 1: debug: true on first, debug: false on second.
    const debugResults = await startPair(
      [{ key: 'a', core: 'http://t/a.wasm', shader: 'http://t/a.wgsl', debug: true }, { key: 'b', core: 'http://t/b.wasm', shader: 'http://t/b.wgsl', debug: false }],
      [() => null, () => null],
    );
    await new Promise((resolve) => realTimeout(resolve, 0));
    assert.deepEqual(debugResults.map((result) => result.status), ['fulfilled', 'fulfilled']);
    assert.ok(frames.a.some((message) => message.type === 'frame'), 'debug:true instance stopped emitting frame timings after debug:false started');
    assert.ok(!frames.b.some((message) => message.type === 'frame'), 'debug:false instance emitted frame timings');
    // Pair 2: first has a broken shader, second succeeds.
    const faultResults = await startPair(
      [{ key: 'bad', core: 'http://t/bad.wasm', shader: 'http://t/bad.wgsl', debug: false }, { key: 'good', core: 'http://t/good.wasm', shader: 'http://t/good.wgsl', debug: false }],
      [() => new Error('broken-first-shader'), () => null],
    );
    await new Promise((resolve) => realTimeout(resolve, 0));
    assert.equal(faultResults[0].status, 'rejected', 'instance with broken shader resolved instead of rejecting');
    assert.match(String(faultResults[0].reason), /broken-first-shader/);
    assert.equal(faultResults[1].status, 'fulfilled', 'healthy instance rejected because of the other instance shader fault');
    assert.ok(!frames.bad.some((message) => message.type === 'drawn'), 'instance with broken shader posted drawn');
    // Pair 3: first succeeds, second has a broken shader.
    const reverseResults = await startPair(
      [{ key: 'revGood', core: 'http://t/g.wasm', shader: 'http://t/g.wgsl', debug: false }, { key: 'revBad', core: 'http://t/f.wasm', shader: 'http://t/f.wgsl', debug: false }],
      [() => null, () => new Error('broken-second-shader')],
    );
    await new Promise((resolve) => realTimeout(resolve, 0));
    assert.equal(reverseResults[0].status, 'fulfilled', 'healthy first instance rejected because of the second instance shader fault');
    assert.equal(reverseResults[1].status, 'rejected', 'second instance with broken shader resolved instead of rejecting');
    assert.match(String(reverseResults[1].reason), /broken-second-shader/);
    assert.ok(!frames.revBad.some((message) => message.type === 'drawn'), 'second instance with broken shader posted drawn');
    // Memory-importing core awaits its manifest before createPackageLoader destructures catalogs, packages, and sha256.
    {
      const memoryModule = new WebAssembly.Module(new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0, 2, 15, 1, 3, 101, 110, 118, 6, 109, 101, 109, 111, 114, 121, 2, 0, 1]));
      const emptyBytes = new Uint8Array([0, 97, 115, 109, 1, 0, 0, 0]);
      const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', emptyBytes));
      const basicHash = digest.reduce((text, byte) => text + byte.toString(16).padStart(2, '0'), '');
      const manifestBody = JSON.stringify({
        layout: { memoryPages: 1, tableSlots: 1 },
        catalogs: { 'jui/basic/v1': { slot: 0, package: 'basic' } },
        packages: { basic: 'basic.wasm' },
        sha256: { basic: basicHash },
      });
      const registered = [];
      globalThis.fetch = async (url) => {
        if (String(url).endsWith('packages.json')) return new Response(manifestBody, { status: 200 });
        if (String(url).endsWith('basic.wasm')) return new Response(emptyBytes, { status: 200 });
        return new Response(String(url), { status: 200 });
      };
      WebAssembly.compileStreaming = async () => memoryModule;
      WebAssembly.instantiate = async (mod) => (mod === memoryModule
        ? { exports: { ...makeExports(), jui_web_package_register: (slot, descriptor) => { registered.push([slot, descriptor]); return 0; } } }
        : { exports: { basic_package: () => 42 } });
      deviceQueue.push(makeDevice('packages', () => null));
      const port = () => ({ onmessage: null, postMessage: nothing });
      const pkgConfig = { core: 'http://t/core.wasm', packages: 'http://t/packages.json', shader: 'http://t/a.wgsl', debug: false };
      const pkgState = await startRender(
        { canvas: fakeCanvas(), config: pkgConfig, records: port(), input: port(), actions: port() },
        nothing,
        (callback) => callback(),
      );
      const loaded = await pkgState.packages.load('jui/basic/v1');
      assert.equal(loaded.loaded, true);
      assert.equal(loaded.reason, 'ok');
      assert.deepEqual(registered, [[0, 42]]);
      console.log('ok   startRender awaits the manifest for memory-importing cores');
    }
  } finally {
    globalThis.fetch = realFetch;
    WebAssembly.compileStreaming = realCompile;
    WebAssembly.instantiate = realInstantiate;
    globalThis.setTimeout = realTimeout;
    globalThis.clearTimeout = realClear;
    console.warn = realWarn;
    if (realGpu) Object.defineProperty(globalThis, 'navigator', realGpu);
    else delete globalThis.navigator;
    globalThis.GPUTextureUsage = realTextureUsage;
    globalThis.GPUBufferUsage = realBufferUsage;
  }
  console.log('ok   startRender and wake keep debug, fault, waiting timer, and refusal warning per instance');
}

// Standalone createA11y sets its mirror styles inline without needing createInput.
{
  const { createA11y } = await import('../js/main.js');
  const realDocument = globalThis.document;
  const makeElement = (tagName) => {
    const attrs = new Map();
    const element = {
      tagName: tagName.toUpperCase(),
      dataset: {},
      style: {},
      children: [],
      childNodes: [],
      parentElement: null,
      textContent: '',
      setAttribute: (name, value) => attrs.set(name, String(value)),
      getAttribute: (name) => attrs.get(name) ?? null,
      removeAttribute: (name) => attrs.delete(name),
      addEventListener: nothing,
      after: (sibling) => { element.nextSibling = sibling; },
      append: (...items) => items.forEach((item) => {
        if (typeof item === 'object') { item.parentElement = element; element.children.push(item); element.childNodes.push(item); }
      }),
      prepend: nothing,
      insertBefore: nothing,
      contains: () => false,
      closest: () => null,
      querySelectorAll: () => [],
      getBoundingClientRect: () => ({ left: 0, top: 0, width: 100, height: 100 }),
      remove: nothing,
    };
    return element;
  };
  globalThis.document = { activeElement: null, createElement: makeElement };
  try {
    const canvas = makeElement('canvas');
    const a11y = createA11y(canvas, nothing, { element: makeElement('textarea') });
    const host = canvas.nextSibling;
    assert.deepEqual(host.style, {
      margin: '0', padding: '0', border: '0', overflow: 'clip', pointerEvents: 'none', position: 'fixed',
      left: '0px', top: '0px', width: '100px', height: '100px',
    });
    a11y.apply(encodeNodes([
      { id: 1, parent: 0, order: 0, role: 2, flags: 0, rect: [1, 2, 30, 40], name: 'Go' },
      { id: 2, parent: 0, order: 1, role: 1, flags: 0, rect: [5, 6, 20, 10], name: 'Hi' },
    ]));
    for (const child of host.children) {
      assert.equal(child.style.position, 'absolute');
      assert.equal(child.style.margin, '0');
      assert.equal(child.style.padding, '0');
      assert.equal(child.style.border, '0');
      assert.equal(child.style.overflow, 'clip');
      assert.equal(child.style.color, 'transparent');
      assert.equal(child.style.pointerEvents, 'none');
      assert.equal(child.style.whiteSpace, 'pre');
    }
    a11y.destroy();
  } finally {
    globalThis.document = realDocument;
  }
  console.log('ok   standalone createA11y applies host and child styles inline');
}

// compositionupdate outside an active composition does not read event.data or touch composition state.
{
  const { createTextInput } = await import('../js/text_input.js');
  const realDocument = globalThis.document;
  const listeners = new Map();
  const textarea = {
    type: 'text', value: '', selectionStart: 0, selectionEnd: 0, readOnly: false,
    addEventListener: (type, handler) => listeners.set(type, handler),
    setSelectionRange: nothing,
  };
  globalThis.document = { activeElement: textarea, addEventListener: nothing, hidden: false };
  try {
    createTextInput(textarea, new RecordBatch(256), nothing, {});
    let reads = 0;
    const stray = { get data() { reads++; return 'stray'; } };
    listeners.get('compositionupdate')(stray);
    assert.equal(reads, 0, 'compositionupdate ran before compositionstart');
    listeners.get('compositionstart')({ data: 'a' });
    listeners.get('compositionupdate')(stray);
    assert.equal(reads, 1, 'compositionupdate did not run during composition');
    listeners.get('compositionend')();
    listeners.get('compositionupdate')(stray);
    assert.equal(reads, 1, 'compositionupdate ran after compositionend');
  } finally {
    globalThis.document = realDocument;
  }
  console.log('ok   compositionupdate is ignored outside an active composition');
}
