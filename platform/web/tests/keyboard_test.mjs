// keyboard_test.mjs ROOT STAGE PROFILE ICD: when a finger opens the keyboard (#1098). iOS opens it only for a focus inside the gesture, so
// the driver focuses the hidden textarea in the tap's own mousedown, before the core has seen the tap. As an iPhone, with the real core:
// 1. a finger that stops the glide of a List of TextFields gives the textarea no focus, neither while nothing is edited nor while a field
//    whose keyboard was dismissed still is. Whether the finger stopped a glide is the core's word: the list was gliding, and the touch
//    changed nothing about what is edited. It takes two such stops of each; a machine that does not get them in 20 swipes fails, as
//    nothing would be judged.
// 2. a tap on that list at rest focuses the textarea inside its mousedown;
// 3. so does a tap on a field that a streaming answer above it pushes up and down.
// 4. a filterable ChoicePicker (#1513): a tap on an option opens no keyboard, also as the very first touch of the page, and a tap on the
//    filter opens it at the first tap; an option after that closes it again.
// 5. text_input.js comes after the first picture (#1997). A tap within 100 ms of the picture opens the field. With the file held back for a
//    second and more, a tap focuses the hidden field inside its mousedown all the same, letters typed then reach the field, also an obscured
//    one, and once the file is there it takes over with the field's text.
// The pages are opened over about:blank and each answers for its own console: Chrome once lost its GPU instance while one page took
// over from another ("Invalid Texture"; that this was the cause is read, not proven).
// KEYBOARD_LOG=1 prints each touch.
import { createServer } from 'node:http';
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const iphone = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.6 Mobile/15E148 Safari/604.1';
const rowCount = 300;
const stopsLeast = 2;
const swipesMost = 20;
const pushMs = 60;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const line = (message) => `${JSON.stringify(message)}\n`;
const surface = (value, components) => [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components } },
].map(line).join('');
const fields = surface({ rows: Array.from({ length: rowCount }, (unused, index) => ({ name: `Row ${index + 1}` })) }, [
  { id: 'root', component: 'List', children: { path: '/rows', componentId: 'row' } },
  { id: 'row', component: 'TextField', label: { '@path': 'name' }, value: { '@path': 'name' } },
]);
const pushed = surface({ answer: 'One line', name: 'Some words' }, [
  { id: 'root', component: 'Column', children: ['answer', 'name'] },
  { id: 'answer', component: 'Text', text: { '@path': '/answer' } },
  { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
]);

const picker = surface({ drinks: [], name: '' }, [
  { id: 'root', component: 'Column', children: ['drinks', 'name'] },
  { id: 'drinks', component: 'ChoicePicker', label: 'Drinks', variant: 'multipleSelection', displayStyle: 'chips', filterable: true, value: { '@path': '/drinks' },
    options: [{ label: 'Espresso', value: 'esp' }, { label: 'Tea', value: 'tea' }] },
  { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
]);

// An agent whose answer grows and shrinks by a line every pushMs, in one stream that stays open.
async function pushingAgent() {
  const agent = createServer((request, response) => {
    response.writeHead(200, { 'content-type': 'application/jsonl', 'access-control-allow-origin': '*' });
    response.write(pushed);
    let lines = 0;
    const timer = setInterval(() => response.write(line({ version: '1.0', updateDataModel: { surfaceId: 'main', path: '/answer', value: lines++ % 2 ? 'One line' : 'One line\nand another' } })), pushMs);
    response.on('close', () => clearInterval(timer));
  });
  await new Promise((resolve) => agent.listen(0, '127.0.0.1', resolve));
  return agent;
}

const lone = surface({ name: '', code: '' }, [
  { id: 'root', component: 'Column', children: ['name', 'code', 'shown'] },
  { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
  { id: 'code', component: 'TextField', label: 'Code', variant: 'obscured', value: { '@path': '/code' } },
  { id: 'shown', component: 'Text', text: { '@path': '/code' } },
]);

const input = "document.querySelector('.jui-input')";
const box = "document.querySelector('[data-jui-a11y] [role=textbox]').getBoundingClientRect()";
const typing = `document.activeElement === ${input}`;
// What the core said last: whether a list glides (docs/web-driver.md, `cursor`) and whether a field is edited.
const lastOf = (type) => `window.juiMessages.findLast((message) => message.type === '${type}')`;
const gliding = `!!(${lastOf('cursor')}?.code & 256)`;
const edited = `[Boolean(${lastOf('ime')}?.edit), ${input}.getAttribute('aria-label')].join()`;

let judged = 0;

function silent(session, page) {
  const complaints = consoleLines(session).slice(judged).filter((text) => !text.startsWith('info') && !text.startsWith('log'));
  check(`no console warning or error on the page ${page}`, complaints.length === 0, complaints.slice(0, 5).join(' | '));
}

async function open(session, url, ready = `document.querySelector('[data-jui-a11y] [role=textbox]') ? "x" : null`) {
  await session.send('Page.navigate', { url: 'about:blank' });
  await until(session, `location.href === 'about:blank' && document.readyState === 'complete' || null`, 20000, 'the blank page');
  judged = consoleLines(session).length;
  await session.send('Page.navigate', { url });
  await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
  await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
  await until(session, ready, 60000, 'a text field');
  await evaluate(session, `addEventListener('mousedown', () => { window.typingInside = ${typing}; }); true`);
}

// A tap that is to open a field is waited for. One that is not (it stops a glide) has this one second to open a keyboard in.
async function tapAt(session, y, opens = false, x = 195) {
  const before = await evaluate(session, `(() => { window.typingInside = false; ${input}.blur(); return ${edited}; })()`);
  const touch = (type, touchPoints) => session.send('Input.dispatchTouchEvent', { type, touchPoints });
  await touch('touchStart', [{ x, y }]);
  await sleep(50);
  await touch('touchEnd', []);
  if (opens) await until(session, `window.typingInside && ${edited} !== ${JSON.stringify(before)} || null`, 20000, 'the field to open').catch(() => {});
  else await sleep(1000);
  const [inside, open, after] = await evaluate(session, `[window.typingInside, ${typing}, ${edited}]`);
  if (process.env.KEYBOARD_LOG) results.push(`note a touch at ${Math.round(y)}: ${before} -> ${after}, focus inside the gesture ${inside}, after it ${open}`);
  return { inside, open, edits: after !== before };
}

// The middle of the first text field below y.
const fieldBelow = (session, y) => evaluate(session, `[...document.querySelectorAll('[data-jui-a11y] [role=textbox]')].map((field) => field.getBoundingClientRect())
  .map((field) => field.y + field.height / 2).find((middle) => middle > ${y})`);

// The picker holds its label, the filter and one line of options, from the top. Each of the three places is the first touch of a page once.
const onPicker = { 'an option': [30, 0.8], 'the space beside the options': [300, 0.8], 'the filter': [195, 0.45] };

async function filterByFinger(session, url) {
  const places = Object.keys(onPicker);
  for (const start of places.keys()) {
    await open(session, url);
    await rest(session);
    const { y, height } = await evaluate(session, `(({ y, height }) => ({ y, height }))(document.querySelector('[data-jui-a11y] [aria-label=Drinks]').getBoundingClientRect())`);
    let edited = false;
    for (const index of places.keys()) {
      const place = places[(start + index) % places.length];
      const [x, share] = onPicker[place];
      const { inside, open: opens } = await tapAt(session, y + height * share, place === 'the filter', x);
      const name = `${place}, touch ${index + 1} of the page`;
      if (place === 'the filter') check(`${name}: opens the keyboard inside the gesture`, inside && opens, JSON.stringify({ inside, opens }));
      // While a field is edited its canvas gives it the focus back in the mousedown, and the core takes it away with the touch.
      else check(`${name}: no keyboard`, (edited || !inside) && !opens, JSON.stringify({ inside, opens }));
      edited = place === 'the filter';
    }
    silent(session, 'of the filter');
  }
}

async function rest(session) {
  let [last, same] = [null, 0];
  for (let tries = 0; tries < 200 && same < 5; tries++) {
    const now = await evaluate(session, `[${box}.y, ${gliding}].join()`);
    same = now === last && now.endsWith('false') ? same + 1 : 0;
    last = now;
    await sleep(100);
  }
}

const drawn = `window.juiMessages?.find((message) => message.type === 'drawn')?.at`;
// The mirror never tells an obscured field's letters: the Text bound to the same value does.
const valueOf = [`document.querySelector('[data-jui-a11y] [role=textbox]').textContent`,
  `[...document.querySelectorAll('[data-jui-a11y] [data-id]')].filter((each) => each.role !== 'textbox' && !each.children.length).at(-1).textContent`];
const focusedValue = 'document.activeElement.value';
const came = `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/text_input.js'))`;

// The tap is sent as soon as the page has drawn, to where the field stands in every load; a machine too busy for 100 ms gets five loads.
async function tapAtOnce(session, url) {
  await open(session, url);
  const y = await fieldBelow(session, 0);
  let after = Infinity;
  for (let load = 0; load < 5 && after >= 100; load++) {
    await session.send('Page.navigate', { url: 'about:blank' });
    await until(session, `location.href === 'about:blank' && document.readyState === 'complete' || null`, 20000, 'the blank page');
    judged = consoleLines(session).length;
    await session.send('Page.navigate', { url });
    await evaluate(session, `new Promise((done) => { const look = () => ${drawn} && document.querySelector('[data-jui-a11y] [role=textbox]')
      ? done(true) : setTimeout(look, 1); addEventListener('mousedown', () => { window.typingInside = ${typing}; }); addEventListener('touchstart', () => { window.touchedAt = performance.now(); }); look(); })`);
    await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x: 195, y }] });
    await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
    await until(session, `window.typingInside && ${edited}.startsWith('true') || null`, 20000, 'the field to open').catch(() => {});
    after = await evaluate(session, `window.touchedAt - ${drawn}`);
    check(`a tap ${Math.round(after)} ms after the first picture opens the field`, await evaluate(session, `window.typingInside && ${typing} && ${edited}.startsWith('true')`), await evaluate(session, edited));
  }
  check('one tap came within 100 ms of the first picture', after < 100, `${Math.round(after)} ms`);
  silent(session, 'of the early tap');
}

