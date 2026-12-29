// Assistive technology puts the browser's focus on an element of the accessibility mirror. Every key that the canvas would take must reach the
// core from there too, or somebody with a screen reader cannot go on with the keyboard (#1630). The browser's focus follows the core's, letters
// arrive once, and an element that goes hands the focus back to the app.
// Usage: node mirror_keys_test.mjs STAGE PROFILE ICD
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const wait = 20000;
const answer = 5000;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const lines = Array.from({ length: 40 }, (_, index) => `line${index}`);
const action = { event: { name: 'pressed' } };
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['one', 'agree', 'guests', 'name', 'last', ...lines] },
    { id: 'one', component: 'Button', child: 'one_words', action }, { id: 'one_words', component: 'Text', text: 'One' },
    { id: 'agree', component: 'CheckBox', label: 'Agree', value: { '@path': '/agree' } },
    { id: 'guests', component: 'Slider', label: 'Guests', min: 0, max: 9, value: { '@path': '/guests' } },
    { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'last', component: 'Button', child: 'last_words', action: { event: { name: 'pressed', context: { name: { '@path': '/name' } } } } }, { id: 'last_words', component: 'Text', text: 'Last' },
    ...lines.map((id) => ({ id, component: 'Text', text: id }))] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { agree: false, guests: 3, name: 'Ana Petrova' } } },
];
const less = [{ version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['last'] }] } }];
const bareMessages = [messages[0], { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: 'Nothing to press' }] } }];
const codes = { Tab: 9, Enter: 13, ' ': 32, End: 35, PageUp: 33, PageDown: 34, Escape: 27, ArrowUp: 38, ArrowDown: 40, ArrowRight: 39, ArrowLeft: 37 };
const formCatalog = 'io.github.simplesoftwareorg.jui.form.v1';
const overlayCatalog = 'io.github.simplesoftwareorg.jui.overlay.v1';
const calendarLines = Array.from({ length: 40 }, (_, index) => `cal_line${index}`);
const calendarMessages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['cal', 'btn', 'off', 'note', ...calendarLines] },
    { id: 'cal', '@catalogId': formCatalog, component: 'Calendar', value: { '@path': '/day' }, month: { '@path': '/shown' }, action: { event: { name: 'turn', context: { month: { '@path': '/shown' } } } } },
    { id: 'btn', component: 'Button', child: 'btn_words', action }, { id: 'btn_words', component: 'Text', text: 'Go' },
    { id: 'off', component: 'TextField', label: 'Off', disabled: true, value: { '@path': '/off' } },
    { id: 'note', component: 'TextField', label: 'Note', variant: 'longText', value: { '@path': '/note' } },
    ...calendarLines.map((id) => ({ id, component: 'Text', text: id }))] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { day: '', shown: '2027-01', off: 'closed', note: 'one\ntwo\nthree' } } },
];
const dialogMessages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['open', 'dlg'] },
    { id: 'open', component: 'Button', child: 'open_t', action: { event: { name: 'open' } } }, { id: 'open_t', component: 'Text', text: 'Open' },
    { id: 'dlg', '@catalogId': overlayCatalog, component: 'Dialog', title: 'Ask', open: { '@path': '/open' }, children: ['inside_btn'] },
    { id: 'inside_btn', component: 'Button', child: 'inside_t', action }, { id: 'inside_t', component: 'Text', text: 'Inside' }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { open: true } } },
];
const listItemMessages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', '@catalogId': 'io.github.simplesoftwareorg.jui.log.v1', component: 'LogView', label: 'Build' }] } },
  { version: '1.0', juiAppendLog: { surfaceId: 'main', componentId: 'root', lines: Array.from({ length: 60 }, (_, index) => `log line ${index}`) } },
];
const inside = (state) => state.where === 'mirror' || state.where === 'app';
const cases = [
  ...['button', 'checkbox', 'slider', 'textbox'].map((role) => [role, 'Tab', 0, 'stays in the app', (before, after) => inside(after)]),
  ['checkbox', ' ', 0, 'ticks the box', (before, after) => after.checked === 'true'],
  ['button', 'Enter', 0, 'presses it', (before, after) => after.sent > before.sent],
  ['button', ' ', 0, 'presses it', (before, after) => after.sent > before.sent],
  ...['button', 'checkbox'].map((role) => [role, 'End', 0, 'scrolls the page as from the canvas', (before, after) => after.top < before.top]),
];
let failures = 0;

