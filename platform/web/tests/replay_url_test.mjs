// The replay ring can hold what a user typed (#1072): a page sends it nowhere unless its host names a URL for it. A page that only
// names `actions`, or sets `replay` to 'none', is left by a navigation and nothing is posted; a page that names a `replay` URL posts its
// ring there. Judged on what the server was asked, whatever it answered. Only a page that records loads js/replay.js, which sends the ring, and it
// loads it at the start; when that file does not come, the page works, its host is told once, and the answer of uploadReplay() says so.
// The clock, the timers and the frames are the test's (stepped.mjs). What a page that was left had still to send has come before the last of
// `trips` further requests, one after the other: that nothing came is said then.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, until } from './browser.mjs';
import { open, settle } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const trips = 50;
const tripsMost = 2000; // for a post that is to come
const pauses = [500, 1000, 2000, 4000]; // between the five times a file is asked for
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

async function withoutFile(session, clock, server, origin, render) {
  server.absent = /\/replay\.js$/;
  await open(session, clock, page(origin, `actions=left/actions&replay=left/kept&debug&render=${render}`));
  const told = 'window.juiMessages.filter((m) => m.type === "error" && /^replay.js: /.test(m.error)).length';
  for (const pause of pauses) {
    await until(session, `self.__juiClock.idle().then(({ timers }) => timers.some(({ delay }) => delay === ${pause}))`, `the pause of ${pause} ms`);
    await clock.advance(pause);
  }
  await until(session, `${told} || null`, 'the error');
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
  writeFileSync(join(folder, 'after.html'), '<!doctype html><link rel="icon" href="data:,">');
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  const clock = await installClock(session, { ownFrames: true });
  let failures = 0;
  try {
    const origin = `http://127.0.0.1:${server.address().port}`;
    for (const { name, query, posted, loads } of cases) {
      server.posts.clear();
      const before = asked(server);
      await open(session, clock, page(origin, query));
      await settle(clock);
      for (const url of ['about:blank', `${origin}/plain/left/after.html`]) {
        await session.send('Page.navigate', { url });
        await until(session, `location.href === ${JSON.stringify(url)} && document.readyState === 'complete' || null`, 'the page after it');
      }
      const trip = () => evaluate(session, 'fetch("screen.jsonl").then((response) => response.arrayBuffer()).then(() => true)');
      for (let more = 0; more < tripsMost && server.posts.size < posted.length; more++) await trip();
      for (let more = 0; more < trips; more++) await trip();
      const got = [...server.posts.keys()];
      const came = asked(server) - before;
      const ok = JSON.stringify(got) === JSON.stringify(posted) && came === loads;
      failures += ok ? 0 : 1;
      console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` posted ${JSON.stringify(got)}, asked ${came} times for replay.js`}`);
    }
    for (const render of ['worker', 'main']) failures += await withoutFile(session, clock, server, origin, render);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
