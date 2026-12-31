import assert from 'node:assert/strict';

let counts = null;
const bump = (name) => { if (counts) counts[name] = (counts[name] || 0) + 1; };
const totalOps = (record) => Object.values(record).reduce((sum, count) => sum + count, 0);

function makeStyle(tag) {
  const store = {};
  return new Proxy(store, {
    get(target, prop) {
      if (prop === 'cssText') return target.cssText || '';
      return target[prop] ?? '';
    },
    set(target, prop, value) {
      if (prop === 'cssText' || prop === 'cursor' || prop === 'left' || prop === 'top' || prop === 'width' || prop === 'height'
        || prop === 'pointerEvents' || prop === 'zIndex' || prop === 'contain' || prop === 'maxHeight' || prop === 'translate') {
        bump(`style.set:${tag}.${String(prop)}`);
      } else {
        bump(`style.set:${tag}.${String(prop)}`);
      }
      target[prop] = String(value);
      return true;
    },
  });
}

function makeListeners(store = new Map()) {
  return {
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
      for (const { fn } of [...(store.get(type) || [])]) fn({ preventDefault() {}, stopPropagation() {}, ...event });
    },
  };
}

let hostRef = null;
let textareaRef = null;
let activeEl = null;
let canvasY = 0;
let created = 0;
let timers = [];
let captureTimers = false;
let nextTimerId = 1;
let renderWorker = null;
const sentActions = [];
const realSetTimeout = globalThis.setTimeout;
const realClearTimeout = globalThis.clearTimeout;
const realNow = performance.now.bind(performance);
let fakeNow = 0;

