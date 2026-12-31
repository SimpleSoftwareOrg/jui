// Tab into an obscured field and the letters at once, before the core has said which field is next (#1916). Its answers come 250 ms late here,
// as on a busy page, so nothing depends on luck. While a letter of a password is typed, the element that a keyboard and an extension read as
// text never holds it; no letter is lost, doubled or put into another field, by Tab and by Shift and Tab, in both directions.
// The clock, the timers and the frames are the test's (stepped.mjs): 250 ms are 15 frames.
// Usage: node tab_password_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { openPlan, pass } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const answerFrames = 90;
const folder = webgl ? 'tab-password-gl' : 'tab-password';
const late = 250;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const four = ['first', 'before', 'secret', 'after'];
const messagesOf = (names) => [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: [...names, ...names.map((id) => `${id}_shown`)] },
    ...names.map((id) => ({ id, component: 'TextField', label: id, value: { '@path': `/${id}` }, ...(id === 'secret' && { variant: 'obscured' }) })),
    ...names.map((id) => ({ id: `${id}_shown`, component: 'Text', text: { '@path': `/${id}` } }))] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: Object.fromEntries(names.map((id) => [id, ''])) } },
];

// Every answer of the core reaches the page late, in its order; and what the textarea held after each input is written down.
const slow = `(() => {
  const timers = self;
  let native = Worker.prototype;
  while (!Object.hasOwn(native, 'onmessage')) native = Object.getPrototypeOf(native);
  const { set } = Object.getOwnPropertyDescriptor(native, 'onmessage');
  Object.defineProperty(Worker.prototype, 'onmessage', { set(handler) { set.call(this, (event) => (window.late ? timers.setTimeout(() => handler(event), window.late) : handler(event))); } });
  window.held = [];
  window.masked = [];
  document.addEventListener('input', ({ target }) => (target.type === 'password' ? masked : held).push(target.value), true);
})()`;
const boxesOf = (names) => `(() => { const found = [...document.querySelectorAll('[role=textbox]')].map((each) => { const { x, y, width, height } = each.getBoundingClientRect(); return [x + width / 2, y + height * 0.65]; });
  return found.length === ${names.length} && found.every(([x]) => x > 0) ? JSON.stringify(found) : null; })()`;
const stateOf = (names) => `JSON.stringify({ takes: document.activeElement.type ?? document.activeElement.tagName, textarea: document.querySelector('textarea.jui-input').value, input: document.querySelector('input.jui-input')?.value ?? '',
  held: held.join('|'), masked: masked.join('|'), shown: [...document.querySelectorAll('[data-id]')].filter((each) => each.role !== 'textbox' && !each.children.length).slice(-${names.length}).map((each) => each.textContent).join('|') })`;

