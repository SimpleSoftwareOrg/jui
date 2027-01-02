// Sharp flicks on an iPhone, through the render worker's host and the core that ships, in a world whose time is the test's: what the finger and the
// eye see of them, counted. The touches are made up; their beat is a phone's: one 12 ms before each frame of the page, now and then another between two,
// each heard with the next frame; and the page's stamps and the worker's clock are whole milliseconds.
// Usage: node sharp_scroll_test.mjs STAGE [port|shared] (js from the repository, the core, its packages and fonts from STAGE). Both ways to the worker,
// one after the other, where none is named: messages with clocks of whole milliseconds, and the memory shared by a page that is cross-origin isolated.
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { readFile } from 'node:fs/promises';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../../../tools/scenario/js/catalogs.mjs';
import { compileScenario, step as steps } from '../../../tools/scenario/js/compile.mjs';
import { loadTable } from '../../../tools/scenario/js/records.mjs';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');
const stage = resolve(process.argv[2]);
const channel = process.argv[3];
if (!channel) {
  for (const each of ['port', 'shared']) {
    const { status } = spawnSync(process.execPath, [...process.execArgv, fileURLToPath(import.meta.url), stage, each], { stdio: 'inherit' });
    if (status !== 0) process.exit(1);
  }
  process.exit(0);
}
const isShared = channel === 'shared';
const clockOf = (time) => (isShared ? time : Math.floor(time));
const origin = 1766000000000;
const scale = 3;
const [width, height] = [390, 700];
const frameMs = 50 / 3;
// How long a message is under way: the page's frame goes straight to the worker, what a port carries takes longer, but for now and then.
const straight = 0.3;
const byPort = [2.5, 0.1, 2.5, 2.5, 0.1, 2.5, 0.1];
const heardAfter = 12;
const workerLate = 0.5;
// A touch that the page hears right after it was given its frame.
const heardLate = 0.5;
// So a frame under a finger is a millisecond later: a lift is answered, and the lines are drawn, by so much after the page's frame began.
const frameWait = 1;

const world = { now: 1000, number: 0, waiting: [] };
const at = (time, run) => { world.waiting.push({ time, number: ++world.number, run }); return world.number; };
const turn = () => new Promise((done) => { nodeImmediate(done); });
const nodeImmediate = setImmediate;
// What reads files or compiles is done before the world's time goes on, however long that takes.
const loads = new Set();
function load(loading) {
  loads.add(loading);
  const done = () => loads.delete(loading);
  loading.then(done, done);
  return loading;
}
async function settle() {
  do {
    await Promise.allSettled(loads);
    for (let round = 0; round < 4; round++) await turn();
  } while (loads.size);
}
async function runTo(end) {
  for (;;) {
    const [first] = world.waiting.filter(({ time }) => time <= end).sort((one, other) => one.time - other.time || one.number - other.number);
    if (!first) break;
    world.waiting = world.waiting.filter((each) => each !== first);
    world.now = Math.max(world.now, first.time);
    first.run();
    await settle();
  }
  world.now = end;
}

Object.defineProperty(globalThis, 'performance', { configurable: true, value: { timeOrigin: origin, now: () => clockOf(world.now - workerLate) } });
globalThis.setTimeout = (call, delay = 0, ...given) => at(world.now + (Number(delay) || 0), () => call(...given));
globalThis.clearTimeout = (number) => { world.waiting = world.waiting.filter((each) => each.number !== number); };
globalThis.setInterval = () => 0;
globalThis.clearInterval = () => {};
globalThis.requestAnimationFrame = (call) => at(world.now + 15, () => call(clockOf(world.now - workerLate)));