const press = async (session, key, modifiers = 0, autoRepeat = false) => {
  const text = { Enter: '\r', ' ': ' ' }[key];
  await session.send('Input.dispatchKeyEvent', { type: text ? 'keyDown' : 'rawKeyDown', key, code: key === ' ' ? 'Space' : key, windowsVirtualKeyCode: codes[key], modifiers, autoRepeat, ...(text ? { text } : {}) });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key, code: key === ' ' ? 'Space' : key, windowsVirtualKeyCode: codes[key], modifiers });
};
const read = `(() => {
  const at = document.activeElement;
  const box = document.querySelector('[data-jui-a11y] [role=checkbox]');
  return { where: at.closest?.('[data-jui-a11y]') ? 'mirror' : at.tagName === 'CANVAS' || at.tagName === 'TEXTAREA' ? 'app' : at.id || at.tagName,
    checked: box?.getAttribute('aria-checked'), top: Math.round(document.querySelector('[data-jui-a11y] [role=button]')?.getBoundingClientRect().top ?? -9999), sent: window.juiMessages.filter(({ type }) => type === 'action').length };
})()`;

async function open(session, url) {
  await session.send('Page.navigate', { url });
  await until(session, `document.querySelectorAll('[role=button]').length > 1 || null`, wait, 'the page');
  await evaluate(session, `(() => {
    for (const [id, side] of [['before', 'afterbegin'], ['after', 'beforeend']]) document.body.insertAdjacentHTML(side, '<button id="' + id + '" style="position:fixed;opacity:0">x</button>');
  })()`);
}

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} mirror keys: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

async function judge(session, url, [role, key, modifiers, what, holds], from = `[data-jui-a11y] [role=${role}]`) {
  await open(session, url);
  await evaluate(session, `document.querySelector('${from}').focus()`);
  await sleep(400);
  const before = await evaluate(session, read);
  await press(session, key, modifiers);
  await sleep(500);
  let after = await evaluate(session, read);
  for (const end = Date.now() + answer; !holds(before, after) && Date.now() < end; after = await evaluate(session, read)) await sleep(50);
  check(`${modifiers ? 'Shift+' : ''}${key === ' ' ? 'Space' : key} with the focus on ${from === 'canvas' ? 'the canvas' : `the ${role} of the mirror`} ${what}`, holds(before, after), `${JSON.stringify(before)} -> ${JSON.stringify(after)}`);
}

const named = `(() => {
  const at = document.activeElement;
  const [role, name] = [at.getAttribute('role'), at.getAttribute('aria-label') ?? at.textContent];
  return at.closest('[data-jui-a11y]') ? role + ' ' + name : at.tagName;
})()`;
const at = (session, name) => until(session, `${named} === ${JSON.stringify(name)} || null`, answer, `the focus on ${name}`).then(() => true, () => false);
const sentTexts = `window.juiMessages.filter(({ type }) => type === 'action').map(({ json }) => json)`;

async function letter(session, key) {
  const code = key.toUpperCase().charCodeAt(0);
  await session.send('Input.dispatchKeyEvent', { type: 'keyDown', key, code: `Key${key.toUpperCase()}`, windowsVirtualKeyCode: code, text: key });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key, code: `Key${key.toUpperCase()}`, windowsVirtualKeyCode: code });
}

