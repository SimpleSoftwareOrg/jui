// The demo page while the real core loads (#668), on the path the browser gives it: WebGPU in a worker, or with JUI_WEBGL=1 WebGL2 on the
// main thread. First the core's jui.wasm request is held (CDP Fetch, which also pauses a dedicated worker's requests), so no frame can
// draw: the canvas must show the page's background (#f5f5f5), never black, while the driver waits. Then a fresh load of the till
// screen must draw. Last, one load counts the rounds of the network up to the first frame with content (the render side's first accessibility
// update) and holds their number.
// Usage: node loading_test.mjs STAGE PROFILE ICD
import { execFileSync } from 'node:child_process';
import { createHash, X509Certificate } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { inflateSync } from 'node:zlib';
import { join } from 'node:path';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { consoleLines, evaluate, installClock, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const background = 'f5f5f5';
const readsMost = 40;
const roundFrames = 30; // so many frames without a request end a round
const loadFrames = 600;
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

const firstFrame = 'window.juiMessages?.find((message) => message.source === "render" && message.type === "a11y")?.at';
const load = (base) => ({ url: `${base}/index.html?adapter=swiftshader&protocol=protocol.wasm&stream=loading/till.jsonl` });

async function heldCore(session, base, server) {
  const from = session.events.length;
  await session.send('Fetch.enable', { patterns: [{ urlPattern: '*jui.wasm*', requestStage: 'Request' }] });
  const glAsked = new Promise((resolve) => { server.before = (url) => { if (url.endsWith('/gl.js')) resolve(); }; });
  await session.send('Page.navigate', load(base));
  const paused = await session.waitEvent('Fetch.requestPaused', from);
  // The driver is set up, so the canvas is its own by now: on WebGPU startJui has returned (the worker has the canvas); on WebGL2 it waits
  // for the core on the page, and gl.js, which no preload line names, says it has come that far.
  if (webgl) await glAsked;
  else await evaluate(session, 'window.juiReady');
  const [width, height] = await evaluate(session, '[innerWidth, innerHeight]');
  let pixel;
  for (let reads = 0; pixel !== background && reads < readsMost; reads++) {
    await evaluate(session, 'new Promise((resolve) => requestAnimationFrame(() => requestAnimationFrame(() => resolve(true))))');
    const shot = await session.send('Page.captureScreenshot', { format: 'png', clip: { x: width / 2, y: height / 2, width: 1, height: 1, scale: 1 } });
    pixel = centrePixel(Buffer.from(shot.result.data, 'base64'));
  }
  check(`the canvas shows the page's background while the core loads, not black (${webgl ? 'WebGL2' : 'WebGPU'})`, pixel === background, `centre pixel #${pixel}`);
  await session.send('Fetch.continueRequest', { requestId: paused.params.requestId });
  await session.send('Fetch.disable');
}

async function freshLoad(session, base) {
  await session.send('Page.navigate', load(base));
  await until(session, 'window.juiReady', 'the driver');
  await until(session, firstFrame, 'the first frame');
  const where = await evaluate(session, 'window.jui.inWorker ? "in a worker" : "on the main thread"');
  check(`the till draws (${webgl ? 'WebGL2' : 'WebGPU'} ${where})`, true);
}

// The rounds of the network up to the first frame. A request that starts only after another has been answered waits for a round: every answer
// is held back until nothing more is asked for. That is so when the page and its workers have had `roundFrames` frames, each with all that it
// caused, without a request: a count, by the test's clock, so work on the machine does not pass for a round.
async function roundsOf(session, server, base) {
  const clock = await installClock(session, { ownFrames: true, lateFiles: true });
  const [asked, held] = [[], []];
  let round = 1;
  // the page itself is the first round, and there is no clock before it
  server.before = (url) => {
    asked.push(`${round} ${url.replace('/plain/', '')}`);
    return round > 1 ? new Promise((resolve) => { held.push(resolve); }) : (round++, null);
  };
  await session.send('Page.navigate', load(base));
  for (let [frames, calm, seen] = [0, 0, 0]; frames < loadFrames && !await evaluate(session, firstFrame); frames++) {
    calm = asked.length === seen ? calm + 1 : 0;
    seen = asked.length;
    if (calm >= roundFrames && held.length) {
      round++;
      calm = 0;
      held.splice(0).forEach((answer) => answer());
    }
    await clock.frame();
  }
  const [drawn, before] = [Boolean(await evaluate(session, firstFrame)), [...asked]];
  server.before = null;
  held.forEach((answer) => answer());
  return { drawn, asked: before };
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
  const server = await serve(stage, { cacheable: true, tls });
  const { chrome, session } = await launch(`${profile}-rounds`, icd, [flag]);
  try {
    const { drawn, asked } = await roundsOf(session, server, `https://127.0.0.1:${server.address().port}/plain`);
    check('the till draws when the network has its rounds', drawn);
    // js/text_input.js and js/a11y.js are asked for after the first picture (#1997), so the frame waits for no round of them.
    const most = Math.max(...asked.filter((each) => !/ js\/(text_input|a11y)\.js$/.test(each)).map((each) => Number(each.split(' ')[0])));
    check(`the first frame takes at most ${roundsAllowed} rounds of the network (preload lines, docs/web-driver.md)`, most <= roundsAllowed, `${most}: ${asked.join(', ')}`);
    console.log(`loading: ${most} rounds up to the first frame, ${asked.length} requests`);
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
    await freshLoad(session, base);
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
