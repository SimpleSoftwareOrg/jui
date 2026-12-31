// A file of the start that fails once or comes late costs a person nothing, and one that never comes is told to the host (#1253). One page that
// shows letters, an icon, a picture and a component of a package with a semibold figure, opened behind a server that spoils files:
// - every file refused the first time, every file 5 s late, every file in drops (longer than a try may be silent, never silent that long):
//   the last picture is the good one;
// - a font answered at the third try only: the page is drawn before, the last picture is the good one, and the replay ring tells it;
// - one file never answered, each in its turn: the host gets a message that names it, the page then asks no more, and without a font it is
//   drawn all the same;
// - a file that is not there (404) is asked for once;
// - a picture refused as often as it is asked for stays grey and comes when the person comes back to the page (#1397).
// - the list of the fonts, a font, a package, signs.js, tile.js, text_input.js and a11y.js refused five times: left alone, also while the page is hidden, and asked for
//   again when the person comes back; five times more at most for each return, and never again after a 404.
// The line of a page that does not start (start_line_test.mjs) is off: here an empty page is empty.
// The files that the page itself imports (main.js and what it imports) are the host's to load, and are not spoiled for the page.
// The clock, the timers and the frames are the test's, and the server is late by that clock: the pauses between the tries and the 10 s of a silent
// one go by as soon as nothing is on its way. While something is, the time stands still.
// Usage: node start_files_test.mjs STAGE PROFILE ICD
import { createServer } from 'node:http';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { crc32, deflateSync } from 'node:zlib';
import { evaluate, installClock, launch, serve } from './browser.mjs';
import { answers, behind, during, requests } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
process.setMaxListeners(0);
const lateMs = 5000;
const drops = 6;
const dropMs = 3000;
const tries = 5;
const beside = 3;
const rest = 30000; // longer than all the pauses between the tries
const pictureSteps = 5;
const headerFonts = 152; // where JuiReplayHeader.fonts (core/replay/replay.h) begins
const chart = 'io.github.simplesoftwareorg.jui.chart.v1';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['words', 'sign', 'figure', 'photo'] },
    { id: 'words', component: 'Text', text: 'Letters' },
    { id: 'sign', component: 'Icon', name: 'favorite' },
    { id: 'figure', '@catalogId': chart, component: 'Kpi', label: 'Guests', value: 312 },
    { id: 'photo', component: 'Image', url: 'ORIGIN/start/photo.png', description: 'Photo', variant: 'smallFeature' }] } },
];

const party = [messages[0], { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: '🎉 Letters' }] } }];

const manifest = JSON.parse(readFileSync(join(stage, 'catalogs/manifest.json'), 'utf8'));
const fonts = JSON.parse(readFileSync(join(stage, 'fonts/fonts.json'), 'utf8'));
const family = fonts.families[fonts.default];
const fontFile = (part) => fonts.files.findIndex((file, index) => family.includes(index) && file.includes(part));
// What the host is told about a file that never comes: a message that names it, or the number of the font.
const named = (name) => (all) => all.some(({ type, error }) => type === 'error' && String(error).includes(name));
const font = (part) => ({ file: fonts.files[fontFile(part)], told: (all) => all.some(({ type, results }) => type === 'fonts' && results.some(({ file, status }) => file === fontFile(part) && status === 'fetch')), drawn: true });
const fontFiles = ['regular-latin', 'semibold-latin', 'icons'].map((part) => fonts.files[fontFile(part)]);
const files = [
  // Without a worker there is nobody to tell it but startJui itself.
  { file: 'render_host.js', told: (all, refused) => refused.includes('render_host.js') },
  ...['transport.js', 'jui.wasm', 'protocol.wasm', 'quad.wgsl'].map((file) => ({ file, told: named(file) })),
  { file: 'manifest.json', told: named('manifest.json'), askers: 2 },
  { file: 'fonts.json', told: named('fonts.json'), drawn: true },
  font('regular-latin'), font('semibold-latin'), font('icons'),
  { file: manifest.packages.chart, told: (all) => all.some(({ type, catalog, loaded, reason }) => type === 'package' && catalog === chart && !loaded && reason === 'fetch'), drawn: true },
  // The host is not told about a picture: its box stays grey (#1397).
  { file: 'photo.png', drawn: true },
  { file: 'text_input.js', told: named('text_input.js'), drawn: true },
  { file: 'a11y.js', told: named('a11y.js'), drawn: true },
];

