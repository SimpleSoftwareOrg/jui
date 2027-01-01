// After a tap into a text field the next touch must land on an editable element, or a phone's browser has nothing to open its edit menu for
// (#290). Two fields under each other; a tap into the first, then into the second, then back, on a page with touch. After each tap the hidden
// textarea must lie over that field: as wide as the field, on its text line, the element under the finger, and with the field's text in it.
// A slow tap lifts when the textarea is already under the finger, so the browser gives its mouse events to the textarea: it must take the focus
// then too. Then a finger that comes down on the text line must reach the textarea and not the canvas. In Chrome, or with JUI_WEBKIT in Playwright's
// WebKit (webkit.sh), where a tap has no length. What neither can show is the edit menu itself: it belongs to Safari on iOS.
// The canvas is the whole page, as an application's. The first tap comes right after a flick: Chrome glides by itself after one, in real time, unless
// every move of the finger is taken from it, and a tap within that glide has no mousedown. The field would be edited without the focus. So the test asks
// whether the moves are taken, and where one is not it ends there, or it would wait for a click that does not come. Before the finger has left its
// place none may be taken. And none at all in a browser with `webkitTouchCallout`, which only WebKit for iOS has: it does not glide so, and gives up
// its own tap for a move that is taken. Neither browser here has that property, so the first page is given it.
// A finger that rests on the field being edited is the browser's (#290): at 400 ms, no sooner and no later, the page takes the press from the core, once,
// and the core neither selects nor writes. The word that the browser selects then is the core's too, and the lift changes nothing. A short tap there,
// and a finger that rests on a field that is not edited, stay the core's. What the core is told is read where the page writes its pointer records.
// Neither browser selects by itself under a resting finger, so the test does; in WebKit it sends that finger too.
// The clock, the timers and the frames are the test's (stepped.mjs).
// Usage: node touch_field_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve } from './browser.mjs';
import { frameMs, framesUntil, goOn, openPlan, tap, touch } from './stepped.mjs';
import { enum_pointer as pointerPhase, enum_text as textPhase } from '../js/records_layout.js';
import { installWebkitClock, launchWebkit, tapWebkit } from './webkit.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const webkit = Boolean(process.env.JUI_WEBKIT);
const answerFrames = 60;
const quick = 20;
const slow = 200;
const flickMoves = 8;
const restMs = 1200;
const yieldMs = 400;
const aFrame = 20;
const values = ['two cups of tea', 'one coffee'];
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['first', 'second'] },
    { id: 'first', component: 'TextField', label: 'First', value: { '@path': '/first' } },
    { id: 'second', component: 'TextField', label: 'Second', value: { '@path': '/second' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { first: values[0], second: values[1] } } },
];

const boxes = `(() => { const found = [...document.querySelectorAll('[role=textbox]')].map((each) => { const { x, y, width, height } = each.getBoundingClientRect(); return [x, y, width, height]; });
  return found.length === 2 && found.every((box) => box[2] > 0) ? JSON.stringify(found) : null; })()`;

// What lies over field `box`, in words; an empty text when the textarea is where a finger needs it.
const wrong = ([x, y, width, height], value) => `(() => {
  const textarea = document.querySelector('textarea');
  const box = textarea.getBoundingClientRect();
  if (document.activeElement !== textarea) return 'the textarea does not have the focus';
  if (textarea.value !== ${JSON.stringify(value)}) return 'the textarea holds ' + JSON.stringify(textarea.value);
  if (Math.abs(box.left - ${x}) > 1 || Math.abs(box.width - ${width}) > 1) return 'the textarea is ' + box.width + ' px wide from ' + box.left + ', the field ${width} from ${x}';
  if (box.top < ${y} || box.bottom > ${y + height} + 1) return 'the textarea lies from ' + box.top + ' to ' + box.bottom + ', the field from ${y} to ${y + height}';
  const under = document.elementFromPoint(${x + width / 2}, box.top + box.height / 2);
  return under === textarea ? '' : 'a finger on the text finds ' + under?.tagName;
})()`;

async function lies(session, clock, box, value) {
  await framesUntil(session, clock, `!${wrong(box, value)}`, answerFrames);
  return evaluate(session, wrong(box, value));
}

// Which moves of a finger the page takes from the browser: at its place, 5 px from it, and 40 px from it. The page sends them itself, as Playwright only taps.
const taken = `(() => {
  const canvas = document.querySelector('canvas');
  canvas.setPointerCapture = () => {};
  const point = (type, clientX) => canvas.dispatchEvent(new PointerEvent(type, { pointerType: 'touch', pointerId: 7, isPrimary: true, clientX, clientY: 500, bubbles: true }));
  const moves = [0, 5, 40].map((far) => {
    point(far ? 'pointermove' : 'pointerdown', 195 + far);
    return !canvas.dispatchEvent(new Event('touchmove', { bubbles: true, cancelable: true }));
  });
  point('pointercancel', 235);
  delete canvas.setPointerCapture;
  return moves.join();
})()`;

