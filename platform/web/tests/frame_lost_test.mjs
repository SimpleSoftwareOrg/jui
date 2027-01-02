import assert from 'node:assert/strict';
import { turn } from './own_timers.mjs';

// In ms of the test's own time: when a page takes a frame that the browser owes it, and how long it waits for the graphics chip.
const owedAfter = 40;
const chipWait = 500;

const virtual = {
  now: 0,
  actor: 'page',
  nextId: 1,
  timers: new Map(),
  rafs: { worker: [], page: [] },
  messages: [],
  dropRaf: { worker: () => false, page: () => false },
  rafDelay: { worker: 16, page: 16 },
  autoRaf: { worker: true, page: true },
  rafAsked: { worker: 0, page: 0 },
  framesInSameRaf: 0,
  lastRafId: { worker: -1, page: -1 },
  currentRafId: 0,
  stalled: null, // what the page has been sent while its thread is busy
  drawn: [],
  actions: [],
  frameClocks: [],
  workerStart: 0, // a worker's clock begins with the worker, so much after the page's
  wholeStamps: false, // Safari's page
  stampBehind: 0, // how long ago the browser began the frame it gives now
  coreMode: { againFrames: 0, draw: true, sendActionOnUp: false, sendActionOnDown: false, acceptLog: [] },
  memory: new WebAssembly.Memory({ initial: 2 }),
  loseDevice: null,
  chip: async () => {}, // answers when all that was handed to the graphics chip is done
  resetLogs() {
    this.drawn = [];
    this.actions = [];
    this.frameClocks = [];
    this.coreMode.acceptLog = [];
    this.framesInSameRaf = 0;
    this.askedFirst = 0;
  },
};

const flushMicrotasks = async () => {
  for (let index = 0; index < 8; index++) await Promise.resolve();
};

const workerStart = () => (virtual.actor === 'worker' ? virtual.workerStart : 0);
const fakePerformance = {
  now: () => virtual.now - workerStart(),
};
Object.defineProperties(fakePerformance, { timeOrigin: { get: () => 1000 + workerStart() } });
Object.defineProperty(globalThis, 'performance', { value: fakePerformance, configurable: true, writable: true });

const after = (delay, callback, args = []) => {
  const id = virtual.nextId++;
  virtual.timers.set(id, { id, at: virtual.now + Math.max(0, Number(delay) || 0), actor: virtual.actor, callback, args });
  return id;
};
globalThis.setTimeout = (callback, delay = 0, ...args) => after(delay, callback, args);
globalThis.clearTimeout = (id) => {
  virtual.timers.delete(id);
};

globalThis.requestAnimationFrame = (callback) => {
  const actor = virtual.actor;
  const id = ++virtual.rafAsked[actor];
  if (virtual.dropRaf[actor](id)) return id;
  if (!virtual.autoRaf[actor]) {
    virtual.rafs[actor].push({ id, at: Infinity, actor, callback });
    return id;
  }
  const delay = virtual.rafDelay[actor];
  virtual.rafs[actor].push({ id, at: virtual.now + (delay.call ? delay() : delay), actor, callback });
  return id;
};
globalThis.cancelAnimationFrame = (id) => {
  for (const actor of ['worker', 'page']) {
    virtual.rafs[actor] = virtual.rafs[actor].filter((entry) => entry.id !== id);
  }
};

function makeDom() {
  const listeners = new Map();
  const add = (map, type, fn) => {
    if (!map.has(type)) map.set(type, new Set());
    map.get(type).add(fn);
  };
  const remove = (map, type, fn) => map.get(type)?.delete(fn);
  const makeEl = (tag) => {
    const elListeners = new Map();
    const attrs = new Map();
    const style = {};
    return {
      tagName: tag.toUpperCase(),
      style,
      childNodes: [],
      children: [],
      dataset: {},
      clientWidth: 400,
      clientHeight: 640,
      width: 400,
      height: 640,
      parentElement: null,
      ownerDocument: null,
      addEventListener: (type, fn) => add(elListeners, type, fn),
      removeEventListener: (type, fn) => remove(elListeners, type, fn),
      setAttribute: (name, value) => attrs.set(name, String(value)),
      getAttribute: (name) => attrs.get(name) ?? null,
      removeAttribute: (name) => attrs.delete(name),
      hasAttribute: (name) => attrs.has(name),
      append() {},
      prepend() {},
      after() {},
      before() {},
      remove() {},
      focus() { doc.activeElement = this; },
      blur() {},
      value: '', selectionStart: 0, selectionEnd: 0, setSelectionRange() {}, setRangeText() {}, select() {}, replaceWith() {}, insertBefore() {}, isConnected: true,
      contains: () => false,
      closest: () => null,
      querySelectorAll: () => [],
      getBoundingClientRect: () => ({ x: 0, y: 0, left: 0, top: 0, right: 400, bottom: 640, width: 400, height: 640 }),
      getContext: () => ({
        configure() {},
        getCurrentTexture: () => ({ createView: () => ({}) }),
      }),
      transferControlToOffscreen: () => ({
        width: 400,
        height: 640,
        getContext: () => ({
          configure() {},
          getCurrentTexture: () => ({ createView: () => ({}) }),
        }),
      }),
    };
  };
  const doc = {
    hidden: false,
    baseURI: 'http://127.0.0.1:8080/plain/index.html',
    activeElement: null,
    documentElement: { clientWidth: 400, clientHeight: 640 },
    scrollingElement: { clientHeight: 640, scrollHeight: 640 },
    head: makeEl('head'),
    body: makeEl('body'),
    createElement: (tag) => makeEl(tag),
    addEventListener: (type, fn) => add(listeners, type, fn),
    removeEventListener: (type, fn) => remove(listeners, type, fn),
  };
  const win = {
    listeners,
    addEventListener: (type, fn, opts) => {
      add(listeners, type, fn);
      opts?.signal?.addEventListener('abort', () => remove(listeners, type, fn));
    },
    removeEventListener: (type, fn) => remove(listeners, type, fn),
    emit(type) {
      for (const fn of [...(listeners.get(type) ?? [])]) fn({ type });
    },
  };
  return { doc, win, makeEl };
}

