// A page that does not start says so where its canvas is (#1545, docs/web-driver.md, "A page that does not start"). One page behind a server that
// spoils one file at a time:
// - a file that is missing, cut in half or an HTML page in its place: the line names the file and nothing of the address, is an alert,
//   lies in the window at 320 px, can be selected, reads in light, dark and forced colours, and its button loads the page again;
// - the file with the line's look is missing too: the words stand there all the same, as an alert;
// - a file that is late: the line is there after 10 s, and gone when the picture comes;
// - a font list, a package or nothing at all missing, or `startLine: false`: no line, at any time.
// The clock, the timers and the frames are the test's, and the server is late by that clock: the 10 s of the line and the pauses between the
// tries go by as soon as nothing is on its way.
// Usage: [JUI_WEBGL=1] node start_line_test.mjs STAGE PROFILE ICD
import { createServer } from 'node:http';
import { readFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { answers, behind, requests } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
process.setMaxListeners(0);
const beside = 3;
const pictureMs = 10000; // for the picture once the late file is there
const silentMs = 21000; // two times the line would have come
const secret = 'a/secret';
const chart = JSON.parse(readFileSync(join(stage, 'catalogs/manifest.json'), 'utf8')).packages.chart;
const shader = webgl ? 'quad.glsl' : 'quad.wgsl';
const words = 'This page could not start. Reload it.';
const loading = 'This page is still loading.';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: 'Letters' }] } },
].map((message) => `${JSON.stringify(message)}\n`).join('');

const spoils = {
  absent: (response) => { response.writeHead(404); response.end(); },
  cut: (response, type, bytes) => { response.writeHead(200, { 'content-type': type }); response.end(bytes.subarray(0, bytes.length >> 1)); },
  html: (response) => { response.writeHead(200, { 'content-type': 'text/html' }); response.end('<!doctype html><title>Sorry</title>Come back later'); },
};

