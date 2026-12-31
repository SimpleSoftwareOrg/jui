// Signs in colour (#106, docs/web-driver.md): a page without an emoji never asks for signs.js, a page with one asks once and draws what the
// browser's fonts have; without the file a box stands there, and nothing but the inside of the sign's place differs between the two.
// Every sign lies below row 512 of the atlas page, which grows when the first one comes: a full page of signs reads all of those rows.
// A graphics device that goes, also while signs.js is on its way, comes back with the signs.
// The clock, the timers and the frames are the test's (stepped.mjs).
// JUI_WEBGL=1 runs the WebGL2 driver. JUI_SIGN_SHOTS=DIR keeps a sheet there: light and dark, text at 100 % and 200 %.
// Usage: node signs_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { arrives, comesTo, drawn, during, has, observed, open as openPage, pass, realFrame, steady, step } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const widest = 24;
// How many frames after the loss signs.js comes; `away`: before the device is back (a WebGL2 context can be kept away).
const letGo = [0, 1, 3, ...(webgl ? ['away'] : [])];
const awayFor = 300;
const places = 100;
const place = { from: 24, width: 17.5, height: 22, inLine: 21, edge: 4 };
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
}

const open = (session, clock, server, name) => openPage(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=signs/${name}.jsonl`);

// The picture of a page with signs: they are there, or it is known that they do not come.
async function shows(session, clock, server, name) {
  await open(session, clock, server, name);
  await arrives(session, clock, has('signs'));
  return steady(session, clock);
}

const said = (session, type) => evaluate(session, `window.juiMessages.filter((message) => message.type === '${type}').length`);
const signStates = (session) => evaluate(session, `JSON.stringify(window.juiMessages.filter((message) => message.type === 'signs').map((message) => message.state))`).then(JSON.parse);

async function lose(session, keep = false, whenGone = () => {}) {
  await evaluate(session, `jui.debug({ command: "lose", keep: ${keep} }).then(() => true)`);
  whenGone();
  await realFrame(session);
}

async function losesDevice(session, clock, server, check) {
  const whole = await shows(session, clock, server, 'sign');
  const frames = await drawn(session);
  await lose(session);
  check('the signs come back with the graphics device', await comesTo(session, clock, whole, frames));
  check('a normal start gets signs ready exactly once', JSON.stringify(await signStates(session)) === '["ready"]', JSON.stringify(await signStates(session)));
  const wrong = [];
  for (const pause of letGo) {
    const file = Promise.withResolvers();
    let wanted = false;
    server.before = (url) => (/\/signs\.js$/.test(url) ? (wanted = true, file.promise) : null);
    await open(session, clock, server, 'sign');
    while (!wanted) await clock.frame();
    const boxed = await steady(session, clock);
    const seen = await drawn(session);
    await lose(session, pause === 'away', () => { if (pause === 0) file.resolve(); }); // at 0 the file is there before the device is back
    await step(clock, Number(pause) || 0);
    file.resolve();
    if (pause === 'away') {
      await pass(clock, awayFor);
      await during(clock, evaluate(session, 'jui.debug({ command: "restore" }).then(() => true)'));
    }
    if (boxed === whole || !await comesTo(session, clock, whole, seen) || await said(session, 'error')) wrong.push(pause);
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
    const [x, y] = [(at >> 2) % first.width - ${place.from}, Math.floor((at >> 2) / first.width) - ${place.from}];
    const across = x % ${place.width};
    if (across < ${place.edge} || across >= ${place.width - place.edge}) continue;
    if (first.data[at] !== second.data[at] && first.data[at] !== first.data[last + at % 4]) seen.add(Math.floor(y / ${place.height}) * ${place.inLine} + Math.floor(x / ${place.width}));
  }
  return [...seen].sort((left, right) => left - right);
})()`;

async function sheets(session, clock, server, folder) {
  mkdirSync(folder, { recursive: true });
  for (const scheme of ['light', 'dark']) {
    await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-color-scheme', value: scheme }] });
    for (const scale of [100, 200]) {
      await shows(session, clock, server, 'sheet');
      await observed(session, `document.documentElement.style.fontSize = '${scale * 0.16}px'`);
      await steady(session, clock);
      const field = { x: 200, y: await evaluate(session, `document.querySelector('[role=textbox], .jui-a11y input, .jui-a11y textarea')?.getBoundingClientRect().bottom - 12`), button: 'left', clickCount: 1 };
      await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', ...field });
      await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', ...field });
      writeFileSync(join(folder, `${scheme}-${scale}${webgl ? '-webgl2' : ''}.png`), Buffer.from(await steady(session, clock), 'base64'));
    }
  }
}

async function signsStatus(session, clock, server, check) {
  await open(session, clock, server, 'plain');
  await steady(session, clock);
  check('a page without an emoji sends no signs message', (await signStates(session)).length === 0, JSON.stringify(await signStates(session)));
  await shows(session, clock, server, 'sign');
  const first = await signStates(session);
  check('a normal start reports signs ready once', JSON.stringify(first) === '["ready"]', JSON.stringify(first));
  await during(clock, evaluate(session, `(async () => {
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
  })()`));
  await arrives(session, clock, `window.juiMessagesAgain.some((message) => message.type === 'signs')`);
  await steady(session, clock);
  const second = await evaluate(session, `JSON.stringify(window.juiMessagesAgain.filter((message) => message.type === 'signs').map((message) => message.state))`).then(JSON.parse);
  check('a renderer started anew reports signs ready again', JSON.stringify(second) === '["ready"]', JSON.stringify(second));
  server.absent = /\/signs\.js$/;
  const { result: { identifier } } = await session.send('Page.addScriptToEvaluateOnNewDocument', {
    source: "if (!navigator.onLine) Object.defineProperty(navigator, 'onLine', { get: () => true, configurable: true });",
  });
  try {
    await shows(session, clock, server, 'sign');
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
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  const check = (name, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} signs ${webgl ? 'WebGL2' : 'WebGPU'}: ${name}${ok ? '' : ` ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  // What the page has asked for is with the server before what it asks for next.
  const asked = async () => {
    await evaluate(session, "fetch('quad.wgsl').then(() => true)");
    return server.requests.filter((url) => /\/signs\.js/.test(url)).length;
  };
  try {
    const clock = await installClock(session, { ownFrames: true });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 420, height: 420, deviceScaleFactor: 1, mobile: false });
    await open(session, clock, server, 'plain');
    await steady(session, clock);
    const [before, sign, after] = [await asked(), await shows(session, clock, server, 'sign'), await asked()];
    check('a page without an emoji does not load signs.js', before === 0, `${before} requests`);
    check('a page with an emoji loads it once', after === 1, `${after} requests`);
    const full = await shows(session, clock, server, 'full');
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
    server.absent = /\/signs\.js$/;
    const boxed = await shows(session, clock, server, 'sign');
    const [left, right] = await evaluate(session, differs(sign, boxed));
    check('the browser draws the sign, a box stands there without the file', left !== undefined, 'the two pictures are the same');
    check('nothing moves when the sign comes', right - left < widest, JSON.stringify([left, right]));
    const signs = await evaluate(session, drawnPlaces(full, await shows(session, clock, server, 'full')));
    check(`${places} different signs stand on one page, the next one is a box`, signs.length === places && signs.at(-1) === places - 1, JSON.stringify(signs));
    server.absent = null;
    await signsStatus(session, clock, server, check);
    await losesDevice(session, clock, server, check);
    if (process.env.JUI_SIGN_SHOTS) await sheets(session, clock, server, process.env.JUI_SIGN_SHOTS);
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