async function typeKeys(session, text) {
  for (const key of text) {
    await session.send('Input.dispatchKeyEvent', { type: 'keyDown', key, text: key });
    await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key });
  }
}

async function beforeTheFile(session, server, url) {
  for (const [index, name] of ['a text field', 'an obscured field'].entries()) {
    let release;
    const held = new Promise((resolve) => { release = resolve; });
    server.before = (path) => (path.endsWith('/text_input.js') ? held : null);
    await open(session, url);
    const began = Date.now();
    const y = await evaluate(session, `(({ y, height }) => y + height / 2)(document.querySelectorAll('[data-jui-a11y] [role=textbox]')[${index}].getBoundingClientRect())`);
    const tap = await tapAt(session, y, true);
    check(`${name}, the file held back: the tap focuses inside its mousedown`, tap.inside && tap.edits, JSON.stringify(tap));
    await typeKeys(session, 'ab');
    const length = (count) => until(session, `${valueOf[index]}.length === ${count} || null`, 5000, `${count} letters`).then(() => true, () => false);
    check(`${name}, the file held back: typed letters reach the field`, await length(2), await evaluate(session, valueOf[index]));
    await sleep(Math.max(0, 1000 - (Date.now() - began)));
    check(`${name}: the file was still held after a second`, !await evaluate(session, came), '');
    release();
    await until(session, `${came} || null`, 20000, 'text_input.js');
    const mirrored = index ? '' : 'ab';
    await until(session, `${focusedValue} === ${JSON.stringify(mirrored)} || null`, 5000, 'the mirror').catch(() => {});
    check(`${name}: the file takes over with the field's text`, await evaluate(session, focusedValue) === mirrored, await evaluate(session, focusedValue));
    await session.send('Input.insertText', { text: 'c' });
    check(`${name}: what a soft keyboard puts in arrives`, await length(3), await evaluate(session, valueOf[index]));
    server.before = null;
    silent(session, `of ${name} with the file held back`);
  }
}

