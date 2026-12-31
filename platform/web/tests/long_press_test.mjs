// A finger that rests on the field being edited belongs to the browser (#290): it selects a word and opens its edit menu, and nothing may write to
// the textarea meanwhile, since that closes the menu. The core must not call the press a long one of its own, and learns the browser's word
// from `selectionchange`. Headless Chrome on Linux has no edit menu and selects nothing at a long press, so the test makes the
// selection, late enough for the core to have written its own first, and counts what is written into the textarea from the touch to a second after the lift. Then a copy takes the
// word, and a letter replaces it. A finger on a field that is not edited yet still gets the core's word, and one that rests on the page's
// scrollbar, beside the field that is edited, holds the bar.
// Usage: node long_press_test.mjs STAGE PROFILE ICD
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, frames, installClock, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const phoneMs = 1200;
const heldMs = 1800;
const restMs = 1000;
const barShownMs = 450;
// Longer than the page waits at most before it says that a finger still rests: 251 ms and three times 300.
const barRestMs = 1300;
const below = Array.from({ length: 40 }, (_, index) => `line${index}`);
const values = ['two cups of tea', 'one coffee'];
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const payMessages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['pay'] },
    { id: 'pay', component: 'Button', variant: 'primary', child: 'payText', action: { event: { name: 'pay' } } },
    { id: 'payText', component: 'Text', text: 'Pay' },
  ] } },
];
const payButtons = [['middle', 4, 1], ['back', 8, 3], ['forward', 16, 4]];
const otherMs = 300;
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['first', 'second', ...below] },
    ...below.map((id) => ({ id, component: 'Text', text: id })),
    { id: 'first', component: 'TextField', label: 'First', value: { '@path': '/first' } },
    { id: 'second', component: 'TextField', label: 'Second', value: { '@path': '/second' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { first: values[0], second: values[1] } } },
];
let failures = 0;

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} long press: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

const state = (session) => evaluate(session, `(() => { const { value, selectionStart, selectionEnd } = document.querySelector('textarea'); return { value, word: value.slice(selectionStart, selectionEnd) }; })()`);
const box = (session, index) => evaluate(session, `(() => { const { x, y, width, height } = document.querySelectorAll('[role=textbox]')[${index}].getBoundingClientRect(); return [x, y, width, height]; })()`);
const said = (session, index) => evaluate(session, `document.querySelectorAll('[role=textbox]')[${index}].textContent`);

const down = (session, x, y) => session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] });
const up = (session) => session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });

// Every write into the textarea from now on, with its time.
const watch = `(() => {
  const textarea = document.querySelector('textarea');
  const { get, set } = Object.getOwnPropertyDescriptor(HTMLTextAreaElement.prototype, 'value');
  window.writes = [];
  const note = (what) => writes.push(self.__juiClock.now() + ' ' + what);
  Object.defineProperty(textarea, 'value', { configurable: true, get() { return get.call(this); }, set(value) { note('value'); set.call(this, value); } });
  textarea.setSelectionRange = function (...range) { note('selection ' + range); HTMLTextAreaElement.prototype.setSelectionRange.apply(this, range); };
})()`;
const byBrowser = (from, to) => `HTMLTextAreaElement.prototype.setSelectionRange.call(document.querySelector('textarea'), ${from}, ${to})`;

async function edited(session, clock, first) {
  const [x, y, , height] = first;
  await down(session, x + 60, y + height * 0.65);
  await up(session);
  await until(session, `document.activeElement?.tagName === 'TEXTAREA' && document.activeElement.value === ${JSON.stringify(values[0])} && getComputedStyle(document.activeElement).pointerEvents === 'auto' || null`, 'the field that is edited');
  // On a busy machine the tap itself may have become a long press: the caret goes to the end, so that every word selected later is a new one.
  for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'End', code: 'End', windowsVirtualKeyCode: 35 });
  await until(session, `(({ selectionStart, value }) => selectionStart === value.length || null)(document.querySelector('textarea'))`, 'the caret at the end');
  await clock.advance(restMs);
  await frames(session, 2);
}

async function browserLeads(session, clock, first) {
  await edited(session, clock, first);
  await evaluate(session, watch);
  const line = await evaluate(session, `(({ top, height }) => top + height / 2)(document.querySelector('textarea').getBoundingClientRect())`);
  await down(session, first[0] + 60, line);
  await frames(session, 2);
  await clock.advance(phoneMs);
  await frames(session, 2);
  // Not the word under the finger, which would be the core's: an answer of the core that comes only with the lift would not show then.
  await evaluate(session, byBrowser(9, 11));
  await clock.advance(heldMs - phoneMs);
  await frames(session, 2);
  // A finger that then moves draws the browser's selection further: the core must not select along.
  await session.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x: first[0] + 120, y: line, id: 1 }] });
  await clock.advance(restMs);
  await frames(session, 2);
  await up(session);
  await clock.advance(restMs);
  await frames(session, 2);
  const writes = await evaluate(session, 'writes.splice(0)');
  check('nothing is written into the textarea', writes.length === 0, writes.join(', '));
  check('the browser\'s word stays', (await state(session)).word === 'of', (await state(session)).word);
  await session.send('Input.insertText', { text: 'and' });
  const wanted = 'two cups and tea';
  await until(session, `document.querySelectorAll('[role=textbox]')[0].textContent === '${wanted}' || null`, 'the new word').catch(() => {});
  check('a word typed then takes its place in the field too', (await state(session)).value === wanted && await said(session, 0) === wanted, `${(await state(session)).value}, ${await said(session, 0)}`);
}

