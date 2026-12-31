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
  const waiters = [];
  let next = 1;
  socket.onmessage = (message) => {
    const data = JSON.parse(message.data);
    if (data.id && pending.has(data.id)) { pending.get(data.id).resolve(data); pending.delete(data.id); } else {
      events.push(data);
      for (let index = waiters.length - 1; index >= 0; index--) {
        if (waiters[index].method === data.method && events.length - 1 >= waiters[index].from) {
          const [waiter] = waiters.splice(index, 1);
          clearTimeout(waiter.timer);
          waiter.resolve(data);
        }
      }
    }
  };
  const send = (method, params = {}) => new Promise((resolve) => {
    const id = next++;
    pending.set(id, { resolve, call: `${method} ${params.expression ?? ''}`.trim().slice(0, 160), since: Date.now() });
    socket.send(JSON.stringify({ id, method, params }));
  });
  const unanswered = () => [...pending.values()].map(({ call, since }) => `${call} (${Math.round((Date.now() - since) / 1000)} s)`).join('; ') || 'nothing';
  const waitEvent = (method, from = 0, what = method) => {
    const seen = events.slice(from).find((event) => event.method === method);
    if (seen) return Promise.resolve(seen);
    return new Promise((resolve, reject) => {
      const waiter = { method, from, resolve, timer: setTimeout(() => {
        const at = waiters.indexOf(waiter);
        if (at >= 0) waiters.splice(at, 1);
        reject(new Error(`hung: ${what}: unanswered: ${unanswered()}`));
      }, outerWait) };
      waiters.push(waiter);
    });
  };
  const close = () => {
    for (const waiter of waiters.splice(0)) clearTimeout(waiter.timer);
    socket.close();
  };
  return new Promise((resolve) => { socket.onopen = () => resolve({ send, events, unanswered, waitEvent, close }); });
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

async function answered(session, expression, deadline, what, asHung = false) {
  let timer;
  const prefix = asHung ? `hung: ${what}` : `timeout waiting for ${what}`;
  const late = new Promise((resolve, reject) => { timer = setTimeout(() => reject(new Error(`${prefix}: the page does not answer; unanswered: ${session.unanswered?.() ?? expression.slice(0, 160)}`)), Math.max(1000, deadline - Date.now())); });
  return Promise.race([evaluate(session, expression), late]).finally(() => clearTimeout(timer));
}

async function waitFrame(session, deadline, what) {
  const waited = await answered(session, `typeof requestAnimationFrame === 'function' && !document.hidden ? new Promise((resolve) => {
    function juiStepFrame() { resolve(true); }
    requestAnimationFrame(juiStepFrame);
  }) : false`, deadline, what, true);
  if (!waited) await sleep(25);
}

export async function frames(session, count = 1) {
  if (count <= 0) return true;
  return answered(session, `new Promise((resolve) => {
    let left = ${count};
    function juiStepFrame() { if (--left > 0) requestAnimationFrame(juiStepFrame); else resolve(true); }
    requestAnimationFrame(juiStepFrame);
  })`, Date.now() + outerWait, `${count} frames`, true);
}

export async function until(session, expression, third, fourth, fifth = outerWait) {
  const asHung = typeof third !== 'number';
  const what = asHung ? third : fourth;
  const milliseconds = asHung ? outerWait : third;
  const outer = asHung ? outerWait : fifth;
  const started = Date.now();
  let deadline = started + milliseconds;
  let seen;
  const hard = started + Math.max(outer, milliseconds);
  const check = () => (typeof expression === 'function' ? expression() : answered(session, expression, hard, what, asHung));
  while (Date.now() < deadline) {
    const value = await check();
    if (value) return value;
    const progress = await answered(session, pageProgress, hard, what, asHung);
    if (seen !== undefined && progress !== seen) deadline = Math.min(Date.now() + milliseconds, started + Math.max(outer, milliseconds));
    seen = progress;
    if (asHung) await waitFrame(session, hard, what);
    else await sleep(25);
  }
  const last = typeof expression === 'function' ? await expression() : await answered(session, expression, Date.now() + milliseconds, what, asHung);
  if (last) return last;
  const error = consoleEvents(session).filter((line) => /^(error|exception|assert)\b/.test(line)).at(-1) ?? 'none';
  const state = await answered(session, pageState, Date.now() + 5000, what, asHung);
  throw new Error(asHung ? `hung: ${what}: ${state}, last console error: ${error}`
    : `timeout waiting for ${what} after ${Date.now() - started} ms: ${state}, last console error: ${error}`);
}