const asOnIos = `if (location.search.includes('&ios')) CSSStyleDeclaration.prototype.webkitTouchCallout = '';`;

// A quick finger over the space below the fields; the answer is how many of its moves the page did not take.
async function flick(session, clock) {
  await evaluate(session, `window.left = []; addEventListener('touchmove', (event) => window.left.push(event.defaultPrevented), { passive: true })`);
  let at = 1;
  await touch(session, clock, 'touchStart', 195, 500, at);
  for (let move = 1; move <= flickMoves; move++) await touch(session, clock, 'touchMove', 195, 500 - move * 40, at += frameMs / 1000);
  await touch(session, clock, 'touchEnd', 0, 0, at);
  const left = await evaluate(session, 'window.left.filter((mine) => !mine).length');
  return left ? `${left} of ${flickMoves} moves are left to the browser` : '';
}

// What the page tells the core of a finger, each with the time in its record, counted from the press, and of a selection; and what is written into the textarea.
const listening = `import('./js/main.js').then(({ RecordBatch: { prototype } }) => {
  const names = ${JSON.stringify(Object.fromEntries(Object.entries(pointerPhase).map(([name, phase]) => [phase, name])))};
  const { pointer, text } = prototype;
  let pressed = 0;
  Object.assign(window, { told: [], writes: [] });
  prototype.pointer = function (time, phase, ...more) {
    if (names[phase] === 'down') pressed = time;
    told.push(names[phase] + ' ' + Math.round((time - pressed) / 1000));
    return pointer.call(this, time, phase, ...more);
  };
  prototype.text = function (time, phase, start, end, ...more) {
    if (phase === ${textPhase.selection}) told.push('selection ' + start + '-' + end);
    return text.call(this, time, phase, start, end, ...more);
  };
  const textarea = document.querySelector('textarea');
  const { get, set } = Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype, 'value');
  Object.defineProperty(textarea, 'value', { configurable: true, get() { return get.call(this); }, set(value) { writes.push(value); set.call(this, value); } });
  textarea.setSelectionRange = function (...range) { writes.push(range.join('-')); HTMLTextAreaElement.prototype.setSelectionRange.apply(this, range); };
})`;
const afresh = 'told.length = writes.length = 0';
const word = `(({ value, selectionStart, selectionEnd }) => value.slice(selectionStart, selectionEnd))(document.querySelector('textarea'))`;

// One event of a finger that rests. Playwright's only taps: there the page sends it to what lies under it.
async function resting(session, clock, type, x, y) {
  if (!webkit) return touch(session, clock, type, x, y);
  const name = type === 'touchStart' ? 'pointerdown' : 'pointerup';
  await evaluate(session, `document.elementFromPoint(${x}, ${y}).dispatchEvent(new PointerEvent('${name}', { pointerType: 'touch', pointerId: 7, isPrimary: true,
    clientX: ${x}, clientY: ${y}, buttons: ${type === 'touchStart' ? 1 : 0}, bubbles: true, cancelable: true }))`);
  return clock.idle();
}

async function restsOnEdited(session, clock, finger, [x], check) {
  const line = await evaluate(session, `(({ top, height }) => top + height / 2)(document.querySelector('textarea').getBoundingClientRect())`);
  await evaluate(session, afresh);
  await finger(session, clock, x + 60, line, quick);
  await goOn(clock, restMs);
  const short = await evaluate(session, `told.map((each) => each.split(' ')[0]).join()`);
  check('a short tap on the edited field stays the core\'s', short === 'down,up' ? '' : `the core is told ${short}`);
  await evaluate(session, afresh);
  await resting(session, clock, 'touchStart', x + 60, line);
  // The record says 400 ms, and it comes then: the page could write that time at any other.
  await goOn(clock, yieldMs - aFrame);
  const before = await evaluate(session, 'told.join()');
  await goOn(clock, 2 * aFrame);
  const then = await evaluate(session, 'told.join()');
  await goOn(clock, restMs);
  const told = await evaluate(session, 'told.join()');
  check('a finger that rests on the edited field is taken from the core at 400 ms, once', before === 'down 0' && then === told && told === 'down 0,cancel 400' ? '' : `the core is told ${told}; ${yieldMs - aFrame} ms after the press ${before}, ${yieldMs + aFrame} ms after it ${then}`);
  // Not the word under the finger, which would be the core's. The browser tells of it in a frame of its own.
  await evaluate(session, `new Promise((resolve) => {
    document.addEventListener('selectionchange', () => resolve(true), { once: true });
    HTMLTextAreaElement.prototype.setSelectionRange.call(document.querySelector('textarea'), 9, 11);
  })`);
  await goOn(clock, restMs);
  const chosen = await evaluate(session, 'told.slice(2).join()');
  check('the core is told what the browser selects, while the finger rests', chosen === 'selection 9-11' ? '' : `it is told ${chosen || 'nothing'}`);
  await resting(session, clock, 'touchEnd', x + 60, line);
  await goOn(clock, restMs);
  const [writes, found] = await evaluate(session, `[writes.join(), ${word}]`);
  check('the core writes nothing under the browser\'s word, nor at the lift', writes === '' && found === 'of' ? '' : `written: ${writes || 'nothing'}, selected: "${found}"`);
  await session.send('Input.insertText', { text: 'and' });
  await goOn(clock, restMs);
  const text = await evaluate(session, `document.querySelector('[role=textbox]').textContent`);
  check('a typed word takes the place of the browser\'s in the core too', text === 'two cups and tea' ? '' : `"${text}"`);
}

