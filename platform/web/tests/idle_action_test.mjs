// An action pressed on the web carries the time of the press, also after the screen has been idle for an hour (#913): the frame record's
// wall time reaches the core before the input records of the frame, with no frame drawn for the clock advance itself.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const oldClock = 0;
const hour = 3600000;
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

async function main() {
  const folder = join(stage, 'idle');
  mkdirSync(folder, { recursive: true });
  writeFileSync(join(folder, 'press.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 640, height: 400, deviceScaleFactor: 1, mobile: false });
    const origin = `http://127.0.0.1:${server.address().port}`;
    await session.send('Page.navigate', { url: `${origin}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=idle/press.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, 'window.juiMessages.some(m => m.type === "fonts") && window.juiMessages.some(m => m.type === "streamed") || null', 60000, 'fonts and stream');
    await until(session, 'document.querySelector("[data-jui-a11y] [role=button]") ? "x" : null', 20000, 'button');
    await sleep(200);
    await trace(session);
    await evaluate(session, `jui.debug({ command: "clock", at: ${oldClock}, origin: performance.timeOrigin }).then(() => true)`);
    const framed = await evaluate(session, 'jui.debug({ command: "frame" }).then((reply) => reply.framed)');
    check('the frame at the old clock is drawn', framed === true);
    const before = await trace(session);
    await evaluate(session, `jui.debug({ command: "clock", origin: performance.timeOrigin - ${hour} }).then(() => true)`);
    await sleep(150);
    const idle = await trace(session);
    check('no frame is drawn when the clock advances an hour', idle.frames.length === 0 && idle.clock && idle.clock.wall === before.clock.wall,
      JSON.stringify({ frames: idle.frames.length, clock: idle.clock, before: before.clock }));
    await evaluate(session, `import('./js/main.js').then(({ pointerPhase }) => {
      const box = document.getElementById('screen').getBoundingClientRect();
      const button = document.querySelector('[data-jui-a11y] [role=button]').getBoundingClientRect();
      const unit = (value) => Math.round(value * devicePixelRatio * 64);
      const x = unit(button.left + button.width / 2 - box.left);
      const y = unit(button.top + button.height / 2 - box.top);
      const time = Math.round((performance.now() + ${hour}) * 1000);
      jui.inject((batch) => {
        batch.pointer(time, pointerPhase.down, 1, x, y, 0, 0, 1, 0);
        batch.pointer(time + 16000, pointerPhase.up, 1, x, y, 0, 0, 0, 0);
      });
      return true;
    })`);
    await until(session, 'window.juiMessages.find(m => m.type === "action") ? "x" : null', 10000, 'action');
    await sleep(250);
    const actionText = await evaluate(session, 'window.juiMessages.find(m => m.type === "action").json');
    const action = JSON.parse(actionText.split('\n').filter(Boolean).at(-1)).action;
    const after = await trace(session);
    const stamp = Date.parse(action.timestamp);
    const oldWall = before.clock.wall;
    const digest = action.metadata?.extensions?.org_simplesoftware_jui_digest;
    check('the action timestamp is the press time, not the last frame an hour earlier', stamp - oldWall >= hour && stamp - oldWall < hour + 60000,
      JSON.stringify({ timestamp: action.timestamp, stamp, oldWall, elapsed: stamp - oldWall }));
    check('the action comes from the first frame drawn for the press, with no extra frame before it',
      after.frames.length >= 1 && Math.abs(stamp - after.frames[0].wall) <= 1000 && after.frames[0].digest === digest,
      JSON.stringify({ stamp, frames: after.frames, digest }));
    const press = action.metadata?.extensions?.org_simplesoftware_jui_press;
    check('the action carries the number of its press, and the session is not zero', /^(?!0{16})[0-9a-f]{16}-[1-9][0-9]*$/.test(press), press);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter(m => m.type === "error" || m.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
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
