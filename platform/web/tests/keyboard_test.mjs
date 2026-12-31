// keyboard_test.mjs ROOT STAGE PROFILE ICD: when a finger opens the keyboard (#1098). iOS opens it only for a focus inside the gesture, so
// the driver focuses the hidden textarea in the tap's own mousedown, before the core has seen the tap. As an iPhone, with the real core:
// 1. a finger that stops the glide of a List of TextFields gives the textarea no focus, neither while nothing is edited nor while a field
//    whose keyboard was dismissed still is. Whether the finger stopped a glide is the core's word: the list was gliding, and the touch
//    changed nothing about what is edited. Each of the two swipes of a state must give such a stop.
// 2. a tap on that list at rest focuses the textarea inside its mousedown;
// 3. so does a tap on a field that a streaming answer above it pushes up and down.
// 4. a filterable ChoicePicker (#1513): a tap on an option opens no keyboard, also as the very first touch of the page, and a tap on the
//    filter opens it at the first tap; an option after that closes it again.
// 5. text_input.js comes after the first picture (#1997). A tap in the frame of the picture, with the file on its way, opens the field. With
//    the file held back for a second and more, a tap focuses the hidden field inside its mousedown all the same, letters typed then reach
//    the field, also an obscured one, and once the file is there it takes over with the field's text.
// The clock, the timers and the frames are the test's (stepped.mjs): "a second" is as many frames, and "opens no keyboard" is said after them.
// The pages are opened over about:blank and each answers for its own console: Chrome once lost its GPU instance while one page took
// over from another ("Invalid Texture"; that this was the cause is read, not proven).
// KEYBOARD_LOG=1 prints each touch.
import { createServer } from 'node:http';
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, until } from './browser.mjs';
import { arrives, frameMs, framesUntil, open as openPage, pass, settle, touch } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const iphone = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.6 Mobile/15E148 Safari/604.1';
const rowCount = 300;
const stops = 2;
// frames that a field has to open, and that a letter has to get into it
const openFrames = 10;
const letterFrames = 10;
const heldMs = 50;
const afterMs = 1000;
const blinkMs = 100;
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

