// Signs in colour (#106, docs/web-driver.md): a page without an emoji never asks for signs.js, a page with one asks once and draws what the
// browser's fonts have; without the file a box stands there, and nothing but the inside of the sign's place differs between the two.
// Every sign lies below row 512 of the atlas page, which grows when the first one comes: a full page of signs reads all of those rows.
// A graphics device that goes, also while signs.js is on its way, comes back with the signs.
// JUI_WEBGL=1 runs the WebGL2 driver. JUI_SIGN_SHOTS=DIR keeps a sheet there: light and dark, text at 100 % and 200 %.
// Usage: node signs_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const settleLimit = 20000;
const steadyReads = 8;
const widest = 24;
// How long after the loss signs.js comes, in milliseconds; `away`: before the device is back (a WebGL2 context can be kept away).
const letGo = [0, 10, 40, ...(webgl ? ['away'] : [])];
const awayFor = 300;
const places = 100;
const place = { width: 17.5, height: 22, inLine: 24, edge: 4 };
const family = '👨‍👩‍👧';
const create = { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } };
const text = (id, words) => ({ id, component: 'Text', text: words });
const page = (components) => [create, { version: '1.0', updateDataModel: { surfaceId: 'main', value: { note: `Петък ${family}` } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: components.filter(({ id }) => id !== 'label').map(({ id }) => id) }, ...components] } }];
const pages = {
  plain: page([text('line', 'x вратите')]),
  sign: page([text('line', '🎉 вратите')]),
  full: page([text('line', Array.from({ length: places + 1 }, (_, index) => String.fromCodePoint(0x1F400 + index)).join(''))]),
  sheet: page([text('heading', '# Петък 🎉 вратите'), text('line', `😈 👍🏽 ${family} 🇧🇬 ❤️ 1️⃣ 🏴󠁧󠁢󠁥󠁮󠁧󠁿🏴󠁧󠁢󠁳󠁣󠁴󠁿🏴󠁧󠁢󠁷󠁬󠁳󠁿 🖤 ⏰ \u{1FAFF} края`),
    { id: 'go', component: 'Button', child: 'label', action: { event: { name: 'send' } } }, text('label', 'Изпрати 🚀'),
    { id: 'note', component: 'TextField', label: 'Бележка', value: { '@path': '/note' } }]),
};

function writePages() {
  const folder = join(stage, 'signs');
  mkdirSync(folder, { recursive: true });
  for (const [name, messages] of Object.entries(pages)) writeFileSync(join(folder, `${name}.jsonl`), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(folder, 'plan.json'), JSON.stringify({ protocol: '../protocol.wasm', fonts: '../fonts/fonts.json', shader: '../quad.wgsl',
    core: '../jui.wasm', layout: '../catalogs/manifest.json', packages: '../catalogs/manifest.json' }));
}

async function steadyScreen(session) {
  const deadline = Date.now() + settleLimit;
  let last = '';
  let same = 0;
  while (Date.now() < deadline && same < steadyReads) {
    await sleep(100);
    const shot = (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;
    same = shot === last ? same + 1 : 0;
    last = shot;
  }
  return last;
}

async function open(session, port, name) {
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/scenario.html?plan=signs/plan.json` });
  await until(session, 'window.renderReady ? "x" : null', settleLimit, 'the page');
  const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
  if (opened) throw new Error(opened);
  await evaluate(session, `window.runner.then((runner) => runner.messages("${name}.jsonl"))`);
  return steadyScreen(session);
}

const said = (session, type) => evaluate(session, `window.juiMessages.filter((message) => message.type === '${type}').length`);
const signStates = (session) => evaluate(session, `JSON.stringify(window.juiMessages.filter((message) => message.type === 'signs').map((message) => message.state))`).then(JSON.parse);

// The page of a person, with the debug command that takes the graphics device away.
async function openPage(session, port, stream = 'sign') {
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=signs/${stream}.jsonl` });
  await until(session, 'window.juiReady?.then(() => true)', settleLimit, 'the page');
  await until(session, `['fonts', 'streamed'].every((type) => window.juiMessages.some((message) => message.type === type)) || null`, settleLimit, 'fonts and stream');
}

