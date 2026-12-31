// The keyboard of a phone lies over the page and leaves it its height: only `visualViewport` gets shorter (#1848). A canvas that is the page
// must end above it, so that the field a person types into, and the last button, can be seen and touched. A headless browser has no keyboard:
// the page gets a `visualViewport` of this test's, which tells of one as Chrome on Android does (one `resize`, then a `scroll` for each step
// by which the browser moves the page up). What it cannot show is when a real phone sends these events.
// The clock, the timers and the frames are the test's (stepped.mjs).
// Usage: node above_keyboard_test.mjs STAGE PROFILE ICD
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve } from './browser.mjs';
import { open as openPage, realFrame, step, swipe, touch } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const answerFrames = 1;
const restFrames = 60;
const [wide, high] = [390, 700];
const keyboard = 300;
const names = Array.from({ length: 12 }, (_, index) => `field${index}`);
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: Object.fromEntries(names.map((name) => [name, ''])) } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: [...names, 'save'] },
    ...names.map((name, index) => ({ id: name, component: 'TextField', label: `Field ${index}`, value: { '@path': `/${name}` } })),
    { id: 'save', component: 'Button', child: 'word', action: { event: { name: 'save' } } }, { id: 'word', component: 'Text', text: 'Save' }] } },
];
const page = (style, before = '', after = '') => `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><link rel="icon" href="data:,">
<style>html,body{margin:0;height:100%}canvas{display:block;width:100%;height:100%;touch-action:none}${style}</style>${before}<canvas id="screen" tabindex="0"></canvas>${after}<script type="module" src="demo.js"></script>`;
const pages = {
  'above_whole.html': page(''),
  'above_header.html': page('body{display:flex;flex-direction:column}header{height:80px;flex:none}main{flex:1;min-height:0}', '<header>Top</header><main>', '</main>'),
  'above_bar.html': page('body{height:auto}canvas{height:756px}'), // 100vh, where the browser's own bar covers 56 px
  'above_long.html': page('body{height:1800px}canvas{height:560px}', '<header>Top</header>'),
};
const fake = `(() => {
  const view = new EventTarget();
  Object.assign(view, { keyboard: 0, offsetTop: 0, scale: 1 });
  Object.defineProperty(view, 'height', { get: () => (document.documentElement.clientHeight - view.keyboard) / view.scale });
  Object.defineProperty(window, 'visualViewport', { value: view });
  window.view = (type, values) => { Object.assign(view, values); view.dispatchEvent(new Event(type)); };
})()`;

let failures = 0;
function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} above the keyboard: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

const box = (what) => `(() => { const found = ${what}; if (!found) return null; const { x, y, width, height } = found.getBoundingClientRect(); return [x, y, width, height].map(Math.round).join(' '); })()`;
const named = (name) => `[...document.querySelectorAll('[data-jui-a11y] [role]')].findLast((each) => (each.ariaLabel ?? each.textContent) === '${name}')`;
const canvas = box("document.getElementById('screen')");
const mirror = box("document.querySelector('[data-jui-a11y]')");
const numbers = async (session, what) => (await evaluate(session, what)).split(' ').map(Number);

// Both kinds of frame until `expression` holds: what it is then. The browser tells the page of a new size in a frame of its own.
async function comes(session, clock, expression) {
  for (let count = 0; count < answerFrames; count++) {
    const seen = await evaluate(session, expression);
    if (seen) return seen;
    await realFrame(session);
    await clock.frame();
  }
  return evaluate(session, expression);
}

// What would answer a change in some frames has done it.
async function rests(session, clock) {
  await realFrame(session);
  await step(clock, restFrames);
  await realFrame(session);
}

// The canvas and the accessibility mirror stand at that place, and the picture has its height.
const settled = async (session, clock, place) => (await comes(session, clock, `${canvas} === '${place}' && ${mirror} === '${place}' && document.getElementById('screen').height === ${place.split(' ')[3]}`) ? ''
  : `the canvas is at ${await evaluate(session, canvas)}, the mirror at ${await evaluate(session, mirror)}, not at ${place}`);
const stands = async (session, clock, what, place) => { const said = await settled(session, clock, place); check(what, !said, said); };
const tell = (session, type, values) => evaluate(session, `view('${type}', ${JSON.stringify(values)})`);

async function press(session, clock, x, y) {
  await touch(session, clock, 'touchStart', x, y);
  await touch(session, clock, 'touchEnd');
}

async function open(session, clock, server, name) {
  await openPage(session, clock, `http://127.0.0.1:${server.address().port}/plain/${name}?debug&protocol=protocol.wasm&stream=above.jsonl&render=main&adapter=swiftshader`, { what: name });
  if (!await comes(session, clock, `Boolean(${named('Field 3')})`)) throw new Error(`${name}: no fields`);
}

const field = box("document.activeElement.className === 'jui-input' ? document.activeElement : null");