const { doc, win, makeEl } = makeDom();

const fakeGpu = {
  getPreferredCanvasFormat: () => 'rgba8unorm',
  requestAdapter: async () => ({
    info: { vendor: 'test', architecture: 'swiftshader' },
    requestDevice: async () => {
      let loseResolve;
      const lost = new Promise((resolve) => { loseResolve = resolve; });
      virtual.loseDevice = () => loseResolve({ reason: 'destroyed', message: 'lost' });
      return {
        lost,
        pushErrorScope() {},
        popErrorScope: async () => null,
        createSampler: () => ({}),
        createBuffer: ({ size }) => ({ size, destroy() {} }),
        createShaderModule: () => ({}),
        createRenderPipeline: () => ({ getBindGroupLayout: () => ({}) }),
        createTexture: () => ({ width: 1, height: 1, createView: () => ({}), destroy() {} }),
        createBindGroup: () => ({}),
        createCommandEncoder: () => ({
          beginRenderPass: () => ({ setPipeline() {}, setVertexBuffer() {}, setBindGroup() {}, draw() {}, end() {} }),
          finish: () => ({}),
        }),
        queue: { writeTexture() {}, writeBuffer() {}, submit() {}, onSubmittedWorkDone: () => virtual.chip() },
      };
    },
  }),
};

globalThis.self = globalThis;
globalThis.top = globalThis;
globalThis.window = globalThis;
globalThis.open = () => null;
globalThis.history ??= { state: null, pushState() {}, replaceState() {} };
globalThis.location = { href: 'http://127.0.0.1:8080/plain/index.html', hash: '' };
Object.defineProperty(globalThis, 'navigator', { value: { onLine: true, gpu: fakeGpu, userAgent: 'Test', platform: 'Linux' }, configurable: true });
globalThis.crossOriginIsolated = true;
globalThis.CSS = { supports: () => false };
globalThis.devicePixelRatio = 1;
globalThis.screen = { width: 400, height: 640 };
globalThis.addEventListener = win.addEventListener;
globalThis.removeEventListener = win.removeEventListener;
globalThis.matchMedia = () => ({ matches: false, addEventListener() {}, removeEventListener() {} });
globalThis.ResizeObserver = class { observe() {} disconnect() {} };
globalThis.visualViewport = { offsetTop: 0, height: 640, scale: 1, addEventListener() {}, removeEventListener() {} };
globalThis.getComputedStyle = () => ({ zIndex: '0' });
globalThis.GPUTextureUsage = { RENDER_ATTACHMENT: 1, COPY_SRC: 2, TEXTURE_BINDING: 4, COPY_DST: 8 };
globalThis.GPUBufferUsage = { UNIFORM: 1, COPY_DST: 2, VERTEX: 4 };
globalThis.fetch = async () => new Response(new Uint8Array([1]));

const inboxOffset = 1024;
const inboxCapacity = 4096;
const outboxOffset = 8192;
let outboxLength = 0;

let recordKindIds = { frame: 17, pointer: 13, open_url: 26 };

function writeOpenUrl(url) {
  const bytes = new TextEncoder().encode(url);
  const length = Math.ceil((24 + bytes.length) / 8) * 8;
  const view = new DataView(virtual.memory.buffer, outboxOffset, length);
  new Uint8Array(virtual.memory.buffer, outboxOffset, length).fill(0);
  view.setUint32(0, length, true);
  view.setUint32(4, recordKindIds.open_url, true);
  view.setUint32(16, 24, true);
  view.setUint32(20, bytes.length, true);
  new Uint8Array(virtual.memory.buffer, outboxOffset + 24, bytes.length).set(bytes);
  outboxLength = length;
}