// A file without which the page goes on.
const back = [
  ...files.filter(({ file }) => file === 'fonts.json' || file === fontFiles[0] || file === manifest.packages.chart),
  { file: 'signs.js', stream: 'party', told: named('signs.js'), every: pictureSteps, holds: async (it, before) => ![before, ''].includes(await picture(it)) },
  { file: 'tile.js', page: 'spoiled_tile.html', holds: ({ session }) => evaluate(session, `!!document.getElementById('screen').tile`) },
  { file: 'text_input.js', told: named('text_input.js'), holds: ({ session }) => evaluate(session, `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/text_input.js') && entry.responseStatus === 200)`) },
  { file: 'a11y.js', told: named('a11y.js'), holds: ({ session }) => evaluate(session, `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/a11y.js') && entry.responseStatus === 200)`) },
];

// A picture of 40 by 40 in one colour.
function photo() {
  const chunk = (name, data) => {
    const body = Buffer.concat([Buffer.from(name), data]);
    const [length, sum] = [Buffer.alloc(4), Buffer.alloc(4)];
    length.writeUInt32BE(data.length);
    sum.writeUInt32BE(crc32(body));
    return Buffer.concat([length, body, sum]);
  };
  const head = Buffer.from([0, 0, 0, 40, 0, 0, 0, 40, 8, 2, 0, 0, 0]);
  const rows = Buffer.concat(Array.from({ length: 40 }, () => Buffer.concat([Buffer.from([0]), Buffer.alloc(120, Buffer.from([200, 40, 60]))])));
  return Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', head), chunk('IDAT', deflateSync(rows)), chunk('IEND', Buffer.alloc(0))]);
}

function writePage() {
  const base = join(stage, 'start');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'page.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(base, 'party.jsonl'), party.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(base, 'photo.png'), photo());
  const page = readFileSync(join(stage, 'index.html'), 'utf8');
  const tag = /<script type="module" src="([^"]+)"><\/script>/;
  if (!tag.test(page)) throw new Error('index.html has no module script');
  writeFileSync(join(stage, 'spoiled_index.html'), page.replace(tag, (whole, source) => `<script type="module">await import('./${source}'); window.juiReady.catch((error) => { window.refusedToStart = String(error); });</script>`));
  writeFileSync(join(stage, 'spoiled_tile.html'), readFileSync(join(stage, 'spoiled_index.html'), 'utf8').replace('</style>', 'body{height:3000px}canvas{width:300px;height:300px}</style>'));
}

// The server in front of the stage. `spoil(name, times)` says what becomes of the request: nothing, 'refuse', 'absent', 'late', 'drops', 'never' or
// 'held': a byte at a time until the test lets go.
async function spoiler(inner, spoil) {
  const state = { spoil, asked: new Map(), held: true };
  const server = answers();
  const answer = async (request, response) => {
    const name = basename(request.url.split('?')[0]);
    const byPage = request.headers['sec-fetch-dest'] === 'script' && !request.headers.referer?.includes('blob:') && /spoiled_(index|tile)/.test(request.headers.referer);
    const times = (state.asked.get(name) ?? 0) + (byPage ? 0 : 1); // a preload line of the page is not one of the driver's tries
    state.asked.set(name, times);
    const fate = byPage ? '' : state.spoil(name, times);
    if (fate === 'never') { server.holds(response); return; }
    if (fate === 'late') await server.later(lateMs, response);
    if (fate === 'refuse') { response.writeHead(503); response.end(); return; }
    if (fate === 'absent') { response.writeHead(404); response.end(); return; }
    // A kept connection that the inner server closes in the same moment fails the fetch: the second one opens its own.
    const get = () => fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
    const reply = await get().catch(get);
    response.writeHead(reply.status, Object.fromEntries([...reply.headers].filter(([key]) => ['content-type', 'cache-control'].includes(key))));
    let bytes = Buffer.from(await reply.arrayBuffer());
    if (name === 'page.jsonl') bytes = Buffer.from(String(bytes).replace('ORIGIN', `http://${request.headers.host}`));
    for (; fate === 'held' && state.held && bytes.length > 1; bytes = bytes.subarray(1)) {
      response.write(bytes.subarray(0, 1));
      await server.later(dropMs, response);
    }
    for (let drop = 0; fate === 'drops' && drop < drops; drop++) {
      response.write(bytes.subarray(Math.floor(bytes.length * drop / drops), Math.floor(bytes.length * (drop + 1) / drops)));
      await server.later(dropMs, response);
    }
    response.end(fate === 'drops' ? '' : bytes);
  };
  const outer = createServer((request, response) => { server.begins(); answer(request, response).finally(server.ends); });
  await new Promise((resolve) => outer.listen(0, '127.0.0.1', resolve));
  return { state, server, outer, port: outer.address().port };
}