// An agent whose answer grows and shrinks by a line with each `push`, in one stream that stays open.
async function pushingAgent() {
  let [stream, lines] = [null, 0];
  const agent = createServer((request, response) => {
    response.writeHead(200, { 'content-type': 'application/jsonl', 'access-control-allow-origin': '*' });
    response.write(pushed);
    stream = response;
  });
  agent.push = () => stream.write(line({ version: '1.0', updateDataModel: { surfaceId: 'main', path: '/answer', value: lines++ % 2 ? 'One line' : 'One line\nand another' } }));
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

async function blank(session) {
  await session.send('Page.navigate', { url: 'about:blank' });
  await until(session, `location.href === 'about:blank' && document.readyState === 'complete' || null`, 'the blank page');
  judged = consoleLines(session).length;
}

const listens = `addEventListener('mousedown', () => { window.typingInside = ${typing}; }); for (const type of ['touchstart', 'touchend'])
  addEventListener(type, (event) => { window.refusedTap = event.defaultPrevented || type === 'touchend' && window.refusedTap; }); true`;

async function open(session, clock, url, options) {
  await blank(session);
  await openPage(session, clock, url, options);
  await until(session, `Boolean(document.querySelector('[data-jui-a11y] [role=textbox]')) || null`, 'a text field');
  await evaluate(session, listens);
}

// The finger lifts. The browser makes mouse events and a click of the touch, unless the page refused them.
async function lift(session, clock) {
  const { click = 0 } = await clock.events();
  await touch(session, clock, 'touchEnd');
  if (!await evaluate(session, 'window.refusedTap')) await clock.waitEvents({ click: click + 1 });
  await clock.idle();
}

// A tap that is to open a field is over once it has. One that is not (it stops a glide) has a second of frames to open a keyboard in.
async function tapAt(session, clock, y, { opens = false, x = 195, meanwhile = () => {} } = {}) {
  const before = await evaluate(session, `(() => { window.typingInside = false; ${input}.blur(); return ${edited}; })()`);
  await touch(session, clock, 'touchStart', x, y);
  await meanwhile();
  await pass(clock, heldMs);
  await lift(session, clock);
  if (opens) await framesUntil(session, clock, `window.typingInside && ${edited} !== ${JSON.stringify(before)}`, openFrames);
  else await pass(clock, afterMs);
  const [inside, open, after] = await evaluate(session, `[window.typingInside, ${typing}, ${edited}]`);
  if (process.env.KEYBOARD_LOG) results.push(`note a touch at ${Math.round(y)}: ${before} -> ${after}, focus inside the gesture ${inside}, after it ${open}`);
  return { inside, open, edits: after !== before };
}

// The middle of the first text field below y.
const fieldBelow = (session, y) => evaluate(session, `[...document.querySelectorAll('[data-jui-a11y] [role=textbox]')].map((field) => field.getBoundingClientRect())
  .map((field) => field.y + field.height / 2).find((middle) => middle > ${y})`);

// The picker holds its label, the filter and one line of options, from the top. Each of the three places is the first touch of a page once.
const onPicker = { 'an option': [30, 0.8], 'the space beside the options': [300, 0.8], 'the filter': [195, 0.45] };

async function filterByFinger(session, clock, url) {
  const places = Object.keys(onPicker);
  for (const start of places.keys()) {
    await open(session, clock, url);
    await rest(session, clock);
    const { y, height } = await evaluate(session, `(({ y, height }) => ({ y, height }))(document.querySelector('[data-jui-a11y] [aria-label=Drinks]').getBoundingClientRect())`);
    let edited = false;
    for (const index of places.keys()) {
      const place = places[(start + index) % places.length];
      const [x, share] = onPicker[place];
      const { inside, open: opens } = await tapAt(session, clock, y + height * share, { opens: place === 'the filter', x });
      const name = `${place}, touch ${index + 1} of the page`;
      if (place === 'the filter') check(`${name}: opens the keyboard inside the gesture`, inside && opens, JSON.stringify({ inside, opens }));
      // While a field is edited its canvas gives it the focus back in the mousedown, and the core takes it away with the touch.
      else check(`${name}: no keyboard`, (edited || !inside) && !opens, JSON.stringify({ inside, opens }));
      edited = place === 'the filter';
    }
    silent(session, 'of the filter');
  }
}

// The caret of an edited field blinks for good: that wake-up is no work.
async function rest(session, clock) {
  await settle(clock, { quiet: blinkMs });
  if (await evaluate(session, gliding)) throw new Error('the list glides without a frame');
}

const drawn = `window.juiMessages?.find((message) => message.type === 'drawn')?.at`;
// The mirror never tells an obscured field's letters: the Text bound to the same value does.
const valueOf = [`document.querySelector('[data-jui-a11y] [role=textbox]').textContent`,
  `[...document.querySelectorAll('[data-jui-a11y] [data-id]')].filter((each) => each.role !== 'textbox' && !each.children.length).at(-1).textContent`];
const focusedValue = 'document.activeElement.value';
const came = `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/text_input.js'))`;

// The tap is sent with the first picture, to where the field stands in every load, and the file comes when the finger is down.
async function tapAtOnce(session, clock, server, url) {
  await open(session, clock, url);
  const y = await fieldBelow(session, 0);
  await blank(session);
  let release;
  const held = new Promise((resolve) => { release = resolve; });
  server.before = (path) => (path.endsWith('/text_input.js') ? held : null);
  await open(session, clock, url, { typing: false });
  await evaluate(session, `addEventListener('touchstart', () => { window.touchedAt = self.__juiClock.now(); }); true`);
  await touch(session, clock, 'touchStart', 195, y);
  release();
  await lift(session, clock);
  await framesUntil(session, clock, `window.typingInside && ${edited}.startsWith('true')`, openFrames);
  const after = await evaluate(session, `window.touchedAt - ${drawn}`);
  check('a tap in the frame of the first picture opens the field', after < frameMs && await evaluate(session, `window.typingInside && ${typing} && ${edited}.startsWith('true')`), `${after} ms after it, ${await evaluate(session, edited)}`);
  server.before = null;
  silent(session, 'of the early tap');
}

async function typeKeys(session, text) {
  for (const key of text) {
    await session.send('Input.dispatchKeyEvent', { type: 'keyDown', key, text: key });
    await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key });
  }
}

