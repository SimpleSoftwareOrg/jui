// start_window_test.mjs STAGE PROFILE ICD: what a page does while the render worker's start still waits for the device (#1705). The worker's
// popErrorScope is held, so the start stays in that wait; then the window is resized, the person turns the dark scheme on and clicks, and the host asks for a debug command, one that fails and the replay. All of it must count: the same page as when nothing is held, the
// same actions, and an answer to every command. Before, a command stood for good and a resize was not drawn.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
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
// Put before the render worker's own lines: its popErrorScope answers only when the test lets the request for window/go through.
const gate = `{ const gate = fetch(new URL('../window/go', import.meta.url)); const real = GPUDevice.prototype.popErrorScope;
  GPUDevice.prototype.popErrorScope = function () { const result = real.call(this); return gate.then(() => result); }; }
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
  let seen = session.events.length;
  let open = false;
  const waiting = [];
  const letThrough = (requestId) => session.send('Fetch.continueRequest', { requestId });
  const timer = setInterval(async () => {
    for (; seen < session.events.length; seen++) {
      const { method, params } = session.events[seen];
      if (method !== 'Fetch.requestPaused') continue;
      const { requestId, request } = params;
      if (request.url.endsWith('window/go')) {
        if (open) letThrough(requestId);
        else waiting.push(requestId);
      } else {
        session.send('Fetch.getResponseBody', { requestId }).then(({ result }) => session.send('Fetch.fulfillRequest', { requestId, responseCode: 200,
          responseHeaders: params.responseHeaders, body: Buffer.concat([Buffer.from(gate), Buffer.from(result.body, result.base64Encoded ? 'base64' : 'utf8')]).toString('base64') }));
      }
    }
  }, 10);
  return { letGo: () => { open = true; return Promise.all(waiting.splice(0).map(letThrough)); }, stop: () => clearInterval(timer) };
}

async function play(session, url, hold, click) {
  await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 500, deviceScaleFactor: 1, mobile: false });
  await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: 'light' }] });
  await session.send('Page.navigate', { url: 'about:blank' });
  await sleep(100);
  const held = gateKeeper(session);
  await session.send('Page.navigate', { url });
  await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
  await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
  if (!hold) await held.letGo();
  await sleep(1000);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 600, height: 400, deviceScaleFactor: 1, mobile: false });
  await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: 'dark' }] });
  await sleep(300);
  await evaluate(session, `window.answers = {}; ${Object.entries(commands).map(([name, command]) => `${command}.then((value) => { window.answers.${name} = value; });`).join(' ')} true`);
  // where the button stands: taken from the run that holds nothing, the held page may not have said it yet
  const point = click ?? await until(session, '(() => { const box = document.querySelector("[data-jui-a11y] [role=button]")?.getBoundingClientRect(); return box ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()', 8000, 'the button')
    .catch(async (error) => { console.log(await evaluate(session, 'JSON.stringify(window.juiMessages.slice(0, 6)).slice(0, 700) + document.body.innerHTML.slice(0, 500)'), consoleLines(session).slice(-6)); throw error; });
  for (const type of ['mousePressed', 'mouseReleased']) {
    await session.send('Input.dispatchMouseEvent', { type, x: point[0], y: point[1], button: 'left', clickCount: 1 });
    await sleep(80);
  }
  await sleep(300);
  const early = await evaluate(session, 'Object.keys(window.answers).length');
  if (hold) await held.letGo();
  await until(session, `Object.keys(window.answers).length === ${Object.keys(commands).length} ? "x" : null`, 8000, 'every answer').catch(() => null);
  await sleep(1500);
  held.stop();
  return {
    early,
    point,
    answers: await evaluate(session, 'JSON.stringify(window.answers)'),
    actions: await evaluate(session, 'window.juiMessages.filter((message) => message.type === "action").length'),
    picture: (await session.send('Page.captureScreenshot', { format: 'png' })).result.data,
  };
}

async function main() {
  mkdirSync(join(stage, 'window'), { recursive: true });
  writeFileSync(join(stage, 'window', 'go'), '');
  writeFileSync(join(stage, 'window', 'screen.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Network.enable');
    await session.send('Network.setCacheDisabled', { cacheDisabled: true });
    await session.send('Fetch.enable', { patterns: [{ urlPattern: '*/render_host.js', requestStage: 'Response' }, { urlPattern: '*/window/go', requestStage: 'Request' }] });
    const url = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=window/screen.jsonl`;
    const free = await play(session, url, false);
    const held = await play(session, url, true, free.point);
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
