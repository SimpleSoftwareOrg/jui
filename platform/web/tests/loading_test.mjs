// The demo page while the real core loads (#668), on the path the browser gives it: WebGPU in a worker, or with JUI_WEBGL=1 WebGL2 on the
// main thread. First the core's jui.wasm request is held (CDP Fetch, which also pauses a dedicated worker's requests), so no frame can
// draw: the canvas must show the page's background (#f5f5f5), never black, while the driver waits. Then a fresh load of the till
// screen is timed from navigation to the first frame with content (the render side's first accessibility update) and printed per path.
// Usage: node loading_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const background = 'f5f5f5';
const settleMilliseconds = 500;
const waitMilliseconds = 30000;
const pngSignature = 8;
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} loading: ${name}${ok ? '' : ` ${detail}`}`);
  failures += ok ? 0 : 1;
}

function centrePixel(png) {
  const parts = [];
  for (let at = pngSignature; at < png.length;) {
    const length = png.readUInt32BE(at);
    if (png.toString('ascii', at + 4, at + 8) === 'IDAT') parts.push(png.subarray(at + 8, at + 8 + length));
    at += length + 12;
  }
  return Buffer.from(inflateSync(Buffer.concat(parts)).subarray(1, 4)).toString('hex');
}

async function nextEvent(session, method, from) {
  const deadline = Date.now() + waitMilliseconds;
  for (;;) {
    const found = session.events.slice(from).find((event) => event.method === method);
    if (found) return found;
    if (Date.now() > deadline) throw new Error(`timeout waiting for ${method}`);
    await sleep(10);
  }
}

async function heldCore(session, base, server) {
  const from = session.events.length;
  await session.send('Fetch.enable', { patterns: [{ urlPattern: '*jui.wasm*', requestStage: 'Request' }] });
  await session.send('Page.navigate', { url: `${base}/index.html?adapter=swiftshader&protocol=protocol.wasm&stream=loading/till.jsonl` });
  const paused = await nextEvent(session, 'Fetch.requestPaused', from);
  const driver = webgl ? '/gl.js' : '/render_host.js';
  for (let tries = 0; tries < 200 && !server.requests.some((url) => url.endsWith(driver)); tries++) await sleep(25);
  await sleep(settleMilliseconds);
  const [width, height] = await evaluate(session, '[innerWidth, innerHeight]');
  const shot = await session.send('Page.captureScreenshot', { format: 'png', clip: { x: width / 2, y: height / 2, width: 1, height: 1, scale: 1 } });
  const pixel = centrePixel(Buffer.from(shot.result.data, 'base64'));
  check(`the canvas shows the page's background while the core loads, not black (${webgl ? 'WebGL2' : 'WebGPU'})`, pixel === background, `centre pixel #${pixel}`);
  await session.send('Fetch.continueRequest', { requestId: paused.params.requestId });
  await session.send('Fetch.disable');
}

async function timedLoad(session, base) {
  await session.send('Page.navigate', { url: `${base}/index.html?adapter=swiftshader&protocol=protocol.wasm&stream=loading/till.jsonl` });
  await until(session, 'window.juiReady', waitMilliseconds, 'the driver');
  const first = await until(session, 'window.juiMessages.find((message) => message.source === "render" && message.type === "a11y")?.at', waitMilliseconds, 'the first frame');
  const where = await evaluate(session, 'window.jui.inWorker ? "in a worker" : "on the main thread"');
  console.log(`loading: the till's first frame with content ${Math.round(first)} ms after navigation (${webgl ? 'WebGL2' : 'WebGPU'} ${where})`);
  check('the till draws', first > 0);
}

async function main() {
  mkdirSync(join(stage, 'loading'), { recursive: true });
  writeFileSync(join(stage, 'loading', 'till.jsonl'), createAgent('till').start().map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    const base = `http://127.0.0.1:${server.address().port}/plain`;
    await heldCore(session, base, server);
    await timedLoad(session, base);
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
