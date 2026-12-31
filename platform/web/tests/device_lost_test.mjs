// The browser may take the graphics device away at any time (#1370): a driver that starts again, a machine that sleeps, a phone that needs the
// memory. The page must come back by itself, with the typed text, the caret, the place in the list and its picture, and draw on. Here Chrome's
// GPU process is ended, once while the page draws and once while another tab is in front, with the renderer in the worker and on the page's
// main thread. Then what a person does in the gap, a device that dies again and again, and one that does not come back, by the debug command `lose`.
// The clock, the timers and the frames of the page are the test's (stepped.mjs). When the graphics are gone and when there are new ones the
// browser says: to a device of the test's own on the page (`witness`).
// Usage: node device_lost_test.mjs ROOT STAGE PROFILE ICD   (JUI_WEBGL=1: WebGL2)
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { deflateSync, crc32 } from 'node:zlib';
import { evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { during, goOn, open as openPage, pass, settle, step, touch } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const label = webgl ? 'WebGL2' : 'WebGPU';
const backFrames = 600; // the pause before a try grows with each loss
const realEvery = 20; // so many frames of the test have one of the browser's own beside them: new graphics take it time
const readsMost = 40;
const gapMs = 150;
const drawsBeside = 20;
const awayFor = 1500;
const barMs = 3000; // the scroll bar goes some time after the last turn of the wheel
const pausesMs = [0, 1000, 2000, 4000, 8000]; // before each try for new graphics
const lastedMs = 61000; // a device that lasted this long gives the next loss all the tries
const mostTries = 30; // a page that asks so often would ask for good
const hiddenMs = 20; // there are no frames out of sight
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} device lost ${label}: ${name}${ok ? '' : ` ${detail}`}`);
  failures += ok ? 0 : 1;
}

function chunk(type, data) {
  const out = Buffer.alloc(data.length + 12);
  out.writeUInt32BE(data.length, 0);
  out.write(type, 4);
  data.copy(out, 8);
  out.writeUInt32BE(crc32(out.subarray(4, data.length + 8)), data.length + 8);
  return out;
}

const side = 60;
const header = Buffer.from([0, 0, 0, side, 0, 0, 0, side, 8, 2, 0, 0, 0]);
const row = Buffer.concat([Buffer.alloc(1), Buffer.alloc(side * 3, Buffer.from([0xc0, 0x30, 0x20]))]);
const red = Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', header), chunk('IDAT', deflateSync(Buffer.concat(Array(side).fill(row)))), chunk('IEND', Buffer.alloc(0))]);
const rows = Array.from({ length: 60 }, (_, index) => ({ id: `row${index}`, component: 'Text', text: `Line ${index} of the list` }));
const content = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { note: '' } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['note', 'picture', 'press', 'list'] },
    { id: 'note', component: 'TextField', label: 'Note', value: { '@path': '/note' } },
    { id: 'press', component: 'Button', child: 'word', action: { event: { name: 'press' } } }, { id: 'word', component: 'Text', text: 'Press' },
    { id: 'picture', component: 'Image', url: `data:image/png;base64,${red.toString('base64')}`, description: 'Red', variant: 'smallFeature' },
    { id: 'list', component: 'List', children: rows.map((row) => row.id), weight: 1 }, ...rows] } },
];

const realFrame = (session) => evaluate(session, 'new Promise((resolve) => { const { realRaf } = self.__juiClock; realRaf(() => realRaf(() => resolve(true))); })');

// The browser puts a frame of the worker on the screen in a frame of its own.
async function picture(session) {
  await realFrame(session);
  return (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;
}

async function steady(session, clock) {
  await settle(clock, { quiet: barMs });
  let last = null;
  for (let reads = 0; reads < readsMost; reads++) {
    const next = await picture(session);
    if (next === last) return next;
    last = next;
  }
  throw new Error(`no two equal pictures in ${readsMost} of a page at rest`);
}

// The browser may go on showing the last picture of a device that is gone: only a frame drawn after `seen` says that the page is back.
const drawn = (session) => evaluate(session, 'window.juiMessages.filter((message) => message.type === "frame").length');

async function soon(session, clock, happened) {
  for (let frames = 0; frames < backFrames; frames++) {
    if (await happened()) return true;
    if (frames % realEvery === realEvery - 1) await realFrame(session);
    await clock.frame();
  }
  return happened();
}

async function comesTo(session, clock, wanted, seen) {
  if (!await soon(session, clock, async () => await drawn(session) > seen)) return false;
  for (let reads = 0; reads < readsMost; reads++) {
    if (await steady(session, clock) === wanted) return true;
    await clock.frame();
  }
  return false;
}

const open = (session, clock, server, render) => openPage(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=lost.jsonl&render=${render}`);