const told = async ({ session }) => JSON.parse(await evaluate(session, 'JSON.stringify((window.juiMessages ?? []).filter(({ type }) => ["error", "fonts", "package"].includes(type)))'));
// The browser puts a frame of the worker on the screen in a frame of its own.
async function picture({ session }) {
  await evaluate(session, 'new Promise((resolve) => { const { realRaf } = self.__juiClock; realRaf(() => realRaf(() => resolve(true))); })');
  return (await session.send('Page.captureScreenshot', { format: 'png' })).result?.data ?? '';
}

// How many fonts the session began with: the replay ring's header names them (JuiReplayHeader, core/replay/replay.h).
const fontsInRing = ({ session, clock }) => during(clock, evaluate(session, `window.jui.uploadReplay(false, '').then(({ ring }) => {
  const view = new DataView(ring.buffer ?? ring);
  return [0, 1, 2, 3, 4, 5, 6].filter((slot) => view.getBigUint64(${headerFonts} + 8 * slot, true)).length;
})`));

let opened = 0;
const records = '&replay=none'; // the page loads the core with the ring, and sends the ring nowhere
async function open(inner, spoil, page = 'spoiled_index.html', more = '', stream = 'page') {
  const { state, server, outer, port } = await spoiler(inner, spoil);
  const { chrome, session } = await launch(`${profile}-${opened++}`, icd);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 360, height: 420, deviceScaleFactor: 1, mobile: false });
  const clock = await installClock(session, { ownFrames: true, lateFiles: true });
  const sent = await requests(session);
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/${page}?debug&protocol=protocol.wasm&stream=start/${stream}.jsonl&render=worker&adapter=swiftshader&line=off${more}` });
  return { session, clock, ...behind(clock, server, sent), asked: state.asked, release: () => { state.held = false; }, close: () => { chrome.kill('SIGKILL'); outer.close(); outer.closeAllConnections(); } };
}

// The photo's red anywhere on the page: a picture that is still to come would make a wrong page the good one.
const points = Array.from({ length: 18 * 21 }, (_, index) => [index % 18 * 20 + 10, Math.floor(index / 18) * 20 + 10]);
const photoShown = `jui.debug({ command: "pixels", points: ${JSON.stringify(points)} }).then(({ pixels }) => pixels.some(([red, green, blue]) => red > 180 && green < 60 && blue < 80) )`;

async function good(inner) {
  const it = await open(inner, () => '', undefined, records);
  const { session, clock, close } = it;
  const has = await it.becomes(() => evaluate(session, 'Boolean(window.juiMessages?.some(({ type, loaded }) => type === "package" && loaded) && window.juiMessages.some(({ type }) => type === "fonts"))'))
    && await it.becomes(() => during(clock, evaluate(session, photoShown)), pictureSteps);
  if (!has) throw new Error('the good page does not come');
  await it.pass(rest);
  const last = await picture(it);
  const all = await told(it);
  const ring = await fontsInRing(it);
  close();
  if (all.some(({ type, results }) => type === 'error' || results?.some(({ status }) => status))) throw new Error(`the good page is not good: ${JSON.stringify(all)}`);
  return { picture: last, fonts: ring };
}

let failures = 0;
function check(what, ok, detail) {
  console.log(`${ok ? 'ok  ' : 'FAIL'} start files: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// Two channels: nobody listens to the first, the second has a listener and gives its message some frames of the browser later.
const lateMessage = `(() => {
  const [silent, slow] = [new MessageChannel(), new MessageChannel()];
  window.heard = 0;
  slow.port2.addEventListener('message', () => { window.heard++; });
  for (const { port1 } of [silent, slow]) port1.postMessage(0);
  const { realRaf } = self.__juiClock;
  realRaf(() => realRaf(() => slow.port2.start()));
  return true;
})()`;