// From the first control to the last and back by Tab alone, a name typed on the way, and the Button pressed.
async function walk(session, url) {
  await open(session, url);
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=button]').focus()`);
  for (const name of ['checkbox Agree', 'slider Guests', 'textbox Name']) {
    await press(session, 'Tab');
    check(`Tab puts the browser's focus on the ${name}`, await at(session, name), await evaluate(session, named));
  }
  await letter(session, 'x');
  await letter(session, 'y');
  await press(session, 'Enter');
  await press(session, 'Tab', 8);
  check('Shift+Tab goes back to the slider', await at(session, 'slider Guests'), await evaluate(session, named));
  await press(session, 'Tab');
  await at(session, 'textbox Name');
  await press(session, 'Tab');
  check('Tab leaves the text box for the Button after it', await at(session, 'button Last'), await evaluate(session, named));
  await press(session, 'Enter');
  await until(session, `${sentTexts}.length > 0 || null`, answer, 'the action');
  await sleep(300);
  const sent = await evaluate(session, `JSON.stringify(${sentTexts})`);
  check('Enter sends the action once, with the letters typed into the text box once each', JSON.parse(sent).map((json) => JSON.parse(json).action.context.name).join('|') === 'xy', sent);
}

async function gone(session, url) {
  await open(session, url);
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=button]').focus()`);
  await press(session, 'Tab');
  await at(session, 'checkbox Agree');
  await evaluate(session, `jui.protocol.postMessage({ type: 'stream', url: new URL('mirror_keys_less.jsonl', location.href).href, tag: 'less' })`);
  await until(session, `document.querySelector('[data-jui-a11y] [role=checkbox]') ? null : true`, wait, 'the page without the checkbox');
  check('the focus goes to the app when its element is gone', inside(await evaluate(session, read)), await evaluate(session, named));
  await press(session, 'Tab');
  await press(session, 'Enter');
  await until(session, `${sentTexts}.length > 0 || null`, answer, 'the action').then(() => check('and Tab and Enter reach the Button that is left', true), (error) => check('and Tab and Enter reach the Button that is left', false, error.message));
}

// A page without a single control: Tab passes the canvas and goes on.
async function bare(session, url, pause = 300) {
  await session.send('Page.navigate', { url: url.replace('stream=mirror_keys.jsonl', 'stream=mirror_keys_bare.jsonl') });
  await until(session, `document.querySelector('[data-jui-a11y]')?.textContent.includes('Nothing') || null`, wait, 'the bare page');
  await evaluate(session, `document.body.insertAdjacentHTML('beforeend', '<button id="after" style="position:fixed;opacity:0">x</button>'); document.querySelector('canvas').focus(); window.late = ${pause ? 0 : late}`);
  for (let index = 0; index < 2; index++) { await press(session, 'Tab'); await sleep(pause); }
  if (!pause) {
    await sleep(4 * late);
    await press(session, 'Tab');
  }
  check(`Tab goes past an app without a control${pause ? '' : ', also when two come before its first answer: the third does'}`, await evaluate(session, `document.activeElement.id`) === 'after', await evaluate(session, named));
}

// Out of the app and back in by Tab alone, from the canvas and from the mirror. The canvas is the stop between the page and the app (#1645).
async function around(session, url, from) {
  await open(session, url);
  await evaluate(session, `document.querySelector('${from}').focus()`);
  const walked = async (modifiers, most) => {
    const seen = [];
    while (seen.length < most && !/^(before|after)$/.test(seen.at(-1))) {
      await press(session, 'Tab', modifiers);
      await sleep(300);
      seen.push(await evaluate(session, `document.activeElement.id || document.activeElement.tagName`));
    }
    return seen;
  };
  const most = 8;
  const steps = [[0, 'after', 'Tab after the last control reaches what stands after the app'], [8, 'before', 'Shift+Tab goes back through the app to what stands before it']];
  for (const [modifiers, end, what] of steps) {
    const seen = await walked(modifiers, most);
    check(`${what}, begun on ${from}`, seen.at(-1) === end && seen.length > 2, seen.join(' '));
  }
}

// Assistive technology goes over three controls faster than the core answers: the browser's focus stays where it was put last.
async function hurried(session, url) {
  await open(session, url);
  const last = await evaluate(session, `(async () => {
    const seen = [];
    document.querySelector('[data-jui-a11y]').addEventListener('focusin', ({ target }) => seen.push(target.getAttribute('role')));
    for (const role of ['button', 'checkbox', 'slider']) { document.querySelector('[data-jui-a11y] [role=' + role + ']').focus(); await new Promise((done) => setTimeout(done, 5)); }
    await new Promise((done) => setTimeout(done, 600));
    return seen.join(' ');
  })()`);
  check('a focus that assistive technology moves on is not pulled back', last === 'button checkbox slider', last);
}

