import { spawn } from 'node:child_process';
import { mkdir, readFile, readdir, readlink, rm } from 'node:fs/promises';
import { createServer } from 'node:http';
import { extname, join, normalize } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';

const [root, page, profile, timeoutText] = process.argv.slice(2);
const timeoutMs = Number(timeoutText || 60000);
const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json',
  '.jsonl': 'application/jsonl' };
const isolationHeaders = { 'cross-origin-opener-policy': 'same-origin', 'cross-origin-embedder-policy': 'require-corp',
  'cross-origin-resource-policy': 'same-origin' };

function headersFor(url, path) {
  const base = { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': 'no-store' };
  return url.startsWith('/coi/') ? { ...base, ...isolationHeaders } : base;
}

function serve() {
  const server = createServer(async (request, response) => {
    const url = new URL(request.url, 'http://x').pathname;
    const relative = url.replace(/^\/(coi|plain)\//, '/');
    const path = normalize(join(root, decodeURIComponent(relative)));
    if (!path.startsWith(normalize(root))) { response.writeHead(403); response.end(); return; }
    try {
      const body = await readFile(path);
      response.writeHead(200, headersFor(url, path));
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
  '--enable-unsafe-webgpu', '--use-webgpu-adapter=swiftshader', '--use-angle=swiftshader', '--enable-unsafe-swiftshader',
  '--use-vulkan=swiftshader', '--enable-features=Vulkan',
  '--window-size=1280,800', '--remote-debugging-port=0', '--disable-gpu-shader-disk-cache',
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

async function evaluate(session, expression) {
  const reply = await session.send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true });
  return reply.result && reply.result.result && reply.result.result.value;
}

async function poll(session, expression, deadline) {
  while (Date.now() < deadline) {
    const value = await evaluate(session, expression);
    if (value) return JSON.parse(value);
    await sleep(20);
  }
  return null;
}

async function clickWhenAsked(session, deadline) {
  const target = await poll(session, 'window.juiClickTarget ? JSON.stringify(window.juiClickTarget) : null', deadline);
  if (!target) return;
  for (const type of ['mouseMoved', 'mousePressed', 'mouseReleased']) {
    await session.send('Input.dispatchMouseEvent', { type, x: target.x, y: target.y, button: 'left', clickCount: 1 });
  }
}

function resultExpression() {
  return `window.juiResult ? window.juiResult.then(value => JSON.stringify(value),
    error => JSON.stringify({ error: String(error && error.stack || error) })) : null`;
}

async function gpuDeviceFiles(marker) {
  let count = 0;
  for (const entry of await readdir('/proc').catch(() => [])) {
    if (!/^\d+$/.test(entry)) continue;
    const command = await readFile(`/proc/${entry}/cmdline`, 'utf8').catch(() => '');
    if (!command.includes(marker)) continue;
    for (const descriptor of await readdir(`/proc/${entry}/fd`).catch(() => [])) {
      const target = await readlink(`/proc/${entry}/fd/${descriptor}`).catch(() => '');
      if (target.startsWith('/dev/dri')) count++;
    }
  }
  return count;
}

function watchGpuFiles(marker) {
  const watch = { samples: 0, deviceFiles: 0, active: true };
  (async () => {
    while (watch.active) {
      watch.deviceFiles += await gpuDeviceFiles(marker);
      watch.samples++;
      await sleep(250);
    }
  })();
  return watch;
}

function consoleLines(events) {
  return events.filter((event) => event.method === 'Runtime.consoleAPICalled' || event.method === 'Log.entryAdded')
    .map((event) => event.method === 'Log.entryAdded' ? `${event.params.entry.level}: ${event.params.entry.text}`
      : `${event.params.type}: ${event.params.args.map((arg) => arg.value ?? arg.description).join(' ')}`);
}

async function main() {
  await rm(profile, { recursive: true, force: true });
  await mkdir(profile, { recursive: true });
  const server = await serve();
  const icd = process.env.JUI_CHROME_VK_DRIVER_FILES;
  if (!icd) throw new Error('set JUI_CHROME_VK_DRIVER_FILES to a CPU Vulkan driver');
  const env = { ...process.env, VK_DRIVER_FILES: icd, VK_ICD_FILENAMES: icd, LIBGL_ALWAYS_SOFTWARE: '1' };
  const chrome = spawn(process.env.CHROME || 'google-chrome', [...chromeFlags, `--user-data-dir=${profile}`, 'about:blank'],
    { env, stdio: ['ignore', 'ignore', 'pipe'] });
  let stderr = '';
  chrome.stderr.on('data', (chunk) => { stderr += chunk; });
  const watch = watchGpuFiles(profile);
  try {
    const port = await devtoolsPort();
    const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
    const session = await connect(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
    await session.send('Runtime.enable');
    await session.send('Log.enable');
    const version = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/${page}` });
    const deadline = Date.now() + timeoutMs;
    await clickWhenAsked(session, deadline);
    const result = (await poll(session, resultExpression(), deadline)) || { error: 'timeout' };
    result.browser = version.Browser;
    result.page = page;
    result.console = consoleLines(session.events);
    watch.active = false;
    result.gpuDeviceFiles = { samples: watch.samples, open: watch.deviceFiles };
    process.stdout.write(JSON.stringify(result) + '\n');
    session.close();
  } finally {
    watch.active = false;
    chrome.kill('SIGTERM');
    server.close();
    if (process.env.JUI_CHROME_STDERR) process.stderr.write(stderr);
  }
}

main().catch((error) => { console.error(error); process.exit(1); });
