// The replay ring can hold what a user typed (#1072): a page sends it nowhere unless its host names a URL for it. A page that only
// names `actions`, or sets `replay` to 'none', is left by a navigation and nothing is posted; a page that names a `replay` URL posts its
// ring there. Judged on what the server was asked, whatever it answered. Only a page that records loads js/replay.js, which sends the ring, and it
// loads it at the start; when that file does not come, the page works, its host is told once, and the answer of uploadReplay() says so.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: 'Left' }] } },
];
const cases = ['worker', 'main'].flatMap((render) => [
  { name: 'a page that names only the actions URL posts nothing when it is left, and loads no replay.js', query: 'actions=left/actions', posted: [], loads: 0 },
  { name: "a page with replay 'none' posts nothing when it is left", query: 'actions=left/actions&replay=none', posted: [], loads: 1 },
  { name: 'a page that names a replay URL posts its ring there when it is left', query: 'actions=left/actions&replay=left/kept', posted: ['/plain/left/kept'], loads: 1 },
].map((entry) => ({ ...entry, name: `${entry.name} (renderer on ${render})`, query: `${entry.query}&render=${render}` })));

const page = (origin, query) => `${origin}/plain/index.html?adapter=swiftshader&protocol=protocol.wasm&stream=left/screen.jsonl&${query}`;
const asked = (server) => server.requests.filter((url) => url.includes('/replay.js')).length;

async function open(session, url) {
  await session.send('Page.navigate', { url });
  await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
  await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
  await until(session, 'window.juiMessages.some(m => m.type === "streamed") || null', 60000, 'stream');
}

async function withoutFile(session, server, origin, render) {
  server.absent = /\/replay\.js$/;
  await open(session, page(origin, `actions=left/actions&replay=left/kept&debug&render=${render}`));
  const told = 'window.juiMessages.filter((m) => m.type === "error" && /^replay.js: /.test(m.error)).length';
  await until(session, `${told} || null`, 30000, 'the error');
  const drawn = await evaluate(session, 'window.juiMessages.some((m) => m.type === "frame")');
  const errors = await evaluate(session, told);
  server.absent = null;
  const { uploaded, reason } = JSON.parse(await evaluate(session, 'jui.uploadReplay().then((r) => JSON.stringify(r))'));
  const ok = drawn && errors === 1 && uploaded && reason === 'ok';
  console.log(`${ok ? 'ok  ' : 'FAIL'} without replay.js the page draws and its host is told once; when the file is there again, the ring goes out (renderer on ${render})${ok ? '' : ` ${JSON.stringify({ drawn, errors, uploaded, reason })}`}`);
  return ok ? 0 : 1;
}

async function main() {
  const folder = join(stage, 'left');
  mkdirSync(folder, { recursive: true });
  writeFileSync(join(folder, 'screen.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  try {
    const origin = `http://127.0.0.1:${server.address().port}`;
    for (const { name, query, posted, loads } of cases) {
      server.posts.clear();
      const before = asked(server);
      await open(session, page(origin, query));
      await sleep(200);
      await session.send('Page.navigate', { url: 'about:blank' });
      for (const deadline = Date.now() + 20000; server.posts.size < posted.length && Date.now() < deadline;) await sleep(50);
      // and then this long for one post too many; a page that is to post nothing has only this time to do it in
      await sleep(posted.length ? 500 : 1500);
      const got = [...server.posts.keys()];
      const came = asked(server) - before;
      const ok = JSON.stringify(got) === JSON.stringify(posted) && came === loads;
      failures += ok ? 0 : 1;
      console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` posted ${JSON.stringify(got)}, asked ${came} times for replay.js`}`);
    }
    for (const render of ['worker', 'main']) failures += await withoutFile(session, server, origin, render);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
