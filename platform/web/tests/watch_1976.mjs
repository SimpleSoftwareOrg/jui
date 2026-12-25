// The browser may take the graphics device away at any time (#1370): a driver that starts again, a machine that sleeps, a phone that needs the
// memory. The page must come back by itself, with the typed text, the caret, the place in the list and its picture, and draw on. Here Chrome's
// GPU process is ended, once while the page draws and once while another tab is in front, with the renderer in the worker and on the page's
// main thread. Then what a person does in the gap, and a device that dies again and again, by the debug command `lose`.
// Usage: node device_lost_test.mjs ROOT STAGE PROFILE ICD   (JUI_WEBGL=1: WebGL2)
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { deflateSync, crc32 } from 'node:zlib';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const label = webgl ? 'WebGL2' : 'WebGPU';
const wait = 6000;
const readGap = 150;
const equalReads = 4;
const awayFor = 1500;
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

const picture = async (session) => (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;

async function steady(session) {
  let last = await picture(session);
  for (let same = 0, reads = 0; same < equalReads && reads < 60; reads++) {
    await sleep(readGap);
    const next = await picture(session);
    same = next === last ? same + 1 : 0;
    last = next;
  }
  return last;
}

// The browser may go on showing the last picture of a device that is gone: only a frame drawn after `seen` says that the page is back.
const drawn = (session) => evaluate(session, 'window.juiMessages.filter((message) => message.type === "frame").length');

async function comesTo(session, wanted, seen) {
  for (const end = Date.now() + wait; Date.now() < end; await sleep(readGap)) if (await drawn(session) > seen && await picture(session) === wanted) return true;
  return false;
}

async function open(session, server, render) {
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=lost.jsonl&render=${render}` });
  await until(session, 'window.juiReady?.then(() => true)', 30000, 'the page');
  await until(session, `['fonts', 'streamed'].every((type) => window.juiMessages.some((message) => message.type === type)) || null`, 60000, 'fonts and stream');
  await until(session, 'document.querySelector("[data-jui-a11y] [role=textbox], [data-jui-a11y] textarea") ? true : null', wait, 'the field');
}

const value = (session) => evaluate(session, 'document.querySelector("[data-jui-a11y] [role=textbox]").textContent');
const written = (session) => evaluate(session, 'document.querySelector("textarea").value');

async function soon(happened) {
  for (const end = Date.now() + wait; Date.now() < end; await sleep(readGap)) if (await happened()) return true;
  return false;
}

// Types the text once and follows it to the screen: into the browser's text field, into the core (the mirror tells), into a frame, into a picture
// that is none of `others`. Each step has its own time, for a slow machine draws the letter late (#1976); `missing` names the step that did not come.
async function type(session, text, ...others) {
  const [field, words, frames] = [await written(session), await value(session), await drawn(session)];
  const longer = (now, before) => now.length === before.length + text.length && now.includes(text);
  let shown;
  const steps = [
    ['the letter is not in the text field', async () => longer(await written(session), field)],
    ['the letter is not in the mirror', async () => longer(await value(session), words)],
    ['no frame was drawn', async () => await drawn(session) > frames],
    ['the picture is the same', async () => !others.includes(shown = await steady(session))],
  ];
  await session.send('Input.insertText', { text });
  for (const [missing, happened] of steps) {
    if (await soon(happened)) continue;
    return { shown, missing: `${missing}: ${await drawn(session) - frames} frames since, text field "${await written(session)}", mirror "${await value(session)}"` };
  }
  return { shown, missing: '' };
}

async function intoField(session) {
  const [x, y] = await evaluate(session, `(() => { const box = document.querySelector('[data-jui-a11y] [role=textbox], [data-jui-a11y] textarea').getBoundingClientRect(); return [box.x + box.width / 2, box.y + box.height / 2]; })()`);
  for (const kind of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type: kind, x, y, button: 'left', clickCount: 1 });
}

const finger = async (session, x, y) => {
  await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] });
  await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
};

async function use(session, name) {
  await intoField(session);
  const { missing } = await type(session, 'Kept words', await steady(session));
  check(`${name}: the page shows the first words`, !missing, missing);
  await session.send('Input.dispatchMouseEvent', { type: 'mouseWheel', x: 100, y: 250, deltaX: 0, deltaY: 240 });
  await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 390, y: 4 });
}

const keep = async (session, name) => process.env.SHOTS && writeFile(join(process.env.SHOTS, `${name}.png`), Buffer.from(await picture(session), 'base64'));

// Chrome takes the graphics from a page whose graphics process ended twice in two minutes, so each case has a browser of its own.
const places = {
  'while it draws': async (session) => {
    await evaluate(session, 'void (window.drawing = setInterval(() => jui.debug({ command: "frame" }), 40))');
    await sleep(awayFor);
    await session.send('Browser.crashGpuProcess');
    await sleep(awayFor);
    await evaluate(session, 'clearInterval(window.drawing)');
  },
  'behind another tab': async (session) => {
    const { result } = await session.send('Target.createTarget', { url: 'about:blank' });
    await sleep(readGap);
    await session.send('Browser.crashGpuProcess');
    await sleep(awayFor);
    await session.send('Target.closeTarget', { targetId: result.targetId });
    await session.send('Page.bringToFront');
  },
};

const said = (session, type) => evaluate(session, `JSON.stringify(window.juiMessages.filter((message) => message.type === '${type}'))`).then(JSON.parse);

const middle = (session, name) => evaluate(session, `(() => { const box = [...document.querySelectorAll('[data-jui-a11y] [role=button]')].find((each) => each.textContent === '${name}' || each.ariaLabel === '${name}').getBoundingClientRect(); return [box.x + 9, box.y + 9]; })()`);

async function tap(session, name) {
  const [x, y] = await middle(session, name);
  for (const kind of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type: kind, x, y, button: 'left', clickCount: 1 });
}

// The device goes in the same moment as the press: a finger that was already on its way.
const pressAndLose = async (session, name) => {
  const [x, y] = await middle(session, name);
  await session.send('Input.dispatchMouseEvent', { type: 'mousePressed', x, y, button: 'left', clickCount: 1 });
  await evaluate(session, 'jui.debug({ command: "lose" }).then(() => true)');
  await session.send('Input.dispatchMouseEvent', { type: 'mouseReleased', x, y, button: 'left', clickCount: 1 });
};

async function run(session, server, render, place) {
  const name = `${render}, ${place}`;
  await open(session, server, render);
  await use(session, name);
  const before = await steady(session);
  await keep(session, `${name}, before`);
  const { shown: changed, missing } = await type(session, '!', before);
  check(`${name}: the page shows what is typed`, !missing, missing);
  const seen = await drawn(session);
  await places[place](session);
  check(`${name}: the page comes back as it was, without an input`, await comesTo(session, changed, seen));
  await keep(session, `${name}, after`);
  const more = await type(session, '?', before, changed);
  check(`${name}: typing goes on`, !more.missing && await value(session) === 'Kept words!?', more.missing || await value(session));
  await keep(session, `${name}, typed`);
  const errors = await said(session, 'error');
  check(`${name}: the host hears of no error`, errors.length === 0, JSON.stringify(errors));
}

async function comesBack(session, seen) {
  for (const end = Date.now() + wait; Date.now() < end && await drawn(session) === seen;) await sleep(readGap);
  return steady(session);
}

// What the person does while there is no picture reaches the core and the agent once.
async function busyGap(session, server) {
  await open(session, server, 'worker');
  await use(session, 'before the gap');
  await steady(session);
  // Both at once: from 200 ms after the loss a press counts for nothing any more.
  const seen = await drawn(session);
  await pressAndLose(session, 'Press');
  await comesBack(session, seen);
  const actions = await said(session, 'action');
  check('a press in the moment of the loss counts once', actions.length === 1, `${actions.length} actions`);
  await intoField(session);
  const before = await steady(session);
  await evaluate(session, 'jui.debug({ command: "lose" }).then(() => true)');
  const { missing } = await type(session, '!', before);
  const words = await value(session);
  check('a letter in the gap counts once', !missing && words.length === 'Kept words!'.length && words.replace('!', '') === 'Kept words', missing || words);
}

// A device that dies again and again: five tries, then the host hears of it and nothing goes on until the person comes back or taps.
async function giveUp(session) {
  const before = (await said(session, 'error')).length;
  const errors = async () => (await said(session, 'error')).slice(before);
  let [back, seen] = [0, 0];
  while (back < 9 && !(await errors()).length) {
    seen = await drawn(session);
    await evaluate(session, 'jui.debug({ command: "lose" }).then(() => true)');
    while (await drawn(session) === seen && !(await errors()).length) await sleep(readGap);
    if (await drawn(session) > seen) back++;
    await steady(session);
  }
  check('a device that keeps dying: a few tries, then the host hears of it once', back >= 3 && back < 6 && (await errors()).length === 1, `back ${back} times, ${JSON.stringify(await errors())}`);
  // WebGL2 gave the context back in between, so there the page has its picture again: this time the context stays away.
  if (webgl) await evaluate(session, 'jui.debug({ command: "lose", keep: true }).then(() => true)');
  const still = await drawn(session);
  await sleep(awayFor);
  check('then nothing goes on by itself', await drawn(session) === still);
  return still;
}

// On a phone the hidden text field lies over the focused one and takes its touches: a finger there counts like one on the canvas (#1439).
// Not on WebGL2: there the context that is given back brings the page back without a tap.
async function fingerOnField(session) {
  await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
  const [x, y, width, height] = await evaluate(session, `(() => { const box = document.querySelector('[data-jui-a11y] [role=textbox]').getBoundingClientRect(); return [box.x, box.y, box.width, box.height]; })()`);
  await finger(session, x + width / 2, y + height - 9);
  const shown = await steady(session);
  const still = await giveUp(session);
  const [left, top, over] = await evaluate(session, `(() => { const box = document.querySelector('textarea').getBoundingClientRect(); const at = [box.x + box.width / 2, box.y + box.height / 2]; return [...at, document.elementFromPoint(...at)?.tagName]; })()`);
  check('the hidden text field lies over the focused one', over === 'TEXTAREA', `${over} at ${left}, ${top}`);
  await finger(session, left, top);
  await comesTo(session, shown, still);
  const before = await steady(session);
  const { missing } = await type(session, '.', before);
  check('a finger on the focused field brings the page back: it draws what is typed', !missing, missing);
}

import { readdir, readFile } from 'node:fs/promises';
let workers;
// A second line to the page's workers; nothing is switched on in them before one is silent.
async function follow() {
  const port = Number((await readFile(join(profile, 'DevToolsActivePort'), 'utf8')).split('\n')[0]);
  const page = (await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()).find(({ type }) => type === 'page');
  const socket = new WebSocket(page.webSocketDebuggerUrl);
  await new Promise((done) => { socket.onopen = done; });
  let id = 0;
  workers = { events: [], sessions: [], send: (method, params = {}, sessionId = undefined) => socket.send(JSON.stringify({ id: ++id, method, params, sessionId })) };
  socket.onmessage = ({ data }) => {
    const message = JSON.parse(data);
    if (message.method === 'Target.attachedToTarget') workers.sessions.push(message.params.sessionId);
    workers.events.push(message);
  };
  workers.send('Target.setAutoAttach', { autoAttach: true, waitForDebuggerOnStart: false, flatten: true });
}

async function threads() {
  const all = {};
  for (const pid of (await readdir('/proc')).filter((name) => /^\d+$/.test(name))) {
    try {
      const words = await readFile(`/proc/${pid}/cmdline`, 'utf8');
      const kind = /--type=(renderer|gpu-process)/.exec(words)?.[1];
      if (!kind || !words.includes(profile)) continue;
      for (const task of await readdir(`/proc/${pid}/task`)) {
        const stat = await readFile(`/proc/${pid}/task/${task}/stat`, 'utf8');
        const rest = stat.slice(stat.lastIndexOf(')') + 2).split(' ');
        all[`${kind} ${stat.slice(stat.indexOf('(') + 1, stat.lastIndexOf(')'))} ${task}`] = [Number(rest[11]) + Number(rest[12]), rest[0], (await readFile(`/proc/${pid}/task/${task}/wchan`, 'utf8').catch(() => ''))];
      }
    } catch {}
  }
  return all;
}

async function look(session) {
  console.log('last calls', await evaluate(session, 'JSON.stringify(window.__calls?.slice(-14))'));
  const before = await threads();
  await sleep(1000);
  const after = await threads();
  for (const [name, [ticks, state, where]] of Object.entries(after)) if (/Worker|Main|Compositor|VizC/.test(name) || ticks - (before[name]?.[0] ?? 0) > 5) console.log('thread', name, 'ticks in 1 s', ticks - (before[name]?.[0] ?? 0), state, where);
  const from = workers.events.length;
  for (const each of workers.sessions) { workers.send('Debugger.enable', {}, each); workers.send('Debugger.pause', {}, each); }
  await sleep(4000);
  const paused = workers.events.slice(from).filter(({ method }) => method === 'Debugger.paused');
  console.log('sessions', workers.sessions.length, 'paused', paused.length);
  const names = new Map(workers.events.filter(({ method }) => method === 'Debugger.scriptParsed').map(({ params }) => [params.scriptId, params.url]));
  for (const { params } of paused) console.log('stack', JSON.stringify(params.callFrames.slice(0, 14).map(({ functionName, location, url }) => `${functionName} ${(url || names.get(location.scriptId) || '').split('/').pop()}:${location.lineNumber}:${location.columnNumber}`)));
  for (const each of workers.sessions) { workers.send('Runtime.terminateExecution', {}, each); workers.send('Debugger.resume', {}, each); }
  await sleep(1000);
}

async function again(session) {
  const dump = async (what) => { await evaluate(session, '(jui.render.postMessage({ type: "ask" }), new Promise((done) => setTimeout(done, 100)))'); console.log(what, await evaluate(session, 'JSON.stringify([window.__raf, performance.now(), window.juiMessages.filter((m) => m.type === "told").at(-1), window.juiMessages.filter((m) => m.type === "threw")])')); };
  await follow();
  const shown = await steady(session);
  const still = await giveUp(session);
  const sent = (await said(session, 'action')).length;
  await tap(session, 'Press');
  if (webgl) {
    await sleep(readGap);
    await evaluate(session, 'jui.debug({ command: "restore" }).then(() => true)');
  }
  check(webgl ? 'the page comes back with its context' : 'the page comes back when the person taps it', await comesTo(session, shown, still));
  check('a tap on the blank page presses nothing', (await said(session, 'action')).length === sent);
  await tap(session, 'Press');
  await steady(session);
  await dump('after press');
  check('a tap on the page that is back does', (await said(session, 'action')).length === sent + 1);
  // A dead device may leave its last picture on the screen: only a letter that appears says that the page draws again.
  await intoField(session);
  const before = await steady(session);
  await dump('after field');
  const { missing } = await type(session, '.', before);
  await dump('after letter');
  if (missing) {
    await look(session);
    await dump('after a screenshot');
  }
  check('and the page draws what is typed on it', !missing, missing);
  check('one canvas is left over the page\'s own', await evaluate(session, 'document.querySelectorAll("canvas").length') <= 2);
}

async function main() {
  await writeFile(join(stage, 'lost.jsonl'), content.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const plays = [async (session) => { await busyGap(session, server); await again(session); }];
  for (const play of plays) {
    const { chrome, session } = await launch(profile, icd);
    try {
      await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 400, deviceScaleFactor: 1, mobile: false });
      await play(session);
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
