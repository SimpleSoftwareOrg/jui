// The canvas resizes while the render worker is still starting, as a phone's address bar hides just after load. The demo rows screen is drawn in
// the worker twice in a small window: once with the canvas grown after the worker is ready, once with it grown before. The worker canvas must take
// the new size both times, and the two pictures must be equal, pixel for pixel. For the early grow the test holds the worker's jui.wasm request
// (CDP Fetch on the page, which also pauses a dedicated worker's requests) until the page has seen the canvas grow, so the worker cannot be
// ready first however loaded the machine is (#391).
// Usage: node resize_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const window = [240, 200];
const grown = [360, 400];
const steadyReads = 5;
const readGap = 100;
const settleLimit = 15000;
const sleep = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));
const grow = `(() => { const canvas = document.getElementById('screen'); canvas.style.width = '${grown[0]}px'; canvas.style.height = '${grown[1]}px'; return true; })()`;
const growAtStart = `(() => {
  const post = Worker.prototype.postMessage;
  Worker.prototype.postMessage = function (message, ...rest) {
    post.call(this, message, ...rest);
    if (!message || message.type !== 'start' || !message.canvas) return;
    const canvas = document.getElementById('screen');
    new ResizeObserver(() => { if (canvas.clientWidth === ${grown[0]}) window.grewBeforeReady = !(window.renderReady && window.renderReady()); }).observe(canvas);
    ${grow};
  };
})()`;

function writePlan() {
  const folder = join(stage, 'resize');
  mkdirSync(folder, { recursive: true });
  writeFileSync(join(folder, 'rows.jsonl'), `${createAgent('rows').start().map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(folder, 'plan.json'), JSON.stringify({ replay: 'replay-sink', protocol: '../protocol.wasm', fonts: '../fonts/fonts.json', shader: '../quad.wgsl',
    core: '../jui.wasm', layout: '../catalogs/manifest.json', packages: '../catalogs/manifest.json' }));
}

async function steadyCanvas(session) {
  const deadline = Date.now() + settleLimit;
  let last = null;
  let same = 0;
  while (Date.now() < deadline && same < steadyReads) {
    await sleep(readGap);
    const canvas = await evaluate(session, 'window.jui.debug({ command: "canvas" }).then((reply) => reply.canvas)');
    same = last && canvas.hash === last.hash ? same + 1 : 0;
    last = canvas;
  }
  return last;
}

async function nextEvent(session, method, from) {
  const deadline = Date.now() + settleLimit;
  for (;;) {
    const found = session.events.slice(from).find((event) => event.method === method);
    if (found) return found;
    if (Date.now() > deadline) throw new Error(`timeout waiting for ${method}`);
    await sleep(10);
  }
}

async function releaseAfterGrow(session, from) {
  const paused = await nextEvent(session, 'Fetch.requestPaused', from);
  await until(session, 'window.grewBeforeReady === true ? "x" : null', settleLimit, 'the grow while the core is held');
  await session.send('Fetch.continueRequest', { requestId: paused.params.requestId });
  await session.send('Fetch.disable');
}

async function draw(session, port, early) {
  const hook = early ? (await session.send('Page.addScriptToEvaluateOnNewDocument', { source: growAtStart })).result.identifier : null;
  if (early) await session.send('Fetch.enable', { patterns: [{ urlPattern: '*jui.wasm*', requestStage: 'Request' }] });
  const from = session.events.length;
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/scenario.html?plan=resize/plan.json` });
  if (early) await releaseAfterGrow(session, from);
  await until(session, 'window.renderReady ? "x" : null', 20000, 'the page');
  if (hook) await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier: hook });
  const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
  if (opened) throw new Error(opened);
  if (!early) await evaluate(session, grow);
  await evaluate(session, 'window.runner.then((runner) => runner.messages("rows.jsonl"))');
  return { before: await evaluate(session, 'window.grewBeforeReady === true'), canvas: await steadyCanvas(session), errors: await evaluate(session, 'window.runner.then((runner) => runner.errors())') };
}

async function main() {
  writePlan();
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  const check = (name, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} resize: ${name}${ok ? '' : ` ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: window[0], height: window[1], deviceScaleFactor: 1, mobile: false });
    const port = server.address().port;
    const late = await draw(session, port, false);
    const early = await draw(session, port, true);
    const sized = ({ canvas }) => canvas && canvas.width === grown[0] && canvas.height === grown[1];
    check('the canvas grew while the render worker was starting', early.before === true);
    check(`the worker canvas is ${grown.join('x')} after a resize once ready`, sized(late), JSON.stringify(late.canvas));
    check(`the worker canvas is ${grown.join('x')} after a resize while starting`, sized(early), JSON.stringify(early.canvas));
    check('both pictures are equal', late.canvas && early.canvas && late.canvas.hash === early.canvas.hash, `${late.canvas?.hash} ${early.canvas?.hash}`);
    check('the driver reports no error', late.errors.length === 0 && early.errors.length === 0, JSON.stringify([...late.errors, ...early.errors]));
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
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
