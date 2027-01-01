// start_window_test.mjs STAGE PROFILE ICD: what a page does while the render worker's start still waits for the device (#1705). The worker's
// popErrorScope is held, so the start stays in that wait; then the window is resized, the person turns the dark scheme on and clicks, and the host asks for a debug command, one that fails and the replay. All of it must count: the same page as when nothing is held, the
// same actions, and an answer to every command. Before, a command stood for good and a resize was not drawn.
// The clock, the timers and the frames are the test's (stepped.mjs).
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, until } from './browser.mjs';
import { framesUntil, has, pass, realFrame, stands, steady } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const startMs = 1000;
const changeMs = 300;
const pressMs = 80;
const answerFrames = 1;
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['press', 'name'] },
    { id: 'press', component: 'Button', child: 'label', action: { event: { name: 'press' } } },
    { id: 'label', component: 'Text', text: 'Press' },
    { id: 'name', component: 'TextField', label: 'Name', value: '' },
  ] } },
];
// Put before the render worker's own lines: its popErrorScope asks for window/go, and answers only when the test lets that request through.
const gate = `{ let gate; const real = GPUDevice.prototype.popErrorScope;
  GPUDevice.prototype.popErrorScope = function () { const result = real.call(this); gate ??= fetch(new URL('../window/go', import.meta.url)); return gate.then(() => result); }; }
`;
const commands = {
  busy: 'jui.debug({ command: "busy" }).then(({ busy }) => typeof busy)',
  failing: 'jui.debug({ command: "pixels" }).then(({ error }) => error ? "error" : "no error")',
  replay: 'jui.uploadReplay().then(({ type }) => type)',
};
const expected = { busy: 'boolean', failing: 'error', replay: 'replay' };

let failures = 0;
function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

// The test stands between the page and its server: the worker's script gets the gate, and the request the gate waits for is held.
function gateKeeper(session) {
  const keeper = { waiting: 0 };
  let letGo;
  const gone = new Promise((resolve) => { letGo = resolve; });
  const listener = async ({ method, params }) => {
    if (method !== 'Fetch.requestPaused') return;
    const { requestId, request, responseHeaders } = params;
    if (request.url.endsWith('window/go')) {
      keeper.waiting++;
      await gone;
      await session.send('Fetch.continueRequest', { requestId });
      return;
    }
    const { result } = await session.send('Fetch.getResponseBody', { requestId });
    const body = Buffer.concat([Buffer.from(gate), Buffer.from(result.body, result.base64Encoded ? 'base64' : 'utf8')]).toString('base64');
    await session.send('Fetch.fulfillRequest', { requestId, responseCode: 200, responseHeaders, body });
  };
  session.listeners.push(listener);
  return Object.assign(keeper, { letGo, stop: () => session.listeners.splice(session.listeners.indexOf(listener), 1) });
}

async function play(session, clock, url, hold, click) {
  await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 500, deviceScaleFactor: 1, mobile: false });
  await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: 'light' }] });
  await session.send('Page.navigate', { url: 'about:blank' });
  await until(session, `location.href === 'about:blank' && document.readyState === 'complete' || null`, 'the blank page');
  const held = gateKeeper(session);
  await session.send('Page.navigate', { url });
  if (!hold) {
    held.letGo();
    await stands(session, clock);
  } else await until(session, async () => held.waiting && await evaluate(session, `Boolean(window.jui) && ${has('ready')} && ${has('streamed')}`), 'the start that waits for the device');
  await pass(clock, startMs);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 600, height: 400, deviceScaleFactor: 1, mobile: false });
  await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: 'dark' }] });
  await realFrame(session);
  await pass(clock, changeMs);
  await evaluate(session, `window.answers = {}; ${Object.entries(commands).map(([name, command]) => `${command}.then((value) => { window.answers.${name} = value; });`).join(' ')} true`);
  // where the button stands: taken from the run that holds nothing, the held page may not have said it yet
  const point = click ?? await evaluate(session, '(() => { const box = document.querySelector("[data-jui-a11y] [role=button]").getBoundingClientRect(); return [box.x + box.width / 2, box.y + box.height / 2]; })()');
  for (const type of ['mousePressed', 'mouseReleased']) {
    await session.send('Input.dispatchMouseEvent', { type, x: point[0], y: point[1], button: 'left', clickCount: 1 });
    await pass(clock, pressMs);
  }
  await pass(clock, changeMs);
  const early = await evaluate(session, 'Object.keys(window.answers).length');
  if (hold) {
    held.letGo();
    await stands(session, clock);
  }
  await framesUntil(session, clock, `Object.keys(window.answers).length === ${Object.keys(commands).length}`, answerFrames);
  const picture = await steady(session, clock);
  held.stop();
  return {
    early,
    point,
    answers: await evaluate(session, 'JSON.stringify(window.answers)'),
    actions: await evaluate(session, 'window.juiMessages.filter((message) => message.type === "action").length'),
    picture,
  };
}

async function main() {
  mkdirSync(join(stage, 'window'), { recursive: true });
  writeFileSync(join(stage, 'window', 'go'), '');
  writeFileSync(join(stage, 'window', 'screen.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    const clock = await installClock(session, { ownFrames: true, lateFiles: true });
    await session.send('Network.enable');
    await session.send('Network.setCacheDisabled', { cacheDisabled: true });
    await session.send('Fetch.enable', { patterns: [{ urlPattern: '*/render_host.js', requestStage: 'Response' }, { urlPattern: '*/window/go', requestStage: 'Request' }] });
    const url = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=window/screen.jsonl`;
    const free = await until(session, () => play(session, clock, url, false), 'the page that nothing holds');
    const held = await until(session, () => play(session, clock, url, true, free.point), 'the page whose start is held');
    // the window is real: nothing is answered before the start has ended
    check('the start was held while the page sent its messages', held.early === 0, `${held.early} commands answered at once`);
    const inOrder = (answers) => JSON.stringify(Object.fromEntries(Object.keys(expected).map((name) => [name, answers[name]])));
    check('every command sent while the start waits is answered', inOrder(JSON.parse(held.answers)) === JSON.stringify(expected), held.answers);
    check('the click made while the start waits sends the action', held.actions === free.actions && free.actions === 1, `${held.actions} actions, ${free.actions} when not held`);
    check('the window resized and the scheme changed while the start waits are drawn', held.picture === free.picture, 'the pictures differ');
    if (held.picture !== free.picture) {
      writeFileSync(join(stage, 'window', 'free.png'), Buffer.from(free.picture, 'base64'));
      writeFileSync(join(stage, 'window', 'held.png'), Buffer.from(held.picture, 'base64'));
    }
    const complaints = consoleLines(session).filter((text) => !text.startsWith('info') && !text.startsWith('log'));
    check('no console warning or error', complaints.length === 0, complaints.slice(0, 5).join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
