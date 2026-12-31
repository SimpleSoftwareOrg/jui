// The first picture with something on it waits for the packages it names, 200 ms at most (#1664), also after an empty page. The package's file is held by the test's server:
// - it comes: the first picture is the whole one. Here the end of the wait is put off to never, so only the package can end it;
// - it is not there (404): the picture comes all the same, also with that end put off;
// - it does not come: the picture comes without it, and the whole one when the file has come;
// - a press during the wait is refused, as on every page nobody was shown (#1284), and one after it is sent.
// The clock, the timers and the frames are the test's (stepped.mjs).
// Usage: node first_picture_test.mjs STAGE PROFILE ICD
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, until } from './browser.mjs';
import { arrives, framesUntil, has, pass, soon } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const chart = 'io.github.simplesoftwareorg.jui.chart.v1';
const file = JSON.parse(readFileSync(join(stage, 'catalogs/manifest.json'), 'utf8')).packages.chart;
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['press', 'figure'] },
    { id: 'press', component: 'Button', child: 'label', action: { event: { name: 'press' } } },
    { id: 'label', component: 'Text', text: 'Press' },
    { id: 'figure', '@catalogId': chart, component: 'Kpi', label: 'Guests', value: 312 }] } },
];
// Before the driver's own lines, on the page and in its workers: the end of the wait never comes.
const endless = `const { setTimeout: real } = self;
self.setTimeout = (call, delay = 0, ...given) => (delay === 200 ? 1 : real.call(self, call, delay, ...given));
if (self.document) {
  const Real = self.Worker;
  self.Worker = class extends Real {
    constructor(url, options) { super(URL.createObjectURL(new Blob([[import.meta.url, String(url)].map((each) => 'import ' + JSON.stringify(each) + ';').join('')], { type: 'text/javascript' })), options); }
  };
}`;
const answerFrames = 60;
const waitMs = 600;
const restMs = 500;
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} first picture: ${name}${ok ? '' : ` ${detail}`}`);
  failures += ok ? 0 : 1;
}

function writePages() {
  mkdirSync(join(stage, 'first'), { recursive: true });
  writeFileSync(join(stage, 'first', 'page.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(stage, 'endless.js'), endless);
  const page = readFileSync(join(stage, 'index.html'), 'utf8');
  const tag = '<script type="module" src="demo.js"></script>';
  if (!page.includes(tag)) throw new Error('index.html has no module script');
  writeFileSync(join(stage, 'endless.html'), page.replace(tag, '<script type="module">import \'./endless.js\'; await import(\'./demo.js\');</script>'));
}

const order = (session) => evaluate(session, 'window.juiMessages.map(({ type, loaded }) => (type === "package" ? `package ${loaded}` : type)).filter((type) => /^(package|drawn|a11y)/.test(type)).join(", ")');
const shows = (session, text) => evaluate(session, `document.querySelector('[data-jui-a11y]')?.textContent.includes(${JSON.stringify(text)}) ?? false`);

async function open(session, clock, server, page, after = false) {
  let letGo = () => {};
  const held = new Promise((resolve) => { letGo = resolve; });
  const from = server.requests.length;
  await session.send('Network.clearBrowserCache');
  server.before = async (url) => { if (url.endsWith(file)) await held; };
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/${page}?adapter=swiftshader&protocol=protocol.wasm${after ? '' : '&stream=first/page.jsonl'}&actions=first/actions` });
  await until(session, 'window.juiReady?.then(() => true)', 'the page');
  if (after) {
    await arrives(session, clock, has('drawn'));
    await evaluate(session, `jui.protocol.postMessage({ type: 'stream', url: new URL('first/page.jsonl', location.href).href, tag: 'after' })`);
  }
  while (!server.requests.slice(from).some((url) => url.endsWith(file))) await clock.frame();
  return letGo;
}

async function click(session, clock) {
  for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x: 40, y: 40, button: 'left', clickCount: 1 });
  await clock.idle();
}

// An empty page may be drawn before the messages are there: it is not the picture meant here.
async function filled(session, clock) {
  await arrives(session, clock, 'document.querySelector(\'[data-jui-a11y]\')?.textContent.includes("Press") ?? false');
  await pass(clock, restMs);
}
const figure = async (session, clock) => await framesUntil(session, clock, '[...document.querySelectorAll("[data-jui-a11y] span")].some((each) => each.textContent === "Guests, 312")', answerFrames) !== null;

async function comes(session, clock, server, after = false) {
  const label = after ? ' (on an empty page that was drawn)' : '';
  server.posts.clear();
  const letGo = await open(session, clock, server, 'endless.html', after);
  await pass(clock, waitMs);
  check(`nothing is shown while the package is on its way${label}`, !/a11y/.test(await order(session)), await order(session));
  await click(session, clock);
  letGo();
  await filled(session, clock);
  const [whole, seen] = [await figure(session, clock), await order(session)];
  check(`the first picture is the whole one${label}`, whole && /^(drawn, )?package true, /.test(seen), seen);
  const refused = await evaluate(session, 'JSON.stringify(window.juiMessages.filter(({ type }) => type === "action"))');
  check(`a press during the wait is refused${label}`, refused === '[]', refused);
  await click(session, clock);
  check(`a press after it is sent${label}`, await soon(session, clock, () => server.posts.size > 0));
}

async function absent(session, clock, server) {
  server.absent = new RegExp(`${file}$`);
  await open(session, clock, server, 'endless.html');
  await filled(session, clock);
  const seen = await order(session);
  check('a package that is not there ends the wait', /^(drawn, )?package false, /.test(seen) && await shows(session, 'Press'), seen);
  server.absent = null;
}

async function late(session, clock, server) {
  const letGo = await open(session, clock, server, 'index.html');
  await filled(session, clock);
  check('without the package the picture comes', /^(drawn, )?(a11y, drawn|drawn, a11y)(, a11y)?$/.test(await order(session)) && await shows(session, 'Press'), await order(session));
  letGo();
  await arrives(session, clock, has('package'));
  check('the package comes later into the picture', await figure(session, clock));
}

async function main() {
  writePages();
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    const clock = await installClock(session, { ownFrames: true });
    for (const play of [comes, (...all) => comes(...all, true), late, absent]) await play(session, clock, server);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    server.closeAllConnections?.();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