// What the graphics chip is given: the instances of a picture, 22 numbers each, its place first.
const floats = 22;
const pictures = [];
let parts = [];
const queue = {
  writeTexture() {},
  writeBuffer(buffer, offset, bytes) { if (buffer.size >= 4 * floats) parts.push(new Float32Array(bytes.slice().buffer)); },
  submit() { pictures.push({ at: world.now, instances: parts }); parts = []; },
  onSubmittedWorkDone: async () => {},
};
const nothing = () => ({});
const pass = { setPipeline() {}, setVertexBuffer() {}, setBindGroup() {}, draw() {}, end() {} };
const device = { lost: new Promise(() => {}), queue, pushErrorScope() {}, popErrorScope: async () => null, createSampler: nothing, createShaderModule: nothing, createBindGroup: nothing,
  createBuffer: ({ size }) => ({ size, destroy() {} }), createRenderPipeline: () => ({ getBindGroupLayout: nothing }),
  createTexture: ({ size: [wide, high] }) => ({ width: wide, height: high, createView: nothing, destroy() {} }),
  createCommandEncoder: () => ({ beginRenderPass: () => pass, finish: nothing }) };
const gpu = { getPreferredCanvasFormat: () => 'rgba8unorm', requestAdapter: async () => ({ info: {}, requestDevice: async () => device }) };
Object.defineProperty(globalThis, 'navigator', { configurable: true, value: { onLine: true, gpu } });
globalThis.GPUTextureUsage = globalThis.GPUBufferUsage = {};
globalThis.self = globalThis;
globalThis.onmessage = null;
globalThis.location = { href: 'http://127.0.0.1/' };
globalThis.addEventListener = () => {};
for (const read of ['arrayBuffer', 'json', 'text']) {
  const own = Response.prototype[read];
  Response.prototype[read] = function () { return load(own.call(this)); };
}
const { compile, instantiate } = WebAssembly;
globalThis.fetch = (url) => load(readFile(join(stage, new URL(url).pathname)).then((bytes) => new Response(bytes)));
WebAssembly.compile = (bytes) => load(compile(bytes));
WebAssembly.compileStreaming = async (response) => WebAssembly.compile(await response.arrayBuffer());
WebAssembly.instantiate = (module, imports) => load(instantiate(module, imports)).then((core) => (core.exports?.jui_web_accept ? { exports: overheard(core.exports, imports) } : core));

// The person's records that the core is given, in their order.
const handed = [];
function overheard(core, imports) {
  const memory = core.memory ?? Object.values(imports.env).find((each) => each instanceof WebAssembly.Memory);
  const jui_web_accept = (length) => {
    const view = new DataView(memory.buffer, core.jui_web_inbox(), length);
    for (let offset = 0; offset < length; offset += view.getUint32(offset, true)) {
      const [is, number] = [view.getUint32(offset + 4, true), view.getUint32(offset + 8, true)];
      if (is === kind.key) handed.push({ number });
      if (is === kind.pointer) handed.push({ number, at: world.now, time: Number(view.getBigUint64(offset + 16, true)), phase: view.getUint32(offset + 24, true), y: view.getInt32(offset + 36, true) });
    }
    return core.jui_web_accept(length);
  };
  return { ...core, jui_web_accept };
}

// Who waits for news in shared memory is woken in the world's order, not by another thread.
const sleepers = [];
Object.assign(Atomics, {
  waitAsync: (array, index, value) => (Atomics.load(array, index) === value ? { async: true, value: new Promise((wake) => { sleepers.push({ buffer: array.buffer, wake }); }) } : { async: false }),
  notify: ({ buffer }) => sleepers.filter((each) => each.buffer === buffer).forEach((each) => { sleepers.splice(sleepers.indexOf(each), 1)[0].wake(); }),
});

// The page's side: its frames, and the two ways to the worker.
const port = () => {
  const end = {};
  let [sent, arrived] = [0, 0];
  const start = { postMessage: (data) => at(arrived = Math.max(arrived, world.now + byPort[sent++ % byPort.length]), () => end.onmessage({ data })) };
  end.postMessage = (data) => at(world.now + byPort[0], () => start.onmessage?.({ data }));
  return [start, end];
};
const page = { frames: 0, asked: 0, hangsUntil: 0, touches: [], told: [] };
globalThis.postMessage = (data) => { page.told.push(data); if (data.type === 'raf') page.asked++; };
const { button, inLine, keyPhase, kind, link, openWriter, pointerPhase, RecordBatch } = await import('../js/main.js');
await import('../js/render_host.js');
const worker = globalThis.onmessage;
const tell = (data) => worker({ data });
const [inputOut, inputIn] = isShared ? link(true) : port();
const [recordsOut, recordsIn] = isShared ? link(true) : port();
const sent = [];
const actionsOut = { postMessage: () => sent.push(world.now) };
const batch = new RecordBatch(65536);
const sendInput = inLine(openWriter(inputOut));
if (!isShared) inputOut.ownWay = { postMessage: (data) => at(world.now + straight, () => tell(data)) };
const unit = 64;

