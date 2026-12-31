// A tap on a page whose main thread is busy is a tap, however late its release is handled, and a held finger is a long press (#1125): the
// core decides by what the page says, never by the worker's clock. The page hangs right after the press has gone to the core, for 0.7 or
// 1.5 s in which the worker has its frames; the release comes 60 ms after the press and waits behind the hang. Then the browser may hand over
// the release first or run the timers that came due first: each tap, by finger and by mouse, is played both ways, and each sends the Button's
// action once, opens no menu and draws nothing while the page hangs (on WebGL2 the core is on the page and cannot). Then a press that
// stays opens the menu while it is held, on a page at rest after half a second and on a busy one once the page is back. The clock, the frames
// and so the hang are the test's (stepped.mjs). JUI_WEBKIT plays the mouse half in Playwright's WebKit (webkit.sh).
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, webgl, withoutWorkerPreloads } from './browser.mjs';
import { framesUntil, open, pass, settle, touch } from './stepped.mjs';
import { launchWebkit } from './webkit.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const webkit = Boolean(process.env.JUI_WEBKIT);
const stalls = [700, 1500];
// after a hang of so many ms the menu opens at most so many after the press: 505 and 1005 are the exact ones
const heldMost = { 0: 550, 700: 1100 };
const origin = 1766000000000;
const tapMs = 60;
const holdMs = 500;
// frames from the release to the action, and from the press or the end of the hang to the menu
const actionFrames = 1;
const menuFrames = 60;
const afterMs = 300;
const offFrame = 5;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const actions = 'window.juiMessages.filter((message) => message.type === "action").length';
const menu = 'Boolean(document.querySelector("[data-jui-a11y] [role=menuitem]"))';
const hang = `window.stall = 0; window.releaseAt = null;
addEventListener('pointerdown', () => {
  window.seen = { down: self.__juiClock.now() };
  if (!window.stall) return;
  window.releaseAt = window.seen.down + ${tapMs};
  self.__juiClock.stall(window.stall);
});
addEventListener('pointerup', (event) => {
  if (window.releaseAt !== null) Object.defineProperty(event, 'timeStamp', { value: window.releaseAt });
  Object.assign(window.seen, { up: event.timeStamp, handled: self.__juiClock.now() });
}, true); true`;

async function press(session, clock, finger, down, [x, y]) {
  if (finger) return touch(session, clock, down ? 'touchStart' : 'touchEnd', x, y);
  if (webkit) await (down ? session.page.mouse.down() : session.page.mouse.up());
  else await session.send('Input.dispatchMouseEvent', { type: down ? 'mousePressed' : 'mouseReleased', x, y, button: 'left', buttons: down ? 1 : 0, clickCount: 1 });
  return clock.idle();
}

const trace = async (session) => JSON.parse(await evaluate(session, 'jui.debug({ command: "trace" }).then((reply) => JSON.stringify(reply))')).frames;

async function tap(session, clock, place, finger, stall, timersFirst) {
  const name = `${finger ? 'finger' : 'mouse'}, page busy ${stall} ms, ${timersFirst ? 'its late timers' : 'the release'} first`;
  await evaluate(session, `window.stall = ${stall}; true`);
  const before = await evaluate(session, actions);
  await trace(session);
  await press(session, clock, finger, true, place);
  if (timersFirst) await clock.frame();
  await press(session, clock, finger, false, place);
  const frames = await framesUntil(session, clock, `${actions} > ${before}`, actionFrames);
  await pass(clock, afterMs);
  const seen = await evaluate(session, 'Object.fromEntries(Object.entries(window.seen).map(([name, time]) => [name, Math.round(time)]))');
  const inside = (await trace(session)).filter(({ wall }) => wall > origin + seen.down + 200 && wall < origin + seen.handled - 20);
  const sent = await evaluate(session, actions) - before;
  const opened = await evaluate(session, menu);
  const ok = sent === 1 && !opened && seen.up - seen.down === tapMs && seen.handled - seen.down >= stall && (webgl || inside.length === 0);
  check(`${name}: a tap of ${tapMs} ms sends its action`, ok, `${sent} actions, the first after ${frames} frames, menu ${opened}, down for ${seen.up - seen.down} ms, release handled after ${seen.handled - seen.down} ms, ${inside.length} frames meanwhile${inside.map((frame) => `, ${Math.round(frame.wall - origin - seen.down)} ms after the press with the records ${JSON.stringify(frame.records)}`).join('')}`);
  if (opened) await closeMenu(session, clock);
  await settle(clock);
}