async function stopByFinger(session, state) {
  let [swipes, stops, opened] = [0, 0, 0];
  for (; swipes < swipesMost && stops < stopsLeast; swipes++) {
    await session.send('Input.synthesizeScrollGesture', { x: 195, y: 700, yDistance: -400, speed: 3000, gestureSourceType: 'touch', preventFling: false });
    const glides = await until(session, `${gliding} || null`, 1000, 'a glide').then(() => true, () => false);
    if (!glides) continue;
    const { inside, open, edits } = await tapAt(session, 420);
    stops += edits ? 0 : 1;
    opened += !edits && (inside || open) ? 1 : 0;
    await rest(session);
  }
  check(`${state}: a finger stopped a glide ${stops} times in ${swipes} swipes`, stops >= stopsLeast, `(at least ${stopsLeast} are needed)`);
  check(`${state}: a finger that stops a glide over the text fields opens no keyboard`, !opened, `${opened} of ${stops} opened it`);
}

async function main() {
  setTimeout(() => { console.error(`timed out; ${results.join(' | ')}`); process.exit(2); }, 180000).unref();
  const server = await serve(stage);
  const agent = await pushingAgent();
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await writeFile(join(stage, 'fields.jsonl'), fields);
    await writeFile(join(stage, 'picker.jsonl'), picker);
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Emulation.setUserAgentOverride', { userAgent: iphone, platform: 'iPhone' });
    const page = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=`;
    await writeFile(join(stage, 'lone.jsonl'), lone);
    await tapAtOnce(session, `${page}lone.jsonl`);
    await beforeTheFile(session, server, `${page}lone.jsonl`);
    await filterByFinger(session, `${page}picker.jsonl`);
    await open(session, `${page}fields.jsonl`);
    await rest(session);
    await stopByFinger(session, 'nothing edited');
    const atRest = await tapAt(session, await fieldBelow(session, 400), true);
    check('a tap on a text field at rest opens it', atRest.inside && atRest.edits, JSON.stringify(atRest));
    await stopByFinger(session, 'a field edited, its keyboard dismissed');
    silent(session, 'of fields');
    await open(session, page + encodeURIComponent(`http://127.0.0.1:${agent.address().port}/`));
    const seen = await evaluate(session, `(async () => { const tops = new Set(); for (let i = 0; i < 100 || (tops.size < 2 && i < 1500); i++) { tops.add(${box}.y); await new Promise((done) => setTimeout(done, 10)); } return [...tops]; })()`);
    const height = await evaluate(session, `${box}.height`);
    const tap = await tapAt(session, (Math.max(...seen) + Math.min(...seen) + height) / 2, true);
    check(`a tap on a text field that streamed text pushes opens it (seen at ${seen.join(' and ')})`, seen.length > 1 && tap.inside, JSON.stringify({ ...tap, height }));
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    silent(session, 'that is pushed');
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    agent.close();
    agent.closeAllConnections();
    session.close();
  }
  console.log(`${version}\n${results.join('\n')}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