const fakeExports = {
  memory: virtual.memory,
  jui_web_start() {},
  jui_web_inbox: () => inboxOffset,
  jui_web_inbox_capacity: () => inboxCapacity,
  jui_web_accept(length) {
    const view = new DataView(virtual.memory.buffer, inboxOffset, length);
    let count = 0;
    for (let at = 0; at < length;) {
      const size = view.getUint32(at, true);
      const recordKind = view.getUint32(at + 4, true);
      if (recordKind === recordKindIds.frame) {
        const wall = Number(view.getBigUint64(at + 24, true));
        virtual.frameClocks.push({ at: virtual.now, wall, time: Number(view.getBigUint64(at + 16, true)) });
      }
      if (recordKind === recordKindIds.pointer) {
        const phase = view.getUint32(at + 24, true);
        virtual.coreMode.acceptLog.push({ at: virtual.now, phase });
        if (phase === 1 && virtual.coreMode.sendActionOnDown) writeOpenUrl(`down:${virtual.now}`);
        if (phase === 2 && virtual.coreMode.sendActionOnUp) writeOpenUrl(`up:${virtual.now}`);
      }
      at += size;
      count++;
    }
    return count;
  },
  jui_web_frame() {
    virtual.askedFirst += pagePostQueue.some(({ data }) => data.type === 'raf') ? 1 : 0;
    let flags = 0;
    if (virtual.coreMode.draw) {
      flags |= 1;
      virtual.drawn.push(virtual.now);
      if (virtual.lastRafId[virtual.actor] === virtual.currentRafId && virtual.currentRafId > 0) virtual.framesInSameRaf++;
      virtual.lastRafId[virtual.actor] = virtual.currentRafId;
    }
    if (virtual.coreMode.againFrames > 0) {
      virtual.coreMode.againFrames--;
      flags |= 2;
    }
    return flags;
  },
  jui_web_commands_take: () => 0,
  jui_web_outbox: () => outboxOffset,
  jui_web_outbox_take: () => {
    const length = outboxLength;
    outboxLength = 0;
    return length;
  },
  jui_web_wake_ms: () => 0,
  jui_web_device_lost() {},
  jui_web_device_returned() {},
  jui_web_redraw() {},
};

WebAssembly.Module.imports = () => [];
WebAssembly.compileStreaming = async () => ({});
WebAssembly.instantiate = async () => ({ exports: fakeExports });

let workerOnMessage = null;
const workerInstances = [];

globalThis.postMessage = (data) => {
  const target = workerInstances.at(-1);
  virtual.messages.push({ to: 'page', actor: 'page', data, at: virtual.now });
  target?.onmessage?.({ data });
};

globalThis.document = undefined;
globalThis.onmessage = null;
await import('../js/render_host.js');
workerOnMessage = globalThis.onmessage;
assert.equal(typeof workerOnMessage, 'function', 'render_host.js installs worker onmessage');

globalThis.document = doc;
const pagePostQueue = [];
globalThis.postMessage = (data) => {
  pagePostQueue.push({ to: 'page', actor: 'page', data });
};

class FakeWorker {
  constructor() {
    this.onmessage = null;
    this.onerror = null;
    this.isRender = false;
    workerInstances.push(this);
  }

  postMessage(data) {
    if (data.type === 'protocol') return;
    if (data.type === 'loaded') {
      pagePostQueue.push({ to: 'page', actor: 'page', target: this, data });
      return;
    }
    this.isRender = true;
    pagePostQueue.push({ to: 'worker', actor: 'worker', data });
  }

  terminate() {}
}

globalThis.Worker = FakeWorker;
const main = await import('../js/main.js');
const { kind, pointerPhase, startJui } = main;
recordKindIds = kind;

let activeRenderWorker = null;
const realFakePost = FakeWorker.prototype.postMessage;
let straight = 0; // what the worker got of the channels' by its own messages
FakeWorker.prototype.postMessage = function (data) {
  if (data.portBuffer) straight++;
  if (data.type === 'start') activeRenderWorker = this;
  return realFakePost.call(this, data);
};

async function drainQueues() {
  for (;;) {
    await flushMicrotasks();
    if (!pagePostQueue.length) break;
    const item = pagePostQueue.shift();
    virtual.actor = item.actor;
    if (item.to === 'page' && virtual.stalled) virtual.stalled.push(item);
    else if (item.to === 'page') {
      const target = item.target ?? activeRenderWorker;
      target?.onmessage?.({ data: item.data });
    } else {
      workerOnMessage({ data: item.data });
    }
  }
}

async function advanceTo(limit) {
  while (virtual.now <= limit) {
    await drainQueues();
    const candidates = [];
    for (const timer of virtual.timers.values()) candidates.push({ kind: 'timer', at: timer.at, item: timer });
    for (const actor of ['worker', 'page']) {
      for (const raf of virtual.rafs[actor]) candidates.push({ kind: 'raf', at: raf.at, item: raf });
    }
    candidates.sort((a, b) => a.at - b.at);
    const next = candidates[0];
    if (!next || next.at > limit) {
      virtual.now = limit;
      break;
    }
    virtual.now = next.at;
    virtual.actor = next.item.actor;
    if (next.kind === 'timer') {
      virtual.timers.delete(next.item.id);
      next.item.callback(...next.item.args);
    } else {
      virtual.rafs[next.item.actor] = virtual.rafs[next.item.actor].filter((entry) => entry.id !== next.item.id);
      virtual.currentRafId = next.item.id;
      const began = virtual.now - workerStart() - virtual.stampBehind;
      next.item.callback(virtual.wholeStamps && next.item.actor === 'page' ? Math.floor(began) : began);
      virtual.currentRafId = 0;
    }
    await drainQueues();
  }
}

async function settled() {
  await turn();
  await drainQueues();
}

function pendingTimers(actor) {
  return [...virtual.timers.values()].filter((timer) => !actor || timer.actor === actor);
}

