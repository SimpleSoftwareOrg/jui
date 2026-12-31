import assert from 'node:assert/strict';

const listeners = () => ({
  addEventListener() {},
  removeEventListener() {},
});

let rectReads = 0;
let rectTop = 0;
let textareaRef = null;
const viewListeners = [];
let hostRef = null;
let fakeOffset = 0;
let nodeCost = 0;
let captureZeroTimers = false;
const zeroTimers = [];
const realNow = performance.now.bind(performance);
const realSetTimeout = globalThis.setTimeout;
const realClearTimeout = globalThis.clearTimeout;
let nextTimerId = 1;

function makeNode(tag) {
  const attrs = new Map();
  const node = Object.assign(listeners(), {
    tagName: tag.toUpperCase(),
    nodeType: 1,
    style: {},
    dataset: {},
    children: [],
    childNodes: [],
    parentElement: null,
    id: '',
    textContent: '',
    value: '',
    selectionStart: 0,
    selectionEnd: 0,
    setSelectionRange() {},
    clientWidth: 300,
    clientHeight: 200,
    offsetWidth: 300,
    isContentEditable: false,
    setAttribute(name, value) {
      if (name === 'data-jui-a11y') hostRef = node;
      if (name === 'tabindex') fakeOffset += nodeCost;
      attrs.set(name, String(value));
    },
    getAttribute(name) { return attrs.has(name) ? attrs.get(name) : null; },
    hasAttribute(name) { return attrs.has(name); },
    removeAttribute(name) { attrs.delete(name); },
    getBoundingClientRect: () => { rectReads++; return { x: 0, y: rectTop, left: 0, top: rectTop, right: 300, bottom: rectTop + 200, width: 300, height: 200 }; },
    append(...items) {
      for (const item of items) {
        if (typeof item === 'string') { node.childNodes.push({ nodeType: 3, data: item }); continue; }
        if (item.parentElement) item.parentElement.removeChild(item);
        item.parentElement = node;
        node.children.push(item);
        node.childNodes.push(item);
      }
    },
    prepend(item) { node.childNodes.unshift(typeof item === 'string' ? { nodeType: 3, data: item } : item); },
    insertBefore(item, ref) {
      if (item.parentElement) item.parentElement.removeChild(item);
      item.parentElement = node;
      const idx = ref ? node.children.indexOf(ref) : node.children.length;
      node.children.splice(idx < 0 ? node.children.length : idx, 0, item);
      node.childNodes = node.children.slice();
    },
    removeChild(item) {
      const idx = node.children.indexOf(item);
      if (idx >= 0) node.children.splice(idx, 1);
      const cidx = node.childNodes.indexOf(item);
      if (cidx >= 0) node.childNodes.splice(cidx, 1);
      item.parentElement = null;
    },
    remove() { node.parentElement?.removeChild(node); },
    after() {},
    before() {},
    focus() {},
    blur() {},
    contains(other) {
      for (let cur = other; cur; cur = cur.parentElement) if (cur === node) return true;
      return false;
    },
    closest() { return null; },
    querySelectorAll() { return []; },
    setPointerCapture() {},
    transferControlToOffscreen: () => ({}),
  });
  return node;
}

const workers = [];
Object.assign(globalThis, {
  self: globalThis,
  top: globalThis,
  window: listeners(),
  crossOriginIsolated: false,
  devicePixelRatio: 1,
  addEventListener() {},
  removeEventListener() {},
  matchMedia: () => ({ matches: false, addEventListener() {}, removeEventListener() {} }),
  ResizeObserver: class ResizeObserver { observe() {} disconnect() {} },
  visualViewport: {
    offsetTop: 0,
    height: 600,
    scale: 1,
    addEventListener(type, fn) { if (type === 'resize') viewListeners.push(fn); },
    removeEventListener() {},
  },
  screen: { width: 800, height: 600 },
  location: { hash: '', href: 'http://localhost/' },
  history: { pushState() {}, replaceState() {}, back() {} },
  getSelection: () => ({ selectAllChildren() {} }),
  CloseWatcher: class FakeWatcher { destroy() {} },
  document: Object.assign(listeners(), {
    baseURI: 'http://localhost/',
    hidden: false,
    activeElement: null,
    head: makeNode('head'),
    body: makeNode('body'),
    documentElement: { clientWidth: 800, clientHeight: 600 },
    scrollingElement: { clientHeight: 600, scrollHeight: 600 },
    createElement(tag) {
      const node = makeNode(tag);
      if (tag === 'textarea') textareaRef = node;
      return node;
    },
  }),
  Worker: class FakeWorker {
    constructor() { this.onmessage = null; workers.push(this); }
    postMessage(data) {
      if (data.type === 'loaded') queueMicrotask(() => this.onmessage?.({ data }));
      if (data.type === 'probe') queueMicrotask(() => this.onmessage?.({ data: { type: 'probe', gpu: true } }));
      if (data.type === 'start') this.started = true;
    }
    terminate() {}
  },
});
Object.defineProperty(globalThis, 'navigator', {
  configurable: true,
  value: { onLine: true, userAgent: '', platform: 'Linux', maxTouchPoints: 5 },
});

