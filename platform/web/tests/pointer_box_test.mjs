// A finger's merged moves are one record each, and the canvas is measured once until something may have moved it. The clock and the timers are
// the test's, and what the page has sent to its worker is taken at once, from the port and then from the worker's own messages.
import assert from 'node:assert/strict';
import { receiveMessageOnPort } from 'node:worker_threads';
import { ownTimers, turn } from './own_timers.mjs';

const timers = ownTimers();
timers.install();
const answerMs = 10;

// What an event has set going is done, with a timer that it has set.
async function settled() {
  await turn();
  timers.run(answerMs);
  await turn();
}

const listeners = (store = new Map()) => ({
  listeners: store,
  addEventListener(type, fn, options) {
    const list = store.get(type) || [];
    list.push({ fn, options });
    store.set(type, list);
    const signal = typeof options === 'object' ? options?.signal : null;
    signal?.addEventListener?.('abort', () => {
      const idx = list.findIndex((entry) => entry.fn === fn);
      if (idx >= 0) list.splice(idx, 1);
    });
  },
  removeEventListener(type, fn) {
    const list = store.get(type);
    const idx = list?.findIndex((entry) => entry.fn === fn) ?? -1;
    if (idx >= 0) list.splice(idx, 1);
  },
  dispatch(type, event = {}) {
    for (const { fn } of [...(store.get(type) || [])]) fn(event);
  },
});

function makeEl(tag) {
  const target = listeners();
  let rect = { x: 10, y: 20, left: 10, top: 20, right: 310, bottom: 220, width: 300, height: 200 };
  let rectReads = 0;
  return Object.assign(target, {
    tagName: tag.toUpperCase(),
    style: {},
    dataset: {},
    children: [],
    childNodes: [],
    className: '',
    clientWidth: 300,
    clientHeight: 200,
    offsetWidth: 300,
    setAttribute() {},
    getAttribute: () => null,
    removeAttribute() {},
    append() {},
    prepend() {},
    after() {},
    before() {},
    remove() {},
    focus() {},
    blur() {},
    contains: () => false,
    querySelectorAll: () => [],
    closest: () => null,
    setPointerCapture() {},
    transferControlToOffscreen: () => ({}),
    getBoundingClientRect() { rectReads++; return rect; },
    setRect(left, top) { rect = { x: left, y: top, left, top, right: left + 300, bottom: top + 200, width: 300, height: 200 }; },
    reads: () => rectReads,
    resetReads: () => { rectReads = 0; },
  });
}

const winTarget = listeners();
const docTarget = listeners();
const viewTarget = Object.assign(listeners(), { offsetTop: 0, height: 600, scale: 1 });
let resizeCallback;

Object.assign(globalThis, {
  self: globalThis,
  top: globalThis,
  window: winTarget,
  crossOriginIsolated: false,
  CSS: { supports: () => false },
  devicePixelRatio: 1,
  addEventListener: winTarget.addEventListener.bind(winTarget),
  removeEventListener: winTarget.removeEventListener.bind(winTarget),
  matchMedia: () => ({ matches: false, addEventListener() {}, removeEventListener() {} }),
  ResizeObserver: class ResizeObserver {
    constructor(cb) { resizeCallback = cb; }
    observe() {}
    disconnect() {}
  },
  visualViewport: viewTarget,
  screen: { width: 800, height: 600 },
  location: { hash: '', href: 'http://localhost/' },
  history: { pushState() {}, replaceState() {}, back() {} },
  document: Object.assign(docTarget, {
    baseURI: 'http://localhost/',
    hidden: false,
    activeElement: null,
    head: makeEl('head'),
    body: makeEl('body'),
    documentElement: { clientWidth: 800, clientHeight: 600 },
    scrollingElement: { clientHeight: 600, scrollHeight: 600 },
    createElement: makeEl,
  }),
  Worker: class FakeWorker {
    constructor() { this.onmessage = null; }
    postMessage(data) {
      if (data.type === 'loaded') queueMicrotask(() => this.onmessage?.({ data }));
      if (data.type === 'probe') queueMicrotask(() => this.onmessage?.({ data: { type: 'probe', gpu: true } }));
      if (data.type === 'start') port = data.inputIn;
      if (data.portBuffer) straight.push(data);
    }
    terminate() {}
  },
});
Object.defineProperty(globalThis, 'navigator', {
  configurable: true,
  value: { onLine: true, userAgent: '', platform: 'Linux', maxTouchPoints: 5 },
});

let port;
const straight = [];
const { kind, pointerPhase, recordLength, startJui } = await import('../js/main.js');
const canvas = makeEl('canvas');
const jui = await startJui(canvas, { renderIn: 'worker', startLine: false });