function makeNode(tag) {
  const attrs = new Map();
  let text = '';
  let readOnlyVal = true;
  let inputModeVal = '';
  const style = makeStyle(tag);
  const node = Object.assign(makeListeners(), {
    tagName: tag.toUpperCase(),
    nodeType: 1,
    style,
    dataset: {},
    children: [],
    childNodes: [],
    parentElement: null,
    id: '',
    value: '',
    className: '',
    selectionStart: 0,
    selectionEnd: 0,
    setSelectionRange() {},
    clientWidth: 390,
    clientHeight: 844,
    offsetWidth: 390,
    isContentEditable: false,
    get textContent() { bump('read:textContent'); return text; },
    set textContent(value) { bump('write:textContent'); text = String(value); },
    get readOnly() { return readOnlyVal; },
    set readOnly(value) { bump('write:readOnly'); readOnlyVal = !!value; },
    get inputMode() { return inputModeVal; },
    set inputMode(value) { bump('write:inputMode'); inputModeVal = String(value); },
    setAttribute(name, value) {
      bump(`write:attr:${name}`);
      if (name === 'data-jui-a11y') hostRef = node;
      attrs.set(name, String(value));
    },
    getAttribute(name) { return attrs.has(name) ? attrs.get(name) : null; },
    hasAttribute(name) { return attrs.has(name); },
    removeAttribute(name) { bump(`write:rmAttr:${name}`); attrs.delete(name); },
    getBoundingClientRect() {
      bump('read:getBoundingClientRect');
      return { x: 0, y: canvasY, left: 0, top: canvasY, right: 390, bottom: canvasY + 844, width: 390, height: 844 };
    },
    append(...items) {
      bump('write:append');
      for (const item of items) {
        if (typeof item === 'string') { node.childNodes.push({ nodeType: 3, data: item }); continue; }
        if (item.parentElement) item.parentElement.removeChild(item);
        item.parentElement = node;
        node.children.push(item);
        node.childNodes.push(item);
      }
    },
    prepend(item) {
      bump('write:prepend');
      node.childNodes.unshift(typeof item === 'string' ? { nodeType: 3, data: item } : item);
    },
    insertBefore(item, ref) {
      bump('write:insertBefore');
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
    remove() { bump('write:remove'); node.parentElement?.removeChild(node); },
    after() {},
    before() {},
    replaceWith(next) {
      bump('write:replaceWith');
      const parent = node.parentElement;
      if (!parent) return;
      const idx = parent.children.indexOf(node);
      if (idx >= 0) parent.children[idx] = next;
      const cidx = parent.childNodes.indexOf(node);
      if (cidx >= 0) parent.childNodes[cidx] = next;
      next.parentElement = parent;
      node.parentElement = null;
    },
    focus() { bump('write:focus'); activeEl = node; },
    blur() { bump('write:blur'); if (activeEl === node) activeEl = null; },
    contains(other) {
      for (let cur = other; cur; cur = cur.parentElement) if (cur === node) return true;
      return false;
    },
    closest(selector) {
      bump('read:closest');
      for (let cur = node; cur; cur = cur.parentElement) {
        if (selector === '[tabindex]' && cur.hasAttribute('tabindex')) return cur;
        if (selector === '[role=grid]' && cur.getAttribute('role') === 'grid') return cur;
        if (selector === '[role=button]' && cur.getAttribute('role') === 'button') return cur;
      }
      return null;
    },
    querySelectorAll(selector) {
      bump('read:querySelectorAll');
      const out = [];
      const walk = (el) => {
        for (const child of el.children) {
          if (selector === '[tabindex]' && child.hasAttribute('tabindex')) out.push(child);
          if (selector === '[data-id]' && child.dataset.id !== undefined) out.push(child);
          walk(child);
        }
      };
      walk(node);
      return out;
    },
    setPointerCapture() {},
    transferControlToOffscreen: () => ({}),
  });
  return node;
}

const docTarget = Object.assign(makeListeners(), {
  baseURI: 'http://localhost/',
  hidden: false,
  get activeElement() { bump('read:activeElement'); return activeEl; },
  head: makeNode('head'),
  body: makeNode('body'),
  documentElement: { clientWidth: 390, clientHeight: 844 },
  scrollingElement: { clientHeight: 844, scrollHeight: 844 },
  createElement(tag) {
    bump('write:createElement');
    created++;
    const node = makeNode(tag);
    if (tag === 'textarea') textareaRef = node;
    return node;
  },
});

const winTarget = makeListeners();
Object.assign(globalThis, {
  self: globalThis,
  top: globalThis,
  window: winTarget,
  crossOriginIsolated: false,
  devicePixelRatio: 1,
  addEventListener: winTarget.addEventListener.bind(winTarget),
  removeEventListener: winTarget.removeEventListener.bind(winTarget),
  matchMedia: () => { bump('read:matchMedia'); return { matches: false, addEventListener() {}, removeEventListener() {} }; },
  ResizeObserver: class ResizeObserver { observe() {} disconnect() {} },
  visualViewport: Object.assign(makeListeners(), { offsetTop: 0, height: 844, scale: 1 }),
  screen: { width: 390, height: 844 },
  location: { hash: '', href: 'http://localhost/' },
  history: { pushState() {}, replaceState() {}, back() {} },
  getSelection: () => ({ selectAllChildren() {} }),
  getComputedStyle: () => { bump('read:getComputedStyle'); return { zIndex: '0' }; },
  CloseWatcher: class FakeWatcher { destroy() {} },
  document: docTarget,
  Worker: class FakeWorker {
    constructor() { this.onmessage = null; }
    postMessage(data) {
      if (data.type === 'loaded') queueMicrotask(() => this.onmessage?.({ data }));
      if (data.type === 'probe') queueMicrotask(() => this.onmessage?.({ data: { type: 'probe', gpu: true } }));
      if (data.type === 'start') {
        renderWorker = this;
        const port = data.input;
        port.onmessage = ({ data: msg }) => {
          if (msg.portBuffer) {
            sentActions.push(new Uint8Array(msg.portBuffer, 0, msg.portLength).slice());
            port.postMessage({ portBuffer: msg.portBuffer }, [msg.portBuffer]);
          }
        };
        port.start?.();
      }
    }
    terminate() {}
  },
});
Object.defineProperty(globalThis, 'navigator', {
  configurable: true,
  value: { onLine: true, userAgent: '', platform: 'Linux', maxTouchPoints: 5 },
});

performance.now = () => fakeNow;
globalThis.setTimeout = (fn, delay = 0, ...args) => {
  if (captureTimers) {
    const id = nextTimerId++;
    timers.push({ id, delay, fn: () => fn(...args) });
    return id;
  }
  return realSetTimeout(fn, delay, ...args);
};
globalThis.clearTimeout = (id) => {
  const idx = timers.findIndex((entry) => entry.id === id);
  if (idx >= 0) timers.splice(idx, 1);
  else realClearTimeout(id);
};

const { flag, kind, recordLength, roles, startJui } = await import('../js/main.js');
const buttonRole = roles.indexOf('button');
const dialogRole = roles.indexOf('dialog');
const textboxRole = roles.indexOf('textbox');
const makeRow = (id, y = id * 40, name = `Row ${id}`, flags = flag.focusable) => ({
  id, parent: 0, order: id, role: buttonRole, flags, rect: [0, y, 390, 40], position: [], name, value: '', description: '',
});
const findId = (id) => hostRef.children.find((child) => child.id === `jui-node-${id}`);

const canvas = makeNode('canvas');
const jui = await startJui(canvas, { renderIn: 'worker', startLine: false });
renderWorker.onmessage({ data: { type: 'drawn' } });
for (let tries = 0; tries < 50 && !hostRef; tries++) await new Promise((resolve) => realSetTimeout(resolve, 10));
assert.ok(hostRef, 'a11y host mounted after drawn');
assert.match(hostRef.style.cssText, /contain:strict/, 'a11y host uses contain:strict');

// Initial visible rows mounted at rest.
renderWorker.onmessage({ data: { type: 'a11y', nodes: Array.from({ length: 20 }, (_, idx) => makeRow(idx + 1, idx * 40)), focused: 0, covered: false } });
await new Promise((resolve) => realSetTimeout(resolve, 30));
const row1 = findId(1);
assert.ok(row1, 'initial row 1 mounted');

// Drain any remaining initial setup, then switch to deterministic timer capture.
captureTimers = true;
timers = [];

// Start touch drag (pointerdown refreshes box once; count strictly during the 60 drag frames).
canvas.dispatch('pointerdown', { pointerType: 'touch', pointerId: 1, isPrimary: true, button: 0, buttons: 1, clientX: 195, clientY: 600, timeStamp: 100, offsetX: 195 });
const createdAtDragStart = created;
counts = {};

for (let frame = 1; frame <= 60; frame++) {
  const shift = frame * 20;
  canvas.dispatch('pointermove', {
    pointerType: 'touch',
    pointerId: 1,
    isPrimary: true,
    buttons: 1,
    clientX: 195,
    clientY: 600 - (frame % 40) * 5,
    timeStamp: 100 + frame * 16,
    getCoalescedEvents: () => [
      { clientX: 195, clientY: 600 - (frame % 40) * 5 - 1, timeStamp: 100 + frame * 16 - 4 },
      { clientX: 195, clientY: 600 - (frame % 40) * 5, timeStamp: 100 + frame * 16 },
    ],
  });
  renderWorker.onmessage({ data: { type: 'selection', text: '' } });
  renderWorker.onmessage({ data: { type: 'cursor', code: frame % 2 ? 256 : 0 } });
  renderWorker.onmessage({ data: { type: 'ime', x: 0, y: 0, width: 1, height: 1, edit: 0, seen: frame } });
  const nodes = [];
  if (frame <= 20) nodes.push({ ...makeRow(frame), flags: flag.removed });
  nodes.push(makeRow(100 + frame, 800, `Row ${100 + frame}`));
  for (let vis = 21; vis <= 40; vis++) nodes.push(makeRow(vis, vis * 40 - shift, `Row ${vis}`));
  renderWorker.onmessage({ data: { type: 'a11y', nodes, focused: 0, covered: false } });
}

const dragOps = counts;
counts = null;
assert.equal(totalOps(dragOps), 0, `expected 0 DOM reads/writes during 60 drag frames, saw ${JSON.stringify(dragOps)}`);
assert.equal(created, createdAtDragStart, 'no DOM elements created during 60 drag frames');

// Logically removed row 1 ignores screen reader activation while dragging.
const beforeClick = sentActions.length;
row1.dispatch('click', { target: row1 });
await new Promise((resolve) => realSetTimeout(resolve, 10));
const hasA11yAction = (chunks) => chunks.some((chunk) => {
  for (let at = 0; at < chunk.length; at += recordLength(chunk, at)) {
    if (new DataView(chunk.buffer, chunk.byteOffset + at).getUint32(4, true) === kind.a11y_action) return true;
  }
  return false;
});
assert.equal(hasA11yAction(sentActions.slice(beforeClick)), false, 'removed row sends no a11y action while dragging');

// Touch release schedules delayed drain; worker reporting gliding (256) cancels it with 0 DOM ops.
counts = {};
canvas.dispatch('pointerup', { pointerType: 'touch', pointerId: 1, isPrimary: true, button: 0, buttons: 0, clientX: 195, clientY: 500, timeStamp: 1100 });
assert.ok(timers.some((entry) => entry.delay === 64), 'pointerup waits 64 ms before draining so gliding can cancel');
renderWorker.onmessage({ data: { type: 'cursor', code: 256 } });
assert.equal(timers.some((entry) => entry.delay === 64), false, 'cursor gliding cancels pending drain timer');
const glideTransitionOps = counts;
counts = null;
assert.equal(totalOps(glideTransitionOps), 0, `expected 0 DOM reads/writes on touchEnd->glide transition, saw ${JSON.stringify(glideTransitionOps)}`);

// Exceptions still run immediately during drag/glide: dialog, focused control, protected field, and editing ime.
renderWorker.onmessage({ data: { type: 'a11y', nodes: [
  { id: 500, parent: 0, order: 500, role: dialogRole, flags: 0, rect: [10, 10, 100, 100], position: [], name: 'Alert', value: '', description: '' },
  { id: 501, parent: 0, order: 501, role: textboxRole, flags: flag.focusable | flag.protected, rect: [10, 120, 100, 30], position: [], name: 'PIN', value: '', description: '' },
  { id: 502, parent: 0, order: 502, role: buttonRole, flags: flag.focusable | flag.focused, rect: [10, 160, 100, 30], position: [], name: 'OK', value: '', description: '' },
], focused: 502, covered: false } });
assert.ok(findId(500), 'dialog mounts immediately during glide');
assert.ok(findId(501), 'protected textbox mounts immediately during glide');
assert.ok(findId(502), 'focused button mounts immediately during glide');
renderWorker.onmessage({ data: { type: 'ime', x: 12, y: 124, width: 90, height: 22, edit: { text: 'a', start: 1, end: 1, flags: 0 }, seen: 61 } });
assert.equal(textareaRef.readOnly, false, 'editing ime enables textarea immediately during glide');
assert.equal(textareaRef.style.left, '12px', 'editing ime places textarea left immediately during glide');
assert.equal(textareaRef.style.top, '124px', 'editing ime places textarea top immediately during glide');

// Glide ends -> deferred additions, moves and removals drain cleanly.
renderWorker.onmessage({ data: { type: 'cursor', code: 0 } });
for (let guard = 0; guard < 100 && timers.length; guard++) {
  const due = timers.splice(0);
  due.forEach(({ fn }) => fn());
}
assert.equal(findId(1), undefined, 'deferred removed row leaves DOM after glide ends');
assert.ok(findId(160), 'deferred added row mounts after glide ends');

// Review fault 2: capture scroll on document and resize on window invalidate box via resetBox(); host must realign without tile.js.
canvasY = 200;
docTarget.dispatch('scroll');
renderWorker.onmessage({ data: { type: 'a11y', nodes: [makeRow(161, 40, 'At200')], focused: 502, covered: false } });
assert.equal(hostRef.style.top, '200px', 'host starts at canvas y=200');

canvasY = 50;
docTarget.dispatch('scroll');
renderWorker.onmessage({ data: { type: 'a11y', nodes: [makeRow(162, 40, 'Scrolled')], focused: 502, covered: false } });
assert.equal(hostRef.style.top, '50px', 'document scroll realigns a11y host on next update');

canvasY = 120;
winTarget.dispatch('resize');
renderWorker.onmessage({ data: { type: 'a11y', nodes: [
  { id: 503, parent: 0, order: 503, role: dialogRole, flags: 0, rect: [0, 0, 80, 80], position: [], name: 'Resized', value: '', description: '' },
], focused: 502, covered: false } });
assert.equal(hostRef.style.top, '120px', 'window resize realigns a11y host on urgent update');

jui.stop();
performance.now = realNow;
globalThis.setTimeout = realSetTimeout;
globalThis.clearTimeout = realClearTimeout;
console.log('ok   60-frame drag performs 0 DOM reads/writes apart from focus/dialog/keyboard exceptions');
process.exit(0);