const shiftKey = 16;
function tellInput(heard) {
  for (const { time, phase, y, x = 200, mouse } of heard) {
    const when = Math.round(time * 1000);
    if (phase === 'key') batch.key(when, keyPhase.down, shiftKey, 0, 0);
    else batch.pointer(when, pointerPhase[phase], 0, x * scale * unit, Math.round(y * scale * unit), 0, 0, mouse ? 0 : button.touch | (phase === 'up' ? 0 : 1), 0);
  }
  if (batch.length) sendInput(batch.take());
}

function pageFrame() {
  const stamp = world.now;
  at(1000 + ++page.frames * frameMs, pageFrame);
  if (stamp < page.hangsUntil) return;
  const heard = page.touches.filter(({ time, mouse }) => time + (mouse ? 3 : heardAfter) <= stamp + 0.001);
  page.touches = page.touches.filter((touch) => !heard.includes(touch));
  tellInput(heard.filter(({ afterFrame }) => !afterFrame));
  if (page.asked) at(stamp + straight, () => tell({ type: 'raf', stamp: clockOf(stamp) + origin }));
  page.asked = 0;
  at(stamp + heardLate, () => tellInput(heard.filter(({ afterFrame }) => afterFrame)));
}

// A page of numbered lines, as records.
const names = Array.from({ length: 400 }, (unused, index) => `line${index}`);
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const lines = [
  { scenario: { motion: 'full' } },
  { viewport: [width, height, scale] },
  { preferences: { motion: 'full', scroll: 'ios' } },
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['go', ...names] },
    { id: 'go', component: 'Button', child: 'word', action: { event: { name: 'go' } } }, { id: 'word', component: 'Text', text: 'Go' },
    ...names.map((id, index) => ({ id, component: 'Text', text: `Line ${index * 7919 % 9973}` }))] } },
];
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
function recordsOf(program) {
  const view = new DataView(program.buffer, program.byteOffset, program.byteLength);
  const found = [];
  for (let offset = 0, end; offset < program.length; offset = Math.ceil(end / 8) * 8) {
    end = offset + 8 + view.getUint32(offset + 4, true);
    for (let at = offset + 8; view.getUint32(offset, true) === steps.records && at < end; at += view.getUint32(at, true)) found.push(program.slice(at, at + view.getUint32(at, true)));
  }
  return found;
}

// How far the lines went from one picture to the next, in points: what most letters that both have agree on.
const placeOf = (instances, at) => ({ key: [0, 2, 3, 8, 9, 10, 11, 12, 13, 14, 15].map((field) => Math.round(instances[at + field] * 64)).join(), top: instances[at + 1] });
const lettersOf = ({ instances }) => instances.flatMap((part) => Array.from({ length: part.length / floats }, (unused, index) => placeOf(part, index * floats)));
function shift(one, other) {
  const votes = new Map();
  const tops = new Map();
  for (const { key, top } of lettersOf(one)) tops.set(key, [...(tops.get(key) ?? []), top]);
  for (const { key, top } of lettersOf(other)) for (const before of tops.get(key) ?? []) { const way = Math.round(before - top); votes.set(way, (votes.get(way) ?? 0) + 1); }
  return [...votes].sort((first, second) => second[1] - first[1] || Math.abs(first[0]) - Math.abs(second[0]))[0]?.[0] / scale;
}

const shader = 'quad.wgsl';
const url = (name) => `http://127.0.0.1/${name}`;
const config = { core: url('jui.wasm'), shader: url(shader), packages: url('catalogs/manifest.json'), fonts: url('fonts/fonts.json'), origin, webgl: false };
tell({ type: 'away', away: false, awake: true });
tell({ type: 'start', canvas: { width: width * scale, height: height * scale, getContext: () => ({ configure() {}, getCurrentTexture: () => ({ createView: nothing }) }) }, config,
  recordsIn, inputIn, actionsOut });