function clockSource(channelName, origin, initialNow, assignedId, siteOrigin = '', workerScriptUrl = '') {
  function bootClock(name, baseOrigin, startNow, fixedId, pageOrigin, ownWorkerUrl) {
    let now = startNow;
    let nextId = 1;
    let nextWorker = 1;
    let seq = 0;
    const timers = new Map();
    const immediate = new MessageChannel();
    const queued = [];
    immediate.port1.onmessage = () => {
      const id = queued.shift();
      const entry = timers.get(id);
      if (!entry) return;
      timers.delete(id);
      entry.fn(...entry.args);
    };
    const schedule = (fn, delay, args, every) => {
      const wait = Math.max(0, Number(delay) || 0);
      const id = nextId++;
      const entry = { due: now + wait, delay: wait, fn: typeof fn === 'function' ? fn : () => {}, args, every };
      timers.set(id, entry);
      if (every === null && wait === 0) {
        queued.push(id);
        immediate.port2.postMessage(0);
      }
      return id;
    };
    const advanceTo = (target) => {
      const stop = Math.max(now, target);
      for (;;) {
        let next = null;
        let nextKey = null;
        for (const [id, entry] of timers) {
          if (entry.due <= stop && (!next || entry.due < next.due || (entry.due === next.due && id < nextKey))) {
            next = entry;
            nextKey = id;
          }
        }
        if (!next) break;
        now = next.due;
        if (next.every !== null) next.due = now + Math.max(1, next.every);
        else timers.delete(nextKey);
        next.fn(...next.args);
      }
      now = stop;
    };
    const nextDue = (minDelay = 0) => {
      let best = null;
      for (const [id, entry] of timers) {
        if (entry.every === null && entry.due === now && queued.includes(id)) continue;
        if (entry.delay < minDelay) continue;
        if (best === null || entry.due < best) best = entry.due;
      }
      return best;
    };
    let streamBytes = 0;
    const isPage = Boolean(self.document);
    const originUrl = pageOrigin || (self.location?.origin && self.location.origin !== 'null' ? self.location.origin : '');
    const macroChannel = new MessageChannel();
    const macroQueue = [];
    macroChannel.port1.onmessage = () => {
      const call = macroQueue.shift();
      if (call) call();
    };
    const macrotask = (call) => {
      macroQueue.push(call);
      macroChannel.port2.postMessage(0);
    };
    const flushMacros = () => new Promise((resolve) => macrotask(() => macrotask(resolve)));
    const started = new Map();
    const awaiting = new Map();
    const settled = new Map();
    const aborted = new Map();
    const resourceSettled = new Map();
    const importStarted = new Map();
    const importDone = new Map();
    const responses = new WeakMap();
    const workerSent = new Map();
    const pageHandled = new Map();
    let handledMessages = 0;
    let pageSent = 0;
    let pendingWork = 0;
    const trackWork = (promise) => {
      if (!promise || typeof promise.then !== 'function') return promise;
      pendingWork++;
      let doneOnce = false;
      const done = () => {
        if (doneOnce) return;
        doneOnce = true;
        macrotask(() => { pendingWork--; });
      };
      promise.then(done, done);
      return promise;
    };
    const bump = (map, key, delta) => {
      const next = (map.get(key) ?? 0) + delta;
      if (next > 0) map.set(key, next);
      else map.delete(key);
    };
    const keyOf = (rawUrl) => {
      try {
        const parsed = new URL(String(rawUrl), self.location.href);
        if (parsed.protocol !== 'http:' && parsed.protocol !== 'https:') return null;
        if (originUrl && parsed.origin !== originUrl) return null;
        return parsed.pathname + parsed.search;
      } catch {
        return null;
      }
    };
    const workerKey = ownWorkerUrl ? keyOf(ownWorkerUrl) : null;
    const recordEntry = (entry) => {
      if (entry.initiatorType === 'fetch') return;
      const key = keyOf(entry.name);
      if (!key || (workerKey && key === workerKey)) return;
      macrotask(() => bump(resourceSettled, key, 1));
    };
    let observer = null;
    if (typeof PerformanceObserver === 'function') {
      try {
        observer = new PerformanceObserver((list) => {
          for (const entry of list.getEntries()) recordEntry(entry);
        });
        observer.observe({ type: 'resource', buffered: true });
      } catch {}
    }
    const trackRead = (target, promise) => {
      const record = target && responses.get(target);
      if (record) record.pendingReads.push(promise.catch(() => {}));
      return promise;
    };
    if (typeof Response === 'function') {
      for (const method of ['json', 'text', 'arrayBuffer', 'blob']) {
        const real = Response.prototype[method];
        if (typeof real === 'function') {
          Response.prototype[method] = function (...args) {
            return trackRead(this, real.apply(this, args));
          };
        }
      }
    }
    if (typeof WebAssembly === 'object') {
      for (const method of ['compile', 'instantiate', 'compileStreaming', 'instantiateStreaming']) {
        const real = WebAssembly[method];
        if (typeof real === 'function') {
          const streaming = method.endsWith('Streaming');
          WebAssembly[method] = (source, ...args) => {
            const promise = trackWork(real.call(WebAssembly, source, ...args));
            if (streaming) {
              if (typeof Response === 'function' && source instanceof Response) return trackRead(source, promise);
              if (source && typeof source.then === 'function') {
                source.then((res) => trackRead(res, promise), () => {});
              }
            }
            return promise;
          };
        }
      }
    }
    if (typeof self.crypto === 'object' && self.crypto?.subtle && typeof self.crypto.subtle.digest === 'function') {
      const realDigest = self.crypto.subtle.digest.bind(self.crypto.subtle);
      self.crypto.subtle.digest = (...args) => trackWork(realDigest(...args));
    }
    if (typeof self.createImageBitmap === 'function') {
      const realCreateImageBitmap = self.createImageBitmap.bind(self);
      self.createImageBitmap = (...args) => trackWork(realCreateImageBitmap(...args));
    }
    const wrapDevice = (device) => {
      if (device && typeof device.popErrorScope === 'function' && !device.__juiClockWrapped) {
        const realPopErrorScope = device.popErrorScope.bind(device);
        Object.defineProperty(device, '__juiClockWrapped', { value: true });
        device.popErrorScope = (...args) => trackWork(realPopErrorScope(...args));
      }
      return device;
    };
    const wrapAdapter = (adapter) => {
      if (adapter && typeof adapter.requestDevice === 'function' && !adapter.__juiClockWrapped) {
        const realRequestDevice = adapter.requestDevice.bind(adapter);
        Object.defineProperty(adapter, '__juiClockWrapped', { value: true });
        adapter.requestDevice = (...args) => trackWork(realRequestDevice(...args).then(wrapDevice));
      }
      return adapter;
    };
    if (typeof self.navigator === 'object' && self.navigator?.gpu && typeof self.navigator.gpu.requestAdapter === 'function') {
      const realRequestAdapter = self.navigator.gpu.requestAdapter.bind(self.navigator.gpu);
      self.navigator.gpu.requestAdapter = (...args) => trackWork(realRequestAdapter(...args).then(wrapAdapter));
    }
    if (typeof self.fetch === 'function') {
      const realFetch = self.fetch.bind(self);
      self.fetch = async (input, init) => {
        const raw = input && typeof input === 'object' && 'url' in input ? input.url : String(input);
        const key = keyOf(raw);
        const signal = init?.signal ?? (input && typeof input === 'object' && 'signal' in input ? input.signal : null);
        if (!key || signal?.aborted) return realFetch(input, init);
        bump(started, key, 1);
        bump(awaiting, key, 1);
        let finished = false;
        const finish = (didSettle) => {
          if (finished) return;
          finished = true;
          macrotask(() => {
            bump(awaiting, key, -1);
            bump(didSettle ? settled : aborted, key, 1);
          });
        };
        const onAbort = () => finish(false);
        if (signal) signal.addEventListener('abort', onAbort, { once: true });
        let response;
        try {
          response = await realFetch(input, init);
        } catch (error) {
          signal?.removeEventListener('abort', onAbort);
          finish(false);
          throw error;
        }
        signal?.removeEventListener('abort', onAbort);
        if (!response.ok || !response.body) {
          finish(true);
          return response;
        }
        const pendingReads = [];
        responses.set(response, { pendingReads });
        let bodyDone;
        try {
          const reader = response.clone().body.getReader();
          bodyDone = (async () => {
            for (;;) {
              const { done } = await reader.read();
              if (done) break;
            }
          })().catch(() => {});
        } catch {
          bodyDone = Promise.resolve();
        }
        bodyDone.then(async () => {
          await Promise.resolve();
          while (pendingReads.length) await Promise.all(pendingReads.splice(0));
          finish(!signal?.aborted);
        });
        return response;
      };
    }
    const addCounts = (target, source) => {
      for (const [key, count] of Object.entries(source || {})) target[key] = (target[key] ?? 0) + count;
    };
    const sumCounts = (obj) => Object.values(obj).reduce((sum, count) => sum + count, 0);
    const mergeNet = (into, part) => {
      if (!part) return;
      addCounts(into.started, part.started);
      addCounts(into.awaiting, part.awaiting);
      addCounts(into.settled, part.settled);
      addCounts(into.aborted, part.aborted);
      addCounts(into.resourceSettled, part.resourceSettled);
      addCounts(into.importStarted, part.importStarted);
      addCounts(into.importDone, part.importDone);
      addCounts(into.handledByWorker, part.handledByWorker);
      addCounts(into.pageSentByWorker, part.pageSentByWorker);
      into.pendingWork += part.pendingWork || 0;
      into.streamBytes += part.streamBytes || 0;
    };
    const readNet = async () => {
      if (observer) for (const entry of observer.takeRecords()) recordEntry(entry);
      await flushMacros();
      return {
        started: Object.fromEntries(started),
        awaiting: Object.fromEntries(awaiting),
        settled: Object.fromEntries(settled),
        aborted: Object.fromEntries(aborted),
        resourceSettled: Object.fromEntries(resourceSettled),
        importStarted: Object.fromEntries(importStarted),
        importDone: Object.fromEntries(importDone),
        handledByWorker: isPage ? {} : { [workerId]: handledMessages },
        pageSentByWorker: isPage ? {} : { [workerId]: pageSent },
        pendingWork,
        streamBytes,
      };
    };
    if (!isPage) {
      if (typeof self.postMessage === 'function') {
        const realPostMessage = self.postMessage.bind(self);
        self.postMessage = (...args) => {
          pageSent++;
          return realPostMessage(...args);
        };
      }
      let userOnMessage = null;
      let proto = self;
      let descriptor = null;
      while (proto && !(descriptor = Object.getOwnPropertyDescriptor(proto, 'onmessage'))) {
        proto = Object.getPrototypeOf(proto);
      }
      if (descriptor?.set) {
        Object.defineProperty(self, 'onmessage', {
          configurable: true,
          get: () => userOnMessage,
          set: (fn) => {
            userOnMessage = fn;
            const wrapped = typeof fn === 'function' ? (event) => {
              try {
                return fn.call(self, event);
              } finally {
                handledMessages++;
              }
            } : fn;
            descriptor.set.call(self, wrapped);
          },
        });
      }
    }
    const channel = new BroadcastChannel(name);
    const workerId = isPage ? 0 : fixedId;
    const live = new Set();
    const loadedWorkers = new Set();
    const pendingAcks = new Map();
    const workerDone = new Map();
    const settleAck = (id, from, due, bytes, net) => {
      const waiting = pendingAcks.get(id);
      if (!waiting) return;
      if (due !== undefined && due !== null && (waiting.due === null || due < waiting.due)) waiting.due = due;
      if (bytes !== undefined && bytes !== null) waiting.bytes += bytes;
      if (net) mergeNet(waiting.net, net);
      waiting.left.delete(from);
      if (!waiting.left.size) {
        pendingAcks.delete(id);
        waiting.resolve({ due: waiting.due, bytes: waiting.bytes, net: waiting.net });
      }
    };
    const dropWorker = (id) => {
      live.delete(id);
      loadedWorkers.delete(id);
      for (const ackId of [...pendingAcks.keys()]) settleAck(ackId, id);
    };
    const sendToWorkers = (message) => {
      const emptyNet = {
        started: {},
        awaiting: {},
        settled: {},
        aborted: {},
        resourceSettled: {},
        importStarted: {},
        importDone: {},
        handledByWorker: {},
        pageSentByWorker: {},
        pendingWork: 0,
        streamBytes: 0,
      };
      if (!live.size) return Promise.resolve({ due: null, bytes: 0, net: emptyNet });
      const id = ++seq;
      return new Promise((resolve) => {
        pendingAcks.set(id, { left: new Set(live), resolve, due: null, bytes: 0, net: emptyNet });
        channel.postMessage({ ...message, seq: id });
      });
    };
    channel.onmessage = ({ data }) => {
      if (isPage) {
        if (data.type === 'hello') {
          if (!data.dead) {
            live.add(data.from);
            channel.postMessage({ type: 'set', seq: 0, to: now });
          }
        } else if (data.type === 'workerLoaded') {
          loadedWorkers.add(data.from);
          workerDone.get(data.from)?.(true);
        } else if (data.type === 'ack') {
          settleAck(data.seq, data.from, data.due, data.bytes, data.net);
        }
        return;
      }
      if (data.type === 'set') advanceTo(data.to);
      else if (data.type === 'advance') {
        advanceTo(data.to);
        channel.postMessage({ type: 'ack', seq: data.seq, from: workerId });
      } else if (data.type === 'due') {
        channel.postMessage({ type: 'ack', seq: data.seq, from: workerId, due: nextDue(data.minDelay ?? 0) });
      } else if (data.type === 'streamBytes') {
        channel.postMessage({ type: 'ack', seq: data.seq, from: workerId, bytes: streamBytes });
      } else if (data.type === 'netState') {
        readNet().then((net) => channel.postMessage({ type: 'ack', seq: data.seq, from: workerId, net }));
      }
    };
    if (typeof self.WritableStream === 'function') {
      const RealWritableStream = self.WritableStream;
      self.WritableStream = class extends RealWritableStream {
        constructor(underlyingSink, strategy) {
          const write = underlyingSink?.write;
          super(underlyingSink && write ? {
            ...underlyingSink,
            write(chunk, controller) {
              const result = write.call(this, chunk, controller);
              streamBytes += chunk?.byteLength || 0;
              return result;
            },
          } : underlyingSink, strategy);
        }
      };
    }
    Object.defineProperty(self.performance, 'timeOrigin', { configurable: true, get: () => baseOrigin });
    Object.defineProperty(self.performance, 'now', { configurable: true, writable: true, value: () => now });
    if (typeof Event === 'function') Object.defineProperty(Event.prototype, 'timeStamp', { configurable: true, get: () => now });
    self.setTimeout = (fn, delay = 0, ...args) => schedule(fn, delay, args, null);
    self.setInterval = (fn, delay = 0, ...args) => schedule(fn, delay, args, Math.max(0, Number(delay) || 0));
    self.clearTimeout = (id) => { timers.delete(id); };
    self.clearInterval = (id) => { timers.delete(id); };
    if (typeof AbortSignal === 'function') {
      AbortSignal.timeout = (delay) => {
        const controller = new AbortController();
        schedule(() => controller.abort(new DOMException('signal timed out', 'TimeoutError')), delay, [], null);
        return controller.signal;
      };
    }
    const clockApi = {
      now: () => now,
      workers: () => live.size,
      async advanceTo(target) {
        const dest = Math.max(now, target);
        advanceTo(dest);
        await sendToWorkers({ type: 'advance', to: dest });
        advanceTo(dest);
        return now;
      },
      async advance(ms) {
        return clockApi.advanceTo(now + Math.max(0, Number(ms) || 0));
      },
      async nextDue(minDelay = 0) {
        const own = nextDue(minDelay);
        const { due: fromWorkers } = await sendToWorkers({ type: 'due', minDelay });
        if (fromWorkers === null) return own;
        if (own === null) return fromWorkers;
        return Math.min(own, fromWorkers);
      },
      async advanceNext(minDelay = 0) {
        const due = await clockApi.nextDue(minDelay);
        if (due === null) return null;
        return clockApi.advanceTo(due);
      },
      async streamBytes() {
        const { bytes } = await sendToWorkers({ type: 'streamBytes' });
        return streamBytes + bytes;
      },
      async netState() {
        const total = {
          started: {},
          awaiting: {},
          settled: {},
          aborted: {},
          resourceSettled: {},
          importStarted: {},
          importDone: {},
          handledByWorker: {},
          pageSentByWorker: {},
          pendingWork: 0,
          streamBytes: 0,
        };
        const { net: fromWorkers } = await sendToWorkers({ type: 'netState' });
        mergeNet(total, fromWorkers);
        mergeNet(total, await readNet());
        let pendingWorkerMessages = 0;
        let pendingPageMessages = 0;
        for (const id of live) {
          if (loadedWorkers.has(id)) {
            const sentCount = workerSent.get(id) ?? 0;
            const handledCount = total.handledByWorker[id] ?? 0;
            if (sentCount > handledCount) pendingWorkerMessages += sentCount - handledCount;
          }
          const replySent = total.pageSentByWorker[id] ?? 0;
          const replyHandled = pageHandled.get(id) ?? 0;
          if (replySent > replyHandled) pendingPageMessages += replySent - replyHandled;
        }
        return {
          started: total.started,
          awaiting: total.awaiting,
          settled: total.settled,
          aborted: total.aborted,
          resourceSettled: total.resourceSettled,
          importStarted: total.importStarted,
          importDone: total.importDone,
          streamBytes: total.streamBytes,
          pendingWorkerMessages,
          pendingPageMessages,
          pendingWork: total.pendingWork,
          totalStarted: sumCounts(total.started),
          totalAwaiting: sumCounts(total.awaiting),
          totalSettled: sumCounts(total.settled),
          totalAborted: sumCounts(total.aborted),
          totalResourceSettled: sumCounts(total.resourceSettled),
          totalImportStarted: sumCounts(total.importStarted),
          totalImportDone: sumCounts(total.importDone),
          workers: live.size,
        };
      },
      trackImport(url, load) {
        const key = keyOf(url);
        if (!key) return load();
        bump(started, key, 1);
        bump(awaiting, key, 1);
        bump(importStarted, key, 1);
        let finished = false;
        const finish = () => {
          if (finished) return;
          finished = true;
          macrotask(() => {
            bump(awaiting, key, -1);
            bump(importDone, key, 1);
          });
        };
        let promise;
        try {
          promise = load();
        } catch (error) {
          finish();
          throw error;
        }
        promise.then(finish, finish);
        return promise;
      },
      noteLoaded() {
        if (!isPage) channel.postMessage({ type: 'workerLoaded', from: workerId });
      },
    };
    self.__juiClock = clockApi;
    if (isPage) {
      const RealWorker = self.Worker;
      const msgDescriptor = Object.getOwnPropertyDescriptor(RealWorker.prototype, 'onmessage');
      const deadIds = new Set();
      const realOnHello = channel.onmessage;
      channel.onmessage = (event) => {
        if ((event.data.type === 'hello' || event.data.type === 'workerLoaded') && deadIds.has(event.data.from)) return;
        realOnHello(event);
      };
      self.Worker = class extends RealWorker {
        constructor(url, options) {
          const id = nextWorker++;
          const wKey = keyOf(url);
          if (wKey) {
            bump(started, wKey, 1);
            bump(awaiting, wKey, 1);
          }
          let finished = false;
          const finishWorker = (didSettle) => {
            if (finished) return;
            finished = true;
            workerDone.delete(id);
            if (wKey) {
              macrotask(() => {
                bump(awaiting, wKey, -1);
                bump(didSettle ? settled : aborted, wKey, 1);
              });
            }
          };
          workerDone.set(id, finishWorker);
          const boot = `(${bootClock.toString()})(${JSON.stringify(name)}, ${JSON.stringify(baseOrigin)}, ${now}, ${id}, ${JSON.stringify(originUrl)}, ${JSON.stringify(String(url))});`;
          const bootUrl = URL.createObjectURL(new Blob([boot], { type: 'text/javascript' }));
          const entry = `import ${JSON.stringify(bootUrl)};\nimport ${JSON.stringify(String(url))};\nself.__juiClock.noteLoaded();\n`;
          const entryUrl = URL.createObjectURL(new Blob([entry], { type: 'text/javascript' }));
          super(entryUrl, options);
          this.__clockWorkerId = id;
          this.__clockUrls = [bootUrl, entryUrl];
          this.__finishWorker = finishWorker;
          if (msgDescriptor?.set) {
            let userOnMessage = null;
            Object.defineProperty(this, 'onmessage', {
              configurable: true,
              get: () => userOnMessage,
              set: (fn) => {
                userOnMessage = fn;
                const wrapped = typeof fn === 'function' ? (event) => {
                  try {
                    return fn.call(this, event);
                  } finally {
                    if (!deadIds.has(id)) pageHandled.set(id, (pageHandled.get(id) ?? 0) + 1);
                  }
                } : fn;
                msgDescriptor.set.call(this, wrapped);
              },
            });
          }
          this.addEventListener('error', () => { deadIds.add(id); dropWorker(id); workerSent.delete(id); pageHandled.delete(id); finishWorker(true); }, { once: true });
        }
        postMessage(message, transfer) {
          workerSent.set(this.__clockWorkerId, (workerSent.get(this.__clockWorkerId) ?? 0) + 1);
          if (transfer === undefined) return super.postMessage(message);
          return super.postMessage(message, transfer);
        }
        terminate() {
          deadIds.add(this.__clockWorkerId);
          dropWorker(this.__clockWorkerId);
          workerSent.delete(this.__clockWorkerId);
          pageHandled.delete(this.__clockWorkerId);
          this.__finishWorker(false);
          for (const blobUrl of this.__clockUrls) URL.revokeObjectURL(blobUrl);
          super.terminate();
        }
      };
    } else {
      channel.postMessage({ type: 'hello', from: workerId });
    }
  }
  return `(${bootClock.toString()})(${JSON.stringify(channelName)}, ${JSON.stringify(origin)}, ${Number(initialNow)}, ${Number(assignedId)}, ${JSON.stringify(siteOrigin)}, ${JSON.stringify(workerScriptUrl)});`;
}

export async function installClock(session, { origin = 1766000000000, channel = 'jui-test-clock' } = {}) {
  const source = clockSource(channel, origin, 0, 0);
  await session.send('Page.addScriptToEvaluateOnNewDocument', { source });
  return {
    now: () => evaluate(session, 'self.__juiClock.now()'),
    advance: (ms) => evaluate(session, `self.__juiClock.advance(${Number(ms)})`),
    advanceTo: (target) => evaluate(session, `self.__juiClock.advanceTo(${Number(target)})`),
    nextDue: (minDelay = 0) => evaluate(session, `self.__juiClock.nextDue(${Number(minDelay)})`),
    advanceNext: (minDelay = 0) => evaluate(session, `self.__juiClock.advanceNext(${Number(minDelay)})`),
    streamBytes: () => evaluate(session, 'self.__juiClock.streamBytes()'),
    netState: () => evaluate(session, 'self.__juiClock.netState()'),
    workers: () => evaluate(session, 'self.__juiClock.workers()'),
  };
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