// A file that is not there. Without the core nothing is drawn, so this page is also what an empty one looks like.
async function absent(inner) {
  const it = await open(inner, (name) => (name === 'jui.wasm' ? 'absent' : ''), 'index.html');
  const { asked, close } = it;
  const heard = await it.becomes(async () => named('jui.wasm')(await told(it)));
  check('a file that is not there: the host is told', heard, JSON.stringify(await told(it)));
  await it.pass(rest);
  check('a file that is not there: asked for once', asked.get('jui.wasm') === 1, `asked ${asked.get('jui.wasm')} times`);
  check('a page that records nothing does not ask for the recording core', !asked.has('jui.recording.wasm'), `${asked.get('jui.recording.wasm')} times`);
  const empty = await picture(it);
  await evaluate(it.session, lateMessage);
  await it.clock.idle();
  check('a page has not come to rest while a message has not come to its listener, whatever nobody listens to', await evaluate(it.session, 'heard') === 1, 'at rest before it');
  close();
  return empty;
}

// A host that asks for a recording and does not ship its core: the page says which file is missing, and does not go on without a ring.
async function noRecording(inner, empty) {
  const it = await open(inner, (name) => (name === 'jui.recording.wasm' ? 'absent' : ''), 'index.html', records);
  const { asked, close } = it;
  const heard = await it.becomes(async () => named('jui.recording.wasm')(await told(it)));
  check('the recording core is not there: the host is told its name', heard, JSON.stringify(await told(it)));
  await it.pass(rest);
  check('the recording core is not there: the page does not start on the plain one', !asked.has('jui.wasm') && await picture(it) === empty, JSON.stringify([...asked]));
  close();
}

const spoiled = (name) => files.some(({ file }) => file === name);

async function heals(inner, wanted, what, spoil) {
  const it = await open(inner, (name, times) => (spoiled(name) ? spoil(times) : ''));
  const { asked, close } = it;
  const same = await it.becomes(async () => await picture(it) === wanted, pictureSteps);
  check(`${what}: the good picture in the end`, same, `asked ${JSON.stringify([...asked].filter(([name]) => spoiled(name)))}, told ${JSON.stringify(await told(it)).slice(0, 400)}`);
  close();
}

async function never(inner, empty, { file, told: hears, drawn, askers = 1 }) {
  const it = await open(inner, (name) => (name === file ? 'never' : ''));
  const { session, asked, close } = it;
  if (hears) {
    const heard = await it.becomes(async () => hears(await told(it), await evaluate(session, 'window.refusedToStart ?? ""')));
    check(`${file} never answered: the host is told`, heard, JSON.stringify(await told(it)).slice(0, 300));
  }
  if (drawn) check(`${file} never answered: the rest of the page is drawn`, await it.becomes(async () => ![empty, ''].includes(await picture(it)), pictureSteps), 'the page stays empty');
  const enough = await it.becomes(async () => asked.get(file) >= tries);
  check(`${file} never answered: asked for ${tries} times`, enough && asked.get(file) <= tries * askers, `${asked.get(file)} times`);
  close();
}

// A picture that is not there is asked for once. One refused as often as it is asked for stays grey, and comes when the person comes back.
async function photoLater(inner, wanted) {
  const gone = await open(inner, (name) => (name === 'photo.png' ? 'absent' : ''), 'index.html');
  await gone.becomes(async () => gone.asked.get('photo.png') > 0);
  await gone.pass(rest);
  check('a picture that is not there: asked for once', gone.asked.get('photo.png') === 1, `${gone.asked.get('photo.png')} times`);
  gone.close();
  const it = await open(inner, (name, times) => (name === 'photo.png' && times <= tries ? 'refuse' : ''), 'index.html');
  const { session, asked, close } = it;
  await it.becomes(async () => asked.get('photo.png') === tries);
  await it.pass(rest);
  check('a picture refused five times: grey, and not asked for again', asked.get('photo.png') === tries && await picture(it) !== wanted, `${asked.get('photo.png')} times`);
  await evaluate(session, 'dispatchEvent(new Event("visibilitychange"))');
  check('a picture refused five times: it comes when the person comes back', await it.becomes(async () => await picture(it) === wanted, pictureSteps), `${asked.get('photo.png')} times`);
  close();
}