// Tabs that do not wait for the core, whose answers come 250 ms late as on a busy page (#1924). A Tab leaves the app only when the core has
// answered the one before it and nothing in the app has the focus: on the way in the second one goes to the second control.
const late = 250;
const slow = `(() => {
  const { set } = Object.getOwnPropertyDescriptor(Worker.prototype, 'onmessage');
  Object.defineProperty(Worker.prototype, 'onmessage', { set(handler) {
    set.call(this, (event) => (window.kept && /^(ime|a11y)$/.test(event.data.type) ? kept.push(() => handler(event)) : setTimeout(() => handler(event), window.late ?? 0)));
  } });
})()`;
const hasty = [
  { what: 'two Tabs, then Space: the second control', from: 'canvas', keys: [['Tab'], ['Tab'], [' ']], holds: (now) => inside(now) && now.checked === 'true' },
  { what: 'two Shift+Tabs: the last but one, which is the field', from: 'canvas', keys: [['Tab', 8], ['Tab', 8]], holds: (now, name) => name === 'TEXTAREA' },
  { what: 'three Tabs, one back, then Space', from: 'canvas', keys: [['Tab'], ['Tab'], ['Tab'], ['Tab', 8], [' ']], holds: (now) => inside(now) && now.checked === 'true' },
  { what: 'Tab after the last control, then one more', from: 'canvas', begin: ['Tab', 8], keys: [['Tab'], null, ['Tab']], holds: (now) => now.where === 'after' },
  { what: 'Shift+Tab before the first control, then one more', from: 'canvas', begin: ['Tab'], keys: [['Tab', 8], null, ['Tab', 8]], holds: (now) => now.where === 'before' },
];

// The core has the page and the browser has not heard of it: the mirror is empty when the Tabs come, and the answers after them come at once.
async function early(session, url) {
  const { result: { identifier } } = await session.send('Page.addScriptToEvaluateOnNewDocument', { source: 'window.kept = []' });
  await session.send('Page.navigate', { url });
  await until(session, `window.kept?.length && juiMessages.some(({ type }) => type === 'streamed') || null`, wait, 'the page');
  await sleep(1000);
  await evaluate(session, `document.body.insertAdjacentHTML('beforeend', '<button id="after" style="position:fixed;opacity:0">x</button>'); document.querySelector('canvas').focus()`);
  const empty = await evaluate(session, `!document.querySelector('[data-jui-a11y] [role]')`);
  for (const key of ['Tab', 'Tab', ' ']) await press(session, key);
  await sleep(1000);
  await evaluate(session, `kept.splice(0).forEach((each) => each()); window.kept = null`);
  const ticked = await until(session, `(${read}).checked === 'true' || null`, answer, 'the tick').then(() => true, () => false);
  const now = await evaluate(session, read);
  check('two Tabs and Space before the mirror has a control: the second control', empty && ticked && inside(now), `${empty} ${JSON.stringify(now)}`);
  await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier });
}

// A core that gives no answer any more does not keep the keyboard: after 5 s the second of two Tabs goes past the app, also when a control had
// the focus before.
async function silent(session, url) {
  const { result: { identifier } } = await session.send('Page.addScriptToEvaluateOnNewDocument', { source: slow });
  for (const [before, most] of [[0, 2], [1, 2]]) {
    await open(session, url);
    await evaluate(session, `document.querySelector('canvas').focus()`);
    for (let index = 0; index < before; index++) { await press(session, 'Tab'); await sleep(4 * late); }
    await evaluate(session, 'window.kept = []');
    for (let index = 0; index < 3; index++) await press(session, 'Tab');
    const during = await evaluate(session, read);
    await sleep(5200);
    let count = 0;
    while (count < most && (await evaluate(session, read)).where !== 'after') { await press(session, 'Tab'); count++; await sleep(200); }
    const now = await evaluate(session, read);
    check(`without an answer three Tabs stay for the moment, and after 5 s Tab goes past the app${before ? ', also from a control' : ''}`, inside(during) && now.where === 'after', `${JSON.stringify(during)} ${JSON.stringify(now)} after ${count}`);
  }
  await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier });
}

