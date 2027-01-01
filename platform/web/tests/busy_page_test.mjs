// busy_page_test.mjs ROOT STAGE PROFILE ICD: a finger on a page that is too busy for it (#1207), with Chrome's real touch events. A List of
// Buttons with a context menu each. The clock and the frames are the test's (stepped.mjs), and the page has its turn in one frame of four only:
// 1. a flick glides: the list goes on after the lift. While the page hangs the browser keeps the finger's moves and hands them over as one, and
//    the core needs each of them to know the speed. The hang ends when the browser has them all (a request that the test answers);
// 2. a finger that stays opens the menu, and its lift sends nothing. (A short tap on a busy page: busy_test.mjs.)
// 3. in a browser without getCoalescedEvents a flick still moves the list: each move goes in as it comes. (Whether it glides then depends
//    on whether the browser merged moves, which is what 1 shows.)
// 4. merged moves that hold only a place and a time (no finger's number, no touch) move the list too: whose they are says the event around them
//    (#1873; what Safari puts in them is not known).
// Whether moves that wait together are merged is the browser's matter: one flick in a hundred has none. Such a flick has to glide and to have all its moves
// too, but judged nothing, and another is played for it: `playsMost` in all, and the test fails when fewer than `rounds` of them had merged moves.
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { during, frameMs, framesUntil, open, pass, settle, touch } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
const rounds = 4;
const playsMost = 12;
const slowdown = 4;
const rowCount = 400;
const finger = 400;
const glideLeast = 200;
// a flick is so many turns of the page, each with as many moves as the frames it takes
const turns = 2;
const menuFrames = 40;
const afterMs = 300;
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
// Each move has the time at which the finger was there, by its place, whenever the page hears of it. The page hangs after the first of a turn.
const watch = `window.merged = 0; window.moves = 0; window.timeOf = {};
  const own = PointerEvent.prototype.getCoalescedEvents;
  const stamp = (event) => { const time = window.timeOf[Math.round(event.clientY)]; if (time !== undefined) Object.defineProperty(event, 'timeStamp', { value: time }); return event; };
  PointerEvent.prototype.getCoalescedEvents = function () { return own.call(this).map(stamp); };
  addEventListener('pointermove', (event) => {
    const { length } = own.call(stamp(event));
    window.moves += length;
    window.merged += length - 1;
  }, true);
  addEventListener('pointermove', () => {
    if (!window.hangs) return;
    window.hangs = false;
    self.__juiClock.stall(${(slowdown - 1) * frameMs});
    const request = new XMLHttpRequest();
    request.open('GET', 'index.html', false);
    request.send();
  }); true`;

const move = (session, y) => session.send('Input.dispatchTouchEvent', { type: 'touchMove', touchPoints: [{ x: 195, y, id: 1 }] });

// One turn of the page: it hangs with the first move, and the browser takes the others meanwhile.
async function turn(session, clock, server, ys) {
  const at = await clock.now();
  await evaluate(session, `Object.assign(window.timeOf, ${JSON.stringify(Object.fromEntries(ys.map((y, index) => [y, at + index * frameMs])))}); window.hangs = true`);
  let goOn;
  const over = new Promise((resolve) => { goOn = resolve; });
  const hangs = new Promise((resolve) => { server.before = (path) => { if (!path.endsWith('/index.html')) return null; resolve(); return over; }; });
  const first = move(session, ys[0]);
  await hangs;
  const others = ys.slice(1).map((y) => move(session, y));
  await session.send('Browser.getVersion');
  goOn();
  await Promise.all([first, ...others]);
  server.before = null;
  await clock.frame();
}

// The same way of the finger on a page that has its turn in every frame.
async function eachMove(session, clock, ys) {
  for (const y of ys) {
    await touch(session, clock, 'touchMove', 195, y);
    await clock.frame();
  }
}