let opened = 0;
let failures = 0;
function check(what, ok, detail) {
  console.log(`${ok ? 'ok  ' : 'FAIL'} start line: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

const watch = `window.lines = [];
new MutationObserver(() => { const line = document.querySelector('[role=alert]')?.textContent ?? ''; if (line !== (window.lines.at(-1) ?? '')) window.lines.push(line); }).observe(document, { childList: true, subtree: true });`;

async function open(inner, file, spoil, more = '', stream = 'page.jsonl', gone = '', lateFiles = true) {
  const state = { asked: 0, held: [] };
  const server = answers();
  const answer = async (request, response) => {
    const name = basename(request.url.split('?')[0]);
    if (name === 'page.jsonl') { response.writeHead(200, { 'content-type': 'application/jsonl' }); response.end(messages); return; }
    if (name === gone) { state.asked++; spoils.absent(response); return; }
    if (name === 'index.html') state.pages = (state.pages ?? 0) + 1;
    const reply = await fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
    const [type, bytes] = [reply.headers.get('content-type') ?? '', Buffer.from(await reply.arrayBuffer())];
    if (name === file) state.asked++;
    if (name === file && spoil === 'late' && !state.go) await server.until(new Promise((resolve) => { state.held.push(resolve); }), response);
    if (name === file && spoils[spoil]) spoils[spoil](response, type, bytes);
    else { response.writeHead(reply.status, { 'content-type': type }); response.end(bytes); }
  };
  const outer = createServer((request, response) => { server.begins(); answer(request, response).finally(server.ends); });
  await new Promise((resolve) => outer.listen(0, '127.0.0.1', resolve));
  const { chrome, session } = await launch(`${profile}-${opened++}`, icd);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 320, height: 420, deviceScaleFactor: 1, mobile: false });
  await session.send('Page.addScriptToEvaluateOnNewDocument', { source: watch });
  const clock = await installClock(session, { ownFrames: true, lateFiles });
  const sent = await requests(session);
  const query = ['core=jui.wasm', 'protocol=protocol.wasm', 'packages=catalogs/manifest.json', 'recording=jui.recording.wasm', 'shader=quad.wgsl'].map((each) => (each.includes(file) ? `${each}?token=${secret}` : each));
  await session.send('Page.navigate', { url: `http://127.0.0.1:${outer.address().port}/plain/index.html?${query.join('&')}&stream=${stream}${more}` });
  return { session, clock, state, ...behind(clock, server, sent), close: () => { chrome.kill('SIGKILL'); outer.close(); outer.closeAllConnections(); } };
}

const lines = async (session) => JSON.parse(await evaluate(session, 'JSON.stringify(window.lines ?? [])'));
// The finished line: before it, the page may say that it is still loading, and the words come before the button and the file's name.
const refused = ({ session, becomes }, file) => becomes(async () => { const last = (await lines(session)).at(-1) ?? ''; return last.startsWith(words) && last.includes(file); });
const drawn = 'Boolean(window.juiMessages?.some(({ type }) => type === "a11y"))';

// Everything a person needs of the line, read from the page.
const look = `(() => {
  const line = document.querySelector('[role=alert]');
  const box = line.getBoundingClientRect();
  const button = line.querySelector('button');
  const at = button.getBoundingClientRect();
  const numbers = (colour) => colour.match(/[\\d.]+/g).slice(0, 3).map(Number);
  const light = (colour) => { const [red, green, blue] = numbers(colour).map((part) => (part / 255 <= 0.04045 ? part / 255 / 12.92 : ((part / 255 + 0.055) / 1.055) ** 2.4)); return 0.2126 * red + 0.7152 * green + 0.0722 * blue; };
  const contrast = (style) => { const [high, low] = [light(style.color), light(style.backgroundColor)].sort((one, other) => other - one); return (high + 0.05) / (low + 0.05); };
  getSelection().selectAllChildren(line);
  return JSON.stringify({ text: line.textContent, left: box.left, right: box.right, top: box.top, bottom: box.bottom, wide: document.documentElement.scrollWidth, contrast: contrast(getComputedStyle(line)), back: getComputedStyle(line).backgroundColor,
    hit: document.elementFromPoint(at.x + at.width / 2, at.y + at.height / 2) === button, high: at.height, chosen: String(getSelection()) });
})()`;

async function judge(what, session, name) {
  const seen = JSON.parse(await evaluate(session, look));
  check(`${what}: it names the file and not its address`, seen.text.startsWith(words) && seen.text.includes(name) && !/secret|token=|127\.0/.test(seen.text), seen.text);
  check(`${what}: it lies in a window of 320 px`, seen.left >= 0 && seen.top >= 0 && seen.right <= 320 && seen.bottom <= 420 && seen.wide <= 320, JSON.stringify(seen));
  check(`${what}: the button can be hit, and the text selected`, seen.hit && seen.high >= 24 && seen.chosen.includes(name), JSON.stringify(seen));
}

async function fails(inner, file, spoil, more) {
  const what = `${file} ${spoil}`;
  const it = await open(inner, file, spoil, more);
  const { session, close } = it;
  const shown = await refused(it, file);
  check(`${what}: the page says that it could not start`, shown, JSON.stringify(await lines(session)));
  if (shown) await judge(what, session, file);
  close();
}

async function colours(inner) {
  const it = await open(inner, 'jui.wasm', 'absent');
  const { session, state, close } = it;
  const shown = await refused(it, 'jui.wasm');
  check('the line whose colours are judged is there', shown, JSON.stringify(await lines(session)));
  if (!shown) { close(); return; }
  const backs = [];
  for (const [scheme, features] of [['light', []], ['dark', []], ['light dark', [{ name: 'forced-colors', value: 'active' }, { name: 'prefers-color-scheme', value: 'dark' }]]]) {
    await session.send('Emulation.setEmulatedMedia', { features });
    await evaluate(session, `document.documentElement.style.colorScheme = ${JSON.stringify(scheme)}`);
    const seen = JSON.parse(await evaluate(session, look));
    backs.push(seen.back);
    check(`the line reads in ${features.length ? 'forced colours' : scheme}`, seen.contrast >= 7, `${seen.contrast}`);
  }
  check('the line is light on a light page and dark on a dark one', backs[0] !== backs[1], JSON.stringify(backs));
  // Between the page that goes and the one that comes there is no clock to ask.
  const from = session.events.length;
  await evaluate(session, 'document.querySelector("[role=alert] button").click()');
  await session.waitEvent('Runtime.executionContextCreated', from).catch(() => {});
  check('the button loads the page again', state.pages === 2, `${state.pages} pages`);
  close();
}

// The words alone: what a person sees whose network is gone.
async function bare(inner) {
  const { session, state, becomes, close } = await open(inner, 'jui.wasm', 'absent', '', 'page.jsonl', 'start_line.js');
  const shown = await becomes(async () => state.asked > 1 && (await lines(session)).at(-1) === words);
  check('start_line.js is missing too: the words stand there as an alert', shown && await evaluate(session, 'document.querySelector("[role=alert]").getBoundingClientRect().height > 0'), JSON.stringify(await lines(session)));
  close();
}

async function late(inner, file) {
  const { session, state, becomes, close } = await open(inner, file, 'late');
  check(`${file} late: the page says that it is still loading`, await becomes(async () => (await lines(session)).at(-1)?.startsWith(loading)), JSON.stringify(await lines(session)));
  state.go = true;
  state.held.forEach((go) => go());
  check(`${file} late: the line is gone when the picture comes`, await becomes(() => evaluate(session, `${drawn} && window.lines.at(-1) === ''`), 1, pictureMs), JSON.stringify(await lines(session)));
  close();
}

// Here the time stands still while the page or a worker is at work, so that a good page never needs the 10 s, however busy the machine is.
async function silent(inner, what, file, spoil, { more, stream, until = 'type === "a11y"' } = {}) {
  const { session, becomes, pass, close } = await open(inner, file, spoil, more, stream, '', file === 'jui.wasm');
  const come = await becomes(() => evaluate(session, `Boolean(window.juiMessages?.some(({ type, start }) => ${until}))`));
  await pass(silentMs);
  check(`${what}: no line`, come && !(await lines(session)).length, `${come ? '' : 'the page did not come that far; '}${JSON.stringify(await lines(session))}`);
  close();
}

async function main() {
  const inner = await serve(stage);
  const pages = [
    ...['jui.wasm', 'protocol.wasm', 'manifest.json', shader].flatMap((file) => Object.keys(spoils).map((spoil) => () => fails(inner, file, spoil))),
    () => fails(inner, 'jui.recording.wasm', 'absent', '&replay=none'),
    () => fails(inner, 'transport.js', 'absent'),
    () => fails(inner, 'render_host.js', 'absent'),
    () => fails(inner, 'jui.wasm', 'absent', '&render=main'),
    ...(webgl ? [() => fails(inner, 'gl.js', 'absent')] : []),
    () => colours(inner),
    () => bare(inner),
    ...['jui.wasm', 'protocol.wasm', 'fonts.json'].map((file) => () => late(inner, file)),
    () => silent(inner, 'a page with everything', '', ''),
    () => silent(inner, 'no list of fonts', 'fonts.json', 'absent'),
    () => silent(inner, 'no package', chart, 'absent'),
    () => silent(inner, 'a page whose agent says nothing yet', '', '', { stream: '', until: 'type === "drawn"' }),
    () => silent(inner, 'a host with words of its own', 'jui.wasm', 'absent', { more: '&line=off', until: 'start' }),
  ];
  await Promise.all(Array.from({ length: beside }, async () => { while (pages.length) await pages.shift()(); }));
  inner.close();
  console.log(`start line: ${failures ? `${failures} checks fail` : 'all checks hold'}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
