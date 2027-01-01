// More actions than the channel to the protocol worker holds: every one must reach the agent once, in the order of the presses. The protocol
// worker stands still while the person presses on, so the ring (64 KiB, on a cross-origin isolated page) fills up; the rest must wait in line and
// not get lost. When the worker goes on it finds more than its buffer takes in one turn, so a record that lies across that cut must stay whole.
// The drawing worker stands still too, as on a busy phone, so one frame gets every press: the core holds 16 KiB of actions (#1450).
// A worker stands still for as long as the server holds an answer back that it waits for. Its clock cannot be asked meanwhile, so the frames are the
// browser's; the clock and the timers are the test's, and stand still too.
// Usage: node full_channel_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { evaluate, frames, installClock, launch, serve, until, webgl } from './browser.mjs';
import { coreReady, frameMs, has } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const steps = 200; // frames of the browser: how many one answer takes is the machine's
const buttons = 20;
const rounds = 2;
const noteBytes = 3000;
const ringBytes = 65536;
const coreBytes = 16384;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const names = Array.from({ length: buttons }, (_, index) => `press${index}`);
const pressed = Array.from({ length: rounds }, () => names).flat();
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { note: 'n'.repeat(noteBytes) } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: names },
    ...names.flatMap((name) => [{ id: name, component: 'Button', child: `${name}_text`, action: { event: { name, context: { note: { '@path': '/note' } } } } },
      { id: `${name}_text`, component: 'Text', text: name }])] } },
];
// The driver's workers start with this: a message { still } makes such a worker wait for that file.
const starter = `import '../js/render_host.js';
addEventListener('message', ({ data }) => {
  if (!data.still) return;
  const file = new XMLHttpRequest();
  file.open('GET', data.still, false);
  file.send();
});
`;
const started = `(() => { const Native = Worker; window.Worker = function (url, options) { return new Native(new URL('./full_channel/starter.js', document.baseURI), options); }; })()`;
const lines = `juiMessages.filter(({ type }) => type === 'action').flatMap(({ json }) => json.split('\\n').filter(Boolean)).map((line) => JSON.parse(line))`;
const sent = `${lines}.flatMap(({ action }) => action ?? [])`;
const pointer = 13; // the kind of a record (records_layout.js)
// The presses and releases that the core has been given since the last question.
const given = `jui.debug({ command: 'trace' }).then(({ frames }) => frames.flatMap(({ records }) => records).filter((kind) => kind === ${pointer}).length)`;
let failures = 0;

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} full channel: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// Each worker's file: `asked` when the worker stands still, which it does until `letGo`.
function gates(server) {
  const all = Object.fromEntries(['protocol', 'render'].map((worker) => {
    const gate = {};
    gate.asked = new Promise((resolve) => { gate.stands = resolve; });
    gate.open = new Promise((resolve) => { gate.letGo = resolve; });
    return [worker, gate];
  }));
  server.before = (url) => {
    const gate = all[basename(url, '.gate')];
    gate?.stands();
    return gate?.open;
  };
  return all;
}

// Frames of the browser, with the test's time going on by as much.
async function comes(session, clock, expression) {
  for (let step = 0; step < steps; step++) {
    if (await evaluate(session, expression)) return true;
    await frames(session);
    await clock.advance(frameMs);
  }
  return evaluate(session, expression);
}

async function press(session, { protocol, render }) {
  await evaluate(session, `for (const worker of ['protocol', 'render']) jui[worker].postMessage({ still: new URL('full_channel/' + worker + '.gate', location.href).href })`);
  await until(session, () => Promise.all([protocol.asked, render.asked]), 'both workers stand still');
  for (const name of pressed) {
    const [x, y] = await evaluate(session, `(() => { const { x, y, width, height } = [...document.querySelectorAll('[role=button]')].find((each) => (each.ariaLabel || each.textContent) === '${name}').getBoundingClientRect(); return [x + width / 2, y + height / 2]; })()`);
    for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
  }
}

async function main() {
  mkdirSync(join(stage, 'full_channel'), { recursive: true });
  writeFileSync(join(stage, 'full_channel', 'starter.js'), starter);
  for (const worker of ['protocol', 'render']) writeFileSync(join(stage, 'full_channel', `${worker}.gate`), '');
  writeFileSync(join(stage, 'full_channel', 'page.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const workers = gates(server);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 500, height: 1600, deviceScaleFactor: 1, mobile: false });
    const clock = await installClock(session);
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: started });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/coi/index.html?debug&protocol=protocol.wasm&stream=full_channel/page.jsonl&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}` });
    await until(session, `window.jui && ${coreReady} && ${has('streamed')} && ${has('drawn')} || null`, 'the page');
    await evaluate(session, 'import(new URL("js/a11y.js", location.href).href).then(() => true)');
    if (!await comes(session, clock, `document.querySelectorAll('[role=button]').length === ${buttons}`)) throw new Error('the buttons are not there');
    await evaluate(session, given);
    await press(session, workers);
    workers.render.letGo();
    let taken = 0;
    await until(session, async () => (taken += await evaluate(session, given)) >= 2 * pressed.length, 'the presses in the core');
    const early = await evaluate(session, `${sent}.length`);
    check('the presses are over while the protocol worker stands still', early === 0, `${early} actions`);
    workers.protocol.letGo();
    check('they are more than the channel holds, and than the core holds in one frame', pressed.length * noteBytes > Math.max(ringBytes, coreBytes));
    await comes(session, clock, `${sent}.length >= ${pressed.length}`);
    const arrived = await evaluate(session, `${sent}.map(({ name, context }) => name + ' ' + (context?.note?.length ?? 0))`);
    const wanted = pressed.map((name) => `${name} ${noteBytes}`);
    check('every action arrives once, whole and in its order', JSON.stringify(arrived) === JSON.stringify(wanted), JSON.stringify(arrived));
    const others = await evaluate(session, `${lines}.filter(({ action }) => !action).map((each) => JSON.stringify(each).slice(0, 200))`);
    check('nothing else is told to the agent', others.length === 0, others.join(' | '));
    const errors = await evaluate(session, `juiMessages.filter(({ type }) => /error|rejected/.test(type)).map((each) => JSON.stringify(each).slice(0, 200))`);
    check('no error', errors.length === 0, errors.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