performance.now = () => realNow() + fakeOffset;
globalThis.setTimeout = (fn, delay = 0, ...args) => {
  if (captureZeroTimers && delay === 0) {
    const id = nextTimerId++;
    zeroTimers.push({ id, fn: () => fn(...args) });
    return id;
  }
  return realSetTimeout(fn, delay, ...args);
};
globalThis.clearTimeout = (id) => {
  const idx = zeroTimers.findIndex((entry) => entry.id === id);
  if (idx >= 0) zeroTimers.splice(idx, 1);
  else realClearTimeout(id);
};

const { flag, roles, startJui } = await import('../js/main.js');
const buttonRole = roles.indexOf('button');
const dialogRole = roles.indexOf('dialog');
const makeRow = (id, y = id * 20) => ({
  id, parent: 0, order: id, role: buttonRole, flags: flag.focusable, rect: [0, y, 200, 20], position: [], name: `Row ${id}`, value: '', description: '',
});

const canvas = makeNode('canvas');
// What a host sees when it is told: how many of the rows stand.
const seenByHost = [];
const rowsUp = () => (hostRef ? hostRef.children.filter((child) => Number(child.dataset.id) >= 100).length : 0);
const jui = await startJui(canvas, { renderIn: 'worker', startLine: false, onMessage: (source, { type }) => { if (type === 'a11y') seenByHost.push(rowsUp()); } });
const renderWorker = workers.find((worker) => worker.started);
assert.ok(renderWorker);

renderWorker.onmessage({ data: { type: 'a11y', nodes: [
  { id: 1, parent: 0, order: 0, role: dialogRole, flags: 0, rect: [0, 0, 100, 100], position: [], name: 'EarlyDialog', value: '', description: '' },
  makeRow(50, 10),
], focused: 0, covered: false } });
for (let index = 0; index < 10; index++) {
  renderWorker.onmessage({ data: { type: 'a11y', nodes: [makeRow(100 + index, 20 + index)], focused: 0, covered: false } });
}
renderWorker.onmessage({ data: { type: 'a11y', nodes: [makeRow(50, 99)], focused: 0, covered: false } });

// Review fault 4: empty Uint8Array while a11y.js has not loaded resets box cache and calls editor.place().
assert.ok(textareaRef, 'hidden textarea created');
renderWorker.onmessage({ data: { type: 'ime', x: 10, y: 20, width: 80, height: 20, edit: { text: 'hi', start: 0, end: 0, flags: 0 }, seen: 1 } });
rectTop = 50;
rectReads = 0;
viewListeners.forEach((fn) => fn());
assert.equal(rectReads, 1, 'empty Uint8Array before a11y.js loads resets box cache and re-places editor');
assert.equal(textareaRef.style.top, '70px', 'editor moves to updated canvas box before a11y.js loads');

await new Promise((resolve) => realSetTimeout(resolve, 60));
assert.equal(Boolean(hostRef), false, 'a11y.js must not load before the first drawn message');

captureZeroTimers = true;
nodeCost = 1.5;
renderWorker.onmessage({ data: { type: 'drawn' } });
for (let tries = 0; tries < 50 && !hostRef; tries++) await new Promise((resolve) => realSetTimeout(resolve, 10));
await new Promise((resolve) => realSetTimeout(resolve, 10));
assert.ok(hostRef, 'a11y.js loads after drawn');

const findId = (id) => hostRef.children.find((child) => child.id === `jui-node-${id}`);
assert.ok(findId(1), 'urgent dialog from queued update mounts immediately when a11y.js arrives');

const mountedSync = hostRef.children.filter((child) => Number(child.dataset.id) >= 100).length;
assert.equal(Math.max(...seenByHost), 0, 'no row stands yet');
assert.equal(mountedSync, 0, `queued non-urgent updates must not drain synchronously in one microtask (mounted ${mountedSync})`);

let maxTurnMs = 0;
for (let guard = 0; guard < 50 && zeroTimers.length; guard++) {
  const due = zeroTimers.splice(0);
  const start = fakeOffset;
  due.forEach(({ fn }) => fn());
  maxTurnMs = Math.max(maxTurnMs, fakeOffset - start);
}
assert.ok(maxTurnMs <= 4, `expected each drain turn <= 4 ms, saw ${maxTurnMs.toFixed(2)} ms`);
assert.equal(hostRef.children.filter((child) => Number(child.dataset.id) >= 100).length, 10, 'all queued rows mount after drain');
assert.equal(findId(50)?.style.top, '99px', 'queued updates coalesce in order');
assert.equal(seenByHost.at(-1), 10, 'the host is told once more when everything that waited stands: it may show its page only then');

jui.stop();
performance.now = realNow;
globalThis.setTimeout = realSetTimeout;
globalThis.clearTimeout = realClearTimeout;
console.log('ok   a11y.js loads only after drawn and drains queued updates in <= 4 ms turns');
process.exit(0);
