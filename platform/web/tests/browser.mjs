import { spawn } from 'node:child_process';
import { mkdir, readFile, rm } from 'node:fs/promises';
import { createServer } from 'node:http';
import { dirname, extname, join, normalize } from 'node:path';
import { existsSync, realpathSync } from 'node:fs';
import { setTimeout as sleep } from 'node:timers/promises';

const types = { '.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript', '.mjs': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json' };
const isolation = { 'cross-origin-opener-policy': 'same-origin', 'cross-origin-embedder-policy': 'require-corp', 'cross-origin-resource-policy': 'same-origin' };

const chromeFlags = [
  '--headless=new', '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--disable-sync', '--disable-background-networking',
  '--disable-component-update', '--disable-default-apps', '--mute-audio', '--use-angle=swiftshader', '--enable-unsafe-swiftshader',
  '--window-size=800,600', '--remote-debugging-port=0', '--disable-gpu-shader-disk-cache',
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

export function serve(root) {
  const requests = [];
  const posts = new Map();
  const server = createServer(async (request, response) => {
    requests.push(request.url);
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
    try {
      const body = await readFile(path);
      response.writeHead(200, { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': /\.[0-9a-f]{12}\.wasm$/.test(path) ? 'public, max-age=31536000, immutable' : 'no-store',
        ...(isolated ? isolation : {}) });
      response.end(body);
    } catch {
      response.writeHead(404);
      response.end();
    }
  });
  server.requests = requests;
  server.posts = posts;
  return new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve(server)));
}

async function devtoolsPort(profile) {
  for (let attempt = 0; attempt < 150; attempt++) {
    try { return Number((await readFile(join(profile, 'DevToolsActivePort'), 'utf8')).split('\n')[0]); } catch { await sleep(100); }
  }
  throw new Error('chrome did not start');
}

function connect(url) {
  const socket = new WebSocket(url);
  const pending = new Map();
  const events = [];
  let next = 1;
  socket.onmessage = (message) => {
    const data = JSON.parse(message.data);
    if (data.id && pending.has(data.id)) { pending.get(data.id)(data); pending.delete(data.id); } else events.push(data);
  };
  const send = (method, params = {}) => new Promise((resolve) => {
    const id = next++;
    pending.set(id, resolve);
    socket.send(JSON.stringify({ id, method, params }));
  });
  return new Promise((resolve) => { socket.onopen = () => resolve({ send, events, close: () => socket.close() }); });
}

export async function launch(profile, icd) {
  await rm(profile, { recursive: true, force: true });
  await mkdir(profile, { recursive: true });
  const driver = webgl ? bundledSwiftshader() : icd;
  const pinned = driver ? { VK_DRIVER_FILES: driver, VK_ICD_FILENAMES: driver } : {};
  const env = { ...process.env, ...pinned, LIBGL_ALWAYS_SOFTWARE: '1' };
  const flags = [...chromeFlags, ...(webgl ? withoutWebgpu : webgpuFlags)];
  const chrome = spawn(process.env.CHROME || 'google-chrome', [...flags, `--user-data-dir=${profile}`, 'about:blank'], { env, stdio: ['ignore', 'ignore', 'pipe'] });
  const port = await devtoolsPort(profile);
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

export async function until(session, expression, milliseconds, what) {
  const deadline = Date.now() + milliseconds;
  while (Date.now() < deadline) {
    const value = await evaluate(session, expression);
    if (value) return value;
    await sleep(25);
  }
  throw new Error(`timeout waiting for ${what}`);
}

// Chrome's own notices on the WebGL2 path: no WebGPU (expected there), and ANGLE's performance note on the test's pixel readback.
const glNotices = /Failed to create WebGPU Context Provider|GL Driver Message \(OpenGL, Performance, [^)]*\): GPU stall due to ReadPixels/;

export function consoleLines(session) {
  return consoleEvents(session).filter((line) => !(webgl && glNotices.test(line)));
}

function consoleEvents(session) {
  return session.events.filter((event) => event.method === 'Runtime.consoleAPICalled' || event.method === 'Log.entryAdded' || event.method === 'Runtime.exceptionThrown')
    .map((event) => (event.method === 'Log.entryAdded' ? `${event.params.entry.level}: ${event.params.entry.text}`
      : event.method === 'Runtime.exceptionThrown' ? `exception: ${JSON.stringify(event.params.exceptionDetails.exception)}`
      : `${event.params.type}: ${event.params.args.map((arg) => arg.value ?? arg.description).join(' ')}`));
}