const told = (type) => page.told.some((data) => data.type === type);
await settle();
assert.ok(told('ready'), 'the worker is ready once all that it loads is there');
pageFrame();
await runTo(world.now + 200);
const given = (record) => new DataView(record.buffer).getUint32(4, true);
const sendAgent = inLine(openWriter(recordsOut));
for (const record of recordsOf(compileScenario(table, lines.map((value, index) => ({ line: index + 1, value }))).steps)) {
  if (given(record) !== kind.frame) ([kind.viewport, kind.preferences].includes(given(record)) ? sendInput : sendAgent)(record);
}
await runTo(world.now + 1500);

// The finger comes down, goes `speed` points a ms and leaves the glass `lift` ms after the last of its `beats`, which count the page's frames. Gives the
// steps of the lines, picture by picture, in the finger's direction; a frame without a picture is a step of none.
async function flick({ beats, lift, speed, from = 600, rest = 400, hangs, keys = [], afterFrame = [] }) {
  const down = 1000 + (Math.ceil((world.now + heardAfter - 1000) / frameMs) + 1) * frameMs - heardAfter;
  const times = beats.map((beat) => down + beat * frameMs);
  const time = times.at(-1);
  page.touches.push({ time: down, phase: 'down', y: from });
  for (const [index, each] of times.entries()) page.touches.push({ time: each, phase: 'move', y: from - speed * (each - down), afterFrame: afterFrame.includes(index) });
  for (const beat of keys) page.touches.push({ time: down + beat * frameMs, phase: 'key' });
  page.touches.sort((one, other) => one.time - other.time);
  const up = time + lift;
  page.touches.push({ time: up, phase: 'up', y: from - speed * (time - down) });
  if (hangs) at(time - hangs[0], () => { page.hangsUntil = time + hangs[1]; });
  const first = pictures.length - 1;
  await runTo(down + rest);
  const seen = pictures.slice(first + 1);
  const went = [];
  for (let index = 0, last = pictures[first]; index < seen.length; last = seen[index++]) {
    for (let missed = Math.round((seen[index].at - last.at) / frameMs); missed > 1; missed--) went.push({ at: last.at + frameMs, step: 0 });
    went.push({ at: seen[index].at, step: shift(last, seen[index]) * Math.sign(speed) });
  }
  return { down, up, went };
}

const keep = 0.998 ** frameMs;
const steady = (one, other) => other / one > 0.86 && other / one < 1.06;
const [leastMove, pixel] = [5, 1 / scale];
const count = { still: 0, moving: 0, jumps: 0, lifts: 0, uneven: 0, glide: 0, back: 0 };
const worst = { jump: 0, uneven: 0, back: 0 };
function judge({ down, up, went }, caught) {
  const steps = went.map(({ step }) => step);
  const start = steps.findIndex((step, index) => went[index].at > up && steps.length > index + 8 && steps.slice(index, index + 8).every((each, next, all) => each > leastMove && (!next || steady(all[next - 1], each))));
  assert.ok(start > 0, `no steady glide after the lift: ${steps.map((step) => step.toFixed(1)).join(' ')}`);
  const touched = went.findIndex(({ at: time }) => time >= down + heardAfter);
  const moved = steps.findIndex((step, index) => index > touched + (caught ? 2 : 0) && step > leastMove);
  for (let index = moved; index < start; index++) {
    count.moving++;
    if (Math.abs(steps[index]) < pixel && steps[index - 1] > leastMove) count.still++;
  }
  for (const step of steps.slice(touched, start)) if (step < -pixel) { count.back++; worst.back = Math.max(worst.back, -step); }
  const jump = steps[start - 1] / steps[start];
  count.lifts++;
  if (jump > 1.3) count.jumps++;
  worst.jump = Math.max(worst.jump, jump);
  const glide = steps.slice(start);
  const first = glide.reduce((sum, step) => sum + step, 0) / glide.reduce((sum, step, index) => sum + keep ** index, 0);
  glide.forEach((step, index) => {
    const off = Math.abs(step - first * keep ** index);
    count.glide++;
    if (off > 1.5 * pixel) count.uneven++; // both pictures are rounded to a pixel
    worst.uneven = Math.max(worst.uneven, off);
  });
  if (process.env.SHOW) console.log(steps.map((step, index) => `${index === start ? '| ' : ''}${step.toFixed(1)}`).join(' '));
}

