// A finger that rests on the field being edited gets the browser's word, and the browser looks for it in the hidden textarea (#290): the letters
// there must lie under the letters that are drawn. Fields of one line, of several, in Cyrillic, and one that is scrolled, on a page that is
// scrolled too, as the club's phones show them. The word that is drawn at a place is the core's: its long press with the textarea out of the way.
// The browser's is what it selects by itself at the same place, by a double click the page does not hear of. In Chrome, or with JUI_WEBKIT in
// Playwright's WebKit (webkit.sh). Neither has an iPhone's gestures: they say where the letters lie, not what Safari's menu and handles do.
// The textarea's fonts are made only for a finger's first tap into a field, never for a mouse; until they are there the field is edited as always, and when
// they come a selected word stays selected. In Chrome the page draws in a worker, in WebKit without one (or in Chrome with FIELD_WORD_IN=main).
// The clock, the timers and the frames are the test's (stepped.mjs).
// Usage: node field_word_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve } from './browser.mjs';
import { arrives, goOn, openPlan, settle, step, tap } from './stepped.mjs';
import { enum_pointer as pointerPhase } from '../js/records_layout.js';
import { installWebkitClock, launchWebkit, tapWebkit } from './webkit.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const webkit = Boolean(process.env.JUI_WEBKIT);
const every = Number(process.env.FIELD_WORD_STEP || 12);
const restMs = 700;
const mostFrames = 1000;
const tappedAt = 50;
const line = 22;
const below = Array.from({ length: 30 }, (_, index) => `line${index}`);
const fields = [
  ['several lines', 'Doors open at nine, the first band plays at ten and the second one after midnight.\nТри бири на цената на две до полунощ, after that the prices of the evening hold.', { variant: 'longText' }],
  ['one line', 'two cups of tea and one coffee with milk', {}],
  ['Cyrillic', 'Петък вечер с музика до сутринта', {}],
  ['scrolled', 'The list of guests closes an hour before the doors open, write to us when somebody comes later', { scrolled: true }],
];
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const names = fields.map((_, index) => `field${index}`);
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['line0', 'line1', 'line2', ...names, ...below.slice(3)] },
    ...below.map((id) => ({ id, component: 'Text', text: id })),
    ...fields.map(([label, , { variant }], index) => ({ id: names[index], component: 'TextField', label, ...(variant ? { variant } : {}), value: { '@path': `/${names[index]}` } }))] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: Object.fromEntries(fields.map(([, value], index) => [names[index], value])) } },
];

const boxOf = (index) => `(({ x, y, width, height }) => [x, y, width, height])(document.querySelectorAll('[role=textbox]')[${index}].getBoundingClientRect())`;
const selected = `(({ value, selectionStart, selectionEnd }) => value.slice(selectionStart, selectionEnd).trim())(document.querySelector('textarea'))`;
// While `deaf` the page hears nothing of the mouse, nor of what the browser selects.
const deafness = `for (const type of ['pointerdown', 'pointerup', 'pointermove', 'mousedown', 'mouseup', 'selectionchange']) addEventListener(type, (event) => self.deaf && event.stopImmediatePropagation(), true)`;
const nextFrame = `new Promise((done) => { const { realRaf } = self.__juiClock; realRaf(() => realRaf(() => done(true))); })`;

async function mouseClick(session, x, y) {
  if (webkit) return session.page.mouse.click(x, y);
  for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mousePressed' ? 1 : 0, clickCount: 1 });
  return null;
}

async function doubleClick(session, x, y) {
  if (webkit) return session.page.mouse.dblclick(x, y);
  for (const clickCount of [1, 2]) for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', buttons: type === 'mousePressed' ? 1 : 0, clickCount });
  return null;
}

// What the browser selects at a place, or null when the textarea is not there; the page's own selection is put back.
async function browserWord(session, x, y) {
  if (!await evaluate(session, `document.elementFromPoint(${x}, ${y})?.tagName === 'TEXTAREA'`)) return null;
  await evaluate(session, `self.deaf = true; self.kept = (({ selectionStart, selectionEnd, scrollTop, scrollLeft }) => ({ selectionStart, selectionEnd, scrollTop, scrollLeft }))(document.querySelector('textarea'))`);
  await doubleClick(session, x, y);
  const word = await evaluate(session, selected);
  await evaluate(session, `(() => { const area = document.querySelector('textarea'); area.setSelectionRange(kept.selectionStart, kept.selectionEnd); Object.assign(area, { scrollTop: kept.scrollTop, scrollLeft: kept.scrollLeft }); return ${nextFrame}.then(() => { self.deaf = false; }); })()`);
  return word;
}

async function drawnWord(session, clock, x, y) {
  await evaluate(session, `document.querySelector('textarea').style.pointerEvents = 'none'`);
  await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] });
  await goOn(clock, restMs);
  await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
  await settle(clock);
  return evaluate(session, selected);
}

const fontsOf = `[...document.fonts].map(({ status }) => status).join()`;
const loaded = 'loaded,loaded,loaded';