async function startSession(renderIn) {
  virtual.now = 0;
  virtual.timers.clear();
  virtual.rafs = { worker: [], page: [] };
  virtual.rafAsked = { worker: 0, page: 0 };
  virtual.dropRaf = { worker: () => false, page: () => false };
  virtual.autoRaf = { worker: true, page: true };
  virtual.rafDelay = { worker: 16, page: 16 };
  virtual.resetLogs();
  pagePostQueue.length = 0;
  doc.hidden = false;
  let readyResolve;
  const ready = new Promise((resolve) => { readyResolve = resolve; });
  const canvas = makeEl('canvas');
  virtual.actor = 'page';
  let jui;
  const begun = startJui(canvas, {
    renderIn,
    webgl: false,
    startLine: false,
    onMessage: (source, data) => {
      if (data.type === 'error') console.log('ERROR', source, String(data.error).slice(0, 600));
      if (source === 'render' && data.type === 'ready') readyResolve();
      if (source === 'render' && data.type === 'open_url') virtual.actions.push({ url: data.url, at: virtual.now });
    },
  });
  begun.then((one) => { jui = one; });
  while (!jui) await settled();
  await drainQueues();
  await ready;
  await advanceTo(50);
  await settled();
  await advanceTo(100);
  virtual.resetLogs();
  return { jui, canvas, mode: renderIn };
}

async function sendPointer(session, phase, y = 20) {
  virtual.actor = 'page';
  const sentAt = virtual.now;
  session.jui.inject((batch) => batch.pointer(Math.round(sentAt * 1000), phase, 0, 20 * 64, y * 64, 0, 0, phase === pointerPhase.up ? 0 : 1, 0));
  await drainQueues();
  virtual.actor = session.mode === 'worker' ? 'worker' : 'page';
  await settled();
  await drainQueues();
  return sentAt;
}

const workerSession = await startSession('worker');

// 1a. Both worker and page lose the frame for down and up (no frames from browser at all).
virtual.autoRaf = { worker: false, page: false };
virtual.coreMode.sendActionOnUp = true;
const downAt = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(downAt + 1200);
const downDelay = virtual.drawn[0] - downAt;
const upAt = await sendPointer(workerSession, pointerPhase.up);
await advanceTo(upAt + 1200);
const upDelay = virtual.actions[0]?.at - upAt;
const upDrawnDelay = virtual.drawn[1] - upAt;
console.log(`worker both-lost tap (owed=false then true): down drawn after ${downDelay} ms, up action after ${upDelay} ms, up drawn after ${upDrawnDelay} ms`);
assert.ok(downDelay <= owedAfter, `worker down picture took ${downDelay} ms`);
assert.ok(upDelay <= owedAfter, `worker up action took ${upDelay} ms`);
assert.ok(upDrawnDelay <= owedAfter, `worker up picture took ${upDrawnDelay} ms`);
assert.equal(pendingTimers().length, 0, 'no timer left at rest after lost tap');

// 1b. Down gets its worker rAF (owed resets to false), then up loses both worker and page rAF.
virtual.resetLogs();
virtual.autoRaf = { worker: true, page: true };
virtual.rafDelay = { worker: 23, page: 23 };
const okDownAt = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(okDownAt + 40);
const okDownDelay = virtual.drawn[0] - okDownAt;
virtual.autoRaf = { worker: false, page: false };
const lostUpAt = await sendPointer(workerSession, pointerPhase.up);
await advanceTo(lostUpAt + 1200);
const lostUpDelay = virtual.actions[0]?.at - lostUpAt;
console.log(`worker down-ok/up-both-lost tap: down drawn after ${okDownDelay} ms, up action after ${lostUpDelay} ms`);
assert.ok(okDownDelay <= virtual.rafDelay.worker, `worker down drew in ${okDownDelay} ms`);
assert.ok(lostUpDelay <= owedAfter, `worker up action after ok down took ${lostUpDelay} ms`);
assert.equal(pendingTimers().length, 0, 'no timer left at rest after down-ok/up-lost tap');

// 1c. With owed=true, worker's own rAF fires before fromPage('raf') resolves: late resolution does nothing.
virtual.resetLogs();
virtual.rafs = { worker: [], page: [] };
virtual.autoRaf = { worker: true, page: false };
virtual.rafDelay = { worker: 16, page: 16 };
const raceStart = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(raceStart + 100);
assert.equal(virtual.drawn[0] - raceStart, 16, 'worker rAF drew before page timeout');
assert.equal(virtual.drawn.length, 1, 'late page raf reply after worker rAF did not draw twice');
assert.equal(pendingTimers().length, 0, 'no timer left at rest after owed race');

// 2. Normal 60 Hz and 30 Hz frames: never ask page for raf, one frame per rAF.
for (const period of [16, 33]) {
  virtual.resetLogs();
  virtual.autoRaf = { worker: true, page: true };
  virtual.rafDelay = { worker: period, page: period };
  virtual.rafs = { worker: [], page: [] };
  // The browser's frames are back: the first of the worker's own ends the time in which the page gives them.
  await sendPointer(workerSession, pointerPhase.down);
  await advanceTo(virtual.now + 300);
  virtual.resetLogs();
  virtual.coreMode.againFrames = 3;
  const pageBefore = virtual.rafAsked.page;
  const start = await sendPointer(workerSession, pointerPhase.down);
  await advanceTo(start + 300);
  assert.equal(virtual.rafAsked.page, pageBefore, `period ${period} ms never fell back to page`);
  assert.equal(virtual.framesInSameRaf, 0, `period ${period} ms never drew twice in one rAF`);
  assert.equal(pendingTimers().length, 0, `period ${period} ms leaves no timer at rest`);
}

