import { consoleLines, evaluate, installClock, launch, serve, until } from './browser.mjs';
import { copyFile, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { kind } from '../js/records_layout.js';
import { during, frameMs, open } from './stepped.mjs';

// fling_test.mjs ROOT STAGE PROFILE ICD: the real core in the plain driver page (index.html, demo.js) as an iPhone (390x844, touch,
// iOS user agent, so the iOS scroll profile), with the page's scripts and so the render worker started four seconds after the document (as a
// phone that loads the page over the network). The clock and the frames are the test's (stepped.mjs), and each worker counts from its own
// start, as a browser has it.
// 1. the frame record's time is on the document's time base: wall - time is the document's origin, to the millisecond the wall is told in;
// 2. a fling of a long list of TextFields, by finger, glides from the release: the third frame drawn after the release that differs from the
//    frame before it is among the first `glideFrames`: three frames, three moves. When the core's clock is not the finger's, as before #638, a
//    frame is drawn first that shows nothing new.
// 3. no frame of the drags, the glides and the fading scrollbar has the picture of the frame before (#1090): site/meter.js counts the
//    draws and compares what they were given, in the page and in the worker, without the driver. New texels make a frame another one.
//    Each such frame is told with what led to it.
// Every row is a TextField: a fling that starts on one scrolls like any other (#677).
const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const rowCount = 300;
const iphone = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.6 Mobile/15E148 Safari/604.1';
const origin = 1766000000000;
const startedAt = 4000;
const glideFrames = 3;
const movesLeast = 3;
const mostFrames = 480;
const flings = 3;
const restSeconds = 30;
const results = [];
const drawn = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const inject = (session, phase, y, buttons, at) => evaluate(session, `import('./js/main.js').then(({ pointerPhase }) => {
  const touch = 256;
  const box = document.getElementById('screen').getBoundingClientRect();
  const unit = (css) => Math.round(css * devicePixelRatio * 64);
  window.jui.inject((batch) => batch.pointer(${Math.round(at * 1000)}, pointerPhase.${phase}, 1, unit(195 - box.left), unit(${y} - box.top), 0, 0, ${buttons} | touch, 0));
  return true;
})`);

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

// The frames after the release until the third that moved, and how many of them were as the one before.
function judge(frames, release) {
  const at = frames.findIndex((frame) => frame.wall > release);
  let previous = frames[at - 1]?.digest;
  let idle = 0;
  let moves = 0;
  for (const [index, frame] of at < 0 ? [] : frames.slice(at).entries()) {
    if (frame.digest === previous) idle++;
    else if (++moves === movesLeast) return { idle, glide: index + 1 };
    previous = frame.digest;
  }
  return { idle, glide: null };
}

async function trace(session) {
  const { frames } = await evaluate(session, 'jui.debug({ command: "trace" })');
  drawn.push(...frames.filter((frame) => frame.wall > (drawn.at(-1)?.wall ?? 0)));
}

async function fling(session, clock, up) {
  let y = up ? 700 : 250;
  await inject(session, 'down', y, 1, await clock.now());
  for (let moves = 1; moves <= 8; moves++) {
    await clock.frame();
    y += up ? -45 : 45;
    await inject(session, 'move', y, 1, await clock.now());
  }
  await clock.frame();
  const release = await clock.now();
  await inject(session, 'up', y, 0, release);
  let frames = 0;
  let state;
  do { state = await clock.frame(); } while (state.pendingRaf && ++frames < mostFrames);
  await trace(session);
  return judge(drawn, origin + release);
}

const metered = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width"><link rel="icon" href="data:,">
<style>html,body{margin:0;height:100%}canvas{display:block;width:100%;height:100%;touch-action:none}#meter{position:fixed;left:-9999px}</style>
<canvas id="screen" tabindex="0"></canvas><pre id="meter"></pre>
<script type="module">import { startMeter } from './meter.js'; const meter = document.getElementById('meter'); window.written = 0; new MutationObserver(() => { window.written++; }).observe(meter, { childList: true }); window.metered = startMeter(meter); await import('./demo.js');</script>`;

// What led to a frame that is equal to the one before it: the time since that one, on the wall and on the core's clock, whether the
// core's frame digest is the same (then only the scroll bars, the tokens or a forced frame are left), and the records it was given.
function tell(same) {
  const at = drawn.findIndex((frame) => frame.wall >= same.time);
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

// The meter writes once a second, on the test's clock: a second is the frames that are asked for and then the rest of it.
async function meterSecond(session, clock) {
  const written = await evaluate(session, 'window.written');
  const end = await clock.now() + 1000;
  while (await clock.now() < end - frameMs && (await clock.idle()).pendingRaf) await clock.frame();
  await clock.advanceTo(end);
  await until(session, `window.written > ${written} || null`, 'the meter');
  return readMeter(session);
}

async function meterAtRest(session, clock) {
  let quiet = 0;
  let last;
  for (let second = 0; quiet < 2 && second < restSeconds; second++) {
    last = await meterSecond(session, clock);
    quiet = last.still ? quiet + 1 : 0;
  }
  return { ...last, rests: quiet === 2 };
}

async function main() {
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await writeFile(join(stage, 'fling.jsonl'), listContent().map((message) => `${JSON.stringify(message)}\n`).join(''));
    await writeFile(join(stage, 'metered.html'), metered);
    for (const name of ['meter.js', 'watch.js']) await copyFile(join(root, 'site', name), join(stage, name));
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Emulation.setUserAgentOverride', { userAgent: iphone, platform: 'iPhone' });
    const clock = await installClock(session, { ownFrames: true, origin, startedAt, workerOrigins: true });
    await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/metered.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=fling.jsonl`);
    check('the page renders in the render worker', await evaluate(session, 'window.jui.inWorker') === true);
    await trace(session);
    await during(clock, evaluate(session, 'jui.debug({ command: "frame" }).then(() => true)'));
    const before = await meterAtRest(session, clock);
    const { time, wall } = await evaluate(session, 'jui.debug({ command: "trace" }).then((reply) => reply.clock)');
    check('the frame record\'s time is on the document\'s time base', Math.abs(wall - time / 1000 - origin) <= 1, `wall - time - origin = ${wall - time / 1000 - origin} ms`);
    for (let round = 0; round < flings; round++) {
      const seen = await fling(session, clock, round % 2 === 0);
      check(`fling ${round + 1}: the list glides from the release (frame ${seen.glide} after it is the third that moved, ${seen.idle} unchanged)`,
        seen.glide !== null && seen.glide <= glideFrames, JSON.stringify(seen));
    }
    const after = await meterAtRest(session, clock);
    check('the page rests before the flings and after them', before.rests && after.rests, JSON.stringify([before, after]));
    const [count, equal] = [after.drawn - before.drawn, after.equal - before.equal];
    await trace(session);
    const told = (await evaluate(session, 'metered().then((threads) => threads.flatMap((thread) => thread.same ?? []))')).slice(-equal).map(tell);
    if (equal > 0) results.push(...told.map((line) => `note ${line} (#1090)`));
    check(`${count} frames drawn from the first touch to rest, ${equal} of them equal to the frame before`, count > flings && equal === 0);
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
