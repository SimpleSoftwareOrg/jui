import { spawn } from 'node:child_process';
import { mkdir, readFile, rm } from 'node:fs/promises';
import { createServer } from 'node:http';
import { createSecureServer } from 'node:http2';
import { dirname, extname, join, normalize } from 'node:path';
import { existsSync, realpathSync } from 'node:fs';
import { setTimeout as sleep } from 'node:timers/promises';

const types = { '.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript', '.mjs': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json' };
const isolation = { 'cross-origin-opener-policy': 'same-origin', 'cross-origin-embedder-policy': 'require-corp', 'cross-origin-resource-policy': 'same-origin' };

const chromeFlags = [
  '--headless=new', '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--disable-sync', '--disable-background-networking',
  '--disable-component-update', '--disable-default-apps', '--mute-audio', '--use-angle=swiftshader', '--enable-unsafe-swiftshader',
  '--window-size=800,600', '--remote-debugging-port=0', '--disable-gpu-shader-disk-cache',
  // element.computedName, the name a screen reader gets (live/names.mjs)
  '--enable-blink-features=ComputedAccessibilityInfo',
  // No test loads a real address: every host but the test's own server does not resolve.
  '--host-resolver-rules=MAP * ~NOTFOUND, EXCLUDE 127.0.0.1',
];
const webgpuFlags = ['--enable-unsafe-webgpu', '--use-webgpu-adapter=swiftshader', '--use-vulkan=swiftshader', '--enable-features=Vulkan'];
const withoutWebgpu = ['--disable-features=WebGPU,WebGPUService,Vulkan'];

export const webgl = process.env.JUI_WEBGL === '1';

function bundledSwiftshader() {
  const name = process.env.CHROME || 'google-chrome';
  const places = name.includes('/') ? [name] : (process.env.PATH || '').split(':').map((directory) => join(directory, name));
  const found = places.find((place) => existsSync(place));
  const icd = found && join(dirname(realpathSync(found)), 'vk_swiftshader_icd.json');
  if (!icd || !existsSync(icd)) throw new Error('JUI_WEBGL=1 needs the SwiftShader Vulkan driver bundled with Chrome (vk_swiftshader_icd.json)');
  return icd;
}

// `delay` holds every answer back that many milliseconds, as a slow line does, for the workers too (Chrome's own network emulation is the
// page's only). `cacheable` answers as a static host does (GitHub Pages: ten minutes), where the default makes every load fetch anew.
// `tls` ({ key, cert }) serves HTTPS with HTTP/2, as a static host does: HTTP/1.1 holds a browser to six requests at once. server.log has
// each request with the times it came and was answered. A test may set server.absent (what answers 404) and server.before (awaited before a file is answered).
export function serve(root, { delay = 0, cacheable = false, tls = null } = {}) {
  const requests = [];
  const log = [];
  const posts = new Map();
  const answer = async (request, response) => {
    requests.push(request.url);
    const entry = { url: request.url, from: performance.now() };
    log.push(entry);
    response.on('finish', () => { entry.to = performance.now(); });
    const url = new URL(request.url, 'http://x').pathname;
    if (request.method === 'POST') {
      const parts = [];
      for await (const part of request) parts.push(part);
      posts.set(url, Buffer.concat(parts));
      response.writeHead(200);
      response.end();
      return;
    }
    const isolated = url.startsWith('/coi/');
    const path = normalize(join(root, decodeURIComponent(url.replace(/^\/(coi|plain)\//, '/'))));
    if (!path.startsWith(normalize(root))) { response.writeHead(403); response.end(); return; }
    if (server.absent?.test(url)) { response.writeHead(404); response.end(); return; }
    try {
      await server.before?.(url);
      const body = await readFile(path);
      if (delay) await sleep(delay);
      response.writeHead(200, { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': /\.[0-9a-f]{12}\.wasm$/.test(path) ? 'public, max-age=31536000, immutable' : cacheable ? 'max-age=600' : 'no-store',
        ...(isolated ? isolation : {}) });
      response.end(body);
    } catch (error) {
      // Any other reason than a file that is not there is told, or a page that lacks a file cannot be explained (#1273).
      const absent = ['ENOENT', 'EISDIR', 'ENOTDIR'].includes(error.code);
      if (!absent) console.error(`test server: ${url}: ${error.stack}`);
      if (!response.headersSent) response.writeHead(absent ? 404 : 500);
      response.end();
    }
  };
  const server = tls ? createSecureServer(tls, answer) : createServer(answer);
  server.requests = requests;
  server.log = log;
  server.posts = posts;
  return new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve(server)));
}

const ended = (chrome) => chrome.exitCode !== null || chrome.signalCode !== null;

// Chrome ends with the run, also when the run is cut off.
function endWith(chrome) {
  process.once('exit', () => chrome.kill('SIGKILL'));
  for (const signal of ['SIGINT', 'SIGTERM']) process.once(signal, () => process.exit(1));
}

async function devtoolsPort(chrome, profile) {
  for (let attempt = 0; attempt < 600; attempt++) {
    if (ended(chrome)) return null;
    try { return Number((await readFile(join(profile, 'DevToolsActivePort'), 'utf8')).split('\n')[0]); } catch { await sleep(100); }
  }
  return null;
}

function connect(url) {
  const socket = new WebSocket(url);
  const pending = new Map();
  const events = [];
  let next = 1;
  socket.onmessage = (message) => {
    const data = JSON.parse(message.data);
    if (data.id && pending.has(data.id)) { pending.get(data.id).resolve(data); pending.delete(data.id); } else events.push(data);
  };
  const send = (method, params = {}) => new Promise((resolve) => {
    const id = next++;
    pending.set(id, { resolve, call: `${method} ${params.expression ?? ''}`.trim().slice(0, 160), since: Date.now() });
    socket.send(JSON.stringify({ id, method, params }));
  });
  // what Chrome has not answered, for a test that hangs to say where (#1705)
  const unanswered = () => [...pending.values()].map(({ call, since }) => `${call} (${Math.round((Date.now() - since) / 1000)} s)`).join('; ') || 'nothing';
  return new Promise((resolve) => { socket.onopen = () => resolve({ send, events, unanswered, close: () => socket.close() }); });
}

async function startChrome(profile, env, flags) {
  for (let attempt = 0; attempt < 2; attempt++) {
    await rm(profile, { recursive: true, force: true, maxRetries: 10, retryDelay: 100 });
    await mkdir(profile, { recursive: true });
    const chrome = spawn(process.env.CHROME || 'google-chrome', [...flags, `--user-data-dir=${profile}`, 'about:blank'], { env, stdio: ['ignore', 'ignore', 'pipe'] });
    chrome.log = [];
    chrome.stderr.setEncoding('utf8');
    chrome.stderr.on('data', (text) => { chrome.log.push(...text.split('\n').filter(Boolean)); if (chrome.log.length > 200) chrome.log.splice(0, chrome.log.length - 200); });
    endWith(chrome);
    const asked = Date.now();
    const port = await devtoolsPort(chrome, profile);
    // Printed for every start: what a day of CI logs says a start limit can be.
    if (port) {
      console.log(`browser: chrome started in ${Date.now() - asked} ms`);
      return { chrome, port };
    }
    const tail = chrome.log.slice(-20).join('\n');
    if (attempt === 1) {
      chrome.kill('SIGKILL');
      throw new Error(`chrome did not start (twice): ${tail}`);
    }
    chrome.kill('SIGKILL');
    if (!ended(chrome)) await new Promise((resolve) => chrome.once('exit', resolve));
    console.log(`browser: chrome did not start in 60 s, retrying once; its stderr: ${tail}`);
  }
}

export async function launch(profile, icd, more = []) {
  const driver = webgl ? bundledSwiftshader() : icd;
  const pinned = driver ? { VK_DRIVER_FILES: driver, VK_ICD_FILENAMES: driver } : {};
  // With a session bus Chrome moves itself into a scope of the desktop's, out of the caller's memory limit.
  const env = { ...process.env, ...pinned, LIBGL_ALWAYS_SOFTWARE: '1', DBUS_SESSION_BUS_ADDRESS: 'disabled:' };
  const flags = [...chromeFlags, ...(webgl ? withoutWebgpu : webgpuFlags), ...more];
  const { chrome, port } = await startChrome(profile, env, flags);
  const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
  const session = await connect(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
  await session.send('Runtime.enable');
  await session.send('Log.enable');
  await session.send('Page.enable');
  const version = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
  return { chrome, session, version: version.Browser };
}

export async function evaluate(session, expression) {
  const reply = await session.send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
  if (reply.result && reply.result.exceptionDetails) throw new Error(JSON.stringify(reply.result.exceptionDetails));
  return reply.result && reply.result.result && reply.result.result.value;
}

// What the page has done so far: the messages of the driver's workers (every frame, field and record is one), and before the runner is there
// the files that have come. A runner that is not ready is never waited for: a test may hold back the very file it needs.
const readyRunner = 'Promise.race([window.runner, null])';
const pageProgress = `${readyRunner}.then((runner) => runner ? runner.progress?.() ?? 0 : document.readyState + performance.getEntriesByType('resource').length)`;
const pageState = `(async () => {
  const runner = await ${readyRunner};
  const active = document.activeElement;
  return 'frames drawn ' + (runner?.drawn?.() ?? 'unknown') + ', focus on ' + (active?.tagName ?? 'nothing').toLowerCase() + (active?.id ? '#' + active.id : '')
    + (document.hasFocus() ? '' : ' (the page has no focus)');
})()`;
export const outerWait = 60000;

// An `evaluate` waits for a promise of the page, and one that never settles would outlive every deadline around it (#1705).
async function answered(session, expression, deadline, what) {
  let timer;
  const late = new Promise((resolve, reject) => { timer = setTimeout(() => reject(new Error(`timeout waiting for ${what}: the page does not answer; unanswered: ${session.unanswered?.() ?? expression.slice(0, 160)}`)), Math.max(1000, deadline - Date.now())); });
  return Promise.race([evaluate(session, expression), late]).finally(() => clearTimeout(timer));
}

// Waits `milliseconds` for a page that does nothing; while the page goes on working, the wait follows it, up to `outer`.
export async function until(session, expression, milliseconds, what, outer = outerWait) {
  const started = Date.now();
  let deadline = started + milliseconds;
  let seen;
  // one answer may take as long as the whole wait may: a slow page that goes on working still gets there
  const hard = started + Math.max(outer, milliseconds);
  while (Date.now() < deadline) {
    const value = await answered(session, expression, hard, what);
    if (value) return value;
    const progress = await answered(session, pageProgress, hard, what);
    if (seen !== undefined && progress !== seen) deadline = Math.min(Date.now() + milliseconds, started + Math.max(outer, milliseconds));
    seen = progress;
    await sleep(25);
  }
  const last = await answered(session, expression, Date.now() + milliseconds, what);
  if (last) return last;
  const error = consoleEvents(session).filter((line) => /^(error|exception|assert)\b/.test(line)).at(-1) ?? 'none';
  throw new Error(`timeout waiting for ${what} after ${Date.now() - started} ms: ${await answered(session, pageState, Date.now() + 5000, what)}, last console error: ${error}`);
}

// Chrome's own notices on the WebGL2 path: no WebGPU (expected there), ANGLE's performance note on the test's pixel readback, and the
// shared-image copy of a frame into the compositor whose destination was already recycled (Chrome's, never the page's: WebGL has no
// mailbox calls; seen on hosted runners 2026-12-19..21).
export const glNotices = /Failed to create WebGPU Context Provider|GL Driver Message \(OpenGL, Performance, [^)]*\): GPU stall due to ReadPixels|GL_INVALID_OPERATION: (invalid mailbox name\.|texture is not a shared image|glCopySubTextureCHROMIUM: The destination level of the destination texture must be defined\.)$/;

// Chrome's advice about the hidden password input (#1225), at its lowest level. A form around it would invite password managers.
const passwordAdvice = /^verbose: \[DOM\] Password field is not contained in a form/;

export function consoleLines(session) {
  return consoleEvents(session).filter((line) => !(webgl && glNotices.test(line)) && !passwordAdvice.test(line));
}

// WebKit warns that the preload lines of the two modules that only the workers import were not used (the lines of #1286, which save
// Chrome a round); WebKit still fetches each file once. Only that warning, only those two files, only in WebKit.
const workerPreload = /^warning: The resource \S+\/js\/(render_host|transport)\.js was preloaded using link preload but not used within /;

export function withoutWorkerPreloads(lines, webkit) {
  return webkit ? lines.filter((line) => !workerPreload.test(line)) : lines;
}

export function consoleEvents(session) {
  return session.events.filter((event) => event.method === 'Runtime.consoleAPICalled' || event.method === 'Log.entryAdded' || event.method === 'Runtime.exceptionThrown')
    .map((event) => (event.method === 'Log.entryAdded' ? `${event.params.entry.level}: ${event.params.entry.text}`
      : event.method === 'Runtime.exceptionThrown' ? `exception: ${JSON.stringify(event.params.exceptionDetails.exception)}`
      : `${event.params.type}: ${event.params.args.map((arg) => arg.value ?? arg.description).join(' ')}`));
}
