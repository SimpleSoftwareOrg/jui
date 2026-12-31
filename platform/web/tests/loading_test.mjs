// The demo page while the real core loads (#668), on the path the browser gives it: WebGPU in a worker, or with JUI_WEBGL=1 WebGL2 on the
// main thread. First the core's jui.wasm request is held (CDP Fetch, which also pauses a dedicated worker's requests), so no frame can
// draw: the canvas must show the page's background (#f5f5f5), never black, while the driver waits. Then a fresh load of the till
// screen is timed from navigation to the first frame with content (the render side's first accessibility update) and printed per path.
// Last, one load over a slow line counts the rounds of the network up to that frame and holds their number.
// Usage: node loading_test.mjs STAGE PROFILE ICD
import { execFileSync } from 'node:child_process';
import { createHash, X509Certificate } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const background = 'f5f5f5';
const waitMilliseconds = 30000;
const roundMilliseconds = 1000;
// The page; the modules its preload lines name; what the workers ask for; the stream and the font files. On WebGL2 gl.js is in the third
// round and the shader it asks for in the fourth.
const roundsAllowed = 4;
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
  // The driver is set up, so the canvas is its own by now: on WebGPU startJui has returned (the worker has the canvas); on WebGL2 it waits
  // for the core on the page, and gl.js, which no preload line names, says it has come that far.
  if (webgl) for (let tries = 0; tries < 200 && !server.requests.some((url) => url.endsWith('/gl.js')); tries++) await sleep(25);
  else await evaluate(session, 'window.juiReady');
  const [width, height] = await evaluate(session, '[innerWidth, innerHeight]');
  let pixel;
  for (const deadline = Date.now() + 20000; pixel !== background && Date.now() < deadline; await sleep(50)) {
    const shot = await session.send('Page.captureScreenshot', { format: 'png', clip: { x: width / 2, y: height / 2, width: 1, height: 1, scale: 1 } });
    pixel = centrePixel(Buffer.from(shot.result.data, 'base64'));
  }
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

// A request that starts only after another has been answered waits for a round of the network. Counted from the server's log with every
// answer held back a second, so that work on the machine does not pass for a round.
function roundsOf(log) {
  const rounds = [];
  for (const request of [...log].sort((one, other) => one.from - other.from)) {
    rounds.push({ ...request, round: 1 + Math.max(0, ...rounds.filter((earlier) => earlier.to <= request.from).map((earlier) => earlier.round)) });
  }
  return rounds;
}

// A key and a certificate of this run only, and the one thing about them Chrome is told to accept (a certificate it merely ignores the
// errors of would keep its answers out of the HTTP cache).
function certificate(folder) {
  const [key, cert] = [join(folder, 'key.pem'), join(folder, 'cert.pem')];
  execFileSync('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '1', '-subj', '/CN=127.0.0.1', '-addext', 'subjectAltName=IP:127.0.0.1', '-keyout', key, '-out', cert], { stdio: 'ignore' });
  const tls = { key: readFileSync(key), cert: readFileSync(cert) };
  const spki = new X509Certificate(tls.cert).publicKey.export({ type: 'spki', format: 'der' });
  return { tls, flag: `--ignore-certificate-errors-spki-list=${createHash('sha256').update(spki).digest('base64')}` };
}

async function countedLoad(profile, icd, stage) {
  const { tls, flag } = certificate(join(stage, 'loading'));
  const server = await serve(stage, { delay: roundMilliseconds, cacheable: true, tls });
  const { chrome, session } = await launch(`${profile}-rounds`, icd, [flag]);
  try {
    await timedLoad(session, `https://127.0.0.1:${server.address().port}/plain`);
    const rounds = roundsOf(server.log);
    // js/text_input.js and js/a11y.js are asked for after the first picture (#1997), so the frame waits for no round of them.
    const most = Math.max(...rounds.filter((request) => !/\/js\/(text_input|a11y)\.js$/.test(request.url.split('?')[0])).map((request) => request.round));
    const list = rounds.map((request) => `${request.round} ${request.url.split('?')[0].replace('/plain/', '')}`).join(', ');
    check(`the first frame takes at most ${roundsAllowed} rounds of the network (preload lines, docs/web-driver.md)`, most <= roundsAllowed, `${most}: ${list}`);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error over HTTP/2', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    server.closeAllConnections?.();
  }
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
  await countedLoad(profile, icd, stage);
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