// WebGL2 hands a context back only once its loss was told, by an event of the browser's: no time goes on before.
async function lose(session, more = '') {
  await evaluate(session, `jui.debug({ command: "lose"${more} }).then(() => true)`);
  await realFrame(session);
}

const value = (session) => evaluate(session, 'document.querySelector("[data-jui-a11y] [role=textbox]").textContent');
const written = (session) => evaluate(session, 'document.querySelector("textarea").value');

// Types the text once and follows it to the screen: into the browser's text field, into the core (the mirror tells), into a frame, into a picture
// that is none of `others`. Each step has its own frames; `missing` names the step that did not come.
async function type(session, clock, text, ...others) {
  const [field, words, frames] = [await written(session), await value(session), await drawn(session)];
  const longer = (now, before) => now.length === before.length + text.length && now.includes(text);
  let shown;
  const steps = [
    ['the letter is not in the text field', async () => longer(await written(session), field)],
    ['the letter is not in the mirror', async () => longer(await value(session), words)],
    ['no frame was drawn', async () => await drawn(session) > frames],
    ['the picture is the same', async () => !others.includes(shown = await steady(session, clock))],
  ];
  await session.send('Input.insertText', { text });
  for (const [missing, happened] of steps) {
    if (await soon(session, clock, happened)) continue;
    return { shown, missing: `${missing}: ${await drawn(session) - frames} frames since, text field "${await written(session)}", mirror "${await value(session)}"` };
  }
  return { shown, missing: '' };
}

async function intoField(session, clock) {
  const [x, y] = await evaluate(session, `(() => { const box = document.querySelector('[data-jui-a11y] [role=textbox], [data-jui-a11y] textarea').getBoundingClientRect(); return [box.x + box.width / 2, box.y + box.height / 2]; })()`);
  for (const kind of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type: kind, x, y, button: 'left', clickCount: 1 });
  await clock.idle();
}

const finger = async (session, clock, x, y) => {
  await touch(session, clock, 'touchStart', x, y);
  await touch(session, clock, 'click');
};

async function use(session, clock, name) {
  await intoField(session, clock);
  const { missing } = await type(session, clock, 'Kept words', await steady(session, clock));
  check(`${name}: the page shows the first words`, !missing, missing);
  await session.send('Input.dispatchMouseEvent', { type: 'mouseWheel', x: 100, y: 250, deltaX: 0, deltaY: 240 });
  await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 390, y: 4 });
}

const keep = async (session, name) => process.env.SHOTS && writeFile(join(process.env.SHOTS, `${name}.png`), Buffer.from(await picture(session), 'base64'));

// Graphics of the test's own on the page: they end with the browser's graphics process, as the page's do, and new ones say that it has another.
const witness = (session) => evaluate(session, webgl ? `(() => {
  const canvas = window.witness = document.createElement('canvas');
  canvas.getContext('webgl2');
  window.gone = new Promise((resolve) => canvas.addEventListener('webglcontextlost', (event) => { event.preventDefault(); resolve(true); }));
  window.there = new Promise((resolve) => canvas.addEventListener('webglcontextrestored', () => resolve(true)));
  return true;
})()` : `(async () => {
  const device = await (await navigator.gpu.requestAdapter()).requestDevice();
  window.gone = device.lost.then(() => true);
  window.there = window.gone.then(async () => { for (;;) { const next = await navigator.gpu.requestAdapter().then((adapter) => adapter?.requestDevice()).catch(() => null); if (next) return true; } });
  return true;
})()`);
const shows = (session) => evaluate(session, "new Promise((resolve) => { const look = () => !document.hidden && resolve(true); document.addEventListener('visibilitychange', look); look(); })");