// 3. Stale worker rAF arriving late does not draw twice and resets owed to normal worker rAF.
virtual.resetLogs();
virtual.autoRaf = { worker: true, page: true };
virtual.rafDelay = { worker: 60, page: 16 };
const slowStart = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(slowStart + 100);
assert.equal(virtual.drawn.length, 1, 'late worker rAF did not draw a second time');
assert.ok(virtual.drawn[0] - slowStart <= owedAfter, `first draw after ${virtual.drawn[0] - slowStart} ms`);
virtual.resetLogs();
virtual.rafDelay = { worker: 16, page: 16 };
const pageBeforeRecovered = virtual.rafAsked.page;
const recoverStart = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(recoverStart + 100);
assert.equal(virtual.rafAsked.page, pageBeforeRecovered, 'after worker rAF returned, next frame uses worker rAF');

// 4. Worker rAF permanently dead, page rAF alive at 60 Hz: subsequent glide frames run at 60 Hz.
virtual.resetLogs();
virtual.autoRaf = { worker: false, page: true };
virtual.rafDelay = { worker: 16, page: 16 };
virtual.coreMode.againFrames = 4;
const glideStart = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(glideStart + 200);
assert.equal(virtual.drawn.length, 5, 'all glide frames drew');
assert.ok(virtual.drawn[0] - glideStart <= owedAfter, `first frame ${virtual.drawn[0] - glideStart} ms`);
for (let index = 2; index < virtual.drawn.length; index++) {
  assert.ok(virtual.drawn[index] - virtual.drawn[index - 1] <= virtual.rafDelay.page, `glide paced by page rAF: ${virtual.drawn}`);
}

// 4b. The browser holds its frames back because the graphics chip is behind: a frame taken without it waits for those before, none pile up.
const chipBehind = async (session, frameCost) => {
  virtual.resetLogs();
  virtual.autoRaf = { worker: false, page: false };
  let freeAt = virtual.now;
  let counted = 0;
  let mostWaiting = 0;
  virtual.chip = () => {
    for (; counted < virtual.drawn.length; counted++) freeAt = Math.max(freeAt, virtual.drawn[counted]) + frameCost;
    mostWaiting = Math.max(mostWaiting, Math.ceil((freeAt - virtual.now) / frameCost));
    return new Promise((resolve) => { after(freeAt - virtual.now, resolve); });
  };
  virtual.coreMode.againFrames = 8;
  const from = await sendPointer(session, pointerPhase.down);
  await advanceTo(from + 9 * Math.max(frameCost, 540) + 100);
  const drawn = [...virtual.drawn];
  virtual.chip = async () => {};
  virtual.coreMode.againFrames = 0;
  await advanceTo(virtual.now + 60000);
  return { drawn, mostWaiting };
};
{
  const { drawn, mostWaiting } = await chipBehind(workerSession, 120);
  assert.equal(drawn.length, 9, `all frames drew: ${drawn}`);
  for (let index = 1; index < drawn.length; index++) assert.ok(drawn[index] - drawn[index - 1] >= 120, `a frame went to a chip still busy with the last: ${drawn}`);
  assert.ok(mostWaiting <= 1, `${mostWaiting} frames waited for the chip`);
  const stuck = await chipBehind(workerSession, 1e6);
  assert.ok(stuck.drawn.length >= 8 && stuck.drawn[1] - stuck.drawn[0] <= chipWait + owedAfter, `a chip that never answers holds the page for 500 ms at most: ${stuck.drawn}`);
}

// 4c. A frame of the browser has the time at which the browser began it, a frame taken without the browser the time it is taken at.
const clocksOf = async (session, own) => {
  virtual.resetLogs();
  virtual.autoRaf = { worker: own, page: own };
  virtual.rafDelay = { worker: 16, page: 16 };
  virtual.stampBehind = 5;
  const from = await sendPointer(session, pointerPhase.move, own ? 30 : 31);
  await advanceTo(from + 100);
  virtual.stampBehind = 0;
  assert.ok(virtual.frameClocks.length > 0, 'a frame ran');
  return virtual.frameClocks.map(({ at, time }) => at * 1000 - time);
};
const clockChecks = async (session) => {
  const behind = [...await clocksOf(session, true), ...await clocksOf(session, false)];
  assert.deepEqual([behind[0], behind.at(-1)], [5000, 0], `${session.mode}: how far the clock of a frame is behind, given and taken`);
};
await clockChecks(workerSession);

