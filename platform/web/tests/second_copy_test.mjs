// second_copy_test.mjs STAGE PROFILE ICD: the first try for render_host.js fails, so the render worker runs as render_host.js?1, and a file
// that it loads later imports render_host.js without the ?1: a second copy of the module in the same worker (#1751). It must not take over the
// worker's messages: after that file has come, a resize still sizes the drawing, and debug and replay commands are answered. On WebGL2 the
// file is gl.js, on WebGPU the signs.js of the first emoji.
import { mkdirSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: 'A sign \u{1F600}' }] } },
];
// the page's preload and the two workers
const refusals = 3;

let failures = 0;
function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

async function main() {
  mkdirSync(join(stage, 'second'), { recursive: true });
  writeFileSync(join(stage, 'second', 'screen.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const inner = await serve(stage);
  const asked = [];
  let refused = 0;
  const outer = createServer(async (request, response) => {
    const name = request.url.split('/').pop();
    if (name.startsWith('render_host.js')) asked.push(name);
    if (name === 'render_host.js' && refused < refusals) {
      refused++;
      return response.writeHead(503).end();
    }
    const got = await fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
    response.writeHead(got.status, Object.fromEntries([...got.headers].filter(([header]) => header === 'content-type' || header === 'cache-control')));
    response.end(Buffer.from(await got.arrayBuffer()));
  });
  await new Promise((done) => outer.listen(0, '127.0.0.1', done));
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 300, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${outer.address().port}/plain/index.html?debug&render=worker&protocol=protocol.wasm&stream=second/screen.jsonl${webgl ? '' : '&adapter=swiftshader'}` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, 'window.juiMessages.some(({ type }) => type === "ready") ? "x" : null', 20000, 'ready');
    // the late file has come when the sign or the drawing has
    await sleep(2500);
    check('the worker runs under the name of a second try', asked.some((name) => name.startsWith('render_host.js?')), asked.join(' '));
    await session.send('Emulation.setDeviceMetricsOverride', { width: 300, height: 500, deviceScaleFactor: 1, mobile: false });
    const size = '(() => { const canvas = document.querySelector("canvas"); return canvas.width === 300 && canvas.height === 500 ? "x" : null; })()';
    const sized = await until(session, size, 4000, 'the new size').then(() => true, () => false);
    check('a resize after the late file sizes the drawing', sized, await evaluate(session, '(() => { const canvas = document.querySelector("canvas"); return canvas.width + " x " + canvas.height; })()'));
    for (const [what, command] of [['a debug command', 'jui.debug({ command: "busy" })'], ['a replay command', 'jui.uploadReplay(false, "")']]) {
      const answer = await evaluate(session, `Promise.race([${command}.then(() => "answered"), new Promise((resolve) => setTimeout(resolve, 4000, "no answer"))])`);
      check(`${what} is answered`, answer === 'answered', answer);
    }
  } finally {
    chrome.kill('SIGTERM');
    outer.close();
    outer.closeAllConnections();
    inner.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