async function closeMenu(session, clock) {
  await session.send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'Escape' });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Escape' });
  if (await framesUntil(session, clock, `!${menu}`, menuFrames) === null) throw new Error('the menu does not close');
}

async function held(session, clock, place, finger, stall) {
  await evaluate(session, `window.stall = ${stall}; true`);
  const before = await evaluate(session, actions);
  await press(session, clock, finger, true, place);
  // half a second is a whole number of frames: with the frames a little off the press no rounding decides which of them comes first
  await clock.advance(offFrame);
  const frames = await framesUntil(session, clock, menu, menuFrames);
  const after = Math.round(await clock.now() - await evaluate(session, 'window.seen.down'));
  await evaluate(session, 'window.releaseAt = null; true');
  await press(session, clock, finger, false, place);
  await pass(clock, afterMs);
  const ok = frames !== null && after >= holdMs && after <= heldMost[stall] && await evaluate(session, menu) && await evaluate(session, actions) === before;
  check(`a held ${finger ? 'finger' : 'mouse button'} opens the menu before it is lifted, page busy ${stall} ms (${after} ms after the press)`, ok);
  if (await evaluate(session, menu)) await closeMenu(session, clock);
  await settle(clock);
}

async function main() {
  const folder = join(stage, 'busy');
  mkdirSync(folder, { recursive: true });
  const lines = readFileSync(join(root, 'scenarios/packages/press_late_frame.jsonl'), 'utf8').split('\n');
  writeFileSync(join(folder, 'menu.jsonl'), `${lines.filter((line) => line.startsWith('{"version"')).join('\n')}\n`);
  const server = await serve(stage);
  const { chrome, session } = await (webkit ? launchWebkit() : launch(profile, icd));
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 400, deviceScaleFactor: 1, mobile: false });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true });
    // WebKit's session takes scripts for a page from Playwright's context only
    const clocked = webkit ? { send: (method, params) => (method === 'Page.addScriptToEvaluateOnNewDocument' ? session.context.addInitScript(params.source) : session.send(method, params)) } : session;
    const clock = await installClock(clocked, { ownFrames: true, origin });
    const adapter = webkit || webgl ? '' : '&adapter=swiftshader';
    await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug${adapter}&protocol=protocol.wasm&stream=busy/menu.jsonl`);
    const button = '[...document.querySelectorAll("[data-jui-a11y] [role=button]")].find((element) => (element.getAttribute("aria-label") || element.textContent) === "Table 7")';
    await settle(clock);
    await evaluate(session, hang);
    const place = await evaluate(session, `(() => { const box = ${button}.getBoundingClientRect(); return [box.x + box.width / 2, box.y + box.height / 2]; })()`);
    if (webkit) await session.page.mouse.move(...place);
    const fingers = webkit ? [false] : [true, false];
    for (const finger of fingers) for (const stall of stalls) for (const timersFirst of [false, true]) await tap(session, clock, place, finger, stall, timersFirst);
    for (const finger of fingers) for (const stall of Object.keys(heldMost).map(Number)) await held(session, clock, place, finger, stall);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const complaints = withoutWorkerPreloads(consoleLines(session), webkit).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', complaints.length === 0, complaints.join(' | '));
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
    session.close?.();
  }
  console.log(`${results.join('\n')}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