async function busy(session, url) {
  const { result: { identifier } } = await session.send('Page.addScriptToEvaluateOnNewDocument', { source: slow });
  for (const { what, from, begin, keys, holds } of hasty) {
    await open(session, url);
    await evaluate(session, `document.querySelector('${from}').focus(); window.late = ${late}`);
    if (begin) await press(session, ...begin);
    await sleep(begin ? 4 * late : 0);
    await Promise.all(keys.includes(null) ? [] : keys.map((key) => press(session, ...key)));
    if (keys.includes(null)) for (const key of keys) await (key ? press(session, ...key) : sleep(4 * late));
    await sleep(4 * late);
    const [now, name] = [await evaluate(session, read), await evaluate(session, named)];
    check(`on a page that answers late: ${what}`, holds(now, name), `${JSON.stringify(now)} ${name}`);
  }
  await bare(session, url, 0);
  await early(session, url);
  await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier });
}

async function pageKeys(session, baseUrl) {
  const calUrl = `${baseUrl}&stream=mirror_keys_calendar.jsonl`;
  const openCal = async () => {
    await session.send('Page.navigate', { url: calUrl });
    await until(session, `document.querySelector('[data-jui-a11y] [role=grid]') && document.querySelector('[data-jui-a11y] [role=button][tabindex="-1"]') || null`, wait, 'the calendar page');
  };
  const label = (selector) => evaluate(session, `document.querySelector(${JSON.stringify(selector)})?.getAttribute('aria-label') ?? null`);
  const topOf = (selector) => evaluate(session, `Math.round(document.querySelector(${JSON.stringify(selector)})?.getBoundingClientRect().top ?? -9999)`);
  const sentCount = () => evaluate(session, `window.juiMessages.filter(({ type }) => type === 'action').length`);

  await openCal();
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=grid]').focus()`);
  await sleep(400);
  const startMonth = await label('[data-jui-a11y] [role=grid]');
  await press(session, 'PageDown');
  const nextOk = await until(session, `document.querySelector('[data-jui-a11y] [role=grid]')?.getAttribute('aria-label')?.startsWith('Feb 2027') || null`, answer, 'Feb 2027').then(() => true, () => false);
  check('PageDown on the mirror element of a Calendar shows the next month', nextOk, `${startMonth} -> ${await label('[data-jui-a11y] [role=grid]')}`);

  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'PageDown', code: 'PageDown', windowsVirtualKeyCode: codes.PageDown });
  await sleep(100);
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'PageDown', code: 'PageDown', windowsVirtualKeyCode: codes.PageDown, autoRepeat: true });
  await sleep(100);
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'PageDown', code: 'PageDown', windowsVirtualKeyCode: codes.PageDown, autoRepeat: true });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'PageDown', code: 'PageDown', windowsVirtualKeyCode: codes.PageDown });
  const repeatOk = await until(session, `document.querySelector('[data-jui-a11y] [role=grid]')?.getAttribute('aria-label')?.startsWith('May 2027') || null`, answer, 'May 2027').then(() => true, () => false);
  await sleep(300);
  const afterRepeat = await label('[data-jui-a11y] [role=grid]');
  check('PageDown held down advances one month per event, nothing twice', repeatOk && afterRepeat?.startsWith('May 2027'), `Feb 2027 -> ${afterRepeat}`);

  await press(session, 'PageUp');
  const prevOk = await until(session, `document.querySelector('[data-jui-a11y] [role=grid]')?.getAttribute('aria-label')?.startsWith('Apr 2027') || null`, answer, 'Apr 2027').then(() => true, () => false);
  check('PageUp on the mirror element of a Calendar shows the previous month', prevOk, `${afterRepeat} -> ${await label('[data-jui-a11y] [role=grid]')}`);

  await openCal();
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=button][tabindex="-1"]').focus()`);
  await sleep(400);
  const btnBefore = await topOf('[data-jui-a11y] [role=grid]');
  await press(session, 'PageDown');
  await sleep(500);
  const btnAfter = await topOf('[data-jui-a11y] [role=grid]');
  check('PageDown on the mirror element of a Button on a longer page scrolls the page', btnAfter < btnBefore, `${btnBefore} -> ${btnAfter}`);

  await openCal();
  const offBefore = await topOf('[data-jui-a11y] [role=grid]');
  const offSentBefore = await sentCount();
  await evaluate(session, `(() => { const el = document.querySelector('[data-jui-a11y] [aria-disabled="true"]'); el.dispatchEvent(new KeyboardEvent('keydown', { key: 'PageDown', bubbles: true, cancelable: true })); })()`);
  await sleep(500);
  const offAfter = await topOf('[data-jui-a11y] [role=grid]');
  const offSentAfter = await sentCount();
  check('PageDown on a disabled control sends nothing to it and scrolls the page', offAfter < offBefore && offSentAfter === offSentBefore, `top ${offBefore} -> ${offAfter}, sent ${offSentBefore} -> ${offSentAfter}`);

  await openCal();
  const textBefore = await topOf('[data-jui-a11y] [role=grid]');
  await evaluate(session, `(() => { const el = [...document.querySelectorAll('[data-jui-a11y] span')].find((node) => node.textContent === 'cal_line0'); el.dispatchEvent(new KeyboardEvent('keydown', { key: 'PageDown', bubbles: true, cancelable: true })); })()`);
  await sleep(500);
  const textAfter = await topOf('[data-jui-a11y] [role=grid]');
  check('PageDown on a Text mirror element scrolls the page', textAfter < textBefore, `${textBefore} -> ${textAfter}`);

  await openCal();
  const noteSelector = `[...document.querySelectorAll('[data-jui-a11y] [role=textbox]')].find((el) => el.getAttribute('aria-label')?.startsWith('Note'))`;
  const canvasBoxBefore = await topOf('[data-jui-a11y] [role=grid]');
  await evaluate(session, `${noteSelector}.focus()`);
  await sleep(400);
  const mirrorBoxStart = await topOf('[data-jui-a11y] [role=grid]');
  await press(session, 'PageDown');
  await sleep(500);
  const mirrorBoxAfter = await topOf('[data-jui-a11y] [role=grid]');
  await openCal();
  await session.send('Input.dispatchMouseEvent', { type: 'mouseWheel', x: 200, y: 200, deltaX: 0, deltaY: 200 });
  await sleep(400);
  const canvasBoxStart = await topOf('[data-jui-a11y] [role=grid]');
  await evaluate(session, `(() => { const box = ${noteSelector}.getBoundingClientRect(); return [box.x + 10, box.y + 10]; })()`).then(async ([x, y]) => {
    await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button: 'left', buttons: 1, clickCount: 1 });
    await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button: 'left', buttons: 0, clickCount: 1 });
  });
  await sleep(400);
  await press(session, 'PageDown');
  await sleep(500);
  const canvasBoxAfter = await topOf('[data-jui-a11y] [role=grid]');
  check('PageDown on a multiline TextField matches the canvas', mirrorBoxAfter < mirrorBoxStart && canvasBoxAfter < canvasBoxStart && mirrorBoxAfter - mirrorBoxStart === canvasBoxAfter - canvasBoxStart, `before ${canvasBoxBefore}, mirror ${mirrorBoxStart} -> ${mirrorBoxAfter}, canvas ${canvasBoxStart} -> ${canvasBoxAfter}`);

  await session.send('Page.navigate', { url: `${baseUrl}&stream=mirror_keys_dialog.jsonl` });
  await until(session, `document.querySelector('[data-jui-a11y] [role=dialog]') || null`, wait, 'the dialog');
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=dialog] [role=button]').focus()`);
  await sleep(400);
  await press(session, 'Escape');
  const closed = await until(session, `document.querySelector('[data-jui-a11y] [role=dialog]') ? null : true`, answer, 'closed dialog').then(() => true, () => false);
  await sleep(200);
  const openAgain = await evaluate(session, `Boolean(document.querySelector('[data-jui-a11y] [role=dialog]'))`);
  check('Escape on a focused control in a Dialog closes it once', closed && !openAgain, `closed=${closed} openAgain=${openAgain}`);

  await open(session, `${baseUrl}&stream=mirror_keys.jsonl`);
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=slider]').focus()`);
  await sleep(400);
  const sliderBefore = await evaluate(session, `document.querySelector('[data-jui-a11y] [role=slider]')?.getAttribute('aria-valuetext')`);
  await press(session, 'ArrowUp');
  await sleep(400);
  const sliderUp = await evaluate(session, `document.querySelector('[data-jui-a11y] [role=slider]')?.getAttribute('aria-valuetext')`);
  await press(session, 'ArrowDown');
  await sleep(400);
  const sliderDown = await evaluate(session, `document.querySelector('[data-jui-a11y] [role=slider]')?.getAttribute('aria-valuetext')`);
  check('Arrow keys on a Slider move one step', Number(sliderUp) === Number(sliderBefore) + 1 && Number(sliderDown) === Number(sliderBefore), `${sliderBefore} -> ${sliderUp} -> ${sliderDown}`);

  await session.send('Page.navigate', { url: `${baseUrl}&stream=mirror_keys_log.jsonl` });
  await until(session, `document.querySelector('[data-jui-a11y] [role=listitem]') || null`, wait, 'the log listitem');
  const logBefore = await evaluate(session, `document.querySelector('[data-jui-a11y] [role=listitem]')?.textContent`);
  await evaluate(session, `document.querySelector('[data-jui-a11y] [role=listitem]').dispatchEvent(new KeyboardEvent('keydown', { key: 'PageUp', bubbles: true, cancelable: true }))`);
  await sleep(500);
  const logAfter = await evaluate(session, `document.querySelector('[data-jui-a11y] [role=listitem]')?.textContent`);
  check('PageUp on a LogView listitem scrolls the log', logAfter !== logBefore, `${logBefore} -> ${logAfter}`);
}

