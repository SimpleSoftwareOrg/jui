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
const codes = { Tab: 9, Enter: 13, ' ': 32, End: 35 };
const inside = (state) => state.where === 'mirror' || state.where === 'app';
const cases = [
  ...['button', 'checkbox', 'slider', 'textbox'].map((role) => [role, 'Tab', 0, 'stays in the app', (before, after) => inside(after)]),
  ['checkbox', ' ', 0, 'ticks the box', (before, after) => after.checked === 'true'],
  ['button', 'Enter', 0, 'presses it', (before, after) => after.sent > before.sent],
  ['button', ' ', 0, 'presses it', (before, after) => after.sent > before.sent],
  ...['button', 'checkbox'].map((role) => [role, 'End', 0, 'scrolls the page as from the canvas', (before, after) => after.top < before.top]),
];
let failures = 0;

const press = async (session, key, modifiers = 0) => {
  const text = { Enter: '\r', ' ': ' ' }[key];
  await session.send('Input.dispatchKeyEvent', { type: text ? 'keyDown' : 'rawKeyDown', key, code: key === ' ' ? 'Space' : key, windowsVirtualKeyCode: codes[key], modifiers, ...(text ? { text } : {}) });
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
  const after = await evaluate(session, read);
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
async function bare(session, url) {
  await session.send('Page.navigate', { url: url.replace('stream=mirror_keys.jsonl', 'stream=mirror_keys_bare.jsonl') });
  await until(session, `document.querySelector('[data-jui-a11y]')?.textContent.includes('Nothing') || null`, wait, 'the bare page');
  await evaluate(session, `document.body.insertAdjacentHTML('beforeend', '<button id="after" style="position:fixed;opacity:0">x</button>'); document.querySelector('canvas').focus()`);
  for (let index = 0; index < 2; index++) { await press(session, 'Tab'); await sleep(300); }
  check('Tab goes past an app without a control', await evaluate(session, `document.activeElement.id`) === 'after', await evaluate(session, named));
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

async function main() {
  for (const [name, lines] of [['mirror_keys.jsonl', messages], ['mirror_keys_less.jsonl', less], ['mirror_keys_bare.jsonl', bareMessages]]) writeFileSync(join(stage, name), lines.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setFocusEmulationEnabled', { enabled: true });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 800, height: 400, deviceScaleFactor: 1, mobile: false });
    const url = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&protocol=protocol.wasm&stream=mirror_keys.jsonl&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}`;
    await judge(session, url, ['button', 'End', 0, 'scrolls the page', (before, after) => after.top < before.top], 'canvas');
    await open(session, url);
    await evaluate(session, `document.querySelector('[data-jui-a11y] [role=checkbox]').click()`);
    await sleep(500);
    check('a click on the checkbox of the mirror ticks it', (await evaluate(session, read)).checked === 'true');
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
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