function takePointers() {
  const pointers = [];
  const next = () => receiveMessageOnPort(port)?.message ?? straight.shift();
  for (let came = next(); came; came = next()) {
    const { portBuffer, portLength } = came;
    const chunk = new Uint8Array(portBuffer, 0, portLength).slice();
    port.postMessage({ portBuffer }, [portBuffer]);
    for (let at = 0; at < chunk.length; at += recordLength(chunk, at)) {
      const view = new DataView(chunk.buffer, chunk.byteOffset + at);
      if (view.getUint32(4, true) === kind.pointer) {
        pointers.push({
          time: Number(view.getBigUint64(16, true)),
          phase: view.getUint32(24, true),
          x: view.getInt32(32, true) / 64,
          y: view.getInt32(36, true) / 64,
        });
      }
    }
  }
  return pointers;
}

const move = (samples) => ({
  pointerType: 'touch',
  pointerId: 1,
  isPrimary: true,
  buttons: 1,
  clientX: samples.at(-1)[0],
  clientY: samples.at(-1)[1],
  timeStamp: samples.at(-1)[2],
  getCoalescedEvents: () => samples.map(([clientX, clientY, timeStamp]) => ({ clientX, clientY, timeStamp })),
});

await settled();
takePointers();

canvas.dispatch('pointermove', move([[110, 120, 1], [112, 122, 2], [114, 124, 3], [116, 126, 4]]));
await settled();
let first = takePointers();
assert.equal(first.length, 4, 'each coalesced move emits one record');
assert.deepEqual(first.map(({ x, y, time }) => [x, y, time]), [[100, 100, 1000], [102, 102, 2000], [104, 104, 3000], [106, 106, 4000]]);

canvas.resetReads();
canvas.dispatch('pointermove', move([[120, 130, 5], [122, 132, 6], [124, 134, 7], [126, 136, 8]]));
await settled();
assert.equal(canvas.reads(), 0, 'steady coalesced pointermove performs no getBoundingClientRect');
assert.equal(takePointers().length, 4);

assert.equal((winTarget.listeners.get('scroll') || []).length, 0, 'does not add scroll listener to window');
const docScroll = (docTarget.listeners.get('scroll') || []).find(({ options }) => options?.capture && options?.passive);
assert.ok(docScroll, 'document listens for scroll in capture passive mode');

canvas.setRect(50, 80);
docTarget.dispatch('scroll');
canvas.resetReads();
canvas.dispatch('pointermove', move([[150, 180, 9], [160, 190, 10], [170, 200, 11]]));
await settled();
assert.equal(canvas.reads(), 1, 'after scroll, coalesced pointermove reads box once for the batch');
assert.deepEqual(takePointers().map(({ x, y }) => [x, y]), [[100, 100], [110, 110], [120, 120]]);

canvas.setRect(15, 25);
winTarget.dispatch('resize');
canvas.resetReads();
canvas.dispatch('pointermove', move([[115, 125, 12]]));
await settled();
assert.equal(canvas.reads(), 1, 'after window resize, box is renewed once');
assert.deepEqual(takePointers().map(({ x, y }) => [x, y]), [[100, 100]]);

canvas.setRect(30, 40);
canvas.resetReads();
resizeCallback?.();
canvas.dispatch('pointermove', move([[130, 140, 13]]));
await settled();
assert.equal(canvas.reads(), 1, 'after ResizeObserver, box is renewed once');
assert.deepEqual(takePointers().map(({ x, y }) => [x, y]), [[100, 100]]);

canvas.setRect(5, 60);
canvas.resetReads();
viewTarget.dispatch('resize');
canvas.dispatch('pointermove', move([[105, 160, 14]]));
await settled();
assert.equal(canvas.reads(), 1, 'after visualViewport resize, box is renewed once');
assert.deepEqual(takePointers().map(({ x, y }) => [x, y]), [[100, 100]]);

canvas.setRect(70, 90);
canvas.resetReads();
canvas.dispatch('pointerdown', { pointerType: 'touch', pointerId: 1, isPrimary: true, button: 0, buttons: 1, clientX: 170, clientY: 190, timeStamp: 15, offsetX: 100 });
canvas.dispatch('pointermove', move([[172, 192, 16], [174, 194, 17]]));
canvas.dispatch('pointerup', { pointerType: 'touch', pointerId: 1, isPrimary: true, button: 0, buttons: 0, clientX: 174, clientY: 194, timeStamp: 18 });
await settled();
assert.equal(canvas.reads(), 1, 'pointerdown refreshes box once; subsequent moves reuse it');
assert.deepEqual(takePointers().map(({ phase, x, y }) => [phase, x, y]), [[pointerPhase.down, 100, 100], [pointerPhase.move, 102, 102], [pointerPhase.move, 104, 104], [pointerPhase.up, 104, 104]]);

jui.stop();
assert.equal((docTarget.listeners.get('scroll') || []).length, 0, 'stop removes scroll invalidation listener');
console.log('ok   coalesced pointermove emits one record each and reuses cached canvas box until changed');
process.exit(0);