// 5. Hidden page in worker mode (with owed reset to false, so `now: 1` arrives while hidden):
// draws nothing and asks no page rAF while hidden, leaves zero timers, answers on page rAF when shown.
virtual.resetLogs();
virtual.autoRaf = { worker: true, page: true };
virtual.rafDelay = { worker: 16, page: 16 };
const resetStart = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(resetStart + 30);
virtual.resetLogs();
virtual.rafs = { worker: [], page: [] };
virtual.autoRaf = { worker: false, page: false };
virtual.coreMode.againFrames = 2;
doc.hidden = true;
win.emit('visibilitychange');
const hiddenPageRafBefore = virtual.rafAsked.page;
const hiddenStart = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(hiddenStart + 1200);
assert.equal(virtual.drawn.length, 0, 'hidden worker page draws nothing');
assert.equal(pendingTimers().length, 0, 'hidden worker page leaves zero timers');
assert.equal(virtual.rafAsked.page, hiddenPageRafBefore, 'hidden worker page requests no page rAF');
virtual.autoRaf = { worker: false, page: true };
virtual.rafDelay = { worker: 16, page: 16 };
const shownAt = virtual.now;
doc.hidden = false;
win.emit('visibilitychange');
await advanceTo(shownAt + 200);
assert.ok(virtual.drawn[0] - shownAt <= virtual.rafDelay.page, `shown worker page waited ${virtual.drawn[0] - shownAt} ms instead of using page rAF`);
assert.equal(virtual.drawn.length, 3, 'shown worker page resumes and draws all frames');
assert.equal(pendingTimers().length, 0, 'no timer left at rest after resuming');

// 6. Frame lost mid-glide and mid-drag: taken in time and monotonic frame clock without jump back.
virtual.resetLogs();
virtual.autoRaf = { worker: false, page: false };
virtual.coreMode.againFrames = 3;
const dragStart = await sendPointer(workerSession, pointerPhase.move, 40);
await advanceTo(dragStart + 250);
assert.equal(virtual.drawn.length, 4, 'drag and glide frames drew with no browser frames');
for (let index = 1; index < virtual.frameClocks.length; index++) {
  const step = virtual.frameClocks[index].at - virtual.frameClocks[index - 1].at;
  assert.ok(step <= owedAfter, `mid-glide frame gap ${step} ms`);
  assert.ok(virtual.frameClocks[index].wall >= virtual.frameClocks[index - 1].wall, 'glide wall clock never jumps back');
  assert.ok(virtual.frameClocks[index].time >= virtual.frameClocks[index - 1].time, 'glide frame clock never jumps back');
}

// 7. After device loss in worker, frames come from the page's rAF when alive, and are taken in time when lost.
virtual.resetLogs();
virtual.autoRaf = { worker: false, page: true };
virtual.rafDelay = { worker: 16, page: 16 };
virtual.actor = 'worker';
virtual.loseDevice();
await advanceTo(virtual.now + 50);
await drainQueues();
virtual.resetLogs();
const pageBeforeLostRaf = virtual.rafAsked.page;
const afterLoss = await sendPointer(workerSession, pointerPhase.down);
await advanceTo(afterLoss + 30);
assert.ok(virtual.rafAsked.page > pageBeforeLostRaf, 'after device loss, page rAF is used');
assert.equal(virtual.drawn.length, 1, 'after device loss, frame arrives on page rAF');
virtual.resetLogs();
virtual.autoRaf = { worker: false, page: false };
const afterLossNoRaf = await sendPointer(workerSession, pointerPhase.up);
await advanceTo(afterLossNoRaf + 1200);
assert.ok(virtual.actions[0]?.at - afterLossNoRaf <= owedAfter, `after device loss with no rAF, action took ${virtual.actions[0]?.at - afterLossNoRaf} ms`);

// 7b. The page's frames after a device loss still wait for the chip, and have the time they are taken at.
{
  const { drawn, mostWaiting } = await chipBehind(workerSession, 120);
  assert.ok(drawn.length === 9 && mostWaiting <= 1, `after device loss ${mostWaiting} frames waited for the chip: ${drawn}`);
  assert.equal((await clocksOf(workerSession, true)).at(-1), 0, 'after device loss a frame of the page has the clock of the worker');
}

// 8. Main-thread mode: no frame from browser at all: taken in time, late page rAF does nothing, hidden pauses without timers.
workerSession.jui.stop();
const mainSession = await startSession('main');
virtual.autoRaf = { worker: false, page: false };
virtual.coreMode.sendActionOnUp = true;
const mainDown = await sendPointer(mainSession, pointerPhase.down);
await advanceTo(mainDown + 1200);
for (const stale of virtual.rafs.page.splice(0)) {
  virtual.actor = 'page';
  stale.callback(virtual.now);
}
await drainQueues();
assert.equal(virtual.drawn.length, 1, 'late page rAF after main timeout does nothing');
const mainUp = await sendPointer(mainSession, pointerPhase.up);
await advanceTo(mainUp + 1200);
const mainDownDelay = virtual.drawn[0] - mainDown;
const mainUpDelay = virtual.actions[0]?.at - mainUp;
console.log(`main both-lost tap: down drawn after ${mainDownDelay} ms, up action after ${mainUpDelay} ms`);
assert.ok(mainDownDelay <= owedAfter, `main down took ${mainDownDelay} ms`);
assert.ok(mainUpDelay <= owedAfter, `main up action took ${mainUpDelay} ms`);
assert.equal(pendingTimers('page').length, 0, 'main leaves no timer at rest');

