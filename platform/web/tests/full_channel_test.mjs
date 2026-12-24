// More actions than the channel to the protocol worker holds: every one must reach the agent once, in the order of the presses. The protocol
// worker stands still while the person presses on, so the ring (64 KiB, on a cross-origin isolated page) fills up; the rest must wait in line and
// not get lost. When the worker goes on it finds more than its buffer takes in one turn, so a record that lies across that cut must stay whole.
// The drawing worker stands still too, as on a busy phone, so one frame gets every press: the core holds 16 KiB of actions (#1450).
// Usage: node full_channel_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const wait = 30000;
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
// The driver's workers start with this: a message { still } makes such a worker wait until the page sets that flag, at most two minutes.
const starter = `import '../js/render_host.js';
addEventListener('message', ({ data }) => { if (data.still) Atomics.wait(new Int32Array(data.still), 0, 0, 120000); });
`;
const started = `(() => { const Native = Worker; window.Worker = function (url, options) { return new Native(new URL('./full_channel/starter.js', document.baseURI), options); }; })()`;
const lines = `juiMessages.filter(({ type }) => type === 'action').flatMap(({ json }) => json.split('\\n').filter(Boolean)).map((line) => JSON.parse(line))`;
const sent = `${lines}.flatMap(({ action }) => action ?? [])`;
let failures = 0;

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} full channel: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

async function press(session) {
  await evaluate(session, 'window.still = new SharedArrayBuffer(4); window.busy = new SharedArrayBuffer(4); jui.protocol.postMessage({ still }); jui.render.postMessage({ still: busy })');
  for (const name of pressed) {
    const [x, y] = await evaluate(session, `(() => { const { x, y, width, height } = [...document.querySelectorAll('[role=button]')].find((each) => (each.ariaLabel || each.textContent) === '${name}').getBoundingClientRect(); return [x + width / 2, y + height / 2]; })()`);
    for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
  }
}

async function main() {
  mkdirSync(join(stage, 'full_channel'), { recursive: true });
  writeFileSync(join(stage, 'full_channel', 'starter.js'), starter);
  writeFileSync(join(stage, 'full_channel', 'page.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 500, height: 1600, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: started });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/coi/index.html?debug&protocol=protocol.wasm&stream=full_channel/page.jsonl&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}` });
    await until(session, `document.querySelectorAll('[role=button]').length === ${buttons} || null`, wait, 'the buttons');
    await press(session);
    const release = (flag) => evaluate(session, `Atomics.store(new Int32Array(${flag}), 0, 1), Atomics.notify(new Int32Array(${flag}), 0)`);
    await release('busy');
    await evaluate(session, 'jui.debug({ command: "frame" }).then(() => true)');
    const early = await evaluate(session, `${sent}.length`);
    check('the presses are over while the protocol worker stands still', early === 0, `${early} actions`);
    await release('still');
    check('they are more than the channel holds, and than the core holds in one frame', pressed.length * noteBytes > Math.max(ringBytes, coreBytes));
    await until(session, `${sent}.length >= ${pressed.length} || null`, wait, 'every action').catch(() => {});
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