const debug = (session, message) => evaluate(session, `jui.debug(${JSON.stringify(message)}).then(() => true)`);

async function pictureAfter(session, frames) {
  await until(session, `window.juiMessages.filter((message) => message.type === 'frame').length > ${frames} || null`, settleLimit, 'a frame of the new device');
  return steadyScreen(session);
}

async function losesDevice(session, server, check) {
  const { port } = server.address();
  await openPage(session, port);
  const whole = await steadyScreen(session);
  const frames = await said(session, 'frame');
  await debug(session, { command: 'lose' });
  check('the signs come back with the graphics device', await pictureAfter(session, frames) === whole);
  check('a normal start gets signs ready exactly once', JSON.stringify(await signStates(session)) === '["ready"]', JSON.stringify(await signStates(session)));
  const wrong = [];
  for (const pause of letGo) {
    const file = Promise.withResolvers();
    const wanted = Promise.withResolvers();
    server.before = (url) => (/\/signs\.js$/.test(url) ? (wanted.resolve(), file.promise) : null);
    await openPage(session, port);
    await wanted.promise;
    const boxed = await steadyScreen(session);
    const seen = await said(session, 'frame');
    await debug(session, { command: 'lose', keep: pause === 'away' });
    await sleep(Number(pause) || 0);
    file.resolve();
    if (pause === 'away') {
      await sleep(awayFor);
      await debug(session, { command: 'restore' });
    }
    const after = await pictureAfter(session, seen);
    if (boxed === whole || after !== whole || await said(session, 'error')) wrong.push(pause);
  }
  server.before = null;
  check('a device that goes while signs.js is on its way comes back with them', wrong.length === 0, `wrong when the file came at ${wrong.join(', ')}`);
}

const pixelsOf = `async (shot) => {
  const bitmap = await createImageBitmap(await (await fetch('data:image/png;base64,' + shot)).blob());
  const context = new OffscreenCanvas(bitmap.width, bitmap.height).getContext('2d');
  context.drawImage(bitmap, 0, 0);
  return context.getImageData(0, 0, bitmap.width, bitmap.height);
}`;

// The box around every pixel that differs between two screenshots: [left, right], or nothing.
const differs = (one, other) => `(async () => {
  const [first, second] = await Promise.all(${JSON.stringify([one, other])}.map(${pixelsOf}));
  let box = [];
  for (let at = 0; at < first.data.length; at++) {
    const x = (at >> 2) % first.width;
    if (first.data[at] !== second.data[at]) box = box.length ? [Math.min(box[0], x), Math.max(box[1], x)] : [x, x];
  }
  return box;
})()`;

// The places of the page `full` where the first of two screenshots shows something else than the second and than the empty page (its last pixel), their
// edges aside: a sign was drawn there.
const drawnPlaces = (one, other) => `(async () => {
  const [first, second] = await Promise.all(${JSON.stringify([one, other])}.map(${pixelsOf}));
  const seen = new Set();
  const last = first.data.length - 4;
  for (let at = 0; at < first.data.length; at++) {
    const pixel = at >> 2;
    const across = (pixel % first.width) % ${place.width};
    if (across < ${place.edge} || across >= ${place.width - place.edge}) continue;
    if (first.data[at] !== second.data[at] && first.data[at] !== first.data[last + at % 4]) seen.add(Math.floor(Math.floor(pixel / first.width) / ${place.height}) * ${place.inLine} + Math.floor((pixel % first.width) / ${place.width}));
  }
  return [...seen].sort((left, right) => left - right);
})()`;

async function sheets(session, port, folder) {
  mkdirSync(folder, { recursive: true });
  for (const scheme of ['light', 'dark']) {
    await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: scheme }] });
    for (const scale of [100, 200]) {
      await open(session, port, 'sheet');
      await evaluate(session, `document.documentElement.style.fontSize = '${scale * 0.16}px'`);
      await steadyScreen(session);
      const field = { x: 200, y: await evaluate(session, `document.querySelector('[role=textbox], .jui-a11y input, .jui-a11y textarea')?.getBoundingClientRect().bottom - 12`), button: 'left', clickCount: 1 };
      await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', ...field });
      await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', ...field });
      writeFileSync(join(folder, `${scheme}-${scale}${webgl ? '-webgl2' : ''}.png`), Buffer.from(await steadyScreen(session), 'base64'));
    }
  }
}