// A tap waits for nothing: its action goes out with the very frame that hears the lift, also of a finger that is not quite still.
{
  const go = page.told.flatMap(({ type, nodes }) => (type === 'a11y' ? nodes : [])).find(({ name }) => name === 'Go').rect;
  const [x, y] = [(go[0] + go[2] / 2) / scale, (go[1] + go[3] / 2) / scale];
  const [waited, pressed] = [[], []];
  for (const way of [0, 1, 4]) {
    for (const lift of [2, 9, 15]) {
      const down = 1000 + (Math.ceil((world.now + heardAfter - 1000) / frameMs) + 1) * frameMs - heardAfter;
      const up = down + 4 * frameMs + lift;
      page.touches.push({ time: down, phase: 'down', x, y }, { time: down + 2 * frameMs, phase: 'move', x, y: y + way }, { time: down + 4 * frameMs, phase: 'move', x, y: y + way }, { time: up, phase: 'up', x, y: y + way });
      const before = sent.length;
      handed.length = 0;
      await runTo(up + 400);
      assert.equal(sent.length, before + 1, `a tap of a finger that moves by ${way} points is one action`);
      pressed.push((handed.find(({ phase }) => phase === pointerPhase.down).at - 1000) % frameMs);
      waited.push(sent.at(-1) - (1000 + Math.ceil((up + heardAfter - 1000) / frameMs - 1e-6) * frameMs));
    }
  }
  const first = Math.max(...pressed);
  console.log(`${channel}: a press is in the core ${first.toFixed(1)} ms after the page's frame began, at most`);
  assert.ok(first < 0.5, `the frame of a press waits: ${pressed.map((each) => each.toFixed(1)).join(' ')}`);
  const most = Math.max(...waited);
  console.log(`a tap is answered ${most.toFixed(1)} ms after the page heard the lift, at most`);
  assert.ok(most < 1 + frameWait, `a tap waits for a later frame: ${waited.map((each) => each.toFixed(1)).join(' ')}`);
}

const sharp = [{ beats: [2, 2.5, 3, 4, 5], lift: 4, speed: 3.5 }, { beats: [1, 2, 2.5, 3, 4, 5], lift: 5, speed: 3 }, { beats: [1, 2, 2.3, 3, 4, 5, 6], lift: 4, speed: 4 },
  { beats: [1, 2, 3, 4, 4.5, 5, 6], lift: 3, speed: 0.6 }, { beats: [1, 2, 3, 3.5, 4, 5, 6, 7], lift: 2, speed: 2.5 }];
// down the page and back, twice, each time out of a page that rests; the flicks begin at other places between two frames
for (const [round, way] of [1, -1, 1, -1].entries()) {
  for (const [index, one] of sharp.entries()) judge(await flick({ ...one, speed: way * one.speed, from: way > 0 ? 600 : 60, rest: 390 + 5 * index + 3 * round }), index > 0);
  await runTo(world.now + 4000);
}

