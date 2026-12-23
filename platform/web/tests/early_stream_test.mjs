// What a host feeds right after startJui() is drawn (#1074), also while the protocol wasm or the render core is still on its way:
// each of the two requests is held (CDP Fetch, which also pauses a dedicated worker's requests), the surface is posted at once, and
// the request goes on only afterwards.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Button', child: 'label', action: { event: { name: 'press' } } },
    { id: 'label', component: 'Text', text: 'Early' },
  ] } },
];
const feed = `jui.protocol.postMessage({ type: 'stream', url: new URL('early/screen.jsonl', location.href).href, tag: 'early' })`;

async function nextEvent(session, method, from) {
  for (let tries = 0; tries < 2000; tries++) {
    const found = session.events.slice(from).find((event) => event.method === method);
    if (found) return found;
    await sleep(10);
  }
  throw new Error(`timeout waiting for ${method}`);
}

async function main() {
  mkdirSync(join(stage, 'early'), { recursive: true });
  writeFileSync(join(stage, 'early', 'screen.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  try {
    const base = `http://127.0.0.1:${server.address().port}/plain`;
    for (const held of ['protocol.wasm', 'jui.wasm']) {
      const from = session.events.length;
      await session.send('Fetch.enable', { patterns: [{ urlPattern: `*/${held}`, requestStage: 'Request' }] });
      await session.send('Page.navigate', { url: `${base}/index.html?adapter=swiftshader&protocol=protocol.wasm` });
      await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
      await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
      const paused = await nextEvent(session, 'Fetch.requestPaused', from);
      await evaluate(session, feed);
      await sleep(300);
      await session.send('Fetch.continueRequest', { requestId: paused.params.requestId });
      await session.send('Fetch.disable');
      let drawn = true;
      await until(session, 'document.querySelector("[data-jui-a11y] [role=button]") ? "x" : null', 20000, 'button').catch(() => { drawn = false; });
      failures += drawn ? 0 : 1;
      console.log(`${drawn ? 'ok  ' : 'FAIL'} a surface fed while ${held} is held is drawn`);
    }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