// Chrome takes the graphics from a page whose graphics process ended twice in two minutes, so each case has a browser of its own.
const places = {
  'while it draws': async (session, clock) => {
    const draws = async () => { for (let each = 0; each < drawsBeside; each++) { await evaluate(session, 'void jui.debug({ command: "frame" })'); await step(clock, 2); } };
    await draws();
    await Promise.all([session.send('Browser.crashGpuProcess'), draws()]);
    await evaluate(session, 'window.gone');
    await draws();
    await evaluate(session, 'window.there');
  },
  'behind another tab': async (session, clock) => {
    const { result } = await session.send('Target.createTarget', { url: 'about:blank' });
    await session.send('Browser.crashGpuProcess');
    await evaluate(session, 'window.gone');
    for (let gone = 0; gone < awayFor; gone += hiddenMs) await clock.advance(hiddenMs);
    await session.send('Target.closeTarget', { targetId: result.targetId });
    await session.send('Page.bringToFront');
    await shows(session);
    await evaluate(session, 'window.there');
  },
};

const said = (session, type) => evaluate(session, `JSON.stringify(window.juiMessages.filter((message) => message.type === '${type}'))`).then(JSON.parse);

const middle = (session, name) => evaluate(session, `(() => { const box = [...document.querySelectorAll('[data-jui-a11y] [role=button]')].find((each) => each.textContent === '${name}' || each.ariaLabel === '${name}').getBoundingClientRect(); return [box.x + 9, box.y + 9]; })()`);

async function tap(session, clock, name) {
  const [x, y] = await middle(session, name);
  for (const kind of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type: kind, x, y, button: 'left', clickCount: 1 });
  await clock.idle();
}

// The device goes in the same moment as the press: a finger that was already on its way.
const pressAndLose = async (session, clock, name) => {
  const [x, y] = await middle(session, name);
  await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button: 'left', clickCount: 1 });
  await lose(session);
  await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button: 'left', clickCount: 1 });
};

// The next animation frame that the page asks for never comes (#1980): after a loss a worker's frames come from the page too.
const withoutFrame = (session) => evaluate(session, `(() => {
  const own = window.requestAnimationFrame;
  window.requestAnimationFrame = () => { window.requestAnimationFrame = own; return 0; };
})()`);

async function run(session, clock, server, render, place) {
  const name = `${render}, ${place}`;
  await open(session, clock, server, render);
  await witness(session);
  await use(session, clock, name);
  const before = await steady(session, clock);
  await keep(session, `${name}, before`);
  const { shown: changed, missing } = await type(session, clock, '!', before);
  check(`${name}: the page shows what is typed`, !missing, missing);
  const seen = await drawn(session);
  await places[place](session, clock);
  check(`${name}: the page comes back as it was, without an input`, await comesTo(session, clock, changed, seen));
  await keep(session, `${name}, after`);
  const more = await type(session, clock, '?', before, changed);
  check(`${name}: typing goes on`, !more.missing && await value(session) === 'Kept words!?', more.missing || await value(session));
  await keep(session, `${name}, typed`);
  const still = await steady(session, clock);
  await withoutFrame(session);
  const late = await type(session, clock, '.', still);
  check(`${name}: a frame that the browser never gives the page does not stop it`, !late.missing, late.missing);
  const errors = await said(session, 'error');
  check(`${name}: the host hears of no error`, errors.length === 0, JSON.stringify(errors));
}

async function comesBack(session, clock, seen) {
  await soon(session, clock, async () => await drawn(session) !== seen);
  return steady(session, clock);
}

