import assert from 'node:assert/strict';

const winEvents = [];
globalThis.addEventListener = (type, fn, options) => winEvents.push({ type, fn, options });
globalThis.document = { scrollingElement: { scrollHeight: 1000, clientHeight: 500, parentElement: null }, body: {} };
globalThis.getComputedStyle = () => ({ overflowY: 'visible', overflowX: 'visible' });

const { tile } = await import('../js/tile.js');

function makeTarget() {
  const events = [];
  return {
    events,
    style: {},
    addEventListener(type, fn, options) { events.push({ type, fn, options }); },
  };
}

const canvas = Object.assign(makeTarget(), { parentElement: globalThis.document.scrollingElement });
const editorEl = makeTarget();
const editor = { element: editorEl, word: 1024 | 2048 | 4096 | 8192 };
const life = new AbortController();
tile({ ownCanvas: canvas, a11yMirror: { apply() {} }, ownConfig: {}, life, ownInput: { editor } });

for (const [name, list] of [['window', winEvents], ['canvas', canvas.events], ['editor', editorEl.events]]) {
  for (const entry of list) {
    if (entry.type === 'touchstart') {
      assert.equal(entry.options?.passive, true, `${name} touchstart must be passive`);
    }
    if (entry.type === 'wheel') {
      assert.equal(entry.options?.passive, true, `${name} wheel in tile.js must be passive`);
    }
    if (entry.type === 'touchmove') {
      assert.equal(entry.options?.passive, false, `${name} touchmove must stay non-passive because it prevents default`);
    }
  }
}

const start = canvas.events.find(({ type }) => type === 'touchstart').fn;
const move = canvas.events.find(({ type }) => type === 'touchmove').fn;
let prevented = 0;
start({ targetTouches: [{ clientX: 10, clientY: 100 }], preventDefault() { prevented++; } });
assert.equal(prevented, 0, 'touchstart never calls preventDefault');
move({ targetTouches: [{ clientX: 10, clientY: 140 }], cancelable: true, preventDefault() { prevented++; } });
assert.equal(prevented, 0, 'touchmove over a scrollable page with closed direction lets page scroll');

editor.word = 0;
start({ targetTouches: [{ clientX: 10, clientY: 100 }], preventDefault() { prevented++; } });
move({ targetTouches: [{ clientX: 10, clientY: 140 }], cancelable: true, preventDefault() { prevented++; } });
assert.equal(prevented, 1, 'touchmove when JUI owns the gesture still prevents default');

console.log('ok   touchstart and tile wheel listeners are passive; touchmove stays non-passive');
