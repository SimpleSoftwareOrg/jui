// A tap on a page whose main thread is busy is a tap, however late its release is handled, and a held finger is a long press (#1125): the
// core decides by what the page says, never by the worker's clock. The page hangs right after the press has gone to the core, the
// release comes 60 ms after the press and waits behind the hang. BUSY_ROUNDS taps (default 4, on WebGL2 2) in a page that hangs for 0.7 or
// 1.5 s, by finger and by mouse in turn, each send the Button's action once, open no menu and draw nothing while the page hangs (on WebGL2
// the core is on the page and cannot). Then a press that stays opens the menu while it is held, on a page at rest after about half a second
// and on a busy one once the page is back. JUI_WEBKIT plays the mouse half in Playwright's WebKit (webkit.sh).
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until, webgl, withoutWorkerPreloads } from './browser.mjs';
import { launchWebkit } from './webkit.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const webkit = Boolean(process.env.JUI_WEBKIT);
const rounds = Number(process.env.BUSY_ROUNDS || (webgl ? 2 : 4));
const stalls = [700, 1500];
const heldStalls = webgl ? stalls.slice(0, 1) : [0, stalls[0]];
const tapMs = 60;
const holdMs = 500;
const slowMs = 4000;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const actions = 'window.juiMessages.filter((message) => message.type === "action").length';
const menu = 'Boolean(document.querySelector("[data-jui-a11y] [role=menuitem]"))';
const hang = `window.stall = 0; for (const type of ['pointerdown', 'pointerup']) addEventListener(type, (event) => {
  window.seen = { ...window.seen, [type]: { at: event.timeStamp, handled: performance.now() } };
  const end = performance.now() + (type === 'pointerdown' ? window.stall : 0);
  while (performance.now() < end);
}); true`;

function press(session, finger, down, [x, y]) {
  if (webkit) return down ? session.page.mouse.down() : session.page.mouse.up();
  if (finger) return session.send('Input.dispatchTouchEvent', { type: down ? 'touchStart' : 'touchEnd', touchPoints: down ? [{ x, y }] : [] });
  return session.send('Input.dispatchMouseEvent', { type: down ? 'mousePressed' : 'mouseReleased', x, y, button: 'left', buttons: down ? 1 : 0, clickCount: 1 });
}

const trace = async (session) => JSON.parse(await evaluate(session, 'jui.debug({ command: "trace" }).then((reply) => JSON.stringify(reply))')).frames;

async function tap(session, place, finger, stall) {
  const name = `${finger ? 'finger' : 'mouse'}, page busy ${stall} ms`;
  await evaluate(session, `window.stall = ${stall}; window.seen = {}`);
  const before = await evaluate(session, actions);
  await trace(session);
  const down = press(session, finger, true, place);
  await sleep(tapMs);
  await Promise.all([down, press(session, finger, false, place)]);
  await until(session, `${actions} > ${before} || null`, slowMs, 'the action').catch(() => null);
  await sleep(300);
  const seen = await evaluate(session, 'window.seen');
  const base = await evaluate(session, 'performance.timeOrigin');
  const inside = (await trace(session)).filter(({ wall }) => wall > base + seen.pointerdown.handled + 200 && wall < base + seen.pointerup.handled - 20);
  const late = seen.pointerup.handled - seen.pointerdown.handled;
  const sent = await evaluate(session, actions) - before;
  const opened = await evaluate(session, menu);
  const ok = sent === 1 && !opened && late >= stall && (webgl || inside.length === 0);
  if (!ok || process.env.BUSY_LOG) results.push(`${ok ? 'note' : 'FAIL'} ${name}: ${sent} actions, menu ${opened}, down for ${Math.round(seen.pointerup.at - seen.pointerdown.at)} ms, release handled after ${Math.round(late)} ms, ${inside.length} frames meanwhile${inside.map((frame) => `, ${Math.round(frame.wall - base - seen.pointerdown.handled)} ms after the press with the records ${JSON.stringify(frame.records)}`).join('')}`);
  if (opened) await closeMenu(session);
  return ok;
}

async function closeMenu(session) {
  await session.send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'Escape' });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Escape' });
  await until(session, `!${menu} || null`, slowMs, 'the closed menu');
}

async function held(session, place, finger, stall) {
  await evaluate(session, `window.stall = ${stall}; window.seen = {}; window.opened = 0; true`);
  await evaluate(session, `window.watch = setInterval(() => { if (!window.opened && ${menu}) window.opened = performance.now(); }, 10); true`);
  const before = await evaluate(session, actions);
  await press(session, finger, true, place);
  await until(session, 'window.opened || null', slowMs, 'the menu').catch(() => null);
  const after = await evaluate(session, 'clearInterval(window.watch); Math.round(window.opened - window.seen.pointerdown.at)');
  await press(session, finger, false, place);
  await sleep(300);
  const ok = after >= holdMs && await evaluate(session, menu) && await evaluate(session, actions) === before;
  check(`a held ${finger ? 'finger' : 'mouse button'} opens the menu before it is lifted, page busy ${stall} ms (${after} ms after the press)`, ok);
  if (await evaluate(session, menu)) await closeMenu(session);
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
    const adapter = webkit || webgl ? '' : '&adapter=swiftshader';
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug${adapter}&protocol=protocol.wasm&stream=busy/menu.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    const button = '[...document.querySelectorAll("[data-jui-a11y] [role=button]")].find((element) => (element.getAttribute("aria-label") || element.textContent) === "Table 7")';
    await until(session, `${button} ? "x" : null`, 60000, 'the button');
    await sleep(500);
    await evaluate(session, hang);
    const place = await evaluate(session, `(() => { const box = ${button}.getBoundingClientRect(); return [box.x + box.width / 2, box.y + box.height / 2]; })()`);
    if (webkit) await session.page.mouse.move(...place);
    let taken = 0;
    for (let round = 0; round < rounds; round++) taken += await tap(session, place, !webkit && round % 2 === 0, stalls[(webgl ? round : round >> 1) % 2]) ? 1 : 0;
    check(`a tap of ${tapMs} ms on a busy page sends its action: ${taken} of ${rounds}`, taken === rounds);
    for (const finger of webkit ? [false] : [true, false]) for (const stall of heldStalls) await held(session, place, finger, stall);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const complaints = withoutWorkerPreloads(consoleLines(session), webkit).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', complaints.length === 0, complaints.join(' | '));
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
    session.close?.();
  }
  console.log(`${results.join('\n')}\nbusy_test: ${Math.round(performance.now() / 100) / 10} s`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