// What the person does while there is no picture reaches the core and the agent once.
async function busyGap(session, clock, server) {
  await open(session, clock, server, 'worker');
  await use(session, clock, 'before the gap');
  await steady(session, clock);
  // Both at once: from 200 ms after the loss a press counts for nothing any more.
  const seen = await drawn(session);
  await pressAndLose(session, clock, 'Press');
  await comesBack(session, clock, seen);
  const actions = await said(session, 'action');
  check('a press in the moment of the loss counts once', actions.length === 1, `${actions.length} actions`);
  await intoField(session, clock);
  const before = await steady(session, clock);
  await lose(session);
  const { missing } = await type(session, clock, '!', before);
  const words = await value(session);
  check('a letter in the gap counts once', !missing && words.length === 'Kept words!'.length && words.replace('!', '') === 'Kept words', missing || words);
}

// A device that dies again and again: five tries, then the host hears of it and nothing goes on until the person comes back or taps.
async function giveUp(session, clock) {
  const before = (await said(session, 'error')).length;
  const errors = async () => (await said(session, 'error')).slice(before);
  let [back, seen] = [0, 0];
  while (back < 9 && !(await errors()).length) {
    seen = await drawn(session);
    await lose(session);
    await soon(session, clock, async () => await drawn(session) !== seen || (await errors()).length > 0);
    if (await drawn(session) > seen) back++;
    await steady(session, clock);
  }
  check('a device that keeps dying: a few tries, then the host hears of it once', back >= 3 && back < 6 && (await errors()).length === 1, `back ${back} times, ${JSON.stringify(await errors())}`);
  // WebGL2 gave the context back in between, so there the page has its picture again: this time the context stays away.
  if (webgl) await lose(session, ', keep: true');
  const still = await drawn(session);
  await pass(clock, awayFor);
  await realFrame(session);
  await pass(clock, awayFor);
  check('then nothing goes on by itself', await drawn(session) === still);
  return still;
}

// On a phone the hidden text field lies over the focused one and takes its touches: a finger there counts like one on the canvas (#1439).
// Not on WebGL2: there the context that is given back brings the page back without a tap.
async function fingerOnField(session, clock) {
  await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
  const [x, y, width, height] = await evaluate(session, `(() => { const box = document.querySelector('[data-jui-a11y] [role=textbox]').getBoundingClientRect(); return [box.x, box.y, box.width, box.height]; })()`);
  await finger(session, clock, x + width / 2, y + height - 9);
  const shown = await steady(session, clock);
  const still = await giveUp(session, clock);
  const [left, top, over] = await evaluate(session, `(() => { const box = document.querySelector('textarea').getBoundingClientRect(); const at = [box.x + box.width / 2, box.y + box.height / 2]; return [...at, document.elementFromPoint(...at)?.tagName]; })()`);
  check('the hidden text field lies over the focused one', over === 'TEXTAREA', `${over} at ${left}, ${top}`);
  await finger(session, clock, left, top);
  await comesTo(session, clock, shown, still);
  const before = await steady(session, clock);
  const { missing } = await type(session, clock, '.', before);
  check('a finger on the focused field brings the page back: it draws what is typed', !missing, missing);
}

// WebGL2 comes back with the context, so there the browser gives it back after the tap.
async function bringBack(session, clock) {
  await tap(session, clock, 'Press');
  if (!webgl) return;
  await pass(clock, gapMs);
  await during(clock, evaluate(session, 'jui.debug({ command: "restore" }).then(() => true)'));
}

