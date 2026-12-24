import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';
import { copyFile, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { kind } from '../js/records_layout.js';

// fling_test.mjs ROOT STAGE PROFILE ICD: the real core in the plain driver page (index.html, demo.js) as an iPhone (390x844, touch,
// iOS user agent, so the iOS scroll profile), with the render worker started a second after the document (a busy wait before the
// page's scripts, as a phone that loads the page over the network), and no runner clock: the page and the worker keep their own clocks.
// 1. the frame record's time is on the document's time base (wall - time = the document's timeOrigin, within 2 ms);
// 2. a fling of a long list of TextFields, by finger, glides from the release: the third frame drawn after the release that differs from the
//    frame before it (the last frame of the drag may still be in flight) comes at most 2 s after the release. Without #638's fix that frame comes after the render worker's start-up delay (the
//    page makes it 4 s) while frames are drawn and unchanged. The judge waits for that frame, up to 8 s, not for a fixed 500 ms. A renderer
//    starved by a busy machine, one that drew fewer than 3 unchanged frames before the glide showed, is not judged: the fling is repeated
//    once, forward, and a second starved fling is a printed skip, not a failure. Frames drawn and unchanged for more than 2 s fail.
//    FLING_THROTTLE=N slows the page's CPU by N (Emulation.setCPUThrottlingRate) to rehearse a starved machine. Exit 0: both hold.
// 3. no frame of the drags, the glides and the fading scrollbar has the picture of the frame before (#1090): site/meter.js counts the
//    draws and compares what they were given, in the page and in the worker, without the driver. New texels make a frame another one.
//    Each such frame is told with what led to it. One frame of each fling is excused until #1631 is cured, and counted: the one that takes in
//    the lift, the fling's last pointer record. The glide starts only in the frame after it.
// Every row is a TextField: a fling that starts on one scrolls like any other (#677).
const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const rowCount = 300;
const iphone = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.6 Mobile/15E148 Safari/604.1';
const lateWorkerMs = 4000;
const starveMs = 8000;
const throttle = Number(process.env.FLING_THROTTLE || 0);
const glideStartMs = 2000;
const drawnLeast = 3;
const movesLeast = 3;
const flings = 3;
const restMs = 30000;
const results = [];
const drawn = [];
const flung = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const flingScript = (up) => `import('./js/main.js').then(async ({ pointerPhase }) => {
  const touch = 256;
  const box = document.getElementById('screen').getBoundingClientRect();
  const unit = (css) => Math.round(css * devicePixelRatio * 64);
  const start = Math.round(performance.now() * 1000);
  const send = (phase, y, buttons, at) => window.jui.inject((batch) => batch.pointer(start + at, phase, 1, unit(195 - box.left), unit(y - box.top), 0, 0, buttons | touch, 0));
  const wait = () => new Promise((resolve) => setTimeout(resolve, 16));
  let y = ${up ? 700 : 250};
  send(pointerPhase.down, y, 1, 0);
  for (let step = 1; step <= 8; step++) { await wait(); y += ${up ? -45 : 45}; send(pointerPhase.move, y, 1, step * 16000); }
  await wait();
  send(pointerPhase.up, y, 0, 136000);
  const now = performance.now();
  return { began: performance.timeOrigin + start / 1000, release: performance.timeOrigin + now, delay: now - (start + 136000) / 1000 };
})`;

function listContent(surfaceId = 'fling') {
  const rows = Array.from({ length: rowCount }, (unused, index) => ({ name: `Row ${index + 1}` }));
  return [
    { version: '1.0', createSurface: { surfaceId, catalogId } },
    { version: '1.0', updateDataModel: { surfaceId, value: { rows } } },
    { version: '1.0', updateComponents: { surfaceId, components: [
      { id: 'root', component: 'List', children: { path: '/rows', componentId: 'row' } },
      { id: 'row', component: 'TextField', label: 'Name', value: { '@path': 'name' } },
    ] } },
  ];
}

function judge(frames, release) {
  const before = frames.filter((frame) => frame.wall <= release).at(-1);
  let previous = before?.digest;
  let idle = 0;
  let moves = 0;
  for (const frame of frames.filter((later) => later.wall > release)) {
    if (frame.digest === previous) idle++;
    else if (++moves === movesLeast) return { idle, stall: Math.round(frame.wall - release) };
    previous = frame.digest;
  }
  return { idle, stall: null };
}

async function fling(session, up) {
  const { began, release, delay } = await evaluate(session, flingScript(up));
  flung.push(began);
  const deadline = Date.now() + starveMs;
  let frames;
  let verdict;
  do {
    await sleep(250);
    ({ frames } = await evaluate(session, 'jui.debug({ command: "trace" })'));
    drawn.push(...frames.filter((frame) => frame.wall > (drawn.at(-1)?.wall ?? 0)));
    verdict = judge(frames, release);
  } while (verdict.stall === null && Date.now() < deadline);
  return { ...verdict, delay: Math.round(delay) };
}

const metered = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><link rel="icon" href="data:,">
<style>html,body{margin:0;height:100%}canvas{display:block;width:100%;height:100%;touch-action:none}#meter{position:fixed;left:-9999px}</style>
<canvas id="screen" tabindex="0"></canvas><pre id="meter"></pre>
<script type="module">import { startMeter } from './meter.js'; window.metered = startMeter(document.getElementById('meter')); await import('./demo.js');</script>`;

const drawnAt = (time) => drawn.findIndex((frame) => frame.wall >= time);

// The frame of the lift: the last one with a pointer record before the next fling begins (#1631).
function lifts({ time }) {
  const fling = flung.findLastIndex((began) => began <= time);
  const until = flung[fling + 1] ?? Infinity;
  const last = drawn.findLastIndex((frame) => frame.wall >= flung[fling] && frame.wall < until && frame.records.includes(kind.pointer));
  return fling >= 0 && last === drawnAt(time);
}

// What led to a frame that is equal to the one before it: the time since that one, on the wall and on the core's clock, whether the
// core's frame digest is the same (then only the scroll bars, the tokens or a forced frame are left), and the records it was given.
function tell(same) {
  const at = drawnAt(same.time);
  const [before, frame] = [drawn[at - 1], drawn[at]];
  if (!before) return `equal frame ${Math.round(same.since)} ms after the one before it, not in the trace`;
  const names = frame.records.map((number) => Object.keys(kind).find((name) => kind[name] === number) ?? number);
  return `equal frame ${Math.round(same.since)} ms after the one before it (${(frame.time - before.time) / 1000} ms on the core's clock), frame digest ${
    frame.digest === before.digest ? 'the same' : 'another'}, records ${names.join(' ') || 'none'}, frame ${at + 1} of ${drawn.length}`;
}

async function readMeter(session) {
  const text = await evaluate(session, 'document.getElementById("meter").textContent');
  const [drawn, equal, asked] = ['frames drawn', 'equal to the last', 'frames asked for'].map((name) => text.split('\n').find((line) => line.startsWith(name))?.trim().split(/\s+/).slice(-2).map(Number) ?? [0, 0]);
  return { still: asked[0] === 0 && drawn[1] > 0, drawn: drawn[1], equal: equal[1] };
}

async function meterAtRest(session) {
  const deadline = Date.now() + restMs;
  let quiet = 0;
  let last;
  while (quiet < 2 && Date.now() < deadline) {
    await sleep(1000);
    last = await readMeter(session);
    quiet = last.still ? quiet + 1 : 0;
  }
  return { ...last, rests: quiet === 2 };
}

async function main() {
  setTimeout(() => { console.error(`timed out; ${results.join(' | ')}`); process.exit(2); }, 150000).unref();
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await writeFile(join(stage, 'fling.jsonl'), listContent().map((message) => `${JSON.stringify(message)}\n`).join(''));
    await writeFile(join(stage, 'metered.html'), metered);
    for (const name of ['meter.js', 'watch.js']) await copyFile(join(root, 'site', name), join(stage, name));
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    if (throttle) await session.send('Emulation.setCPUThrottlingRate', { rate: throttle });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Emulation.setUserAgentOverride', { userAgent: iphone, platform: 'iPhone' });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: `{ const until = performance.now() + ${lateWorkerMs}; while (performance.now() < until) {} }` });
    const origin = `http://127.0.0.1:${server.address().port}`;
    await session.send('Page.navigate', { url: `${origin}/plain/metered.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=fling.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, 'window.juiMessages.some(m => m.type === "fonts") && window.juiMessages.some(m => m.type === "streamed") || null', 60000, 'fonts and stream');
    check('the page renders in the render worker', await evaluate(session, 'window.jui.inWorker') === true);
    await evaluate(session, 'jui.debug({ command: "trace" }).then(() => jui.debug({ command: "frame" })).then(() => true)');
    await sleep(1000);
    const clock = await evaluate(session, 'jui.debug({ command: "trace" }).then((reply) => ({ ...reply.clock, origin: performance.timeOrigin }))');
    const off = clock.wall - clock.time / 1000 - clock.origin;
    check('the frame record\'s time is on the document\'s time base', Math.abs(off) <= 2, `wall - time - timeOrigin = ${off.toFixed(1)} ms`);
    const before = await meterAtRest(session);
    for (let round = 0; round < flings; round++) {
      const label = `fling ${round + 1}`;
      let seen = await fling(session, round % 2 === 0);
      const judged = (found) => found.idle >= drawnLeast || (found.stall !== null && found.stall <= glideStartMs);
      if (!judged(seen)) {
        results.push(`note ${label}: a starved renderer (${seen.idle} unchanged frames, glide ${seen.stall ?? 'not'} started); flung once more, forward`);
        seen = await fling(session, true);
      }
      if (!judged(seen)) {
        results.push(`skip ${label}: ${seen.idle} unchanged frames, glide ${seen.stall ?? 'not'} started, twice: a starved renderer, nothing to judge`);
        continue;
      }
      check(`${label}: the list glides from the release (up sent ${seen.delay} ms after its stamp; ${seen.idle} unchanged frames, the third moved one ${seen.stall} ms after the release)`,
        seen.stall !== null && seen.stall <= glideStartMs, JSON.stringify(seen));
    }
    const after = await meterAtRest(session);
    check('the page rests before the flings and after them', before.rests && after.rests, JSON.stringify([before, after]));
    const [count, equal] = [after.drawn - before.drawn, after.equal - before.equal];
    const late = await evaluate(session, 'jui.debug({ command: "trace" })');
    drawn.push(...late.frames);
    const same = (await evaluate(session, 'metered().then((threads) => threads.flatMap((thread) => thread.same ?? []))')).slice(before.equal);
    const excused = same.filter(lifts).length;
    results.push(...same.map((each) => `note ${tell(each)} (${lifts(each) ? 'the lift, excused, #1631' : '#1090'})`));
    check(`${count} frames drawn from the first touch to rest, ${equal} of them equal to the frame before, ${excused} of these excused as the frame of a lift (#1631)`,
      count > flings && equal === excused);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter(m => m.type === "error" || m.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  console.log(`${version}\n${results.join('\n')}`);
  const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
  if (lines.length) console.log(lines.slice(0, 5).join('\n'));
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