// from: the field that is tapped; first: what is typed there; keys: the Tabs (8: with Shift); then the letters, all without a pause.
// beside: a press where no field is comes before the Tabs. gaps: the pause before each Tab. astray: a wrong guess would give the letters to the
// password input. unsure: the page is made to expect a plain field; then the letters stand in the textarea until the core answers, and no longer.
const plays = [
  { what: 'Tab from a plain field into the obscured one', from: 1, first: 'ab', keys: [0], shown: '|ab|3xy|', takes: 'password' },
  { what: 'Shift and Tab from a plain field into the obscured one', from: 3, first: 'ab', keys: [8], shown: '||3xy|ab', takes: 'password' },
  { what: 'Tab twice into the obscured one', from: 0, first: 'ab', keys: [0, 0], shown: 'ab||3xy|', takes: 'password' },
  { what: 'Tab from the obscured field into a plain one', from: 2, first: 'ab', keys: [0], shown: '||ab|3xy', takes: 'textarea' },
  { what: 'Shift and Tab from the obscured field into a plain one', from: 2, first: 'ab', keys: [8], shown: '|3xy|ab|', takes: 'textarea' },
  { what: 'Tab from a plain field into a plain one', from: 0, first: 'ab', keys: [0], shown: 'ab|3xy||', takes: 'textarea' },
  { what: 'Tab twice over the obscured one', from: 1, first: 'ab', keys: [0, 0], shown: '|ab||3xy', takes: 'textarea' },
  { what: 'Tab into the obscured field and back', from: 1, first: 'ab', keys: [0, 8], shown: '|3xy||', takes: 'textarea' },
  { what: 'Tab where the page expects another field', from: 1, first: 'ab', keys: [0], shown: '|ab|3xy|', takes: 'password', unsure: true },
  { what: 'Shift and Tab from the canvas, the obscured field is the last', names: ['before', 'secret'], keys: [8], shown: '|3xy', takes: 'password' },
  { what: 'two of them from the canvas, the obscured field is the last but one', names: ['before', 'secret', 'after'], keys: [8, 8], shown: '|3xy|', takes: 'password' },
  { what: 'Shift and Tab from the canvas, the obscured field is the last but one', names: ['before', 'secret', 'after'], keys: [8], shown: '||3xy', takes: 'textarea', astray: true },
  { what: 'Tab at the last field of a page that goes round, the obscured one is the first', names: ['secret', 'before', 'after'], from: 2, first: 'ab', keys: [0], shown: '3xy||ab', takes: 'password' },
  { what: 'Tab out at the last field, the obscured one is the first', names: ['secret', 'before', 'after'], out: true, from: 2, first: 'ab', keys: [0], shown: '||ab', takes: 'CANVAS', astray: true },
  { what: 'a press beside the fields and Tab, the obscured one is the first', names: ['secret', 'before', 'after'], from: 1, beside: true, keys: [0], shown: '3xy||', takes: 'password' },
  { what: 'Tab three times, the third between the answers to the first and the second', names: ['first', 'before', 'after', 'secret'], from: 0, keys: [0, 0, 0], gaps: [0, 150, 130], shown: '|||3xy', takes: 'password' },
  { what: 'a press on the field before the obscured one and Tab before its answer', press: 1, keys: [0], shown: '||3xy|', takes: 'password' },
  { what: 'a press on the field after the obscured one and Shift and Tab before its answer', press: 3, keys: [8], shown: '||3xy|', takes: 'password' },
  { what: 'a press on the first field and Tab twice before its answer', press: 0, keys: [0, 0], shown: '||3xy|', takes: 'password' },
];

class Page {
  constructor(session, clock, server) {
    Object.assign(this, { session, clock, url: `http://127.0.0.1:${server.address().port}/plain/scenario.html?plan=live/${folder}/plan` });
  }

  // names: the fields in their order. out: Tab does not go round, as on a page of the web.
  async open(names, out) {
    Object.assign(this, { names });
    writeFileSync(join(base, 'group-0.jsonl'), `${messagesOf(names).map((message) => JSON.stringify(message)).join('\n')}\n`);
    await this.session.send('Page.navigate', { url: 'about:blank' });
    await openPlan(this.session, this.clock, `${this.url}${out ? '-out' : ''}.json`, `Boolean(${boxesOf(names)})`);
    this.fields = JSON.parse(await evaluate(this.session, boxesOf(names)));
  }

