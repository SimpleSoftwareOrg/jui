// An action pressed on the web carries the time of the press, also after the screen has been idle for an hour (#913): the frame record's
// wall time reaches the core before the input records of the frame, with no frame drawn for the clock advance itself. The clock, the timers and
// the frames are the test's (stepped.mjs): the hour is one step.
// And a key that no frame has taken yet: the page says that it is busy until one has (js/debug.js), or the live player would take the picture from
// before the key for the answer to it. In the worker and on the page itself, through the ring of an isolated page and through a port.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, until } from './browser.mjs';
import { during, frameMs, framesUntil, open, pass, settle } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const origin = 1766000000000;
const hour = 3600000;
const idleMs = 150;
const afterMs = 250;
const actionFrames = 1;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['press'] },
    { id: 'press', component: 'Button', child: 'press_label', action: { event: { name: 'press' } } },
    { id: 'press_label', component: 'Text', text: 'Press' },
  ] } },
];

async function trace(session) {
  return JSON.parse(await evaluate(session, 'jui.debug({ command: "trace" }).then((reply) => JSON.stringify(reply))'));
}

const isBusy = (session) => evaluate(session, 'jui.debug({ command: "busy" }).then(({ busy }) => busy)');

async function keyWaits(session, clock, origin, path, render) {
  await open(session, clock, `${origin}/${path}/index.html?debug&adapter=swiftshader&render=${render}&protocol=protocol.wasm&stream=idle/press.jsonl`);
  await settle(clock);
  await evaluate(session, 'document.getElementById("screen").focus()');
  const seen = [await evaluate(session, 'crossOriginIsolated'), await isBusy(session)];
  for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'Enter', code: 'Enter', windowsVirtualKeyCode: 13 });
  await clock.idle();
  seen.push(await isBusy(session));
  await clock.frame();
  seen.push(await isBusy(session));
  const wanted = [path === 'coi', false, true, false];
  check(`a key waits for a frame, and the page says so until one has come: ${path === 'coi' ? 'ring' : 'port'}, ${render}`, JSON.stringify(seen) === JSON.stringify(wanted), `[isolated, before, waiting, after] ${seen}`);
}

async function main() {
  const folder = join(stage, 'idle');
  mkdirSync(folder, { recursive: true });
  writeFileSync(join(folder, 'press.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 640, height: 400, deviceScaleFactor: 1, mobile: false });
    const clock = await installClock(session, { ownFrames: true, origin });
    await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=idle/press.jsonl`);
    await until(session, 'document.querySelector("[data-jui-a11y] [role=button]") ? "x" : null', 'button');
    await settle(clock);
    await trace(session);
    const framed = await during(clock, evaluate(session, 'jui.debug({ command: "frame" }).then((reply) => reply.framed)'));
    check('the frame at the old clock is drawn', framed === true);
    const before = await trace(session);
    await clock.advance(hour);
    await pass(clock, idleMs);
    const idle = await trace(session);
    check('no frame is drawn when the clock advances an hour', idle.frames.length === 0 && idle.clock && idle.clock.wall === before.clock.wall,
      JSON.stringify({ frames: idle.frames.length, clock: idle.clock, before: before.clock }));
    await evaluate(session, `import('./js/main.js').then(({ pointerPhase }) => {
      const box = document.getElementById('screen').getBoundingClientRect();
      const button = document.querySelector('[data-jui-a11y] [role=button]').getBoundingClientRect();
      const unit = (value) => Math.round(value * devicePixelRatio * 64);
      const x = unit(button.left + button.width / 2 - box.left);
      const y = unit(button.top + button.height / 2 - box.top);
      const time = Math.round(self.__juiClock.now() * 1000);
      jui.inject((batch) => {
        batch.pointer(time, pointerPhase.down, 1, x, y, 0, 0, 1, 0);
        batch.pointer(time + 16000, pointerPhase.up, 1, x, y, 0, 0, 0, 0);
      });
      return true;
    })`);
    const pressed = origin + await clock.now();
    const frames = await framesUntil(session, clock, 'window.juiMessages.some(m => m.type === "action")', actionFrames);
    if (frames === null) throw new Error(`no action in ${actionFrames} frames`);
    await pass(clock, afterMs);
    const actionText = await evaluate(session, 'window.juiMessages.find(m => m.type === "action").json');
    const action = JSON.parse(actionText.split('\n').filter(Boolean).at(-1)).action;
    const after = await trace(session);
    const stamp = Date.parse(action.timestamp);
    const oldWall = before.clock.wall;
    const digest = action.metadata?.extensions?.org_simplesoftware_jui_digest;
    check('the action timestamp is the press time, not the last frame an hour earlier', stamp - oldWall >= hour && Math.abs(stamp - pressed) <= frameMs + 1,
      JSON.stringify({ timestamp: action.timestamp, stamp, pressed, oldWall, elapsed: stamp - oldWall }));
    check('the action comes from the first frame drawn for the press, with no extra frame before it',
      after.frames.length >= 1 && Math.abs(stamp - after.frames[0].wall) <= 1 && after.frames[0].digest === digest,
      JSON.stringify({ stamp, frames: after.frames, digest }));
    const press = action.metadata?.extensions?.org_simplesoftware_jui_press;
    check('the action carries the number of its press, and the session is not zero', /^(?!0{16})[0-9a-f]{16}-[1-9][0-9]*$/.test(press), press);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter(m => m.type === "error" || m.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    for (const path of ['coi', 'plain']) {
      for (const render of ['worker', 'main']) await keyWaits(session, clock, `http://127.0.0.1:${server.address().port}`, path, render);
    }
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  console.log(results.join('\n'));
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