async function coreLeads(session, clock, second) {
  const [x, y, , height] = second;
  await down(session, x + 30, y + height * 0.65);
  await frames(session, 2);
  await clock.advance(heldMs);
  await frames(session, 2);
  await up(session);
  const word = await until(session, `(() => { const { value, selectionStart, selectionEnd } = document.querySelector('textarea'); return value === ${JSON.stringify(values[1])} && selectionEnd > selectionStart ? value.slice(selectionStart, selectionEnd) : null; })()`, 'a word').catch(() => '');
  check('a finger that rests on a field not edited yet selects a word', word === 'one', word);
}

async function barLeads(session, clock, second) {
  const edge = await evaluate(session, 'innerWidth') - 5; // the page's bar, at the window's edge beside the field
  const top = () => evaluate(session, `document.querySelectorAll('[role=textbox]')[1].getBoundingClientRect().top`);
  const drag = async (x, from, to, held) => {
    await down(session, x, from);
    if (held) await clock.advance(held);
    for (let step = 1; step <= 6; step++) {
      await session.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x, y: from + (to - from) * step / 6, id: 1 }] });
      await clock.advance(16);
      await frames(session, 1);
    }
    await clock.advance(100);
    await up(session);
    await frames(session, 2);
  };
  await evaluate(session, `['pointermove', 'pointerdown'].forEach((type) => addEventListener(type, (event) => {
    if (type === 'pointerdown') window.shownFor = self.__juiClock.now() - window.movedAt;
    window.movedAt = event.timeStamp;
  }, true))`);
  await drag(100, 500, 460, 0);
  await clock.advance(restMs);
  await frames(session, 2);
  const at = await evaluate(session, `(({ top, height }) => top + height / 2)(document.querySelector('textarea').getBoundingClientRect())`);
  await drag(100, 500, 480, 0);
  await drag(100, 480, 500, 0);
  await down(session, edge, at);
  await frames(session, 2);
  const gap = await evaluate(session, 'window.shownFor');
  check('the scrollbar is pressed while it shows on the test clock', gap < barShownMs, `${gap} ms on the test clock after the last move`);
  const before = await top();
  await clock.advance(barRestMs);
  await frames(session, 2);
  for (let step = 1; step <= 6; step++) {
    await session.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x: edge, y: at + step * 7, id: 1 }] });
    await frames(session, 1);
  }
  await clock.advance(restMs);
  await frames(session, 2);
  const after = await top();
  await up(session);
  check('a finger that rests on the scrollbar beside the field moves the page with it', after < before - 40, `from ${before} to ${after}, pressed ${gap} ms after the last move`);
}

async function otherButtons(session, clock, port) {
  await session.send('Emulation.setTouchEmulationEnabled', { enabled: false });
  await session.send('Emulation.setDeviceMetricsOverride', { width: 800, height: 600, deviceScaleFactor: 1, mobile: false });
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/index.html?debug&protocol=protocol.wasm&stream=pay.jsonl&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}` });
  const pay = `[...document.querySelectorAll('[data-jui-a11y] [role=button]')].find((element) => (element.getAttribute('aria-label') || element.textContent) === 'Pay')`;
  await until(session, `${pay} || null`, 'the Pay button');
  // A same-document entry keeps Back on this page instead of leaving it.
  await evaluate(session, `history.pushState(null, '', '#pay'); window.downButtons = []; addEventListener('pointerdown', (event) => window.downButtons.push(event.button), true);`);
  const [x, y] = await evaluate(session, `(() => { const { x, y, width, height } = ${pay}.getBoundingClientRect(); return [x + width / 2, y + height / 2]; })()`);
  const actions = 'window.juiMessages.filter((message) => message.type === "action").length';
  const click = async (button, buttons) => {
    await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y, button: 'none', buttons: 0 });
    await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button, buttons, clickCount: 1 });
    await clock.advance(60);
    await frames(session, 1);
    await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button, buttons: 0, clickCount: 1 });
  };
  for (const [name, buttons, code] of payButtons) {
    const before = await evaluate(session, actions);
    await evaluate(session, 'window.downButtons = []');
    await click(name, buttons);
    await clock.advance(otherMs);
    await frames(session, 5);
    const seen = await evaluate(session, 'window.downButtons');
    const sent = await evaluate(session, actions) - before;
    check(`a ${name} click on Pay sends no action`, seen.includes(code) && sent === 0, `pointerdown ${JSON.stringify(seen)}, ${sent} actions`);
  }
  const before = await evaluate(session, actions);
  await click('left', 1);
  const arrived = await until(session, `${actions} === ${before + 1} || null`, 'the Pay action').catch(() => false);
  await clock.advance(otherMs);
  await frames(session, 5);
  const sent = await evaluate(session, actions) - before;
  check('a left click on Pay after them sends one action', Boolean(arrived) && sent === 1, `${sent} actions`);
}

async function main() {
  writeFileSync(join(stage, 'long_press.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(stage, 'pay.jsonl'), payMessages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    const clock = await installClock(session);
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 600, deviceScaleFactor: 2, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug&protocol=protocol.wasm&stream=long_press.jsonl&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}` });
    await until(session, `document.querySelectorAll('[role=textbox]').length === 2 || null`, 'both fields');
    const fields = [await box(session, 0), await box(session, 1)];
    await browserLeads(session, clock, fields[0]);
    await coreLeads(session, clock, fields[1]);
    await barLeads(session, clock, fields[1]);
    await otherButtons(session, clock, server.address().port);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