async function beforeTheFile(session, clock, server, url) {
  for (const [index, name] of ['a text field', 'an obscured field'].entries()) {
    let release;
    const held = new Promise((resolve) => { release = resolve; });
    server.before = (path) => (path.endsWith('/text_input.js') ? held : null);
    await open(session, clock, url, { typing: false });
    const y = await evaluate(session, `(({ y, height }) => y + height / 2)(document.querySelectorAll('[data-jui-a11y] [role=textbox]')[${index}].getBoundingClientRect())`);
    const tap = await tapAt(session, clock, y, { opens: true });
    check(`${name}, the file held back: the tap focuses inside its mousedown`, tap.inside && tap.edits, JSON.stringify(tap));
    await typeKeys(session, 'ab');
    const length = async (count) => await framesUntil(session, clock, `${valueOf[index]}.length === ${count}`, letterFrames) !== null;
    check(`${name}, the file held back: typed letters reach the field`, await length(2), await evaluate(session, valueOf[index]));
    await pass(clock, afterMs);
    check(`${name}: the file was still held after a second`, !await evaluate(session, came), '');
    release();
    await arrives(session, clock, came);
    const mirrored = index ? '' : 'ab';
    await evaluate(session, `import(new URL('js/text_input.js', location.href).href).then(() => true)`);
    await framesUntil(session, clock, `${focusedValue} === ${JSON.stringify(mirrored)}`, letterFrames);
    check(`${name}: the file takes over with the field's text`, await evaluate(session, focusedValue) === mirrored, await evaluate(session, focusedValue));
    await session.send('Input.insertText', { text: 'c' });
    check(`${name}: what a soft keyboard puts in arrives`, await length(3), await evaluate(session, valueOf[index]));
    server.before = null;
    silent(session, `of ${name} with the file held back`);
  }
}

// To the browser a second passes between two moves, or it would begin a glide of its own, whose end by the next touch takes that one's click.
let seconds = 1;
async function swipe(session, clock) {
  await touch(session, clock, 'touchStart', 195, 700, seconds++);
  for (let y = 650; y >= 300; y -= 50) {
    await touch(session, clock, 'touchMove', 195, y, seconds++);
    await clock.frame();
  }
  await touch(session, clock, 'touchEnd', 195, 300, seconds++);
  await pass(clock, heldMs);
}

async function stopByFinger(session, clock, state) {
  let [glides, stopped, opened] = [0, 0, 0];
  for (let swipes = 0; swipes < stops; swipes++) {
    await swipe(session, clock);
    glides += await evaluate(session, gliding) ? 1 : 0;
    const { inside, open, edits } = await tapAt(session, clock, 420);
    stopped += edits ? 0 : 1;
    opened += inside || open ? 1 : 0;
    await rest(session, clock);
  }
  check(`${state}: a finger stopped a glide ${stopped} times in ${stops} swipes`, glides === stops && stopped === stops, `${glides} glides`);
  check(`${state}: a finger that stops a glide over the text fields opens no keyboard`, !opened, `${opened} of ${stops} opened it`);
}

// The field stands at one of two places by turns, and moves to the other while the finger is on it.
async function pushedAway(session, clock, agent) {
  const top = () => evaluate(session, `${box}.y`);
  const push = async () => {
    const from = await top();
    agent.push();
    await arrives(session, clock, `${box}.y !== ${from}`);
  };
  const seen = [await top()];
  await push();
  seen.push(await top());
  await push();
  const height = await evaluate(session, `${box}.height`);
  const taps = [];
  for (let turn = 0; turn < 2; turn++) taps.push(await tapAt(session, clock, (Math.max(...seen) + Math.min(...seen) + height) / 2, { opens: turn === 0, meanwhile: push }));
  check(`a tap on a text field that streamed text pushes opens it (seen at ${seen.join(' and ')})`, seen[0] !== seen[1] && taps.every(({ inside }) => inside), JSON.stringify({ taps, height }));
}

async function main() {
  const server = await serve(stage);
  const agent = await pushingAgent();
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await writeFile(join(stage, 'fields.jsonl'), fields);
    await writeFile(join(stage, 'picker.jsonl'), picker);
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Emulation.setUserAgentOverride', { userAgent: iphone, platform: 'iPhone' });
    const clock = await installClock(session, { ownFrames: true });
    const page = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=`;
    await writeFile(join(stage, 'lone.jsonl'), lone);
    await tapAtOnce(session, clock, server, `${page}lone.jsonl`);
    await beforeTheFile(session, clock, server, `${page}lone.jsonl`);
    await filterByFinger(session, clock, `${page}picker.jsonl`);
    await open(session, clock, `${page}fields.jsonl`);
    await rest(session, clock);
    await stopByFinger(session, clock, 'nothing edited');
    const atRest = await tapAt(session, clock, await fieldBelow(session, 400), { opens: true });
    check('a tap on a text field at rest opens it', atRest.inside && atRest.edits, JSON.stringify(atRest));
    await stopByFinger(session, clock, 'a field edited, its keyboard dismissed');
    silent(session, 'of fields');
    await open(session, clock, page + encodeURIComponent(`http://127.0.0.1:${agent.address().port}/`), { streamed: false });
    await pushedAway(session, clock, agent);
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
