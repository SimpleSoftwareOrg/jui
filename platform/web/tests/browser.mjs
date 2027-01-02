import { spawn } from 'node:child_process';
import { mkdir, readFile, rm } from 'node:fs/promises';
import { createServer } from 'node:http';
import { createSecureServer } from 'node:http2';
import { dirname, extname, join, normalize } from 'node:path';
import { existsSync, realpathSync } from 'node:fs';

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

// `cacheable` answers as a static host does (GitHub Pages: ten minutes), where the default makes every load fetch anew
// but for the files named by their content, which a browser keeps; `server.fresh`: those too.
// `tls` ({ key, cert }) serves HTTPS with HTTP/2, as a static host does: HTTP/1.1 holds a browser to six requests at once. A test may set
// server.absent (what answers 404) and server.before (awaited before a file is answered: a promise holds it back).
export function serve(root, { cacheable = false, tls = null } = {}) {
  const requests = [];
  const posts = new Map();
  const answer = async (request, response) => {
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
    if (server.absent?.test(url)) { response.writeHead(404); response.end(); return; }
    try {
      await server.before?.(url);
      const body = await readFile(path);
      response.writeHead(200, { 'content-type': types[extname(path)] || 'application/octet-stream', 'cache-control': !server.fresh && /\.[0-9a-f]{12}\.wasm$/.test(path) ? 'public, max-age=31536000, immutable' : cacheable ? 'max-age=600' : 'no-store',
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
  server.posts = posts;
  return new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve(server)));
}

const ended = (chrome) => chrome.exitCode !== null || chrome.signalCode !== null;

// Chrome ends with the run, also when the run is cut off.
function endWith(chrome) {
  process.once('exit', () => chrome.kill('SIGKILL'));
  for (const signal of ['SIGINT', 'SIGTERM']) process.once(signal, () => process.exit(1));
}

export const outerWait = 60000;

// For a wait that nothing else can end when the browser hangs: what is waited for comes by itself and never because of this, and a run that gets
// here is red, or asks a browser that did not start once more. Gives what takes the guard away.
export function hangGuard(milliseconds, hangs) {
  const timer = setTimeout(hangs, milliseconds);
  return () => clearTimeout(timer);
}

// Where Chrome listens, as it says itself on its stderr.
function listens(chrome) {
  let said = '';
  return new Promise((resolve) => {
    const hears = (text) => {
      said += text;
      const [, url] = /^DevTools listening on (ws:\S+)\s/m.exec(said) ?? [];
      if (!url) return;
      chrome.stderr.off('data', hears);
      resolve(url);
    };
    chrome.stderr.on('data', hears);
  });
}

function connect(url) {
  const socket = new WebSocket(url);
  const pending = new Map();
  const events = [];
  const waiters = [];
  const listeners = [];
  let next = 1;
  socket.onmessage = (message) => {
    const data = JSON.parse(message.data);
    if (data.id && pending.has(data.id)) { pending.get(data.id).resolve(data); pending.delete(data.id); } else {
      events.push(data);
      for (const listener of listeners) listener(data);
      for (let index = waiters.length - 1; index >= 0; index--) {
        if (waiters[index].method === data.method && events.length - 1 >= waiters[index].from) {
          const [waiter] = waiters.splice(index, 1);
          waiter.release();
          waiter.resolve(data);
        }
      }
    }
  };
  // `sessionId`: a worker the browser has attached (Target.setAutoAttach, flat) in place of the page.
  const send = (method, params = {}, sessionId = undefined) => new Promise((resolve) => {
    const id = next++;
    pending.set(id, { resolve, call: `${method} ${params.expression ?? ''}`.trim().slice(0, 160), since: Date.now() });
    socket.send(JSON.stringify({ id, method, params, sessionId }));
  });
  const unanswered = () => [...pending.values()].map(({ call, since }) => `${call} (${Math.round((Date.now() - since) / 1000)} s)`).join('; ') || 'nothing';
  const waitEvent = (method, from = 0, what = method) => {
    const seen = events.slice(from).find((event) => event.method === method);
    if (seen) return Promise.resolve(seen);
    return new Promise((resolve, reject) => {
      const waiter = { method, from, resolve, release: hangGuard(outerWait, () => {
        const at = waiters.indexOf(waiter);
        if (at >= 0) waiters.splice(at, 1);
        reject(new Error(`hung: ${what}: unanswered: ${unanswered()}`));
      }) };
      waiters.push(waiter);
    });
  };
  const close = () => {
    for (const waiter of waiters.splice(0)) waiter.release();
    socket.close();
  };
  return new Promise((resolve, reject) => {
    socket.onopen = () => resolve({ send, events, listeners, unanswered, waitEvent, close, calls: () => next - 1 });
    socket.onerror = () => reject(new Error(`chrome takes no connection at ${url}`));
  });
}

// The page of a Chrome that has just started; null when it ends before it has one, or hangs on the way, whatever the way is then waiting for.
function opens(chrome) {
  return new Promise((resolve) => {
    const ends = (session) => { release(); chrome.off('exit', gone); resolve(session); };
    const gone = () => ends(null);
    const release = hangGuard(outerWait, gone);
    chrome.once('exit', gone);
    listens(chrome).then(firstPage).then(ends, ({ message }) => { chrome.log.push(message); gone(); });
  });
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
    const session = await opens(chrome);
    // Printed for every start: what a day of CI logs says a start limit can be.
    if (session) {
      console.log(`browser: chrome started in ${Date.now() - asked} ms`);
      return { chrome, session };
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

// Chrome may listen before it has its page: it tells of each target, those that are there already too.
async function firstPage(url) {
  const browser = await connect(url);
  const first = browser.waitEvent('Target.targetCreated', 0, 'the first page of the browser').finally(browser.close);
  browser.send('Target.setDiscoverTargets', { discover: true, filter: [{ type: 'page' }] });
  const { params } = await first;
  return connect(`${new URL(url).origin}/devtools/page/${params.targetInfo.targetId}`);
}

export async function launch(profile, icd, more = []) {
  const driver = webgl ? bundledSwiftshader() : icd;
  const pinned = driver ? { VK_DRIVER_FILES: driver, VK_ICD_FILENAMES: driver } : {};
  // With a session bus Chrome moves itself into a scope of the desktop's, out of the caller's memory limit.
  const env = { ...process.env, ...pinned, LIBGL_ALWAYS_SOFTWARE: '1', DBUS_SESSION_BUS_ADDRESS: 'disabled:' };
  const flags = [...chromeFlags, ...(webgl ? withoutWebgpu : webgpuFlags), ...more];
  const { chrome, session } = await startChrome(profile, env, flags);
  await session.send('Runtime.enable');
  await session.send('Log.enable');
  await session.send('Page.enable');
  const { result: version } = await session.send('Browser.getVersion');
  return { chrome, session, version: version.product };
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

async function answered(session, expression, deadline, what, asHung = false) {
  let release;
  const prefix = asHung ? `hung: ${what}` : `timeout waiting for ${what}`;
  const late = new Promise((resolve, reject) => { release = hangGuard(Math.max(1000, deadline - Date.now()), () => reject(new Error(`${prefix}: the page does not answer; unanswered: ${session.unanswered?.() ?? String(expression).slice(0, 160)}`))); });
  const work = typeof expression === 'function' ? expression() : evaluate(session, expression);
  return Promise.race([work, late]).finally(release);
}

// The page's next frame, in which something may have changed. A page out of sight has none, and one that is only being opened gives no answer: there
// the next question comes when what the browser has said meanwhile was heard.
async function waitFrame(session, deadline, what) {
  const waited = await answered(session, `(() => {
    const raf = self.__juiClock?.realRaf ?? (typeof requestAnimationFrame === 'function' ? requestAnimationFrame : null);
    return raf && !document.hidden ? new Promise((resolve) => {
      function juiStepFrame() { resolve(true); }
      raf(juiStepFrame);
    }) : false;
  })()`, deadline, what, true);
  if (!waited) await new Promise((next) => { setImmediate(next); });
}

const outermost = () => Date.now() + outerWait;
export async function nextFrames(session, count = 1) {
  for (let each = 0; each < count; each++) await waitFrame(session, outermost(), 'the next frame of the page');
}

// Asks again until the answer holds, after `next` each time (a new frame of the page), and gives the last answer. The guard ends only a wait for what never
// comes; who asked says then what was missing.
export async function askedUntil(next, read, holds, milliseconds) {
  let late = false;
  const release = hangGuard(milliseconds, () => { late = true; });
  try {
    let answer = await read();
    while (!holds(answer) && !late) {
      await next();
      answer = await read();
    }
    return answer;
  } finally {
    release();
  }
}

export async function frames(session, count = 1) {
  if (count <= 0) return true;
  return answered(session, `new Promise((resolve) => {
    let left = ${count};
    function juiStepFrame() { if (--left > 0) requestAnimationFrame(juiStepFrame); else resolve(true); }
    requestAnimationFrame(juiStepFrame);
  })`, outermost(), `${count} frames`, true);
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
  const check = () => answered(session, expression, hard, what, asHung);
  while (Date.now() < deadline) {
    const value = await check();
    if (value) return value;
    const progress = await answered(session, pageProgress, hard, what, asHung);
    if (seen !== undefined && progress !== seen) deadline = Math.min(Date.now() + milliseconds, started + Math.max(outer, milliseconds));
    seen = progress;
    await waitFrame(session, hard, what);
  }
  const last = await answered(session, expression, Date.now() + milliseconds, what, asHung);
  if (last) return last;
  const error = consoleEvents(session).filter((line) => /^(error|exception|assert)\b/.test(line)).at(-1) ?? 'none';
  const state = await answered(session, pageState, Date.now() + 5000, what, asHung);
  throw new Error(asHung ? `hung: ${what}: ${state}, last console error: ${error}`
    : `timeout waiting for ${what} after ${Date.now() - started} ms: ${state}, last console error: ${error}`);
}

function clockSource(channelName, origin, initialNow, assignedId, ownFrames, a11yStep = 0, workerOrigins = false, lateFiles = false, whole = false) {
  function bootClock(name, baseOrigin, startNow, fixedId, stepFrames, a11yNowStep = 0, ownOrigins = false, filesWait = false, wholeClock = false) {
    // A worker counts from its own start when `ownOrigins` says so: `born` is that moment on the page's clock, which `now` is everywhere.
    const born = ownOrigins && !self.document ? startNow : 0;
    let now = startNow;
    let frameBase = startNow;
    let frameIndex = 0;
    let nextId = 1;
    let nextRafId = 1;
    let nextWorker = 1;
    let seq = 0;
    let pendingAsync = 0;
    let inRaf = 0;
    let timerFires = 0;
    let a11yCalls = 0;
    let sentToPage = 0;
    let handledFromPage = 0;
    let portSent = 0;
    let portHandled = 0;
    let changeSeq = 0;
    let eventTime = null;
    const timers = new Map();
    const rafCallbacks = new Map();
    const ringWaits = new Set();
    const dirtyGlContexts = new Set();
    const isPage = Boolean(self.document);
    const channel = new BroadcastChannel(name);
    const workerId = isPage ? 0 : fixedId;
    const live = new Set();
    const pendingWorkers = new Set();
    const workerUrls = new Map();
    const deadIds = new Set();
    const sentToWorker = new Map();
    const handledFromWorker = new Map();
    const pendingAcks = new Map();
    const pendingProbes = new Map();
    const changeWaiters = [];
    const seenPorts = new WeakSet();
    // With `lateFiles` each end of the page's channels is counted by itself. Of a pair the numbers are n and n ^ 1; a worker knows an end by its place
    // among those it was handed, whose numbers are in `handed`.
    const ends = new Map();
    const handed = new Map();
    const countEnds = (ports) => { for (const port of ports) ends.set(port, { number: ends.size, sent: 0, handled: 0, heard: false }); };
    const listEnds = () => [...ends.values()].map((end) => ({ ...end }));
    const closedPorts = new WeakSet();
    const realPortPost = typeof self.MessagePort === 'function' ? self.MessagePort.prototype.postMessage : null;
    const realPortOnMessage = typeof self.MessagePort === 'function' ? Object.getOwnPropertyDescriptor(self.MessagePort.prototype, 'onmessage') : null;
    const realAddListener = typeof self.EventTarget === 'function' ? self.EventTarget.prototype.addEventListener : null;
    const realRaf = typeof self.requestAnimationFrame === 'function' ? self.requestAnimationFrame.bind(self) : null;
    const realGlFinish = stepFrames && typeof self.WebGL2RenderingContext === 'function' ? self.WebGL2RenderingContext.prototype.finish : null;
    const realAtomicsLoad = stepFrames && typeof self.Atomics === 'object' && typeof self.Atomics.load === 'function' ? self.Atomics.load.bind(self.Atomics) : null;
    const realAtomicsWaitAsync = stepFrames && typeof self.Atomics === 'object' && typeof self.Atomics.waitAsync === 'function' ? self.Atomics.waitAsync.bind(self.Atomics) : null;
    const hasPendingRing = () => {
      for (const entry of ringWaits) {
        if (realAtomicsLoad(entry.control, entry.index) !== entry.expected) return true;
      }
      return false;
    };
    const flushGl = () => {
      if (!realGlFinish || !dirtyGlContexts.size) return;
      const pending = [...dirtyGlContexts];
      dirtyGlContexts.clear();
      for (const gl of pending) {
        if (!gl.isContextLost?.()) realGlFinish.call(gl);
      }
    };
    const setRawOnMessage = (port, handler) => {
      if (realPortOnMessage?.set) realPortOnMessage.set.call(port, handler);
      else port.onmessage = handler;
    };
    const postRaw = (port, value) => {
      if (realPortPost) realPortPost.call(port, value);
      else port.postMessage(value);
    };
    const notifyState = () => {
      if (isPage) {
        changeSeq += 1;
        while (changeWaiters.length) changeWaiters.shift()();
      } else if (stepFrames && pendingAsync === 0 && inRaf === 0) {
        channel.postMessage({ type: 'change', from: workerId });
      }
    };
    const waitChange = (seen) => (changeSeq !== seen ? Promise.resolve() : new Promise((resolve) => { changeWaiters.push(resolve); }));
    const flushChannel = stepFrames ? new MessageChannel() : null;
    const flushQueue = [];
    if (flushChannel) {
      setRawOnMessage(flushChannel.port1, function juiClockOnFlush() {
        const callback = flushQueue.shift();
        callback?.();
      });
    }
    const afterMicrotasks = (callback) => {
      flushQueue.push(callback);
      postRaw(flushChannel.port2, 0);
    };
    const waitMicrotasks = () => new Promise((resolve) => afterMicrotasks(resolve));
    const immediate = new MessageChannel();
    const queued = [];
    setRawOnMessage(immediate.port1, function juiClockOnImmediate() {
      const id = queued.shift();
      const entry = timers.get(id);
      try {
        if (entry) {
          timers.delete(id);
          timerFires += 1;
          entry.fn(...entry.args);
        }
      } finally {
        if (stepFrames) {
          afterMicrotasks(function juiClockOnImmediateDone() {
            pendingAsync -= 1;
            notifyState();
          });
        }
      }
    });
    const schedule = (fn, delay, args, every) => {
      const wait = Math.max(0, Number(delay) || 0);
      const id = nextId++;
      const entry = { due: now + wait, delay: wait, fn: typeof fn === 'function' ? fn : () => {}, args, every, mirror: wholeClock && isPage && wait > 0 && /\/a11y\.js/.test(new Error().stack) };
      timers.set(id, entry);
      if (every === null && wait === 0) {
        if (stepFrames) pendingAsync += 1;
        queued.push(id);
        postRaw(immediate.port2, 0);
      }
      return id;
    };
    const advanceTo = (target) => {
      const stop = Math.max(now, target);
      if (a11yNowStep > 0) a11yCalls = 0;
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
        now = Math.max(now, next.due);
        if (next.every !== null) next.due = now + Math.max(1, next.every);
        else timers.delete(nextKey);
        timerFires += 1;
        next.fn(...next.args);
      }
      now = stop;
    };
    const runRaf = (stamp) => {
      const batch = [...rafCallbacks.values()];
      rafCallbacks.clear();
      for (const entry of batch) {
        if (entry.active) entry.fn(stamp - born);
      }
    };
    const listTimers = () => [...timers.values()].map((entry) => ({ from: workerId, due: entry.due, delay: entry.delay, repeat: entry.every !== null }));
    let undrawn = 0; // pictures that the graphics have since the last time something was drawn
    const localState = () => {
      const ringPending = hasPendingRing();
      if (pendingAsync === 0 && inRaf === 0 && !ringPending) flushGl();
      return {
        from: workerId,
        sentToPage,
        handledFromPage,
        portSent,
        portHandled,
        ends: listEnds(),
        pendingAsync,
        inRaf,
        ringPending,
        pendingRaf: rafCallbacks.size,
        undrawn,
        timers: listTimers(),
      };
    };
    const settleAck = (id, from) => {
      const waiting = pendingAcks.get(id);
      if (!waiting) return;
      waiting.left.delete(from);
      if (!waiting.left.size) {
        pendingAcks.delete(id);
        waiting.resolve();
      }
    };
    const settleProbe = (id, from, state) => {
      const waiting = pendingProbes.get(id);
      if (!waiting) return;
      if (state) waiting.states.set(from, state);
      waiting.left.delete(from);
      if (!waiting.left.size) {
        pendingProbes.delete(id);
        waiting.resolve(waiting.states);
      }
    };
    const dropWorker = (id) => {
      deadIds.add(id);
      live.delete(id);
      pendingWorkers.delete(id);
      workerUrls.delete(id);
      sentToWorker.delete(id);
      handledFromWorker.delete(id);
      for (const ackId of [...pendingAcks.keys()]) settleAck(ackId, id);
      for (const probeId of [...pendingProbes.keys()]) settleProbe(probeId, id, null);
      notifyState();
    };
    const sendToWorkers = (message) => {
      if (!live.size) return Promise.resolve();
      const id = ++seq;
      return new Promise((resolve) => {
        pendingAcks.set(id, { left: new Set(live), resolve });
        channel.postMessage({ ...message, seq: id });
      });
    };
    const probeWorkers = () => {
      if (!live.size) return Promise.resolve(new Map());
      const id = ++seq;
      return new Promise((resolve) => {
        pendingProbes.set(id, { left: new Set(live), states: new Map(), resolve });
        channel.postMessage({ type: 'probe', seq: id });
      });
    };
    const takeSnapshot = async () => {
      await waitMicrotasks();
      const workerStates = await probeWorkers();
      const ringPending = hasPendingRing();
      if (pendingAsync === 0 && inRaf === 0 && !ringPending) flushGl();
      const pageState = {
        liveIds: [...live].sort((first, second) => first - second),
        pendingWorkerCount: pendingWorkers.size,
        pendingAsync,
        inRaf,
        ringPending,
        timerFires,
        portSent,
        portHandled,
        ends: [listEnds(), ...[...workerStates].map(([id, { ends: held }]) => held.map((end) => ({ ...end, number: handed.get(id)[end.number] })))].flat(),
        sentToWorker: new Map(sentToWorker),
        handledFromWorker: new Map(handledFromWorker),
        pendingRaf: rafCallbacks.size,
        undrawn,
        timers: listTimers(),
      };
      return { pageState, workerStates };
    };
    const isIdle = ({ pageState, workerStates }) => {
      if ((pageState.pendingWorkerCount && !filesWait) || pageState.pendingAsync || pageState.inRaf || pageState.ringPending) return false;
      if (workerStates.size !== pageState.liveIds.length) return false;
      let totalPortSent = pageState.portSent;
      let totalPortHandled = pageState.portHandled;
      for (const id of pageState.liveIds) {
        const state = workerStates.get(id);
        if (!state || state.pendingAsync || state.inRaf || state.ringPending) return false;
        if ((pageState.sentToWorker.get(id) ?? 0) !== state.handledFromPage) return false;
        if (state.sentToPage !== (pageState.handledFromWorker.get(id) ?? 0)) return false;
        totalPortSent += state.portSent;
        totalPortHandled += state.portHandled;
      }
      const sentTo = (number) => pageState.ends.reduce((sum, end) => sum + (end.number === (number ^ 1) ? end.sent : 0), 0);
      return totalPortSent === totalPortHandled && pageState.ends.every(({ number, heard, handled }) => !heard || handled >= sentTo(number));
    };
    const sameSnapshot = (first, second) => {
      if (!first || !second) return false;
      const pageA = first.pageState;
      const pageB = second.pageState;
      if (pageA.portSent !== pageB.portSent || pageA.portHandled !== pageB.portHandled || pageA.timerFires !== pageB.timerFires) return false;
      if (JSON.stringify(pageA.ends) !== JSON.stringify(pageB.ends)) return false;
      if (pageA.liveIds.length !== pageB.liveIds.length) return false;
      for (let index = 0; index < pageA.liveIds.length; index++) {
        const id = pageA.liveIds[index];
        if (id !== pageB.liveIds[index]) return false;
        if ((pageA.sentToWorker.get(id) ?? 0) !== (pageB.sentToWorker.get(id) ?? 0)) return false;
        if ((pageA.handledFromWorker.get(id) ?? 0) !== (pageB.handledFromWorker.get(id) ?? 0)) return false;
        const workerA = first.workerStates.get(id);
        const workerB = second.workerStates.get(id);
        if (!workerA || !workerB) return false;
        if (workerA.sentToPage !== workerB.sentToPage || workerA.handledFromPage !== workerB.handledFromPage) return false;
        if (workerA.portSent !== workerB.portSent || workerA.portHandled !== workerB.portHandled) return false;
      }
      return true;
    };
    const summaryOf = ({ pageState, workerStates }) => {
      let { pendingRaf, undrawn: pictures } = pageState;
      const allTimers = [...pageState.timers];
      for (const id of pageState.liveIds) {
        const state = workerStates.get(id);
        pendingRaf += state.pendingRaf;
        pictures += state.undrawn;
        allTimers.push(...state.timers);
      }
      return { now, pendingRaf, undrawn: pictures, timers: allTimers, timerFires: pageState.timerFires, workers: [...workerUrls.values()] };
    };
    const waitIdle = async () => {
      let prev = null;
      for (;;) {
        const seen = changeSeq;
        const snap = await takeSnapshot();
        if (!isIdle(snap)) {
          prev = null;
          await waitChange(seen);
          continue;
        }
        if (sameSnapshot(prev, snap)) return summaryOf(snap);
        prev = snap;
      }
    };
    channel.onmessage = function juiClockOnChannel({ data }) {
      if (isPage) {
        if (data.type === 'hello') {
          if (!deadIds.has(data.from)) {
            pendingWorkers.delete(data.from);
            live.add(data.from);
            channel.postMessage({ type: 'set', seq: 0, to: now });
            notifyState();
          }
        } else if (data.type === 'ack') {
          settleAck(data.seq, data.from);
        } else if (data.type === 'state') {
          settleProbe(data.seq, data.from, data);
        } else if (data.type === 'change') {
          if (!deadIds.has(data.from)) notifyState();
        }
        return;
      }
      if (data.type === 'set') {
        advanceTo(data.to);
        frameBase = now;
        frameIndex = 0;
      } else if (data.type === 'advance') {
        advanceTo(data.to);
        frameBase = now;
        frameIndex = 0;
        channel.postMessage({ type: 'ack', seq: data.seq, from: workerId });
      } else if (data.type === 'frame') {
        inRaf += 1;
        try {
          if (data.before) now = Math.max(now, data.to);
          else advanceTo(data.to);
          runRaf(data.to);
          if (data.before) advanceTo(data.to);
        } finally {
          afterMicrotasks(function juiClockOnFrameDone() {
            inRaf -= 1;
            notifyState();
            channel.postMessage({ type: 'ack', seq: data.seq, from: workerId });
          });
        }
      } else if (data.type === 'probe') {
        channel.postMessage({ type: 'state', seq: data.seq, ...localState() });
      }
    };
    Object.defineProperty(self.performance, 'timeOrigin', { configurable: true, get: () => baseOrigin + born });
    Object.defineProperty(self.performance, 'now', {
      configurable: true,
      writable: true,
      value: () => {
        if (a11yNowStep > 0) {
          const caller = (new Error().stack || '').split('\n')[2] || '';
          if (/\/a11y\.js(?:\?|:|$)/.test(caller)) {
            const stamp = (eventTime ?? now) + a11yCalls * a11yNowStep;
            a11yCalls += 1;
            return stamp;
          }
        }
        return (eventTime ?? now) - born;
      },
    });
    if (typeof Event === 'function') Object.defineProperty(Event.prototype, 'timeStamp', { configurable: true, get: () => (eventTime ?? now) - born });
    const stampEvents = (items, stamp) => Array.from(items || [], (item) => {
      if (item && typeof item === 'object') {
        Object.defineProperty(item, 'timeStamp', { configurable: true, get: () => stamp });
      }
      return item;
    });
    if (typeof self.PointerEvent === 'function') {
      for (const method of ['getCoalescedEvents', 'getPredictedEvents']) {
        const realMethod = self.PointerEvent.prototype[method];
        if (typeof realMethod === 'function') {
          self.PointerEvent.prototype[method] = function () {
            return stampEvents(realMethod.call(this), (eventTime ?? now) - born);
          };
        }
      }
    }
    const eventCounts = Object.create(null);
    const eventWaiters = [];
    const checkEventWaiters = () => {
      for (let index = eventWaiters.length - 1; index >= 0; index--) {
        const waiter = eventWaiters[index];
        if (waiter.rejectIf && (eventCounts[waiter.rejectIf.type] ?? 0) > waiter.rejectIf.above) {
          eventWaiters.splice(index, 1);
          waiter.reject(new Error(`saw ${waiter.rejectIf.type} while waiting for ${waiter.targets.map(([type, target]) => `${type}>=${target}`).join(', ')} (counts: ${JSON.stringify(eventCounts)})`));
          continue;
        }
        if (waiter.targets.every(([type, target]) => (eventCounts[type] ?? 0) >= target)) {
          eventWaiters.splice(index, 1);
          waiter.resolve({ ...eventCounts });
        }
      }
    };
    const onWatchedEvent = function juiClockOnEvent(event) {
      eventCounts[event.type] = (eventCounts[event.type] ?? 0) + 1;
      checkEventWaiters();
    };
    if (stepFrames && isPage && realAddListener) {
      for (const type of ['pointerdown', 'pointermove', 'pointerup', 'pointercancel', 'pointerleave', 'touchstart', 'touchmove', 'touchend', 'touchcancel', 'mousedown', 'mouseup', 'click', 'contextmenu']) {
        realAddListener.call(self, type, onWatchedEvent, { capture: true, passive: true });
      }
    }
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
    if (stepFrames) {
      self.requestAnimationFrame = (fn) => {
        const id = nextRafId++;
        rafCallbacks.set(id, { fn: typeof fn === 'function' ? fn : () => {}, active: true });
        return id;
      };
      self.cancelAnimationFrame = (id) => {
        const entry = rafCallbacks.get(id);
        if (entry) entry.active = false;
        rafCallbacks.delete(id);
      };
      if (realPortPost && realPortOnMessage && realAddListener) {
        const onPortMessage = function juiClockOnPortMessage() {
          const end = ends.get(this);
          afterMicrotasks(function juiClockOnPortMessageDone() {
            if (end) end.handled += 1;
            else portHandled += 1;
            notifyState();
          });
        };
        const watchPort = (port) => {
          if (seenPorts.has(port)) return;
          seenPorts.add(port);
          if (ends.has(port)) ends.get(port).heard = true;
          realAddListener.call(port, 'message', onPortMessage);
        };
        const realPortClose = self.MessagePort.prototype.close;
        const realPortStart = self.MessagePort.prototype.start;
        self.MessagePort.prototype.close = function () {
          closedPorts.add(this);
          if (ends.has(this)) ends.get(this).heard = false;
          return realPortClose.call(this);
        };
        self.MessagePort.prototype.postMessage = function (...args) {
          const [counted, end] = [!closedPorts.has(this), ends.get(this)];
          const count = (more) => {
            if (!counted) return;
            if (end) end.sent += more;
            else portSent += more;
          };
          count(1);
          try {
            return realPortPost.apply(this, args);
          } catch (error) {
            count(-1);
            throw error;
          }
        };
        Object.defineProperty(self.MessagePort.prototype, 'onmessage', {
          configurable: true,
          enumerable: true,
          get() { return realPortOnMessage.get.call(this); },
          set(handler) {
            if (handler !== null && handler !== undefined) watchPort(this);
            return realPortOnMessage.set.call(this, handler);
          },
        });
        self.MessagePort.prototype.start = function () {
          watchPort(this);
          return realPortStart.call(this);
        };
        self.MessagePort.prototype.addEventListener = function (type, ...rest) {
          if (type === 'message') watchPort(this);
          return realAddListener.call(this, type, ...rest);
        };
      }
      if (typeof self.GPUQueue === 'function' && self.GPUQueue.prototype.onSubmittedWorkDone) {
        const realDone = self.GPUQueue.prototype.onSubmittedWorkDone;
        self.GPUQueue.prototype.onSubmittedWorkDone = function () {
          pendingAsync += 1;
          const promise = realDone.call(this);
          const done = () => afterMicrotasks(function juiClockOnGpuDone() {
            pendingAsync -= 1;
            notifyState();
          });
          promise.then(done, done);
          return promise;
        };
      }
      if (realGlFinish) {
        for (const method of ['clear', 'drawArrays', 'drawElements', 'drawArraysInstanced', 'drawElementsInstanced']) {
          const realMethod = self.WebGL2RenderingContext.prototype[method];
          if (typeof realMethod === 'function') {
            self.WebGL2RenderingContext.prototype[method] = function (...args) {
              dirtyGlContexts.add(this);
              return realMethod.apply(this, args);
            };
          }
        }
        self.WebGL2RenderingContext.prototype.finish = function () {
          dirtyGlContexts.delete(this);
          return realGlFinish.call(this);
        };
      }
      if (realAtomicsWaitAsync && realAtomicsLoad) {
        const settleRing = () => {
          pendingAsync += 1;
          afterMicrotasks(function juiClockOnRingDone() {
            pendingAsync -= 1;
            notifyState();
          });
        };
        self.Atomics.waitAsync = function (typedArray, index, value, ...rest) {
          const wait = realAtomicsWaitAsync(typedArray, index, value, ...rest);
          const shared = typeof self.SharedArrayBuffer === 'function' && typedArray?.buffer instanceof self.SharedArrayBuffer;
          if (shared) {
            if (wait.async) {
              const expected = typeof self.BigInt64Array === 'function' && typedArray instanceof self.BigInt64Array
                ? BigInt.asIntN(64, BigInt(value))
                : value | 0;
              const entry = { control: typedArray, index, expected };
              ringWaits.add(entry);
              const onWake = () => {
                if (ringWaits.delete(entry)) settleRing();
              };
              wait.value.then(onWake, onWake);
            } else {
              settleRing();
            }
          }
          return wait;
        };
      }
      if (!isPage) {
        if (realAddListener) {
          realAddListener.call(self, 'message', function juiClockOnPageMessage({ ports }) {
            if (filesWait) countEnds(ports);
            afterMicrotasks(function juiClockOnPageMessageDone() {
              handledFromPage += 1;
              notifyState();
            });
          });
        }
        const realSelfPost = self.postMessage.bind(self);
        self.postMessage = function (...args) {
          sentToPage += 1;
          try {
            return realSelfPost(...args);
          } catch (error) {
            sentToPage -= 1;
            throw error;
          }
        };
      }
    }
    // The work that the browser does beside the page and its workers: what a file holds, a module that is compiled, a picture that is read. While one
    // of them is under way the page is not idle, so no time passes in it. A file that never comes would hold the time for good.
    const countWork = (owner, name) => {
      const real = owner?.[name];
      if (typeof real !== 'function') return;
      owner[name] = function (...args) {
        const work = real.apply(this, args);
        if (typeof work?.then !== 'function') return work;
        pendingAsync += 1;
        const done = () => afterMicrotasks(function juiClockOnWorkDone() {
          pendingAsync -= 1;
          notifyState();
        });
        work.then(done, done);
        return work;
      };
    };
    if (stepFrames && wholeClock) {
      // what is asked of a server that holds files back is counted by who knows the requests (stepped.mjs)
      if (!filesWait) countWork(self, 'fetch');
      countWork(self, 'createImageBitmap');
      for (const name of ['arrayBuffer', 'blob', 'json', 'text']) countWork(self.Response?.prototype, name);
      for (const name of ['compile', 'instantiate', 'compileStreaming', 'instantiateStreaming']) countWork(self.WebAssembly, name);
      countWork(self.ReadableStreamDefaultReader?.prototype, 'read');
      countWork(self.SubtleCrypto?.prototype, 'digest');
      countWork(self.OffscreenCanvas?.prototype, 'convertToBlob');
      countWork(self.GPUBuffer?.prototype, 'mapAsync');
      const counts = (owner, name, next) => {
        const real = owner?.[name];
        if (!real) return;
        owner[name] = function (...args) {
          undrawn = next(args);
          return real.apply(this, args);
        };
      };
      counts(self.GPUQueue?.prototype, 'copyExternalImageToTexture', () => undrawn + 1);
      counts(self.WebGL2RenderingContext?.prototype, 'texSubImage2D', (args) => undrawn + (args.at(-1) instanceof ImageBitmap ? 1 : 0));
      counts(self.GPUQueue?.prototype, 'submit', () => 0);
      counts(self.WebGL2RenderingContext?.prototype, 'drawArraysInstanced', () => 0);
    }
    // Who reads the clock past the page's own `performance.now` (js/debug.js) has the time of the test too.
    self.Performance.prototype.now = () => now - born;
    const clockApi = {
      now: () => now,
      ...(stepFrames ? {
        realRaf,
        // The page hangs, called from within one of its listeners: its clock goes on with none of its timers and frames run, while the workers have
        // theirs. What came due on the page meanwhile runs with the next step, late.
        stall(ms) {
          const end = now + ms;
          for (let at = frameBase + ((frameIndex += 1) * 1000) / 60; at < end; at = frameBase + ((frameIndex += 1) * 1000) / 60) channel.postMessage({ type: 'frame', seq: 0, to: at });
          frameBase = now = end;
          frameIndex = 0;
        },
        // The page comes to the events from here on as if it were that time; null: as they come.
        stamps(at) { eventTime = at; },
        idle: () => waitIdle(),
        // The accessibility mirror waits until nothing moves on the page. Where the time stands it never would: what it waits with is done now.
        async mirror() {
          for (;;) {
            await waitIdle();
            const next = [...timers].find(([, entry]) => entry.mirror);
            if (!next) return;
            timers.delete(next[0]);
            next[1].fn(...next[1].args);
          }
        },
        events: () => ({ ...eventCounts }),
        waitEvents(targets, rejectIf = null) {
          const entries = Object.entries(targets || {});
          if (rejectIf && (eventCounts[rejectIf.type] ?? 0) > rejectIf.above) {
            return Promise.reject(new Error(`saw ${rejectIf.type} while waiting for ${entries.map(([type, target]) => `${type}>=${target}`).join(', ')} (counts: ${JSON.stringify(eventCounts)})`));
          }
          if (entries.every(([type, target]) => (eventCounts[type] ?? 0) >= target)) {
            return Promise.resolve({ ...eventCounts });
          }
          return new Promise((resolve, reject) => {
            eventWaiters.push({ targets: entries, rejectIf, resolve, reject });
          });
        },
        // The next frame of a screen of 60 Hz, or one at the time `at`: at the time that it is, nothing moves and what waits to be drawn is drawn.
        // `before`: who has it before the timers that are due by then: 'worker', as after a pause without frames, or 'all', as after one in
        // which the page was busy.
        async frame(at = null, before = '') {
          await waitIdle();
          frameIndex += at === null ? 1 : 0;
          const dest = at === null ? frameBase + (frameIndex * 1000) / 60 : Math.max(now, at);
          if (at !== null) [frameBase, frameIndex] = [dest, 0];
          // what a timer of the page sends is with the workers before they have their frame, or which of the two comes first is chance
          if (before !== 'all' && [...timers.values()].some(({ due }) => due <= dest)) {
            advanceTo(dest);
            await waitIdle();
          }
          const workersPromise = sendToWorkers({ type: 'frame', to: dest, before: before !== '' });
          inRaf += 1;
          try {
            if (before === 'all') now = Math.max(now, dest);
            else advanceTo(dest);
            runRaf(dest);
            if (before === 'all') advanceTo(dest);
          } finally {
            await waitMicrotasks();
            inRaf -= 1;
            notifyState();
          }
          await workersPromise;
          return waitIdle();
        },
      } : {}),
      async advanceTo(target) {
        const dest = Math.max(now, target);
        if (stepFrames) await waitIdle();
        frameBase = dest;
        frameIndex = 0;
        advanceTo(dest);
        await sendToWorkers({ type: 'advance', to: dest });
        advanceTo(dest);
        if (stepFrames) await waitIdle();
        return now;
      },
      async advance(ms) {
        return clockApi.advanceTo(now + Math.max(0, Number(ms) || 0));
      },
    };
    self.__juiClock = clockApi;
    if (isPage) {
      const RealWorker = self.Worker;
      if (stepFrames) {
        const realWorkerPost = RealWorker.prototype.postMessage;
        if (filesWait) {
          const RealChannel = self.MessageChannel;
          self.MessageChannel = class extends RealChannel {
            constructor() {
              super();
              countEnds([this.port1, this.port2]);
            }
          };
        }
        RealWorker.prototype.postMessage = function (...args) {
          const id = this.__clockWorkerId;
          if (filesWait) handed.set(id, [...handed.get(id) ?? [], ...(args[1]?.transfer ?? args[1] ?? []).filter((given) => ends.has(given)).map((given) => ends.get(given).number)]);
          const counted = id !== undefined && !deadIds.has(id);
          if (counted) sentToWorker.set(id, (sentToWorker.get(id) ?? 0) + 1);
          try {
            return realWorkerPost.apply(this, args);
          } catch (error) {
            if (counted) sentToWorker.set(id, (sentToWorker.get(id) ?? 1) - 1);
            throw error;
          }
        };
      }
      self.Worker = class extends RealWorker {
        constructor(url, options) {
          const id = nextWorker++;
          const boot = `(${bootClock.toString()})(${JSON.stringify(name)}, ${JSON.stringify(baseOrigin)}, ${now}, ${id}, ${stepFrames}, 0, ${ownOrigins}, ${filesWait}, ${wholeClock});`;
          const bootUrl = URL.createObjectURL(new Blob([boot], { type: 'text/javascript' }));
          const entry = `import ${JSON.stringify(bootUrl)};\nimport ${JSON.stringify(String(url))};\n`;
          const entryUrl = URL.createObjectURL(new Blob([entry], { type: 'text/javascript' }));
          super(entryUrl, options);
          this.__clockWorkerId = id;
          this.__clockUrls = [bootUrl, entryUrl];
          workerUrls.set(id, entryUrl);
          if (stepFrames) {
            pendingWorkers.add(id);
            if (realAddListener) {
              realAddListener.call(this, 'message', function juiClockOnWorkerMessage() {
                afterMicrotasks(function juiClockOnWorkerMessageDone() {
                  if (deadIds.has(id)) return;
                  handledFromWorker.set(id, (handledFromWorker.get(id) ?? 0) + 1);
                  notifyState();
                });
              });
              realAddListener.call(this, 'error', () => dropWorker(id), { once: true });
            }
          } else {
            this.addEventListener('error', () => dropWorker(id), { once: true });
          }
        }
        terminate() {
          dropWorker(this.__clockWorkerId);
          for (const blobUrl of this.__clockUrls) URL.revokeObjectURL(blobUrl);
          super.terminate();
        }
      };
    } else {
      channel.postMessage({ type: 'hello', from: workerId });
    }
  }
  return `(${bootClock.toString()})(${JSON.stringify(channelName)}, ${JSON.stringify(origin)}, ${Number(initialNow)}, ${Number(assignedId)}, ${Boolean(ownFrames)}, ${Number(a11yStep)}, ${Boolean(workerOrigins)}, ${Boolean(lateFiles)}, ${Boolean(whole)});\n//# sourceURL=jui-test-clock`;
}

// `startedAt`: the page's scripts run that many ms after its document began, as on a slow line. `workerOrigins`: a worker's times count from its
// own start, as a browser has it; without it they are the page's.
// `lateFiles`: a server refuses or holds back files, for as long as the time says. A worker that waits for one is not there yet, or it or the page does
// not listen to a port: neither is then something the page still does, or the time could never go on.
// `whole`: no time passes either while a file is read, a module compiled or a picture decoded.
export async function installClock(session, { origin = 1766000000000, channel = 'jui-test-clock', ownFrames = false, a11yStep = ownFrames ? 0.25 : 0, startedAt = 0, workerOrigins = false, lateFiles = false, whole = false } = {}) {
  const source = clockSource(channel, origin, startedAt, 0, ownFrames, a11yStep, workerOrigins, lateFiles, whole);
  const added = await session.send('Page.addScriptToEvaluateOnNewDocument', { source });
  const tag = ownFrames ? '\n//# sourceURL=jui-test-clock' : '';
  return {
    // the pages opened from here on have the browser's clock again
    uninstall: () => session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier: added.result.identifier }),
    now: () => evaluate(session, `self.__juiClock.now()${tag}`),
    advance: (ms) => evaluate(session, `self.__juiClock.advance(${Number(ms)})${tag}`),
    advanceTo: (target) => evaluate(session, `self.__juiClock.advanceTo(${Number(target)})${tag}`),
    ...(ownFrames ? {
      frame: (at = null, before = '') => evaluate(session, `self.__juiClock.frame(${at === null ? null : Number(at)}, '${before}')${tag}`),
      idle: () => evaluate(session, `self.__juiClock.idle()${tag}`),
      stamps: (at) => evaluate(session, `self.__juiClock.stamps(${at})${tag}`),
      mirror: () => evaluate(session, `self.__juiClock.mirror()${tag}`),
      events: () => evaluate(session, `self.__juiClock.events()${tag}`),
      waitEvents: (targets, rejectIf = null) => evaluate(session, `self.__juiClock.waitEvents(${JSON.stringify(targets)}, ${JSON.stringify(rejectIf)})${tag}`),
    } : {}),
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