// A person types into a field of the lower half and goes on to the button at the end of the page.
async function form(session, clock, from) {
  const to = from + high - keyboard;
  const [x, y, , tall] = await numbers(session, box(named('Field 7')));
  await press(session, clock, x + 40, y + tall / 2);
  if (!await comes(session, clock, `document.activeElement.className === 'jui-input'`)) throw new Error('the field does not take the letters');
  await tell(session, 'resize', { keyboard });
  if (from) await tell(session, 'scroll', { offsetTop: from });
  await stands(session, clock, `the canvas ends where the keyboard begins, ${from} px down the page`, `0 ${from} ${wide} ${high - keyboard}`);
  const lies = `(() => {
    const [over, under] = [${field}, ${box(named('Field 7'))}].map((each) => each?.split(' ').map(Number));
    return over && under && under[1] >= ${from} && under[1] + under[3] <= ${to} && over[1] >= under[1] && over[1] + over[3] <= under[1] + under[3] && over[2] === under[2] || null;
  })()`;
  const seen = await comes(session, clock, lies);
  check('the field that is typed into is seen, and the text field lies on it', seen, `${await evaluate(session, field)}, the field at ${await evaluate(session, box(named('Field 7')))}`);
  for (let i = 0; i < 3; i++) await swipe(session, clock, [[200, to - 40], [200, to - 320]]);
  const last = await comes(session, clock, `(() => { const place = ${box(named('Save'))}?.split(' ').map(Number); return place && place[1] >= ${from} && place[1] + place[3] <= ${to} ? place : null; })()`);
  check('the last button is above the keyboard', last, `it is at ${await evaluate(session, box(named('Save')))}`);
  if (!last) return;
  await press(session, clock, last[0] + 20, last[1] + last[3] / 2);
  check('and answers a finger', await comes(session, clock, `juiMessages.some(({ type, json }) => type === 'action' && /"save"/.test(json))`), 'no action');
}

async function whole(session, clock, server) {
  const all = `0 0 ${wide} ${high}`;
  await open(session, clock, server, 'above_whole.html');
  await stands(session, clock, 'without a keyboard the canvas is the page', all);
  await form(session, clock, 0);
  await tell(session, 'resize', { keyboard: 0 });
  await stands(session, clock, 'the keyboard goes: the canvas is the page again', all);
  await open(session, clock, server, 'above_whole.html');
  await form(session, clock, 200);
  await tell(session, 'resize', { keyboard: 340 });
  await stands(session, clock, 'a keyboard that grows takes more', `0 200 ${wide} ${high - 340}`);
  await tell(session, 'scroll', { offsetTop: 0 });
  await stands(session, clock, 'the canvas follows the page back up', `0 0 ${wide} ${high - 340}`);
  await tell(session, 'resize', { keyboard: 0 });
  await stands(session, clock, 'and has all of it when the keyboard goes', all);
}

// Two fingers zoom the page. A zoom is no keyboard, neither is the rounding in its numbers, and with a keyboard it moves nothing.
async function zoom(session, clock) {
  const all = `0 0 ${wide} ${high}`;
  await evaluate(session, `window.sizes = 0; new ResizeObserver(() => { sizes++; }).observe(document.getElementById('screen')); 0`);
  await rests(session, clock);
  const first = await evaluate(session, 'sizes');
  for (const scale of [1.01, 1.37, 2, 5]) await tell(session, 'resize', { scale, offsetTop: 40 * scale });
  await rests(session, clock);
  check('a zoom moves nothing', await evaluate(session, 'sizes') === first && await evaluate(session, canvas) === all, await evaluate(session, canvas));
  await tell(session, 'resize', { scale: 1, offsetTop: 0, keyboard });
  const above = `0 0 ${wide} ${high - keyboard}`;
  await settled(session, clock, above);
  await tell(session, 'resize', { scale: 2, offsetTop: 90 });
  await rests(session, clock);
  await stands(session, clock, 'nor does it with a keyboard', above);
  await tell(session, 'resize', { keyboard: 0 });
  await stands(session, clock, 'the keyboard goes while the page is zoomed', all);
  await tell(session, 'resize', { scale: 1, offsetTop: 0 });
}

// A canvas that is started again has nothing left of the keyboard that its last run saw, and a stopped one hears of none.
async function again(session, clock) {
  await tell(session, 'resize', { keyboard });
  await settled(session, clock, `0 0 ${wide} ${high - keyboard}`);
  await evaluate(session, 'jui.stop()');
  check('stop() with the keyboard open gives the canvas its place back', await evaluate(session, canvas) === `0 0 ${wide} ${high}`, await evaluate(session, canvas));
  await tell(session, 'resize', { keyboard });
  await rests(session, clock);
  check('a stopped canvas hears of no keyboard', await evaluate(session, canvas) === `0 0 ${wide} ${high}`, await evaluate(session, canvas));
  await tell(session, 'resize', { keyboard: 0 });
  await evaluate(session, `import('./demo.js?again').then(() => juiReady)`);
  await stands(session, clock, 'started again without a keyboard it is the page', `0 0 ${wide} ${high}`);
}

async function main() {
  writeFileSync(join(stage, 'above.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  Object.entries(pages).forEach(([name, html]) => writeFileSync(join(stage, name), html));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: wide, height: high, deviceScaleFactor: 1, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    const clock = await installClock(session, { ownFrames: true });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: fake });
    await whole(session, clock, server);
    await zoom(session, clock);
    await again(session, clock);
    await open(session, clock, server, 'above_header.html');
    await tell(session, 'resize', { keyboard });
    await stands(session, clock, 'under a header of the site the canvas keeps its place', `0 80 ${wide} ${high - keyboard - 80}`);
    await tell(session, 'scroll', { offsetTop: 120 });
    await stands(session, clock, 'and takes what is seen when the header is out of view', `0 120 ${wide} ${high - keyboard}`);
    await open(session, clock, server, 'above_bar.html');
    await tell(session, 'resize', { keyboard });
    await stands(session, clock, 'a canvas that is higher than the window by the browser\'s bar ends above the keyboard', `0 0 ${wide} ${high - keyboard}`);
    await open(session, clock, server, 'above_long.html');
    const before = await evaluate(session, canvas);
    await tell(session, 'resize', { keyboard });
    await rests(session, clock);
    check('a page that scrolls by more than the keyboard covers keeps its canvas', await evaluate(session, canvas) === before, `${before}, then ${await evaluate(session, canvas)}`);
    const wrong = session.events.filter(({ method }) => method === 'Runtime.exceptionThrown').length;
    check('none of it is an error', wrong === 0, `${wrong} exceptions`);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