// By mouse, then by a finger while the file that makes the fonts is held back.
async function beforeTheFonts(session, clock, finger, server, check) {
  const [, text] = fields[1];
  const [left, top, width, height] = await evaluate(session, boxOf(1));
  const [place, other] = [[left + width / 2, top + height - line], [left + 30, top + height - line]];
  const isEdited = `document.activeElement?.tagName === 'TEXTAREA' && document.activeElement.value === ${JSON.stringify(text)}`;
  const asked = () => server.requests.filter((url) => url.includes('/faces.js')).length;
  check('nobody asks for the fonts at the start', asked() || await evaluate(session, fontsOf));
  await mouseClick(session, ...other);
  await arrives(session, clock, isEdited);
  await settle(clock);
  check('nor for a mouse', asked() || await evaluate(session, fontsOf));
  if (!webkit) {
    await session.send('Input.insertText', { text: 'x' });
    await evaluate(session, nextFrame);
    await settle(clock);
    check('by mouse the textarea stays scrolled to the browser\'s caret, where an input method opens its window', await evaluate(session, `document.querySelector('textarea').scrollTop`) > 0 ? '' : 'it is scrolled back');
    for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'Backspace', code: 'Backspace', windowsVirtualKeyCode: 8 });
    await settle(clock);
  }
  let give;
  const held = new Promise((resolve) => { give = resolve; });
  server.before = (url) => url.endsWith('/faces.js') && held;
  await finger(session, clock, ...place);
  await within(session, clock, asked);
  check('for a finger the renderer asks for the file that makes them', asked() ? '' : `not in ${mostFrames} frames, the page has ${await evaluate(session, fontsOf) || 'none'}`);
  if (!asked()) return give();
  const area = `document.querySelector('textarea')`;
  const select = (word) => evaluate(session, `((area) => area.setSelectionRange(area.value.indexOf('${word}'), area.value.indexOf('${word}') + ${word.length}))(${area})`);
  for (const [word, instead] of [['cups', 'mugs'], ['mugs', 'cups']]) {
    await select(word);
    await step(clock, 3);
    await session.send('Input.insertText', { text: instead });
    await step(clock, 3);
    const seen = await evaluate(session, `${area}.value`);
    check(`without the fonts a word can be written over: ${instead}`, seen.startsWith(`two ${instead} of`) ? '' : seen);
  }
  await select('coffee');
  await step(clock, 3);
  await evaluate(session, `self.writes = 0; ${area}.setSelectionRange = function (...range) { self.writes++; HTMLTextAreaElement.prototype.setSelectionRange.apply(this, range); }`);
  check('the fonts are still held back', await evaluate(session, fontsOf));
  give();
  const came = await within(session, clock, async () => await evaluate(session, fontsOf) === loaded);
  check('the fonts come when the file does', came ? '' : `not in ${mostFrames} frames, the page has ${await evaluate(session, fontsOf) || 'none'}`);
  await settle(clock);
  const after = await evaluate(session, `[${selected}, self.writes].join()`);
  check('a word selected before the fonts came stays selected, and nobody writes the selection again', after === 'coffee,0' ? '' : after);
  await evaluate(session, `delete ${area}.setSelectionRange`);
}

// Frames of the test, each with two of the browser's own beside it, until the page says so; false when it does not in `mostFrames`.
async function within(session, clock, holds) {
  for (let frames = 0; frames < mostFrames; frames++) {
    if (await holds()) return true;
    await step(clock);
    await evaluate(session, nextFrame);
  }
  return false;
}

// The third line of a wrapped field under a finger; the browser scrolls by itself; then the same line by mouse and by a finger again.
async function thirdLine(session, clock, finger, check) {
  const [left, top, width, height] = await evaluate(session, boxOf(0));
  const place = [left + 60, top + height - line - line];
  const scrolled = (to) => evaluate(session, `((area) => { ${to === undefined ? '' : `area.scrollTop = ${to};`} return Math.round(area.scrollTop); })(document.querySelector('textarea'))`);
  const isLaid = (wanted) => within(session, clock, () => evaluate(session, `(document.querySelector('textarea').style.pointerEvents === 'auto') === ${wanted}`));
  await finger(session, clock, ...place);
  await isLaid(true);
  await settle(clock);
  const there = await scrolled();
  await scrolled(0);
  const back = await within(session, clock, async () => await scrolled() === there);
  check('when the browser scrolls by itself under a finger, the line comes back', there > line && back ? '' : `at ${await scrolled()}, not ${there}`);
  await goOn(clock, restMs);
  await mouseClick(session, place[0] + 120, place[1]);
  const byMouse = await isLaid(false);
  await settle(clock);
  // What is left of the scroll offset is the browser's affair: it may cut it to nothing.
  await scrolled(0);
  await evaluate(session, nextFrame);
  await goOn(clock, restMs);
  await finger(session, clock, place[0] + 60, place[1]);
  const again = await isLaid(true);
  await settle(clock);
  const now = await scrolled();
  check('a finger, the mouse and a finger again on one line: the line is there', byMouse && again && now === there ? '' : `at ${now}, not ${there}; by mouse ${byMouse}, laid again ${again}`);
}