// A finger that draws the lines at one speed and then rests: where it rests they are exactly where it is, and from there back each picture says how
// many ms it lies behind the finger.
async function behind() {
  const speed = 2;
  const beats = [2, 2.5, 3, 4, 5, 6, 6.5, 7, 8, 9, 10, 10.3, 11, 12];
  const moving = beats.at(-1) * frameMs;
  const { down, went } = await flick({ beats, lift: 300, speed, rest: moving + 280 });
  const late = [];
  for (let index = went.length - 1, left = 0; index >= 0; left += went[index--].step) {
    const time = went[index].at - down;
    if (time > 50 && time < moving) late.push(time - moving + left / speed);
  }
  await runTo(world.now + 2000);
  return { mean: late.reduce((sum, each) => sum + each, 0) / late.length, most: Math.max(...late), pictures: late.length };
}
// The page hangs while the finger leaves the glass, and hears its last touches late and all at once: the list goes on as far as ever.
const far = [];
for (const hangs of [null, [5, 20], [5, 45], [5, 80], [25, 20], [25, 45], [25, 80], [60, 45]]) {
  const { went } = await flick({ beats: [1, 2, 3, 4, 5, 6], lift: 1, speed: 2, rest: 4000, hangs });
  far.push(went.reduce((sum, { step }) => sum + step, 0));
  await flick({ beats: [1, 2, 3, 4, 5, 6], lift: 1, speed: -2, from: 60, rest: 4000 });
}
console.log(`a page that hangs at the lift: the list goes ${far.map((each) => each.toFixed(0)).join(', ')} points`);
assert.ok(far.every((each) => Math.abs(each / far[0] - 1) < 0.02), 'a lift that is heard late costs the glide no speed');
// What the person does reaches the core in the order of its arrival, also where a key stands between the touches, and the list goes as far.
for (const keys of [[0.5], [2.6], [3.1], [4.5], [5.5], [1.5, 3.5, 4.6]]) {
  handed.length = 0;
  const { went } = await flick({ beats: [1, 2, 2.5, 3, 4, 4.5, 5, 6], lift: 1, speed: 2, rest: 4000, keys });
  const wrong = handed.filter(({ number, time }, index) => handed.slice(0, index).some((before) => before.number > number || before.time > time));
  assert.deepEqual(wrong, [], `keys ${keys} beats after the finger came down: the core is given each record after all that came before it`);
  const steps = went.map(({ step }) => step);
  const moves = steps.slice(steps.findIndex((step) => step > leastMove), steps.findLastIndex((step) => step > leastMove));
  assert.ok(moves.every((step) => step > pixel), `no picture stands still for a key: ${moves.map((step) => step.toFixed(0)).join(' ')}`);
  const way = steps.reduce((sum, step) => sum + step, 0);
  assert.ok(Math.abs(way / far[0] - 1) < 0.02, `a key costs the glide no speed: ${way.toFixed(0)} points`);
  await flick({ beats: [1, 2, 3, 4, 5, 6], lift: 1, speed: -2, from: 60, rest: 4000 });
}

// The finger has gone: a mouse that comes then is where it is, and nowhere between.
handed.length = 0;
const places = [300, 340, 420].map((y, index) => ({ time: world.now + 20 + index * 21, phase: 'move', y, mouse: true }));
page.touches.push(...places);
await runTo(world.now + 400);
assert.deepEqual(handed.map(({ y }) => y / scale / unit), places.map(({ y }) => y), 'a mouse after a finger is given as it came');

// A touch that the page hears right after its frame is in that frame all the same, also when the next one is as late.
for (const afterFrame of [[1], [2], [3], [4], [5], [2, 3], [3, 4], [1, 2, 3, 4, 5]]) {
  const { went, up } = await flick({ beats: [1, 2, 3, 4, 5, 6], lift: 4, speed: 2, rest: 4000, afterFrame });
  const steps = went.map(({ step }) => step);
  const moves = went.slice(steps.findIndex((step) => step > leastMove) + 1).filter(({ at: time }) => time < up);
  assert.ok(moves.every(({ step }) => step > leastMove), `touch ${afterFrame} comes after the frame: ${moves.map(({ step }) => step.toFixed(0)).join(' ')}`);
  await flick({ beats: [1, 2, 3, 4, 5, 6], lift: 1, speed: -2, from: 60, rest: 4000 });
}
const late = await behind();
console.log(`the lines lie ${late.mean.toFixed(1)} ms behind the finger, ${late.most.toFixed(1)} at most, in ${late.pictures} pictures`);
assert.ok(late.mean < 13 + frameWait && late.most < 13 + frameWait, 'the lines are no further behind the finger than the newest touch is old');
console.log(`under the finger ${count.still} of ${count.moving} pictures stand still; the last step before the glide is more than 1.3 times its first in ${count.jumps} of ${count.lifts} lifts, ${worst.jump.toFixed(1)} times at worst; `
  + `${count.uneven} of ${count.glide} steps of the glides are off their curve, by ${worst.uneven.toFixed(1)} points at worst; ${count.back} steps back at a catch, ${worst.back.toFixed(1)} points at worst`);
assert.deepEqual({ still: count.still, jumps: count.jumps, uneven: count.uneven, back: count.back }, { still: 0, jumps: 0, uneven: 0, back: 0 });
console.log(`ok   sharp_scroll_test ${channel}`);
