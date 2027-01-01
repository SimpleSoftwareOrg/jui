// The clock of the test (installClock, browser.mjs) on a page of its own, without JUI: what the browser does beside the page holds the time, a frame
// comes at the time it is given and before or after the timers, an event has the time it is given, the accessibility mirror goes on where the time
// stands, a picture is undrawn until something is drawn, and a page and its worker read the same clock also past the one that was put in its place. Nothing here waits: what must not happen is looked
// for after so many questions to the worker and back, and the same number is enough where nothing holds the time.
// Usage: node clock_test.mjs PROFILE ICD
import assert from 'node:assert/strict';
import { createServer } from 'node:http';
import { evaluate, hangGuard, installClock, launch, outerWait, until } from './browser.mjs';
import { realFrame } from './stepped.mjs';

const [profile, icd] = process.argv.slice(2);
const turns = 50;
const beside = {
  self: ['fetch', 'createImageBitmap'],
  'Response.prototype': ['arrayBuffer', 'blob', 'json', 'text'],
  WebAssembly: ['compile', 'instantiate', 'compileStreaming', 'instantiateStreaming'],
  'ReadableStreamDefaultReader.prototype': ['read'],
  'SubtleCrypto.prototype': ['digest'],
  'OffscreenCanvas.prototype': ['convertToBlob'],
  'GPUBuffer.prototype': ['mapAsync'],
};
const works = Object.entries(beside).flatMap(([owner, names]) => names.map((name) => [owner, name]));
// In place of the browser's own: a work that is under way until the test says otherwise. And a way of messages that the clock does not count.
const held = `{
  const { port1, port2 } = new MessageChannel();
  const post = port2.postMessage;
  const { set } = Object.getOwnPropertyDescriptor(MessagePort.prototype, 'onmessage');
  const echo = new BroadcastChannel('echo');
  self.turn = () => new Promise((next) => { echo.onmessage = () => { set.call(port1, next); post.call(port2, 0); }; echo.postMessage(0); });
}
${works.map(([owner, name]) => `${owner}[${JSON.stringify(name)}] = () => new Promise((done, fail) => { self.ends = done; self.fails = fail; });`).join('\n')}
${['copyExternalImageToTexture', 'submit'].map((name) => `GPUQueue.prototype.${name} = () => {};`).join('\n')}
self.asked = (name) => (self.order ??= []).push(name);`;

const ordered = `self.timers = self; self.clock = performance;
self.both = (wait) => { self.order = []; timers.setTimeout(() => self.order.push('timer'), wait); requestAnimationFrame((stamp) => self.order.push('frame', stamp, clock.now())); };`;
const files = {
  '/': ['text/html', `<!doctype html><script type="module">import { mirrors } from './js/a11y.js'; self.mirrors = mirrors; self.ready = true;
    self.worker = new Worker(new URL('/worker.js', location.href), { type: 'module' });
    self.ask = (text) => new Promise((done) => { self.worker.onmessage = ({ data }) => done(data); self.worker.postMessage(text); });</script>`],
  '/js/a11y.js': ['text/javascript', `export function mirrors(left) { timers.setTimeout(() => { self.asked('mirror'); if (left > 1) mirrors(left - 1); }, 100); }`],
  '/worker.js': ['text/javascript', `${ordered}\nconst echo = new BroadcastChannel('echo');\necho.onmessage = () => echo.postMessage(0);\nself.onmessage = ({ data }) => self.postMessage((0, eval)(data) ?? null);`],
};

