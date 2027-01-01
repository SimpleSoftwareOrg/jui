// What a host feeds right after startJui() is drawn (#1074), also while the protocol wasm or the render core is still on its way:
// each of the two requests is held (CDP Fetch, which also pauses a dedicated worker's requests), the surface is posted at once, and
// the request goes on only once the worker has the surface and some frames have passed. The clock and the frames are the test's (stepped.mjs).
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, until } from './browser.mjs';
import { framesUntil, has, pass } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const heldMs = 300;
const drawnFrames = 2;
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Button', child: 'label', action: { event: { name: 'press' } } },
    { id: 'label', component: 'Text', text: 'Early' },
  ] } },
];
// The protocol worker says `ready` too, and its word is not the core's.
const coreReady = "window.juiMessages.some(({ source, type }) => source === 'render' && type === 'ready')";
const told = "window.juiMessages.some(({ type, nodes }) => type === 'a11y' && nodes?.length > 0)";
const feed = `jui.protocol.postMessage({ type: 'stream', url: new URL('early/screen.jsonl', location.href).href, tag: 'early' })`;

async function main() {
  mkdirSync(join(stage, 'early'), { recursive: true });
  writeFileSync(join(stage, 'early', 'screen.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  const clock = await installClock(session, { ownFrames: true, lateFiles: true });
  let failures = 0;
  try {
    const base = `http://127.0.0.1:${server.address().port}/plain`;
    for (const held of ['protocol.wasm', 'jui.wasm']) {
      const from = session.events.length;
      await session.send('Fetch.enable', { patterns: [{ urlPattern: `*/${held}`, requestStage: 'Request' }] });
      await session.send('Page.navigate', { url: `${base}/index.html?adapter=swiftshader&protocol=protocol.wasm` });
      await until(session, 'window.juiReady ? "x" : null', 'page');
      await until(session, 'window.juiReady.then(() => true)', 'jui');
      const paused = await session.waitEvent('Fetch.requestPaused', from);
      await evaluate(session, feed);
      if (held === 'jui.wasm') await until(session, has('streamed'), 'the surface');
      await pass(clock, heldMs);
      await session.send('Fetch.continueRequest', { requestId: paused.params.requestId });
      await session.send('Fetch.disable');
      const came = await until(session, `${coreReady} && ${has('fonts')} && ${has('streamed')} || null`, 'the core, the fonts and the surface').catch((error) => console.log(error.message));
      const drawn = Boolean(came) && await framesUntil(session, clock, told, drawnFrames) !== null
        // The page asks for the mirror's file after the first picture: how long the network takes is nobody's fault.
        && await until(session, 'document.querySelector("[data-jui-a11y] [role=button]") ? "x" : null', 'the mirror').then(Boolean, (error) => console.log(error.message));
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