async function main() {
  for (const [name, lines] of [['mirror_keys.jsonl', messages], ['mirror_keys_less.jsonl', less], ['mirror_keys_bare.jsonl', bareMessages], ['mirror_keys_calendar.jsonl', calendarMessages], ['mirror_keys_dialog.jsonl', dialogMessages], ['mirror_keys_log.jsonl', listItemMessages]]) writeFileSync(join(stage, name), lines.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setFocusEmulationEnabled', { enabled: true });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 800, height: 400, deviceScaleFactor: 1, mobile: false });
    const baseUrl = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&protocol=protocol.wasm&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}`;
    const url = `${baseUrl}&stream=mirror_keys.jsonl`;
    await pageKeys(session, baseUrl);
    await judge(session, url, ['button', 'End', 0, 'scrolls the page', (before, after) => after.top < before.top], 'canvas');
    await open(session, url);
    await evaluate(session, `document.querySelector('[data-jui-a11y] [role=checkbox]').click()`);
    check('a click on the checkbox of the mirror ticks it', await until(session, `(${read}).checked === 'true' || null`, answer, 'the tick').then(() => true, () => false));
    await judge(session, url, ['button', 'Tab', 0, 'goes on to the first control', (before, after) => after.sent === before.sent && inside(after)], 'canvas');
    await press(session, 'Enter');
    await sleep(500);
    check('Enter from the canvas then presses the Button', (await evaluate(session, read)).sent === 1);
    for (const each of cases) await judge(session, url, each);
    await walk(session, url);
    for (const from of ['canvas', '[data-jui-a11y] [role=slider]']) await around(session, url, from);
    await gone(session, url);
    await bare(session, url);
    await hurried(session, url);
    await busy(session, url);
    await silent(session, url);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
