// The accessibility mirror's file comes after the first picture, and what waited for it goes in turns. The clock and the timers are the test's.
import assert from 'node:assert/strict';
import { ownTimers, time, turn } from './own_timers.mjs';

const listeners = () => ({
  addEventListener() {},
  removeEventListener() {},
});

let rectReads = 0;
let rectTop = 0;
let textareaRef = null;
const viewListeners = [];
let hostRef = null;
let hostCame;
const mirror = new Promise((resolve) => { hostCame = resolve; });
let nodeCost = 0; // the time that one row takes
let written = 0;
const timers = ownTimers();
timers.install();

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
      if (name === 'data-jui-a11y') hostCame(hostRef = node);
      if (name === 'tabindex') { written += 1; time.now += nodeCost; }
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
  CSS: { supports: () => false },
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

// Whoever asked for the file before has it when the test has it, by either name (query in main.js).
timers.run(60);
await Promise.all([import('../js/a11y.js'), import('../js/a11y.js?1')]);
await turn();
assert.equal(Boolean(hostRef), false, 'a11y.js must not load before the first drawn message');

nodeCost = 1.5;
renderWorker.onmessage({ data: { type: 'drawn' } });
await mirror;
await turn();

const findId = (id) => hostRef.children.find((child) => child.id === `jui-node-${id}`);
assert.ok(findId(1), 'urgent dialog from queued update mounts immediately when a11y.js arrives');

const mountedSync = hostRef.children.filter((child) => Number(child.dataset.id) >= 100).length;
assert.equal(Math.max(...seenByHost), 0, 'no row stands yet');
assert.equal(mountedSync, 0, `queued non-urgent updates must not drain synchronously in one microtask (mounted ${mountedSync})`);

let most = 0;
for (let before = written; timers.next(); before = written) most = Math.max(most, written - before);
assert.ok(most > 0 && most <= 2, `2 rows are the 2 ms of a turn: one drained ${most}`);
assert.equal(hostRef.children.filter((child) => Number(child.dataset.id) >= 100).length, 10, 'all queued rows mount after drain');
assert.equal(findId(50)?.style.top, '99px', 'queued updates coalesce in order');
assert.equal(seenByHost.at(-1), 10, 'the host is told once more when everything that waited stands: it may show its page only then');

jui.stop();
timers.restore();
console.log('ok   a11y.js loads only after drawn and drains queued updates in turns of at most 2 rows');
process.exit(0);
