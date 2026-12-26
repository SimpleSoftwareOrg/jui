// busy_page_test.mjs ROOT STAGE PROFILE ICD: a finger on a page that is slowed down (#1207), with real touch events and the real clock. A List
// of Buttons with a context menu each, in a page slowed by 4 (Chrome's CPU throttling):
// 1. a flick glides: the list goes on after the lift; all flicks but one must, for a busy machine can lose one. The browser hands a busy page many of a finger's moves as one, and the core needs
//    each of them to know the speed;
// 2. a finger that stays opens the menu, and its lift sends nothing. (A short tap on a busy page can still open it, too: #1125.)
// 3. in a browser without getCoalescedEvents a flick still moves the list: each move goes in as it comes. (Whether it glides then depends
//    on whether the browser merged moves, which is what 1 shows.)
// 4. merged moves that hold only a place and a time (no finger's number, no touch) move the list too: whose they are says the event around them
//    (#1873; what Safari puts in them is not known).
// A run in which the browser merged no moves judged nothing and fails. BUSY_ROUNDS (default 4) flicks on the slowed page.
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
const rounds = Number(process.env.BUSY_ROUNDS || 4);
const slowdown = 4;
const rowCount = 400;
const finger = 400;
const glideLeast = 200;
const pauseMost = 36;
const movesLeast = 3;
const triesEach = 4;
const slowMs = 5000;
const idleMs = 1000;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const page = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { rows: Array.from({ length: rowCount }, (unused, index) => ({ name: `Row ${index + 1}` })) } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'List', children: { path: '/rows', componentId: 'row' } },
    { id: 'row', '@catalogId': overlay, component: 'ContextMenu', children: ['open', 'move'] },
    { id: 'open', component: 'Button', child: 'name', action: { event: { name: 'open' } } },
    { id: 'name', component: 'Text', text: { '@path': 'name' } },
    { id: 'move', '@catalogId': overlay, component: 'MenuItem', label: 'Move', action: { event: { name: 'move' } } },
  ] } },
].map((message) => `${JSON.stringify(message)}\n`).join('');

const actions = 'window.juiMessages.filter((message) => message.type === "action").length';
const menu = 'Boolean(document.querySelector("[data-jui-a11y] [role=menuitem]"))';
const rows = `[...document.querySelectorAll('[data-jui-a11y] [role=button]')].map((row) => [Number((row.getAttribute('aria-label') || row.textContent).slice(4)), row.getBoundingClientRect()]).filter(([row]) => row > 0)`;
// Two rows inside the window: the focused row stays in the mirror when it has left it.
const place = `(() => { const [one, two] = ${rows}.filter(([, { y }]) => y > 100 && y < 700); return two && Math.round(one[0] * (two[1].y - one[1].y) / (two[0] - one[0]) - one[1].y); })()`;
const middle = `(() => { const box = ${rows}.find(([, { y }]) => y > 300)[1]; return [box.x + box.width / 2, box.y + box.height / 2]; })()`;
// The times of a finger's moves as the browser took them, and how many of them it merged into others.
const watch = `window.merged = 0; window.times = []; addEventListener('pointerdown', () => { window.times = []; }, true);
  for (const type of ['pointermove', 'pointerup']) addEventListener(type, (event) => {
    const moves = event.getCoalescedEvents?.() ?? [];
    window.merged += Math.max(0, moves.length - 1);
    window.times.push(...(moves.length ? moves : [event]).map(({ timeStamp }) => timeStamp));
  }, true); true`;
// The longest time without a move in the last tenth of a second before the lift.
const pause = '(() => { const near = window.times.filter((time) => window.times.at(-1) - time <= 100); return Math.max(...near.slice(1).map((time, index) => time - near[index])); })()';

const touch = (session, type, points) => session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y })) });

async function rest(session) {
  const drawn = 'jui.debug({ command: "trace" }).then(({ frames }) => frames.length)';
  for (let [now, last] = [Date.now(), Date.now()]; now - last < idleMs; now = Date.now()) {
    if (await evaluate(session, drawn)) last = now;
    await sleep(100);
  }
  return Number(await until(session, `String(${place} ?? '')`, slowMs, 'two rows in the window'));
}

async function flick(session, upward) {
  const from = await rest(session);
  await evaluate(session, 'window.times = []; window.merged = 0');
  await session.send('Input.synthesizeScrollGesture', { x: 195, y: upward ? 700 : 200, yDistance: upward ? -finger : finger, speed: 3000, gestureSourceType: 'touch', preventFling: false });
  const way = Math.abs(await rest(session) - from);
  const [moves, merged] = JSON.parse(await evaluate(session, 'JSON.stringify([window.times.length, window.merged])'));
  return { way, from, moves, merged, pause: Math.round(await evaluate(session, pause)) };
}