async function press(session, clock, key) {
  for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key, code: key, windowsVirtualKeyCode: 35 });
  await settle(clock);
}

// The words of one line from left to right, each with the first and the last place where the core finds it. One that is found at a single place may
// lie at its edge: it is left out.
async function wordsOf(session, clock, [left, , width], top, ready) {
  const words = [];
  for (let x = left + every; x < left + width - 24; x += every) {
    await ready();
    const word = await drawnWord(session, clock, x, top);
    if (!words.length || words.at(-1).word !== word) words.push({ word, from: x, to: x });
    words.at(-1).to = x;
  }
  return words.filter(({ word, from, to }) => to > from && /^[\p{L}\d]+$/u.test(word));
}

async function main() {
  const base = join(stage, 'live', 'field_word');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'group-0.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ renderIn: webkit ? 'auto' : process.env.FIELD_WORD_IN || 'worker', expectAdapter: webkit ? '' : 'swiftshader', theme: 'ant',
    protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session, version } = webkit ? await launchWebkit() : await launch(profile, icd);
  let failures = 0;
  const check = (what, said) => {
    console.log(`${said ? 'FAIL' : 'ok  '} field word: ${what}${said ? `: ${said}` : ''}`);
    failures += said ? 1 : 0;
  };
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 700, deviceScaleFactor: 3, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    const clock = await (webkit ? installWebkitClock : installClock)(session, { ownFrames: true, lateFiles: true });
    const finger = webkit ? tapWebkit : tap;
    await openPlan(session, clock, `http://127.0.0.1:${server.address().port}/plain/scenario.html?plan=live/field_word/plan.json`, `document.querySelectorAll('[role=textbox]').length === ${fields.length}`);
    await evaluate(session, deafness);
    const before = await evaluate(session, boxOf(0));
    await evaluate(session, `window.runner.then((runner) => runner.inject({ pointer: [${pointerPhase.scroll}, 0, ${[100, 300, 0, 40].map((css) => css * 3 * 64)}, 0, 0] }))`);
    await settle(clock);
    check('the page is scrolled', (await evaluate(session, boxOf(0)))[1] < before[1] - 20 ? '' : `from ${before}`);
    await beforeTheFonts(session, clock, finger, server, check);
    await thirdLine(session, clock, finger, check);
    for (const [index, [label, , { scrolled, variant }]] of fields.entries()) {
      const box = await evaluate(session, boxOf(index));
      await finger(session, clock, box[0] + box[2] / 2, box[1] + box[3] - line);
      await arrives(session, clock, `document.activeElement?.tagName === 'TEXTAREA' && document.activeElement.value === ${JSON.stringify(fields[index][1])}`);
      await settle(clock);
      const last = await evaluate(session, `(({ top, height }) => top + height / 2)(document.querySelector('textarea').getBoundingClientRect())`);
      const lines = variant ? Math.round((box[3] - (await evaluate(session, boxOf(1)))[3]) / line) + 1 : 1;
      const first = last - (lines - 1) * line;
      const tapped = await browserWord(session, tappedAt, last);
      const drawn = await drawnWord(session, clock, tappedAt, last);
      check(`${label}: the word after the first tap`, tapped === drawn ? '' : `"${drawn}" is drawn, the browser finds "${tapped}"`);
      const ready = async () => { if (scrolled) await press(session, clock, 'End'); };
      const wrong = [];
      const table = [];
      for (let row = 0; row < lines; row++) {
        const top = first + row * line;
        for (const { word, from, to } of await wordsOf(session, clock, box, top, ready)) {
          const x = (from + to) / 2;
          if (scrolled) await ready();
          else await finger(session, clock, x, top);
          await settle(clock);
          const found = await browserWord(session, x, top);
          table.push(`${row + 1}:${Math.round(x)} ${word}${found === word ? '' : ` -> ${found}`}`);
          if (found !== word) wrong.push(`at ${Math.round(x)} in line ${row + 1} "${word}" is drawn, the browser finds "${found}"`);
        }
      }
      if (process.env.FIELD_WORD_TABLE) console.log(table.join('\n'));
      check(`${label}: ${table.length} words, each under the finger`, table.length < 4 ? `only ${table.length} words found` : wrong.join('; '));
    }
    const look = await evaluate(session, `(({ fontSize, color, backgroundColor, caretColor }) => [fontSize, color, backgroundColor, caretColor].join(' '))(getComputedStyle(document.querySelector('textarea')))`);
    const unseen = 'rgba(0, 0, 0, 0)';
    check('the letters of the textarea are 16 px, or iOS zooms in, and nobody sees them', look === ['16px', unseen, unseen, unseen].join(' ') ? '' : look);
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`field word in ${version ?? 'Chrome'}: ${failures ? `${failures} checks fail` : 'all checks hold'}`);
  process.exit(failures ? 1 : 0);
}

await main();
