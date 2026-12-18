import { spawn } from 'node:child_process';
import { readFile, mkdir, rm } from 'node:fs/promises';
import { createServer } from 'node:http';
import { extname, join, normalize } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';

const [root, profile, linkageList, timeoutText] = process.argv.slice(2);
const timeoutMs = Number(timeoutText || 30000);
const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json' };
const hashed = /\.[0-9a-f]{12}\.wasm$/;

if (!process.env.JUI_CHROME_VK_DRIVER_FILES) throw new Error('refusing: set JUI_CHROME_VK_DRIVER_FILES to the lavapipe ICD');

function serve() {
  const server = createServer(async (request, response) => {
    const path = normalize(join(root, decodeURIComponent(new URL(request.url, 'http://x').pathname)));
    if (!path.startsWith(normalize(root))) { response.writeHead(403); response.end(); return; }
    try {
      const body = await readFile(path);
      const cache = hashed.test(path) ? 'public, max-age=31536000, immutable' : 'no-store';
      response.writeHead(200, { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': cache,
        'cross-origin-opener-policy': 'same-origin', 'cross-origin-embedder-policy': 'require-corp' });
      response.end(body);
    } catch {
      response.writeHead(404); response.end();
    }
  });
  return new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve(server)));
}

const chromeFlags = [
  '--headless=new', '--no-first-run', '--no-default-browser-check', '--disable-extensions', '--disable-sync',
  '--disable-background-networking', '--disable-component-update', '--disable-default-apps', '--mute-audio',
  '--use-webgpu-adapter=swiftshader', '--use-angle=swiftshader', '--enable-unsafe-swiftshader',
  '--use-vulkan=swiftshader', '--enable-features=Vulkan', '--disable-gpu-shader-disk-cache',
  '--window-size=800,600', '--remote-debugging-port=0',
];

async function devtoolsPort() {
  for (let attempt = 0; attempt < 100; attempt++) {
    try {
      return Number((await readFile(join(profile, 'DevToolsActivePort'), 'utf8')).split('\n')[0]);
    } catch {
      await sleep(100);
    }
  }
  throw new Error('chrome did not start');
}

function connect(url) {
  const socket = new WebSocket(url);
  const pending = new Map();
  let next = 1;
  socket.onmessage = (message) => {
    const data = JSON.parse(message.data);
    if (data.id && pending.has(data.id)) { pending.get(data.id)(data); pending.delete(data.id); }
  };
  const send = (method, params = {}) => new Promise((resolve) => {
    const id = next++;
    pending.set(id, resolve);
    socket.send(JSON.stringify({ id, method, params }));
  });
  return new Promise((resolve) => { socket.onopen = () => resolve({ send, close: () => socket.close() }); });
}

async function waitForResult(session, query) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const reply = await session.send('Runtime.evaluate', {
      expression: `location.search === ${JSON.stringify(`?${query}`)} && window.juiResult ? window.juiResult.then((value) => JSON.stringify(value), (error) => JSON.stringify({ error: String(error && error.stack || error) })) : null`,
      awaitPromise: true, returnByValue: true,
    });
    const value = reply.result && reply.result.result && reply.result.result.value;
    if (value) return JSON.parse(value);
    await sleep(25);
  }
  return { error: 'timeout' };
}

async function visit(session, base, query) {
  await session.send('Page.navigate', { url: `${base}/index.html?${query}` });
  return waitForResult(session, query);
}

async function main() {
  await rm(profile, { recursive: true, force: true });
  await mkdir(profile, { recursive: true });
  const server = await serve();
  const env = { ...process.env, VK_DRIVER_FILES: process.env.JUI_CHROME_VK_DRIVER_FILES,
    VK_ICD_FILENAMES: process.env.JUI_CHROME_VK_DRIVER_FILES, LIBGL_ALWAYS_SOFTWARE: '1' };
  const chrome = spawn(process.env.CHROME || 'google-chrome', [...chromeFlags, `--user-data-dir=${profile}`, 'about:blank'],
    { env, stdio: ['ignore', 'ignore', 'ignore'] });
  try {
    const port = await devtoolsPort();
    const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
    const session = await connect(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
    await session.send('Runtime.enable');
    const base = `http://127.0.0.1:${server.address().port}`;
    await visit(session, base, 'linkage=none&mode=warmup');
    for (const linkage of linkageList.split(',')) {
      for (const mode of ['cold', 'http', 'cache']) {
        process.stdout.write(JSON.stringify({ linkage, mode, ...(await visit(session, base, `linkage=${linkage}&mode=${mode}`)) }) + '\n');
      }
    }
    session.close();
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
}

main().catch((error) => { console.error(error); process.exit(1); });