let asked;
const late = new Promise((resolve) => { asked = resolve; });
const server = createServer((request, response) => {
  if (request.url === '/held') { asked(response); return; }
  const [type, body] = files[request.url.split('?')[0]] ?? ['text/plain', ''];
  response.writeHead(files[request.url.split('?')[0]] ? 200 : 404, { 'content-type': type }).end(body);
});
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
const { chrome, session } = await launch(profile, icd);
await session.send('Page.addScriptToEvaluateOnNewDocument', { source: `${held}\n${ordered}` });
let clock;
async function opens(options) {
  await clock?.uninstall();
  clock = await installClock(session, { ownFrames: true, ...options });
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/?${JSON.stringify(options)}` });
  await until(session, 'self.ready ?? null', 'the page');
  await worker('0');
}
const page = (expression) => evaluate(session, expression);
const worker = (expression) => page(`self.ask(${JSON.stringify(expression)})`);
const release = hangGuard(outerWait, () => { console.error(`FAIL clock: hung: unanswered: ${session.unanswered()}`); process.exit(1); });
await opens({ whole: true });
await clock.idle();

// Whether the page has come to rest within so many questions while `begin` is under way, and that it does when that ends.
const restsDuring = (begin, ends = 'self.ends?.()') => page(`(async () => {
  let calm = false;
  ${begin};
  const rest = self.__juiClock.idle().then(() => { calm = true; });
  for (let turns = 0; turns < ${turns} && !calm; turns++) await self.turn();
  const early = calm;
  ${ends};
  await rest;
  return early;
})()`);

async function holdsTheTime() {
  assert.equal(await restsDuring(''), true, 'a page that does nothing rests within the turns that are counted');
  for (const [owner, name] of works) assert.equal(await restsDuring(`${owner}[${JSON.stringify(name)}]()`), false, `${owner}.${name} is under way, and the page is said to rest`);
  assert.equal(await restsDuring('createImageBitmap().catch(() => {})', 'self.fails()'), false, 'a work that fails is under way until then, and after it the page rests');
  await worker(`fetch('http://127.0.0.1:${server.address().port}/held'); 0`);
  assert.equal(await page(`(async () => {
    let calm = false;
    self.rest = self.__juiClock.idle().then(() => { calm = true; });
    for (let turns = 0; turns < ${turns} && !calm; turns++) await self.turn();
    return calm;
  })()`), false, 'a file of the worker is under way, and the page is said to rest');
  (await late).end();
  await page('self.rest');
  console.log(`ok   clock: the page does not rest while the browser works for it (${works.length} ways)`);
}

async function framesAt() {
  const start = await clock.advance(5);
  const drawn = async (...given) => { await page('self.both(1000)'); await clock.frame(...given); return page('self.order'); };
  assert.deepEqual(await drawn(start), ['frame', start, start], 'a frame at the time that it is');
  assert.deepEqual(await drawn(start + 7), ['frame', start + 7, start + 7], 'a frame at a later time');
  assert.deepEqual(await drawn(start), ['frame', start + 7, start + 7], 'a frame at a time that is over comes now');
  const beat = start + 7 + 1000 / 60;
  assert.deepEqual(await drawn(), ['frame', beat, beat], 'the next frame of the screen counts from there');
  await clock.advance(2000);
  const wanted = { '': [['timer', 'frame'], ['timer', 'frame']], worker: [['timer', 'frame'], ['frame', 'timer']], all: [['frame', 'timer'], ['frame', 'timer']] };
  for (const [before, orders] of Object.entries(wanted)) {
    await page('self.both(10)');
    await worker('self.both(10)');
    await clock.frame(await clock.now() + 20, before);
    const names = [await page('self.order'), await worker('self.order')].map((order) => order.filter((each) => typeof each === 'string'));
    assert.deepEqual(names, orders, `a frame before the timers of '${before}': the page's order, the worker's order`);
  }
  console.log('ok   clock: a frame comes at the time it is given, before or after the timers');
}

async function stampsEvents() {
  await page(`self.seen = []; self.addEventListener('pointermove', (event) => self.seen.push(event.timeStamp, clock.now(), ...event.getCoalescedEvents().map(({ timeStamp }) => timeStamp))); true`);
  const now = await clock.now();
  const sends = async (x) => {
    await page('self.seen = []; true');
    await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y: 20, button: 'none' });
    await realFrame(session);
    return [...new Set(await page('self.seen.map(Math.floor)'))];
  };
  await clock.stamps(now + 30);
  assert.deepEqual(await sends(20), [Math.floor(now + 30)], 'an event has the time it is given');
  assert.equal(await clock.now(), now, 'and the page\'s time stands');
  await clock.stamps(null);
  assert.deepEqual(await sends(40), [Math.floor(now)], 'then events come at the time that it is');
  console.log('ok   clock: an event of a burst has its own time');
}

async function mirrorGoesOn() {
  const now = await clock.now();
  await page(`self.order = []; self.mirrors(3); timers.setTimeout(() => self.order.push('other'), 50); true`);
  await clock.mirror();
  assert.deepEqual(await page('self.order'), ['mirror', 'mirror', 'mirror'], 'all that the mirror waits with is done, and no other timer');
  assert.equal(await clock.now(), now, 'at the same time');
  await page(`self.order = []; void self.ask('0').then(() => self.mirrors(1)); self.__juiClock.mirror().then(() => true)`);
  assert.deepEqual(await page('self.order'), ['mirror'], 'also what the mirror only begins to wait for with the answer of a worker');
  console.log('ok   clock: the accessibility mirror goes on where the time stands');
}

async function picturesUndrawn() {
  const undrawn = async () => (await clock.idle()).undrawn;
  const graphics = `self.graphics ??= new OffscreenCanvas(1, 1).getContext('webgl2')`;
  const picture = "(() => { const sheet = new OffscreenCanvas(1, 1); sheet.getContext('2d'); return sheet.transferToImageBitmap(); })()";
  const ways = [
    [page, 'GPUQueue.prototype.copyExternalImageToTexture()', 'GPUQueue.prototype.submit()'],
    ...[page, worker].map((where) => [where, `(${graphics}).texSubImage2D(graphics.TEXTURE_2D, 0, 0, 0, 1, 1, graphics.RGBA, graphics.UNSIGNED_BYTE, ${picture})`,
      `(${graphics}).drawArraysInstanced(graphics.TRIANGLES, 0, 3, 1)`]),
  ];
  for (const [where, comes, draws] of ways) {
    await where(`(${comes}, true)`);
    await where(`(${comes}, true)`);
    assert.equal(await undrawn(), 2, `two pictures wait after ${comes}`);
    await where(`(${draws}, true)`);
    assert.equal(await undrawn(), 0, `and none after ${draws}`);
  }
  await worker(`(${graphics}).texSubImage2D(graphics.TEXTURE_2D, 0, 0, 0, 1, 1, graphics.RGBA, graphics.UNSIGNED_BYTE, new Uint8Array(4))`);
  assert.equal(await undrawn(), 0, 'signs are no picture');
  console.log('ok   clock: a picture is undrawn until something is drawn');
}

async function oneClock() {
  const read = 'Performance.prototype.now.call(clock)';
  for (const ms of [40, 10]) {
    const now = await clock.advance(ms);
    assert.deepEqual([await page(read), await worker(read)], [now, now], 'the page and its worker read one clock past the one put in its place');
  }
  console.log('ok   clock: a page and its worker read one clock');
}

// What is asked of the clock holds the time, and no more.
async function asItIsAsked() {
  await opens({});
  assert.equal(await restsDuring('createImageBitmap()'), true, 'without `whole` what the browser does holds nothing');
  await opens({ whole: true, lateFiles: true });
  assert.equal(await restsDuring('fetch()'), true, 'a file that a server holds back holds nothing with `lateFiles`');
  assert.equal(await restsDuring('createImageBitmap()'), false, 'and a picture still does');
  console.log('ok   clock: the time is held by what is asked for, and no more');
}

let code = 0;
try {
  for (const part of [holdsTheTime, framesAt, stampsEvents, mirrorGoesOn, picturesUndrawn, oneClock, asItIsAsked]) await part();
} catch (error) {
  console.error(`FAIL clock: ${error.stack}`);
  code = 1;
}
release();
chrome.kill('SIGKILL');
session.close();
server.close();
process.exit(code);