virtual.resetLogs();
doc.hidden = true;
win.emit('visibilitychange');
const mainHidden = await sendPointer(mainSession, pointerPhase.down);
await advanceTo(mainHidden + 1200);
assert.equal(virtual.drawn.length, 0, 'hidden main page draws nothing');
assert.equal(pendingTimers('page').length, 0, 'hidden main page leaves zero timers');
doc.hidden = false;
win.emit('visibilitychange');
await advanceTo(mainHidden + 100 + 1200);
assert.equal(virtual.drawn.length, 1, 'shown main page draws after wait restarts');

virtual.coreMode.againFrames = 0;
await clockChecks(mainSession);
{
  const { drawn, mostWaiting } = await chipBehind(mainSession, 120);
  assert.ok(drawn.length === 9 && mostWaiting <= 1, `on the main thread ${mostWaiting} frames waited for the chip: ${drawn}`);
}

mainSession.jui.stop();

// 9. Safari: a worker's frames are a timer of 15 ms from its last one, of no screen; the page's come with the screen, stamped in whole ms. The worker
// draws on the page's. A screen of 60 Hz, counted: what it never showed, where it showed the same twice, and how far two steps in a row differ.
const behind = 12;
virtual.wholeStamps = true;
virtual.workerStart = 7;
const screen60 = 1000 / 59.94;
globalThis.CSS = { supports: () => true };
globalThis.crossOriginIsolated = false;
const appleSession = await startSession('worker');
assert.equal(straight, 0, 'what the page says before the worker runs is there for its first picture');
for (let round = 0; round < 5; round++) await settled(); // the port brings the buffer back
const safari = (pageFrame) => {
  let last = -Infinity;
  virtual.autoRaf = { worker: true, page: true };
  virtual.rafDelay = {
    worker: () => { last = Math.max(virtual.now, last + 15); return last - virtual.now; },
    page: () => (Math.floor(virtual.now / pageFrame + 1e-6) + 1) * pageFrame - virtual.now,
  };
};
const glide = async (frames, until, during) => {
  virtual.resetLogs();
  virtual.coreMode.againFrames = frames;
  const before = straight;
  const from = await sendPointer(appleSession, pointerPhase.down);
  assert.equal(straight, before + 1, 'a touch goes the way of the page\'s frames, and is there before the one that follows it');
  await during?.(from);
  await advanceTo(from + until);
  assert.equal(virtual.coreMode.againFrames, 0, 'the glide came to its end');
  return virtual.frameClocks.map(({ at, time }) => ({ at, time: time / 1000 }));
};
const onScreen = (pictures) => {
  const shown = [];
  for (let at = (Math.floor(pictures[0].at / screen60) + 1) * screen60; at <= pictures.at(-1).at + screen60 + 1e-3; at += screen60) shown.push(pictures.findLast((one) => one.at < at - 1e-6));
  const steps = shown.slice(1).map((one, index) => one.time - shown[index].time);
  return {
    neverShown: pictures.filter((one) => !shown.includes(one)).length,
    twice: steps.filter((step) => step === 0).length,
    unlike: Math.max(...steps.slice(2).map((step, index) => Math.abs(step - steps[index + 1]))),
  };
};
const restsNow = async (why) => {
  const asked = virtual.rafAsked.page + virtual.rafAsked.worker;
  const drawn = virtual.drawn.length;
  await advanceTo(virtual.now + 5000);
  assert.deepEqual([virtual.rafAsked.page + virtual.rafAsked.worker, virtual.drawn.length, pendingTimers().length], [asked, drawn, 0], why);
};

safari(screen60);
const even = await glide(300, 5100);
const seen = onScreen(even);
console.log(`Safari, 60 Hz: ${even.length} pictures, ${JSON.stringify(seen)}`);
assert.deepEqual([seen.neverShown, seen.twice], [0, 0], 'the screen shows each picture, and each once');
assert.ok(virtual.askedFirst >= 300, 'the next frame is asked for before this one is drawn');
assert.ok(even.every(({ at, time }) => Math.abs(at - time - behind - 0.5) < 1), 'the time of a picture is that of its frame, less what the finger is behind, and never ahead of the clock');
assert.ok(seen.unlike < 0.25, `two steps in a row differ by ${seen.unlike} ms of the time of the glide`);
await restsNow('nothing moves: no thread asks for a frame, no timer waits');

for (const rest of [1003, 1007, 1011, 1013, 1017]) {
  await advanceTo(virtual.now + rest);
  const [{ at, time }] = await glide(2, 100);
  assert.ok(Math.abs(time + behind - Math.floor(at)) < 0.01, 'after a rest the first stamp is taken as it is');
}