async function again(session, clock) {
  const shown = await steady(session, clock);
  const still = await giveUp(session, clock);
  const sent = (await said(session, 'action')).length;
  await bringBack(session, clock);
  check(webgl ? 'the page comes back with its context' : 'the page comes back when the person taps it', await comesTo(session, clock, shown, still));
  check('a tap on the blank page presses nothing', (await said(session, 'action')).length === sent);
  await tap(session, clock, 'Press');
  await steady(session, clock);
  check('a tap on the page that is back does', (await said(session, 'action')).length === sent + 1);
  // A dead device may leave its last picture on the screen: only a letter that appears says that the page draws again.
  await intoField(session, clock);
  const before = await steady(session, clock);
  const { missing } = await type(session, clock, '.', before);
  check('and the page draws what is typed on it', !missing, missing);
  check('one canvas is left over the page\'s own', await evaluate(session, 'document.querySelectorAll("canvas").length') <= 2);
}

// From here on the page counts its tries for new graphics, and gets none while `refused` holds. One that tries without a pause would never come to
// rest: its timers end with `mostTries`.
const countTries = (session) => evaluate(session, `(() => {
  window.tries = 0;
  const tried = () => {
    if (++tries === ${mostTries}) window.setTimeout = () => 0;
    return window.refused;
  };
  const [holder, name] = ${webgl ? "[OffscreenCanvas.prototype, 'getContext']" : "[navigator.gpu, 'requestAdapter']"};
  const own = holder[name];
  holder[name] = function (...asked) { return tried() ? null : own.apply(this, asked); };
  return true;
})()`);

// The moments of the page's tries, from the first on, until `lastedMs` are over.
async function triesOf(session, clock) {
  const begin = await clock.now();
  const moments = [];
  for (let state = await clock.idle(); state.now < begin + lastedMs; state = await clock.idle()) {
    const tries = await evaluate(session, 'tries');
    while (moments.length < tries) moments.push(Math.round(state.now - begin));
    if (tries >= mostTries) break;
    if (state.pendingRaf) await clock.frame();
    else await clock.advanceTo(Math.min(begin + lastedMs, ...state.timers.map(({ due }) => due)));
  }
  return moments;
}

// A device that is lost and that no other follows: the tries with their pauses, one word to the host, and the person still brings the page back. The
// first loss of a page is like that, and one long after a device that came back.
async function forGood(session, clock, server) {
  await open(session, clock, server, 'main');
  await countTries(session);
  await tap(session, clock, 'Press');
  for (const loss of ['the first loss', 'a loss long after a return']) {
    const shown = await steady(session, clock);
    const [still, before] = [await drawn(session), (await said(session, 'error')).length];
    await evaluate(session, 'tries = 0; window.refused = true');
    await lose(session, ', keep: true');
    const moments = await triesOf(session, clock);
    const wanted = pausesMs.map((_, index) => pausesMs.slice(0, index + 1).reduce((sum, pause) => sum + pause));
    check(`${loss}, for good: ${pausesMs.length} tries with growing pauses`, moments.join() === wanted.join(), `${moments.length} tries, after ${moments} ms`);
    const errors = (await said(session, 'error')).slice(before);
    check(`${loss}, for good: the host hears of it once`, errors.length === 1 && errors[0].error === 'graphics: lost', JSON.stringify(errors));
    if (moments.length >= mostTries) return;
    await evaluate(session, 'window.refused = false; true');
    await bringBack(session, clock);
    check(`${loss}, for good: the page still comes back`, await comesTo(session, clock, shown, still));
    await goOn(clock, lastedMs);
  }
}

async function main() {
  await writeFile(join(stage, 'lost.jsonl'), content.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const plays = ['worker', 'main'].flatMap((render) => Object.keys(places).map((place) => (session, clock) => run(session, clock, server, render, place)));
  plays.push(async (session, clock) => { await busyGap(session, clock, server); await goOn(clock, lastedMs); await again(session, clock); });
  plays.push((session, clock) => forGood(session, clock, server));
  if (!webgl) plays.push(async (session, clock) => { await open(session, clock, server, 'worker'); await fingerOnField(session, clock); });
  for (const play of plays) {
    const { chrome, session } = await launch(profile, icd);
    try {
      await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 400, deviceScaleFactor: 1, mobile: false });
      await play(session, await installClock(session, { ownFrames: true }));
    } finally {
      chrome.kill('SIGTERM');
    }
  }
  server.close();
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
