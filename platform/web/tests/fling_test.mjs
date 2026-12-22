import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';

// fling_test.mjs ROOT STAGE PROFILE ICD: the real core in the plain driver page (index.html, demo.js) as an iPhone (390x844, touch,
// iOS user agent, so the iOS scroll profile), with the render worker started a second after the document (a busy wait before the
// page's scripts, as a phone that loads the page over the network), and no runner clock: the page and the worker keep their own clocks.
// 1. the frame record's time is on the document's time base (wall - time = the document's timeOrigin, within 2 ms);
// 2. a fling of a long list of borderless Button rows glides from the release: of the frames drawn in the 500 ms after the release was sent,
//    at least 3 are drawn and at most 2 look the same as the frame before. A fling that draws fewer than 3 (a renderer starved by a busy
//    machine: the glide is live but frames come 300 ms and more apart) is flung once more, forward, and judged on that fling alone; the
//    test fails if that one is starved too. Exit 0: both hold for every fling.
// The list has no TextField: a touch press on a TextField starts a text selection drag, so a fling that starts on one never scrolls.
const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const rowCount = 300;
const iphone = 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.6 Mobile/15E148 Safari/604.1';
const lateWorkerMs = 1000;
const windowMs = 500;
const staleMost = 2;
const drawnLeast = 3;
const flings = 3;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const flingScript = (up) => `import('./js/main.js').then(async ({ pointerPhase }) => {
  const box = document.getElementById('screen').getBoundingClientRect();
  const unit = (css) => Math.round(css * devicePixelRatio * 64);
  const start = Math.round(performance.now() * 1000);
  const send = (phase, y, buttons, at) => window.jui.inject((batch) => batch.pointer(start + at, phase, 1, unit(195 - box.left), unit(y - box.top), 0, 0, buttons, 0));
  const wait = () => new Promise((resolve) => setTimeout(resolve, 16));
  let y = ${up ? 700 : 250};
  send(pointerPhase.down, y, 1, 0);
  for (let step = 1; step <= 8; step++) { await wait(); y += ${up ? -45 : 45}; send(pointerPhase.move, y, 1, step * 16000); }
  await wait();
  send(pointerPhase.up, y, 0, 136000);
  const now = performance.now();
  return { release: performance.timeOrigin + now, delay: now - (start + 136000) / 1000 };
})`;

function listContent(surfaceId = 'fling') {
  const rows = Array.from({ length: rowCount }, (unused, index) => ({ name: `Row ${index + 1}` }));
  return [
    { version: '1.0', createSurface: { surfaceId, catalogId } },
    { version: '1.0', updateDataModel: { surfaceId, value: { rows } } },
    { version: '1.0', updateComponents: { surfaceId, components: [
      { id: 'root', component: 'List', children: { path: '/rows', componentId: 'row' } },
      { id: 'row', component: 'Button', variant: 'borderless', child: 'row_label', action: { event: { name: 'row' } } },
      { id: 'row_label', component: 'Text', text: { '@path': 'name' } },
    ] } },
  ];
}

function judge(frames, release) {
  const before = frames.filter((frame) => frame.wall <= release).at(-1);
  const after = frames.filter((frame) => frame.wall > release && frame.wall <= release + windowMs);
  let previous = before?.digest;
  let stale = 0;
  for (const frame of after) {
    if (frame.digest === previous) stale++;
    previous = frame.digest;
  }
  return { drawn: after.length, stale, moved: after.length - stale };
}

async function fling(session, up) {
  const { release, delay } = await evaluate(session, flingScript(up));
  await sleep(1500);
  const { frames } = await evaluate(session, 'jui.debug({ command: "trace" })');
  return { ...judge(frames, release), delay: Math.round(delay) };
}

async function main() {
  setTimeout(() => { console.error(`timed out; ${results.join(' | ')}`); process.exit(2); }, 150000).unref();
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await writeFile(join(stage, 'fling.jsonl'), listContent().map((message) => `${JSON.stringify(message)}\n`).join(''));
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Emulation.setUserAgentOverride', { userAgent: iphone, platform: 'iPhone' });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: `{ const until = performance.now() + ${lateWorkerMs}; while (performance.now() < until) {} }` });
    const origin = `http://127.0.0.1:${server.address().port}`;
    await session.send('Page.navigate', { url: `${origin}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=fling.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, 'window.juiMessages.some(m => m.type === "fonts") && window.juiMessages.some(m => m.type === "streamed") || null', 60000, 'fonts and stream');
    check('the page renders in the render worker', await evaluate(session, 'window.jui.inWorker') === true);
    await evaluate(session, 'jui.debug({ command: "trace" }).then(() => jui.debug({ command: "frame" })).then(() => true)');
    await sleep(1000);
    const clock = await evaluate(session, 'jui.debug({ command: "trace" }).then((reply) => ({ ...reply.clock, origin: performance.timeOrigin }))');
    const off = clock.wall - clock.time / 1000 - clock.origin;
    check('the frame record\'s time is on the document\'s time base', Math.abs(off) <= 2, `wall - time - timeOrigin = ${off.toFixed(1)} ms`);
    for (let round = 0; round < flings; round++) {
      const label = `fling ${round + 1}`;
      let seen = await fling(session, round % 2 === 0);
      if (seen.drawn < drawnLeast) {
        results.push(`note ${label}: ${seen.drawn} frames drawn in ${windowMs} ms, a starved renderer; flung once more, forward`);
        seen = await fling(session, true);
      }
      check(`${label}: enough frames drawn to judge (up sent ${seen.delay} ms after its stamp; ${seen.drawn} frames in ${windowMs} ms)`,
        seen.drawn >= drawnLeast, `too few frames drawn to judge, twice: ${seen.drawn} in ${windowMs} ms`);
      check(`${label}: the list glides from the release (up sent ${seen.delay} ms after its stamp; ${seen.drawn} frames in ${windowMs} ms, ${seen.stale} unchanged, ${seen.moved} moved)`,
        seen.stale <= staleMost, JSON.stringify(seen));
    }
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
