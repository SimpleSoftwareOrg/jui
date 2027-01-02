// At rest the browser runs nothing for JUI (#1089): one page with a Button, a TextField and a long list, on the real core, judged by
// rest.mjs after its start, a tap, with the focused field, after typing, after a glide, hidden behind another tab (once from rest, once in
// the middle of a glide) and shown again. Every page is played with the renderer in its worker and on the page, with and without
// cross-origin isolation (shared memory or messages between the threads); JUI_WEBGL=1 plays them on WebGL2. scenario_live.mjs judges the
// rest of every live scenario; this test has the states that no scenario has.
// The frames, the timers and the clock are the test's (stepped.mjs); out of sight the time goes on and no frame comes, as in a browser.
// As Safari, whose workers fall asleep with a message in hand, each worker in view has one timer that does nothing, and out of view none.
// Then the judge itself: a page or a worker that runs on in one of six ways must be called busy, each time with the reason.
// Usage: node rest_test.mjs ROOT STAGE PROFILE ICD. The last line says how many states and faults were judged.
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, until, webgl } from './browser.mjs';
import { browserFrame, comeToRest, look, outstanding, stayAtRest, watchedPage } from './rest.mjs';
import { frameMs, framesUntil, has, open as openPage, step, tap, touch } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const label = webgl ? 'WebGL2' : 'WebGPU';
const rowCount = 80;
const stateLeast = 300;
const pageLeast = 1000;
const pressed = 150;
const drawsWithin = 1;
const glideBegun = 5;
const faultFrames = 30;
// site/watch.js asks a worker again after this time.
const askedAgain = 50;
const wantedJudged = { states: 34, awake: 8, faults: 6 };
const judged = { states: 0, awake: 0, faults: 0 };
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} rest ${label}: ${name}${ok ? '' : ` ${detail}`}`);
  failures += ok ? 0 : 1;
}

const rows = Array.from({ length: rowCount }, (none, index) => ({ id: `row_${index}`, component: 'Text', text: `Row ${index}` }));
const content = [
  { version: '1.0', createSurface: { surfaceId: 'rest', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'rest', value: { note: '' } } },
  { version: '1.0', updateComponents: { surfaceId: 'rest', components: [
    { id: 'root', component: 'List', children: ['go', 'note', ...rows.map(({ id }) => id)] },
    { id: 'go', component: 'Button', child: 'go_label', action: { event: { name: 'go' } } },
    { id: 'go_label', component: 'Text', text: 'Go' },
    { id: 'note', component: 'TextField', label: 'Note', value: { '@path': '/note' } },
    ...rows,
  ] } },
];

async function rests(session, clock, name, { least = stateLeast, ...state } = {}) {
  await clock.idle();
  const pace = { ...state, step: state.hidden ? () => clock.advance(frameMs) : () => clock.frame() };
  const problems = await stayAtRest(session, await comeToRest(session, pace), { least, ...pace });
  judged.states++;
  check(name, problems.length === 0, problems.join('; '));
}

async function tapOn(session, clock, role) {
  const [x, y] = await evaluate(session, `(() => { const box = document.querySelector('[role=${role}]').getBoundingClientRect(); return [box.x + box.width / 2, box.y + box.height / 2]; })()`);
  await tap(session, clock, x, y, pressed);
}

async function fling(session, clock) {
  await touch(session, clock, 'touchStart', 200, 500);
  for (let y = 460; y >= 260; y -= 40) {
    await touch(session, clock, 'touchMove', 200, y);
    await clock.frame();
  }
  await touch(session, clock, 'touchEnd');
}

const drawn = 'window.look().then((threads) => threads.reduce((sum, each) => sum + (each.drawn ?? 0), 0))';

// Something must have been drawn by what was done, or the rest after it says nothing.
async function draws(session, clock, name, act) {
  const before = await evaluate(session, drawn);
  await act();
  const frames = await framesUntil(session, clock, `${drawn}.then((count) => count > ${before})`, drawsWithin);
  check(`${name} draws`, frames !== null, `nothing drawn ${drawsWithin} frames after it`);
}

async function hide(session, during) {
  const { result } = await session.send('Target.createTarget', { url: 'about:blank' });
  await session.send('Target.activateTarget', { targetId: result.targetId });
  await until(session, 'document.hidden || null', `the hidden page ${during}`);
  return result.targetId;
}

async function show(session, targetId) {
  await session.send('Target.closeTarget', { targetId });
  await session.send('Page.bringToFront');
  await until(session, '!document.hidden || null', 'the page in front again');
}

const errorsOf = 'JSON.stringify(window.juiMessages.filter(({ type }) => ["error", "rejected", "protocol-error"].includes(type)))';

async function open(session, clock, base, page, path, render) {
  await openPage(session, clock, `${base}/${path}/${page}?debug&protocol=protocol.wasm&stream=rest.jsonl&render=${render}${webgl ? '' : '&adapter=swiftshader'}`);
  const errors = await evaluate(session, errorsOf);
  if (errors !== '[]') throw new Error(`the page reports ${errors}`);
}

async function states(session, clock, name) {
  await rests(session, clock, `${name}, started`, { least: pageLeast });
  await draws(session, clock, `${name}, a tap`, () => tapOn(session, clock, 'button'));
  await rests(session, clock, `${name}, after a tap`);
  await draws(session, clock, `${name}, the focus`, () => tapOn(session, clock, 'textbox'));
  await rests(session, clock, `${name}, with the field focused`);
  await draws(session, clock, `${name}, typing`, () => session.send('Input.insertText', { text: 'two cups' }));
  await rests(session, clock, `${name}, after typing`);
  await draws(session, clock, `${name}, a fling`, () => fling(session, clock));
  await rests(session, clock, `${name}, after a glide`);
  let other = await hide(session, 'at rest');
  await rests(session, clock, `${name}, hidden`, { hidden: true, least: pageLeast });
  await show(session, other);
  await fling(session, clock);
  const { pendingRaf } = await step(clock, glideBegun);
  check(`${name}, hidden while it glides`, pendingRaf > 0, 'nothing moves');
  other = await hide(session, 'in a glide');
  await rests(session, clock, `${name}, hidden in the middle of a glide`, { hidden: true, least: pageLeast });
  await show(session, other);
  await rests(session, clock, `${name}, shown again`, { least: pageLeast });
}

// Only WebKit for iOS and macOS has this name. The timers of each worker are those of two seconds; a browser without the name has none at all in
// the states above.
const safari = "const says = CSS.supports.bind(CSS); CSS.supports = (...all) => all[0] === 'font:-apple-system-body' || says(...all);";
const beats = { ms: 500, seconds: 2 };
const beatLeft = ['setInterval', `of ${beats.ms} ms to run`].join(' ');
const timersRun = (threads) => threads.map(({ timers }) => timers);

async function awake(session, clock, name, workers) {
  await clock.idle();
  const before = await look(session);
  for (let past = 0; past < beats.seconds * 1000; past += beats.ms) await clock.advance(beats.ms);
  const after = await look(session);
  const waiting = outstanding(after).join('; ');
  const run = timersRun(after).map((timers, index) => timers - timersRun(before)[index]);
  judged.awake++;
  check(`${name}: each worker has its empty timer, twice a second, and the page none`,
    waiting === workers.map((worker) => `${worker}: ${beatLeft}`).join('; ') && String(run) === String([0, ...workers.map(() => beats.seconds * 1000 / beats.ms)]),
    `outstanding: ${waiting || 'nothing'}; timers run: ${run}`);
}

const online = (is) => `Object.defineProperty(navigator, 'onLine', { configurable: true, value: ${is} }); dispatchEvent(new Event('${is ? 'online' : 'offline'}')); true`;

async function keptAwake(session, clock, name, workers) {
  await comeToRest(session, { limit: glideBegun, step: () => clock.frame() });
  await awake(session, clock, `${name}, started`, workers);
  const other = await hide(session, 'of Safari');
  await rests(session, clock, `${name}, hidden`, { hidden: true, least: pageLeast });
  await show(session, other);
  await awake(session, clock, `${name}, shown again`, workers);
  await evaluate(session, online(false));
  await awake(session, clock, `${name}, in view without a network`, workers);
  await evaluate(session, online(true));
  await awake(session, clock, `${name}, with the network back`, workers);
}

// Each starts a loop that ends when window.enough is set, and is called busy for its reason. `timers` is the page or the worker itself, whose
// timers the test's clock runs. A worker is judged once it says that it is there.
const timers = 'const timers = self;';
const workerOf = (body) => `new Worker(URL.createObjectURL(new Blob([${JSON.stringify(`${timers} ${body} postMessage('there');`)}], { type: 'text/javascript' })), { type: 'module' })`;
const inWorker = (body) => `window.loop = ${workerOf(body)}; await new Promise((resolve) => { window.loop.onmessage = resolve; });`;
// What the judge says of a timer that is to run, by the name of the call that set it.
const toRun = (where, kind, delay) => new RegExp(`${where}: set${kind} of ${delay} ms to run`);
const faults = [
  ['a loop of animation frames', '(function again() { if (!window.enough) requestAnimationFrame(again); })()', /page: 1 animation frames to run/],
  ['a chain of timers', '(function again() { if (!window.enough) timers.setTimeout(again, 20); })()', toRun('page', 'Timeout', 20)],
  ['an interval', 'window.interval = timers.setInterval(() => { if (window.enough) clearInterval(window.interval); }, 50)', toRun('page', 'Interval', 50)],
  ['a message that answers itself', `(() => { const { port1, port2 } = window.pair = new MessageChannel();
    for (const port of [port1, port2]) port.onmessage = () => { if (!window.enough) port.postMessage('again'); };
    port1.postMessage('first'); })()`, /page: messages sent \d+ then \d+/],
  ['an observer that resizes what it observes', `(() => { const box = document.body.appendChild(document.createElement('div')); box.style.cssText = 'position:fixed;width:10px;height:10px;left:-99px';
    let wide = 10; new ResizeObserver(() => { if (!window.enough) box.style.width = (wide ^= 1) + 'px'; }).observe(box); })()`, /page: resize events \d+ then \d+/],
  ['a chain of timers in a worker', inWorker('const again = () => timers.setTimeout(again, 20); again();'), toRun('worker', 'Timeout', 20)],
];

// These pages have the browser's own frames, or an observer and a message that go round would never be seen: the clock moves on with each.
async function judges(session, clock) {
  const step = async () => { await browserFrame(session)(); await clock.advance(frameMs); };
  for (const [name, start, reason] of faults) {
    await evaluate(session, `(async () => { ${timers} window.enough = false; ${start}; return true; })()`);
    const problems = await stayAtRest(session, await comeToRest(session, { limit: faultFrames, step }), { least: 200, step });
    judged.faults++;
    check(`${name} is called busy`, reason.test(problems.join('; ')), `the judge says: ${problems.join('; ') || 'at rest'}`);
    await evaluate(session, 'window.enough = true; window.loop?.terminate(); true');
    const after = await comeToRest(session, { step });
    check(`${name}, ended: at rest again`, after.problems.length === 0, after.problems.join('; '));
  }
}

// Workers hear each other's answers. One that answered them too would go on for good, and the count itself would keep the page busy.
const listens = `{ const Real = BroadcastChannel; window.names = []; window.BroadcastChannel = class extends Real { constructor(name) { super(name); window.names.push(name); } }; }`;
async function answersOnce(session) {
  const heard = await evaluate(session, `(async () => {
    const heard = [];
    let more = () => {};
    new BroadcastChannel(window.names.find((name) => name.startsWith('jui-watch-'))).onmessage = ({ data }) => { heard.push(data.from ?? 'question'); more(); };
    for (let looks = 1; looks <= 3; looks++) {
      await window.look();
      while (heard.length < 3 * looks) await new Promise((resolve) => { more = resolve; });
    }
    return heard.sort().join(' ');
  })()`);
  check('a look is one question and one answer of each worker', heard === '1 1 1 2 2 2 question question question', heard);
}

// A worker asked right after its start does not listen yet: it must be asked again until it answers. One that never answers is called silent.
async function answers(session, clock) {
  const asked = evaluate(session, `(async () => {
    const loop = ${workerOf('timers.setInterval(() => {}, 50);')};
    window.there = new Promise((resolve) => { loop.onmessage = () => resolve(true); });
    const threads = await window.look(10000);
    loop.terminate();
    return threads;
  })()`);
  await evaluate(session, 'window.there');
  await clock.advance(askedAgain);
  const early = outstanding(await asked).join('; ');
  check('a worker asked right after its start answers', toRun('worker', 'Interval', 50).test(early), `the judge says: ${early || 'at rest'}`);
  const silent = evaluate(session, `(async () => {
    const loop = ${workerOf('for (;;);')};
    const threads = await window.look(1000);
    loop.terminate();
    return threads;
  })()`);
  await clock.advance(1000);
  const never = outstanding(await silent).join('; ');
  check('a worker that never answers is called silent', /thread does not answer/.test(never), `the judge says: ${never || 'at rest'}`);
}

async function main() {
  await writeFile(join(stage, 'rest.jsonl'), content.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const page = watchedPage(root, stage, 'index.html');
  const server = await serve(stage);
  const base = `http://127.0.0.1:${server.address().port}`;
  const { chrome, session } = await launch(profile, icd);
  try {
    let clock = await installClock(session, { ownFrames: true });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 640, deviceScaleFactor: 1, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    for (const path of ['plain', 'coi']) {
      for (const render of ['worker', 'main']) {
        const name = `${path === 'coi' ? 'isolated' : 'not isolated'}, drawn ${render === 'main' ? 'on the page' : 'in the worker'}`;
        await open(session, clock, base, page, path, render);
        check(`${name}: shared memory and place as asked`, await evaluate(session, `window.jui.shared === ${path === 'coi'} && window.jui.inWorker === ${render === 'worker'}`));
        await states(session, clock, name);
      }
    }
    const { result: { identifier } } = await session.send('Page.addScriptToEvaluateOnNewDocument', { source: safari });
    for (const render of ['worker', 'main']) {
      await open(session, clock, base, page, 'plain', render);
      await keptAwake(session, clock, `as Safari, drawn ${render === 'main' ? 'on the page' : 'in the worker'}`, render === 'main' ? ['protocol'] : ['protocol', 'renderer']);
    }
    await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier });
    await clock.uninstall();
    clock = await installClock(session);
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: listens });
    await session.send('Page.navigate', { url: `${base}/plain/${page}?debug&protocol=protocol.wasm&stream=rest.jsonl${webgl ? '' : '&adapter=swiftshader'}` });
    await until(session, `window.juiReady && ${has('drawn')} || null`, 'the page of the faults');
    await answersOnce(session);
    await judges(session, clock);
    await answers(session, clock);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  check('every state and every fault was judged', Object.entries(wantedJudged).every(([key, count]) => judged[key] === count), JSON.stringify(judged));
  console.log(`rest ${label}: ${judged.states} states, ${judged.awake} looks at workers kept awake and ${judged.faults} faults judged`);
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