  async tap([x, y]) {
    await this.session.send('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button: 'left', clickCount: 1 });
    await this.session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button: 'left', clickCount: 1 });
    await this.clock.idle();
  }

  press(key, code, windowsVirtualKeyCode, more = {}) {
    return ['keyDown', 'keyUp'].map((type) => this.session.send('Input.dispatchKeyEvent', { type, key, code, windowsVirtualKeyCode, ...more, ...(type === 'keyUp' && { text: undefined }) }));
  }

  // All at once: nothing here waits for an answer.
  async type(before, keys, letters, gaps) {
    for (const [index, gap] of (gaps ?? []).entries()) {
      await pass(this.clock, gap);
      await Promise.all(this.press('Tab', 'Tab', 9, { modifiers: keys[index] }));
    }
    if (gaps) keys = [];
    const put = (text) => [...text].map((letter) => this.press(letter, '', letter.toUpperCase().charCodeAt(0), { text: letter }));
    return Promise.all([...put(before), ...keys.map((modifiers) => this.press('Tab', 'Tab', 9, { modifiers })), ...put(letters)].flat());
  }

  async state() { return JSON.parse(await evaluate(this.session, stateOf(this.names))); }

  async becomes(wanted) {
    const holds = (now) => Object.entries(wanted).every(([key, value]) => now[key] === value);
    let now = await this.state();
    for (let frames = 0; !holds(now) && frames < answerFrames; frames++) {
      await this.clock.frame();
      now = await this.state();
    }
    await pass(this.clock, 2 * late);
    now = await this.state();
    return [holds(now), now];
  }
}

async function play(page, check, { what, names = four, out, from, press, first = '', keys, gaps, beside, shown, takes, unsure, astray }) {
  await page.open(names, out);
  if (press !== undefined) {
    await evaluate(page.session, `window.late = ${late}`);
    await page.tap(page.fields[press]);
  } else {
    if (from === undefined) await evaluate(page.session, `document.querySelector('canvas').focus()`);
    else await page.tap(page.fields[from]);
    const [ready, begun] = await page.becomes({ takes: from === undefined ? 'CANVAS' : names[from] === 'secret' ? 'password' : 'textarea' });
    if (!ready) return check(`${what}: begins`, false, begun);
    if (beside) {
      await page.tap(await evaluate(page.session, '[innerWidth - 5, innerHeight - 5]'));
      await pass(page.clock, 500);
    }
    if (unsure) await evaluate(page.session, `document.querySelector('[aria-roledescription]').removeAttribute('aria-roledescription')`);
    await evaluate(page.session, `window.late = ${late}`);
  }
  await page.type(first, keys, '3xy', gaps);
  const secret = shown.split('|')[names.indexOf('secret')] === '3xy';
  const [right, now] = await page.becomes({ shown, takes, input: '' });
  check(`${what}: every letter is in its field, once`, right, now);
  if (secret && !unsure) check(`${what}: the textarea never held a letter of the password`, !/[3xy]/.test(now.held), now);
  check(`${what}: nothing of it is left in the textarea`, !secret || now.textarea === '', now);
  if (!secret) return astray && check(`${what}: the password input took no letter`, !now.masked, now);
  await evaluate(page.session, 'held.length = 0');
  await page.type('', [8 - keys[0]], '');
  const [back, plain] = await page.becomes({ takes: 'textarea' });
  await evaluate(page.session, 'document.execCommand("undo")');
  const after = await page.state();
  check(`${what}: back in a plain field, the browser's own undo brings no letter`, back && !/[3xy]/.test(plain.textarea + after.textarea + after.held), { plain, after });
}

const base = join(stage, 'live', folder);

async function main() {
  mkdirSync(base, { recursive: true });
  for (const [name, browser] of [['plan', false], ['plan-out', true]]) writeFileSync(join(base, `${name}.json`), JSON.stringify({ browser, renderIn: 'worker', expectAdapter: 'swiftshader',
    protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failed = 0;
  const check = (what, ok, now) => {
    if (!ok) failed++;
    console.log(`${ok ? 'ok  ' : 'FAIL'} Tab to a password: ${what}${ok ? '' : `: ${JSON.stringify(now)}`}`);
  };
  try {
    const clock = await installClock(session, { ownFrames: true });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: slow });
    await session.send('Emulation.setFocusEmulationEnabled', { enabled: true });
    const page = new Page(session, clock, server);
    for (const each of plays) await play(page, check, each);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('nothing on the console', !lines.length, lines);
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`Tab to a password on ${webgl ? 'WebGL2' : 'WebGPU'}: ${failed ? `${failed} checks fail` : 'all checks hold'}`);
  process.exit(failed ? 1 : 0);
}

await main();