async function signsStatus(session, server, check) {
  const { port } = server.address();
  await openPage(session, port, 'plain');
  await steadyScreen(session);
  check('a page without an emoji sends no signs message', (await signStates(session)).length === 0, JSON.stringify(await signStates(session)));
  await openPage(session, port, 'sign');
  await until(session, `window.juiMessages.some((message) => message.type === 'signs') || null`, settleLimit, 'signs ready');
  await steadyScreen(session);
  const first = await signStates(session);
  check('a normal start reports signs ready once', JSON.stringify(first) === '["ready"]', JSON.stringify(first));
  await evaluate(session, `(async () => {
    window.jui.stop();
    const again = [];
    window.juiMessagesAgain = again;
    const old = document.getElementById('screen');
    const canvas = old.cloneNode();
    old.replaceWith(canvas);
    const { startJui } = await import('./js/main.js');
    window.jui = await startJui(canvas, {
      core: 'jui.wasm', protocol: 'protocol.wasm', stream: 'signs/sign.jsonl',
      packages: 'catalogs/manifest.json', layout: 'catalogs/manifest.json',
      shader: 'quad.wgsl', fonts: 'fonts/fonts.json', expectAdapter: 'swiftshader',
      renderIn: 'auto', onMessage: (source, data) => again.push({ source, ...data }),
    });
    return true;
  })()`);
  await until(session, `window.juiMessagesAgain?.some((message) => message.type === 'signs') || null`, settleLimit, 'signs ready again');
  await steadyScreen(session);
  const second = await evaluate(session, `JSON.stringify(window.juiMessagesAgain.filter((message) => message.type === 'signs').map((message) => message.state))`).then(JSON.parse);
  check('a renderer started anew reports signs ready again', JSON.stringify(second) === '["ready"]', JSON.stringify(second));
  server.absent = /\/signs\.js$/;
  const { result: { identifier } } = await session.send('Page.addScriptToEvaluateOnNewDocument', {
    source: "if (!navigator.onLine) Object.defineProperty(navigator, 'onLine', { get: () => true, configurable: true });",
  });
  try {
    await openPage(session, port, 'sign');
    await until(session, `window.juiMessages.some((message) => message.type === 'signs') || null`, 30000, 'signs failed');
    const failed = await signStates(session);
    check('a blocked signs.js reports signs failed', JSON.stringify(failed) === '["failed"]', JSON.stringify(failed));
  } finally {
    await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier });
    server.absent = null;
  }
}

async function main() {
  writePages();
  const server = await serve(stage);
  const { port } = server.address();
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  const check = (name, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} signs ${webgl ? 'WebGL2' : 'WebGPU'}: ${name}${ok ? '' : ` ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  const asked = () => server.requests.filter((url) => /\/signs\.js/.test(url)).length;
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 420, height: 420, deviceScaleFactor: 1, mobile: false });
    await open(session, port, 'plain');
    check('a page without an emoji does not load signs.js', asked() === 0, `${asked()} requests`);
    const drawn = await open(session, port, 'sign');
    check('a page with an emoji loads it once', asked() === 1, `${asked()} requests`);
    const full = await open(session, port, 'full');
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
    server.absent = /\/signs\.js$/;
    const boxed = await open(session, port, 'sign');
    const [left, right] = await evaluate(session, differs(drawn, boxed));
    check('the browser draws the sign, a box stands there without the file', left !== undefined, 'the two pictures are the same');
    check('nothing moves when the sign comes', right - left < widest, JSON.stringify([left, right]));
    const signs = await evaluate(session, drawnPlaces(full, await open(session, port, 'full')));
    check(`${places} different signs stand on one page, the next one is a box`, signs.length === places && signs.at(-1) === places - 1, JSON.stringify(signs));
    server.absent = null;
    await signsStatus(session, server, check);
    await losesDevice(session, server, check);
    if (process.env.JUI_SIGN_SHOTS) await sheets(session, port, process.env.JUI_SIGN_SHOTS);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
