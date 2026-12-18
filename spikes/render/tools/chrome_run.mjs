import { spawn } from 'node:child_process';
import { readFile, mkdir, rm, writeFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { extname, join, normalize } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';

const [root, page, profile, timeoutText] = process.argv.slice(2);
const timeoutMs = Number(timeoutText || 30000);
const types = { '.html': 'text/html', '.js': 'text/javascript', '.mjs': 'text/javascript', '.wasm': 'application/wasm',
  '.wgsl': 'text/plain', '.json': 'application/json' };

function serve() {
  const server = createServer(async (request, response) => {
    const path = normalize(join(root, decodeURIComponent(new URL(request.url, 'http://x').pathname)));
    if (!path.startsWith(normalize(root))) { response.writeHead(403); response.end(); return; }
    try {
      const body = await readFile(path);
      response.writeHead(200, { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': 'no-store' });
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
  '--window-size=1920,1080', '--remote-debugging-port=0', '--disable-gpu-shader-disk-cache',
];

async function devtoolsPort() {
  for (let attempt = 0; attempt < 100; attempt++) {
    try {
      const text = await readFile(join(profile, 'DevToolsActivePort'), 'utf8');
      return Number(text.split('\n')[0]);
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

async function waitForResult(session) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const reply = await session.send('Runtime.evaluate', {
      expression: `window.juiResult ? Promise.race([window.juiResult, new Promise((resolve, reject) => setTimeout(() => reject(new Error('page timeout')), ${timeoutMs}))]).then(value => JSON.stringify(value), error => JSON.stringify({error: String(error && error.stack || error)})) : null`,
      awaitPromise: true, returnByValue: true,
    });
    const value = reply.result && reply.result.result && reply.result.result.value;
    if (value) return JSON.parse(value);
    await sleep(50);
  }
  return { error: 'timeout' };
}

function consoleLines(events) {
  return events.filter((event) => event.method === 'Runtime.consoleAPICalled' || event.method === 'Log.entryAdded')
    .map((event) => event.method === 'Log.entryAdded' ? `${event.params.entry.level}: ${event.params.entry.text}`
      : `${event.params.type}: ${event.params.args.map((arg) => arg.value ?? arg.description).join(' ')}`);
}

async function main() {
  await mkdir(profile, { recursive: true });
  await rm(join(profile, 'DevToolsActivePort'), { force: true });
  const server = await serve();
  const env = { ...process.env, VK_DRIVER_FILES: process.env.JUI_CHROME_VK_DRIVER_FILES || '', LIBGL_ALWAYS_SOFTWARE: '1' };
  if (!env.VK_DRIVER_FILES) delete env.VK_DRIVER_FILES;
  const chrome = spawn(process.env.CHROME || 'google-chrome', [...chromeFlags, ...(process.env.JUI_CHROME_EXTRA_FLAGS || '').split(' ').filter(Boolean),
    `--user-data-dir=${profile}`, 'about:blank'],
    { env, stdio: ['ignore', 'ignore', 'pipe'] });
  let stderr = '';
  chrome.stderr.on('data', (chunk) => { stderr += chunk; });
  try {
    const port = await devtoolsPort();
    const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
    const session = await connect(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
    await session.send('Runtime.enable');
    await session.send('Log.enable');
    const version = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
    const url = `http://127.0.0.1:${server.address().port}/${page}`;
    await session.send('Page.navigate', { url });
    const result = await waitForResult(session);
    if (process.env.JUI_CHROME_SCREENSHOT) {
      const shot = await session.send('Page.captureScreenshot', { format: 'png',
        clip: { x: 0, y: 0, width: 512, height: 320, scale: 1 } });
      await writeFile(process.env.JUI_CHROME_SCREENSHOT, Buffer.from(shot.result.data, 'base64'));
    }
    result.browser = version.Browser;
    result.console = consoleLines(session.events);
    process.stdout.write(JSON.stringify(result) + '\n');
    session.close();
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    if (process.env.JUI_CHROME_STDERR) process.stderr.write(stderr);
  }
}

main().catch((error) => { console.error(error); process.exit(1); });