async function restsElsewhere(session, clock, [x, y, , height], check) {
  await evaluate(session, afresh);
  await resting(session, clock, 'touchStart', x + 30, y + height * 0.65);
  await goOn(clock, restMs);
  const told = await evaluate(session, 'told.join()');
  check('a finger that rests on a field that is not edited stays the core\'s', told === 'down 0,move 251,move 501' ? '' : `the core is told ${told}`);
  await resting(session, clock, 'touchEnd', x + 30, y + height * 0.65);
  await goOn(clock, restMs);
  const found = await evaluate(session, word);
  check('and the core selects its word', found === 'one' ? '' : `"${found}"`);
}

async function main() {
  const base = join(stage, 'live', 'touch_field');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'group-0.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ page: true, renderIn: webkit ? 'auto' : 'worker', expectAdapter: webkit ? '' : 'swiftshader',
    protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session, version } = webkit ? await launchWebkit() : await launch(profile, icd);
  const failures = [];
  const check = (what, said) => {
    console.log(`${said ? 'FAIL' : 'ok  '} touch field: ${what}${said ? `: ${said}` : ''}`);
    if (said) failures.push(what);
  };
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 600, deviceScaleFactor: 2, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    const clock = await (webkit ? installWebkitClock : installClock)(session, { ownFrames: true });
    const finger = webkit ? tapWebkit : tap;
    const address = `http://127.0.0.1:${server.address().port}/plain/scenario.html?plan=live/touch_field/plan.json`;
    await (webkit ? session.context.addInitScript(asOnIos) : session.send('Page.addScriptToEvaluateOnNewDocument', { source: asOnIos }));
    await openPlan(session, clock, `${address}&ios`, `Boolean(${boxes})`);
    const left = await evaluate(session, taken);
    check('no move of a finger is taken from Safari on iOS', left === 'false,false,false' ? '' : `taken at 0, 5 and 40 px: ${left}`);
    await openPlan(session, clock, address, `Boolean(${boxes})`);
    const fields = JSON.parse(await evaluate(session, boxes));
    await evaluate(session, `window.touched = []; document.addEventListener('pointerdown', ({ target }) => window.touched.push(target.tagName), true)`);
    const moves = await evaluate(session, taken);
    check('only the moves of a finger that has left its place are taken from the browser', moves === 'false,false,true' ? '' : `taken at 0, 5 and 40 px: ${moves}`);
    if (!webkit) check('a flick leaves the browser nothing to glide with', await flick(session, clock));
    await evaluate(session, listening);
    const taps = !failures.length;
    if (taps) for (const [name, index, heldMs] of [['the first field', 0, quick], ['the second field', 1, slow], ['the first field again', 0, slow]]) {
      const [x, y, width, height] = fields[index];
      await finger(session, clock, x + width / 2, y + height * 0.65, heldMs);
      check(`a tap into ${name} lays the textarea over it`, await lies(session, clock, fields[index], values[index]));
      await evaluate(session, 'window.touched.length = 0');
      const line = await evaluate(session, `(({ top, height }) => top + height / 2)(document.querySelector('textarea').getBoundingClientRect())`);
      await finger(session, clock, x + width / 2, line, quick);
      const touched = await evaluate(session, 'window.touched.join()');
      check(`the next touch on ${name} reaches the textarea`, touched === 'TEXTAREA' ? '' : `it reaches ${touched}`);
    }
    if (taps) {
      await restsOnEdited(session, clock, finger, fields[0], check);
      await restsElsewhere(session, clock, fields[1], check);
    }
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`touch field in ${version ?? 'Chrome'}: ${failures.length ? `${failures.length} checks fail` : 'all checks hold'}`);
  process.exit(failures.length ? 1 : 0);
}

await main();
