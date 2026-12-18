import { spawn } from 'node:child_process';
import { readFile, mkdir, rm, writeFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import { extname, join, normalize } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';

const [root, page, profile, output] = process.argv.slice(2);
const timeoutMs = 120000;
const types = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.ttf': 'font/ttf' };
const isolation = { 'cross-origin-opener-policy': 'same-origin', 'cross-origin-embedder-policy': 'require-corp' };

function serve() {
  const server = createServer(async (request, response) => {
    const path = normalize(join(root, decodeURIComponent(new URL(request.url, 'http://x').pathname)));
    if (!path.startsWith(normalize(root))) { response.writeHead(403); response.end(); return; }
    try {
      const body = await readFile(path);
      response.writeHead(200, { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': 'no-store', ...isolation });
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
  '--disable-gpu', '--disable-gpu-compositing', '--window-size=800,600',
  '--remote-debugging-port=0',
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

async function waitForResult(session) {
  const deadline = Date.now() + timeoutMs;
  while (Date.now() < deadline) {
    const reply = await session.send('Runtime.evaluate', {
      expression: 'window.juiResult ? window.juiResult.then((value) => JSON.stringify(value), (error) => JSON.stringify({ error: String(error && error.stack || error) })) : null',
      awaitPromise: true, returnByValue: true,
    });
    const value = reply.result && reply.result.result && reply.result.result.value;
    if (value) return JSON.parse(value);
    await sleep(100);
  }
  return { error: 'timeout' };
}

async function main() {
  await mkdir(profile, { recursive: true });
  await rm(join(profile, 'DevToolsActivePort'), { force: true });
  const server = await serve();
  const chrome = spawn(process.env.CHROME || 'google-chrome', [...chromeFlags, `--user-data-dir=${profile}`, 'about:blank'],
    { stdio: ['ignore', 'ignore', 'ignore'] });
  try {
    const port = await devtoolsPort();
    const targets = await (await fetch(`http://127.0.0.1:${port}/json/list`)).json();
    const session = await connect(targets.find((target) => target.type === 'page').webSocketDebuggerUrl);
    await session.send('Runtime.enable');
    const version = await (await fetch(`http://127.0.0.1:${port}/json/version`)).json();
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/${page}` });
    const result = await waitForResult(session);
    result.browser = version.Browser;
    result.console = session.events.filter((event) => event.method === 'Runtime.consoleAPICalled')
      .map((event) => event.params.args.map((arg) => arg.value ?? arg.description).join(' '));
    await writeFile(output, JSON.stringify(result));
    session.close();
    if (result.error) { console.error(result.error); process.exitCode = 1; }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
}

main().catch((error) => { console.error(error); process.exit(1); });