// 9b. Low Power Mode: the page's frames are half as many. The worker goes on by its own, as many as ever, and by the page's again once they are whole.
safari(2 * screen60);
const halved = await glide(120, 2400);
const halfAt = halved[20].at;
const own = halved.slice(20).filter(({ at }) => at < halfAt + 1200).length;
assert.ok(own >= 72, `${own} pictures in 1,200 ms`);
const closest = (pictures) => Math.min(...pictures.slice(1).map(({ at }, index) => at - pictures[index].at));
assert.ok(closest(halved.slice(20)) > 14.9, 'frames of the page draw nothing between those of the worker');
await restsNow('at rest in Low Power Mode too');
const stays = await glide(20, 400);
assert.ok(stays.at(-1).at - stays[0].at <= 20 * 16, 'the next glide begins with what the last one learned');
// The page is whole for ten frames and misses one, again and again: that is no reason to go back.
safari(screen60);
const missing = (every) => {
  const regular = virtual.rafDelay.page;
  virtual.rafDelay.page = () => {
    const delay = regular();
    return Math.round((virtual.now + delay) / screen60) % every ? delay : delay + screen60;
  };
};
missing(11);
const torn = await glide(120, 2400);
assert.ok(torn.at(-1).at - torn[0].at <= 120 * 15.1, 'ten whole frames are not enough');
// Every second frame is missed, from the step after the change on: it does not go back and forth.
await restsNow('at rest before frames that alternate');
for (let first = 9; first < 15; first++) {
  safari(screen60);
  await glide(40, 1000);
  const regular = virtual.rafDelay.page;
  let asked = 0;
  virtual.rafDelay.page = () => regular() + (asked++ < first || (asked - first) % 2 === 0 ? screen60 : 0);
  const pictures = (await glide(80, 2900)).slice(30);
  const own = pictures.slice(1).filter(({ at }, i) => at - pictures[i].at < 15.5).length;
  assert.ok(own < 4 || own > 45, [own, first].join(' pictures by frames of its own, long steps of the page: '));
}
// The worker's own frames fail too: the page's draw.
safari(2 * screen60);
virtual.dropRaf.worker = () => true;
const byHalf = await glide(10, 1000);
assert.ok(byHalf.at(-1).at - byHalf[0].at <= 10 * 4.1 * screen60, 'a worker without frames of its own draws on those of the page');
virtual.dropRaf.worker = () => false;
await restsNow('at rest after lost frames');
safari(screen60);
const whole = onScreen((await glide(120, 2100)).slice(20));
assert.deepEqual([whole.neverShown, whole.twice], [0, 0], 'the page has its frames again');

// A frame missed now and then is none of half the speed.
missing(5);
const some = onScreen(await glide(120, 2800));
assert.equal(some.neverShown, 0, 'the worker stays with the frames of the page');
safari(screen60);

// 9c. A page busy for 100 ms is not one of half the frames, and does not hold the drawing up for longer than a lost frame.
const stall = async (from, length) => {
  await advanceTo(from);
  virtual.stalled = [];
  virtual.autoRaf.page = false;
  const waiting = virtual.rafs.page.splice(0);
  await advanceTo(from + length);
  pagePostQueue.push(...virtual.stalled);
  virtual.stalled = null;
  virtual.autoRaf.page = true;
  waiting.forEach((one) => { one.at = virtual.now; });
  virtual.rafs.page.push(...waiting);
};
const busy = await glide(150, 2700, async (from) => {
  for (const at of [400, 700, 1000]) await stall(from + at, 100);
});
const gaps = busy.slice(1).map(({ at }, index) => at - busy[index].at);
assert.ok(Math.max(...gaps) <= owedAfter + 15, `${Math.max(...gaps)} ms without a picture`);
const between = busy.filter(({ at }) => at > busy[0].at + 1150);
const after100 = onScreen(between);
assert.deepEqual([after100.neverShown, after100.twice], [0, 0], 'after a busy page its frames are the worker\'s again at once');
await restsNow('at rest after a busy page');

// 9d. The page's thread stands still for good: the worker draws by its own frames.
const alone = await glide(60, 1100, async (from) => { await stall(from + 200, 800); });
assert.ok(alone.filter(({ at }) => at > alone[0].at + 300 && at < alone[0].at + 800).length >= 30, 'the drawing goes on without the page');

// A page that gives a frame every 50 ms only: the worker goes by its own.
await restsNow('at rest after a page that stood still');
safari(3 * screen60);
const slowPage = await glide(120, 2400);
assert.ok(slowPage.at(-1).at - slowPage[40].at <= 80 * 15.1, 'a slow page does not hold the drawing up');

// 9e. Neither thread is given a frame by the browser: the page answers after its 40 ms all the same.
await restsNow('at rest after a slow page');
safari(screen60);
await glide(30, 1000);
// A lost device changes nothing of that.
virtual.actor = 'worker';
virtual.loseDevice();
await advanceTo(virtual.now + 50);
const pictures = await glide(60, 1100);
const anew = onScreen(pictures);
assert.deepEqual([anew.neverShown, anew.twice], [0, 0], 'on a new device too the worker draws on the frames of the page');
assert.ok(pictures.some(({ at, time }) => at - time > 0.3), 'and with their stamps');
await restsNow('at rest on a new device');
virtual.rafs = { worker: [], page: [] };
virtual.autoRaf = { worker: false, page: false };
const lost = await glide(3, 400);
assert.ok(lost.length === 4 && lost[3].at - lost[0].at <= 3 * owedAfter, `${lost.map(({ at }) => at)}`);
// Nor do they come back: no picture waits for two of the page's 40 ms.
const none = await glide(12, 1100);
assert.ok(none.slice(1).every(({ at }, index) => at - none[index].at <= owedAfter + 1), `no frames at all: ${none.map(({ at }) => at)}`);

appleSession.jui.stop();
console.log('ok   frame_lost_test');
process.exit(0);