// What was refused five times is left alone, also while the page is hidden, and asked for again when the person comes back (#1253).
const turn = (session, hidden) => evaluate(session, `Object.defineProperty(document, 'hidden', { configurable: true, value: ${hidden} }); dispatchEvent(new Event('visibilitychange'))`);
async function comesBack(inner, wanted, { file, page, stream, told: hears, every, holds = async (it) => await picture(it) === wanted }) {
  const it = await open(inner, (name, times) => (name === file && times <= tries ? 'refuse' : ''), page, '', stream);
  const { session, asked, close } = it;
  if (page) await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 100, y: 100 });
  await it.becomes(async () => asked.get(file) >= tries);
  if (hears) check(`${file} refused five times: the host is told`, await it.becomes(async () => hears(await told(it))), JSON.stringify(await told(it)).slice(0, 300));
  await it.pass(rest);
  const before = await picture(it);
  await turn(session, true);
  await it.pass(rest);
  check(`${file} refused five times: left alone, and while the page is hidden`, asked.get(file) === tries && !await holds(it, before), `asked ${asked.get(file)} times`);
  await turn(session, false);
  if (page) await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 100, y: 900 }).then(() => session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 110, y: 110 }));
  check(`${file} refused five times: it comes when the person comes back`, await it.becomes(() => holds(it, before), every ?? 1) && asked.get(file) === tries + 1, `asked ${asked.get(file)} times, told ${JSON.stringify(await told(it)).slice(0, 400)}`);
  close();
}

// One that is gone is asked for once, however often the person comes back; one that goes on being refused five times for each return.
async function staysAway(inner, { file, told: hears }) {
  for (const [fate, first, second] of [['absent', 1, 1], ['refuse', tries, 2 * tries]]) {
    const it = await open(inner, (name) => (name === file ? fate : ''));
    const { session, asked, close } = it;
    await it.becomes(async () => asked.get(file) >= first && hears(await told(it)));
    await it.pass(rest);
    const before = asked.get(file);
    await turn(session, false);
    await it.becomes(async () => asked.get(file) >= second);
    await it.pass(rest);
    check(`${file} ${fate === 'absent' ? 'is not there' : 'is refused for ever'}: asked for ${first} and, after a return, ${second} times in all`, before === first && asked.get(file) === second, `${before}, then ${asked.get(file)}`);
    close();
  }
}

async function thirdTry(inner, wanted, empty) {
  const [text] = fontFiles;
  const it = await open(inner, (name, times) => (name !== text ? '' : times < 3 ? 'never' : 'held'), undefined, records);
  const { release, close } = it;
  check('a font at the third try: the page is drawn before', await it.becomes(async () => ![empty, wanted, ''].includes(await picture(it)), pictureSteps), 'empty');
  release();
  check('a font at the third try: the good picture in the end', await it.becomes(async () => await picture(it) === wanted, pictureSteps), JSON.stringify(await told(it)));
  const kept = await fontsInRing(it);
  check('a font at the third try: the ring tells it', kept === 6, `${kept} of 7`);
  close();
}

async function main() {
  writePage();
  const inner = await serve(stage);
  const { picture: wanted, fonts: whole } = await good(inner);
  check('the ring of the good page names every font', whole === 7, `${whole} of 7`);
  const empty = await absent(inner);
  const pages = [
    () => heals(inner, wanted, 'every file refused the first time', (times) => (times === 1 ? 'refuse' : '')),
    () => heals(inner, wanted, 'every file late', () => 'late'),
    () => heals(inner, wanted, 'every file in drops', () => 'drops'),
    () => thirdTry(inner, wanted, empty),
    () => photoLater(inner, wanted),
    () => noRecording(inner, empty),
    ...back.map((file) => () => comesBack(inner, wanted, file)),
    ...back.slice(0, 3).map((file) => () => staysAway(inner, file)),
    ...files.map((file) => () => never(inner, empty, file)),
  ];
  // Most of the time is waiting: some pages stand side by side, each with a server of its own.
  await Promise.all(Array.from({ length: beside }, async () => { while (pages.length) await pages.shift()(); }));
  inner.close();
  console.log(`start files: ${files.length} files, ${failures ? `${failures} checks fail` : 'all checks hold'}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