// A busy machine lets the finger itself pause: after 40 ms without a move the core rightly takes it for resting. It also sends a whole flick as
// one move and a lift of the same time, which has no speed to take (#1705). Both are done again.
async function flicks(session, name) {
  const ways = [];
  let merged = 0;
  for (let tries = 0; ways.length < rounds && tries < rounds * triesEach; tries++) {
    const seen = await flick(session, tries % 2 === 0);
    // Says of a list that stood still whether the page got the finger at all.
    if (seen.way === 0) results.push(`note ${name}: flick ${tries + 1} did not move the list from ${seen.from} px; the page got ${seen.moves} moves, ${seen.merged} of them merged`);
    merged += seen.merged;
    if (seen.moves < movesLeast) results.push(`note ${name}: the page got the flick as ${seen.moves} events (${seen.way} px), not judged`);
    else if (seen.pause < pauseMost) ways.push(seen.way);
    else results.push(`note ${name}: the finger paused for ${seen.pause} ms (${seen.way} px), not judged`);
  }
  return { ways, merged };
}

async function hold(session) {
  const at = await evaluate(session, middle);
  const before = await evaluate(session, actions);
  const down = touch(session, 'touchStart', [at]);
  await until(session, `${menu} || null`, slowMs, 'the menu').catch(() => null);
  const opened = await evaluate(session, menu);
  await Promise.all([down, touch(session, 'touchEnd', [])]);
  await sleep(300);
  const sent = await evaluate(session, actions) - before;
  if (await evaluate(session, menu)) await closeMenu(session);
  return { opened, sent };
}

async function closeMenu(session) {
  for (const type of ['keyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'Escape' });
  await until(session, `!${menu} || null`, slowMs, 'the closed menu');
}

async function judge(session) {
  await session.send('Emulation.setCPUThrottlingRate', { rate: slowdown });
  const name = `page slowed by ${slowdown}`;
  const { ways, merged } = await flicks(session, name);
  const glided = ways.filter((way) => way >= finger + glideLeast).length;
  check(`${name}: a flick of ${finger} px glides, all of ${rounds} but one at least (${ways.join(', ')} px)`, ways.length === rounds && glided >= rounds - 1);
  check(`${name}: the browser merged moves`, merged > 0);
  const held = await hold(session);
  check(`${name}: a finger that stays opens the menu, and its lift sends nothing`, held.opened && held.sent === 0, JSON.stringify(held));
}

async function main() {
  let running;
  setTimeout(() => { console.error(`timed out; unanswered: ${running?.unanswered() ?? 'Chrome not started'}; ${results.join(' | ')}`); process.exit(2); }, 240000).unref();
  await mkdir(join(stage, 'busy'), { recursive: true });
  await writeFile(join(stage, 'busy/rows.jsonl'), page);
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  running = session;
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=busy/rows.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, `${rows}.length > 1 ? "x" : null`, 60000, 'the rows');
    await evaluate(session, watch);
    // a command that fails is answered too: without a reply the promise, and the test, stood for good (#1705)
    const refused = await evaluate(session, 'Promise.race([jui.debug({ command: "pixels" }).then(({ error }) => error ? String(error) : "no error"), new Promise((resolve) => setTimeout(resolve, 5000, "no answer"))])');
    check('a debug command that fails is answered with its error', refused.includes('Error'), refused);
    await judge(session);
    await session.send('Emulation.setCPUThrottlingRate', { rate: 1 });
    await evaluate(session, `PointerEvent.prototype.getCoalescedEvents = function () {
      return [new PointerEvent('pointermove', { clientX: this.clientX, clientY: this.clientY })];
    }`);
    const { way: bare } = await flick(session, true);
    check(`merged moves that do not say whose they are: a flick of ${finger} px moves the list (${bare} px)`, bare > finger / 2);
    await evaluate(session, 'delete PointerEvent.prototype.getCoalescedEvents');
    const { way } = await flick(session, true);
    check(`without getCoalescedEvents: a flick of ${finger} px moves the list (${way} px)`, way > finger / 2);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const complaints = consoleLines(session).filter((text) => !text.startsWith('info') && !text.startsWith('log'));
    check('no console warning or error', complaints.length === 0, complaints.slice(0, 5).join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  console.log(`${version}\n${results.join('\n')}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