async function flick(session, clock, upward, takeTurn) {
  await settle(clock);
  const from = await evaluate(session, place);
  await evaluate(session, 'window.timeOf = {}; window.moves = 0; window.merged = 0');
  const start = upward ? 700 : 200;
  const by = (upward ? -finger : finger) / (turns * slowdown);
  await touch(session, clock, 'touchStart', 195, start);
  await clock.frame();
  for (let each = 0; each < turns; each++) await takeTurn(Array.from({ length: slowdown }, (none, index) => start + by * (each * slowdown + index + 1)));
  await touch(session, clock, 'touchEnd');
  await settle(clock);
  const [to, moves, merged] = await evaluate(session, `[${place}, window.moves, window.merged]`);
  return { way: Math.abs(to - from), moves, merged };
}

async function hold(session, clock) {
  const [x, y] = await evaluate(session, middle);
  const before = await evaluate(session, actions);
  await touch(session, clock, 'touchStart', x, y);
  let opened = false;
  for (let frames = 0; !opened && frames < menuFrames; frames += slowdown) {
    await evaluate(session, `self.__juiClock.stall(${(slowdown - 1) * frameMs}); true`);
    await clock.frame();
    opened = await evaluate(session, menu);
  }
  await touch(session, clock, 'touchEnd');
  await pass(clock, afterMs);
  const sent = await evaluate(session, actions) - before;
  if (await evaluate(session, menu)) await closeMenu(session, clock);
  return { opened, sent };
}

// Whether the canvas has the focus after a long press is the browser's word, by a clock of its own.
async function closeMenu(session, clock) {
  await evaluate(session, 'document.getElementById("screen").focus()');
  for (const type of ['keyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'Escape' });
  if (await framesUntil(session, clock, `!${menu}`, menuFrames) === null) throw new Error('the menu does not close');
}

async function judge(session, clock, server) {
  const name = `page slowed by ${slowdown}`;
  const flicks = [];
  const judged = () => flicks.filter(({ merged }) => merged > 0).length;
  while (judged() < rounds && flicks.length < playsMost) flicks.push(await flick(session, clock, flicks.length % 2 === 0, (ys) => turn(session, clock, server, ys)));
  check(`${name}: each of ${flicks.length} flicks of ${finger} px glides (${flicks.map(({ way }) => way).join(', ')} px)`, flicks.every(({ way }) => way >= finger + glideLeast), JSON.stringify(flicks));
  check(`${name}: the page has all moves of each`, flicks.every(({ moves }) => moves === turns * slowdown), JSON.stringify(flicks));
  check(`${name}: the browser merged moves in ${rounds} of them`, judged() === rounds, JSON.stringify(flicks));
  const held = await hold(session, clock);
  check(`${name}: a finger that stays opens the menu, and its lift sends nothing`, held.opened && held.sent === 0, JSON.stringify(held));
}

async function main() {
  await mkdir(join(stage, 'busy'), { recursive: true });
  await writeFile(join(stage, 'busy/rows.jsonl'), page);
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    const clock = await installClock(session, { ownFrames: true });
    await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=busy/rows.jsonl`);
    await settle(clock);
    await evaluate(session, watch);
    // a command that fails is answered too: without a reply the promise, and the test, stood for good (#1705)
    const refused = await during(clock, evaluate(session, 'jui.debug({ command: "pixels" }).then(({ error }) => error ? String(error) : "no error")'));
    check('a debug command that fails is answered with its error', refused.includes('Error'), refused);
    await judge(session, clock, server);
    await evaluate(session, `PointerEvent.prototype.getCoalescedEvents = function () {
      return [new PointerEvent('pointermove', { clientX: this.clientX, clientY: this.clientY })];
    }`);
    const { way: bare } = await flick(session, clock, true, (ys) => eachMove(session, clock, ys));
    check(`merged moves that do not say whose they are: a flick of ${finger} px moves the list (${bare} px)`, bare > finger / 2);
    await evaluate(session, 'delete PointerEvent.prototype.getCoalescedEvents');
    const { way } = await flick(session, clock, true, (ys) => eachMove(session, clock, ys));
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
