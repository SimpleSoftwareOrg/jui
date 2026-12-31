// What JUI does in a page and in the driver's workers, counted by wrapping the browser's functions before the driver starts (#1089). The
// driver knows nothing of it. The demo's meter (meter.js) shows it, the web tests judge it (platform/web/tests/rest.mjs).
// Counted: frames drawn, those equal to the frame before, animation frames asked for, timers run, messages sent, Atomics.waitAsync that
// woke, resize and scroll events. Outstanding: the animation frames and timers that have yet to run, and frames the graphics chip has yet
// to finish where the driver asked to be told.
const timesKept = 120;
const sentKept = 8;
export const seen = { thread: self.document ? 'page' : 'worker', drawn: 0, equal: 0, asked: 0, timers: 0, posted: 0, woken: 0, resized: 0, scrolled: 0,
  times: [], same: [], sent: [], last: 0, renderer: '' };
export const later = self.setTimeout.bind(self);
export const now = () => performance.now();
const outstanding = { frames: new Set(), timers: new Map(), work: 0 };
const answerMilliseconds = 1000;
const againMilliseconds = 50;
let mark = 0;
let shown = 0;
let texels = false;
let own = 0;

function before(prototype, name, call) {
  const real = prototype?.[name];
  if (real) prototype[name] = function (...given) { call(...given); return real.apply(this, given); };
}

// The shift brings the high bits down. Without it a change in the first byte of two words, a scroll bar's level, was lost once in 40 times.
const mix = (word) => { mark = Math.imul(mark ^ word, 16777619); mark ^= mark >>> 15; };

function mixBytes(...given) {
  const started = now();
  const view = given.find((each) => ArrayBuffer.isView(each));
  if (view) new Uint32Array(view.buffer.slice(view.byteOffset, view.byteOffset + (view.byteLength & ~3))).forEach(mix);
  own += now() - started;
}

const mixColour = (...parts) => parts.forEach((part) => mix(Math.round(part * 255)));

function drew(renderer) {
  seen.renderer = renderer;
  seen.drawn++;
  const time = performance.timeOrigin + now();
  if (mark === shown && !texels) {
    seen.equal++;
    seen.same = [...seen.same, { time, since: time - seen.last }].slice(-timesKept);
  }
  seen.last = time;
  shown = mark;
  mark = 0;
  texels = false;
}

// New texels under equal instances are another picture. The frame after them is compared with their frame as any other.
const touched = () => { texels = true; };

function watchFrames() {
  const gl = self.WebGL2RenderingContext?.prototype;
  for (const name of ['bufferData', 'bufferSubData']) before(gl, name, mixBytes);
  before(gl, 'texSubImage2D', touched);
  before(gl, 'clearColor', mixColour);
  before(gl, 'drawArraysInstanced', () => drew('WebGL2'));
  const queue = self.GPUQueue?.prototype;
  before(queue, 'writeBuffer', mixBytes);
  for (const name of ['writeTexture', 'copyExternalImageToTexture']) before(queue, name, touched);
  before(self.GPUCommandEncoder?.prototype, 'beginRenderPass', ({ colorAttachments: [{ clearValue: { r, g, b, a } }] }) => mixColour(r, g, b, a));
  before(queue, 'submit', () => drew('WebGPU'));
  const done = queue?.onSubmittedWorkDone;
  if (done) queue.onSubmittedWorkDone = function () {
    outstanding.work++;
    return done.call(this).finally(() => { outstanding.work--; });
  };
}

function timed(callback) {
  return (...given) => {
    const [drawn, started] = [seen.drawn, now()];
    own = 0;
    try { callback(...given); } finally {
      if (seen.drawn > drawn) seen.times = [...seen.times, now() - started - own].slice(-timesKept);
    }
  };
}

function watchFrameCalls() {
  const ask = self.requestAnimationFrame?.bind(self);
  if (!ask) return;
  self.requestAnimationFrame = (callback) => {
    seen.asked++;
    const run = timed(callback);
    const id = ask((time) => { outstanding.frames.delete(id); run(time); });
    outstanding.frames.add(id);
    return id;
  };
  before(self, 'cancelAnimationFrame', (id) => outstanding.frames.delete(id));
}

function watchTimers() {
  for (const name of ['setTimeout', 'setInterval']) {
    const real = self[name].bind(self);
    self[name] = (callback, delay = 0, ...given) => {
      const id = real((...passed) => {
        if (name === 'setTimeout') outstanding.timers.delete(id);
        seen.timers++;
        callback(...passed);
      }, delay, ...given);
      outstanding.timers.set(id, { name, delay });
      return id;
    };
  }
  for (const name of ['clearTimeout', 'clearInterval']) before(self, name, (id) => outstanding.timers.delete(id));
}

// What goes round without a timer: a message that is answered, a wait on shared memory, an observer or a listener that causes itself.
function watchRounds() {
  const posted = (message) => { seen.posted++; seen.sent = [...seen.sent, String(message?.type ?? Object.keys(message ?? {}))].slice(-sentKept); };
  before(self.Worker?.prototype, 'postMessage', posted);
  before(self.MessagePort?.prototype, 'postMessage', posted);
  if (!self.document) before(self, 'postMessage', posted);
  const wait = Atomics.waitAsync;
  if (wait) {
    Atomics.waitAsync = (...given) => {
      const result = wait.apply(Atomics, given);
      if (result.async) result.value.then(() => { seen.woken++; });
      return result;
    };
  }
  const Observer = self.ResizeObserver;
  if (Observer) self.ResizeObserver = class extends Observer { constructor(callback) { super((...given) => { seen.resized++; callback(...given); }); } };
  self.document?.addEventListener('scroll', () => { seen.scrolled++; }, { capture: true, passive: true });
}

function watch() {
  watchFrames();
  watchFrameCalls();
  watchTimers();
  watchRounds();
}

const told = () => ({ ...seen, frames: outstanding.frames.size, work: outstanding.work, waiting: [...outstanding.timers.values()] });

function watchWorkers(channel) {
  const Real = self.Worker;
  const alive = new Set();
  let started = 0;
  self.Worker = class extends Real {
    constructor(url, options) {
      const modules = [import.meta.url, String(url)].map((each) => `import ${JSON.stringify(each)};`).join('');
      const from = String(++started);
      super(URL.createObjectURL(new Blob([modules], { type: 'text/javascript' })), { ...options, name: `${channel} ${from}` });
      this.from = from;
      alive.add(from);
    }

    terminate() {
      alive.delete(this.from);
      super.terminate();
    }
  };
  return alive;
}

// Starts the count on the page, and in each worker the page starts from then on. The answer looks at all of them: one entry for each
// thread; a worker that does not answer within `patience` ms (a second, unless the caller says more) is there with `silent`.
export function watchPage() {
  const name = `jui-watch-${Math.random().toString(36).slice(2)}`;
  const channel = new BroadcastChannel(name);
  watch();
  const alive = watchWorkers(name);
  const workers = new Map();
  let heard = () => {};
  channel.onmessage = ({ data }) => { workers.set(data.from, data.seen); heard(data); };
  return (patience = answerMilliseconds) => new Promise((resolve) => {
    const answers = new Set();
    const round = Math.random();
    let asking;
    let open = true;
    const finish = () => {
      if (!open) return;
      open = false;
      clearTimeout(asking);
      heard = () => {};
      resolve([told(), ...[...alive].map((from) => (answers.has(from) ? workers.get(from) : { ...(workers.get(from) ?? { thread: 'worker' }), silent: true }))]);
    };
    heard = (data) => {
      if (data.round === round) answers.add(data.from);
      if ([...alive].every((from) => answers.has(from))) finish();
    };
    if (!alive.size) finish();
    else {
      // A worker that has only just been started does not listen yet, and a question it did not hear is lost: it is asked again.
      const ask = () => {
        channel.postMessage({ round });
        asking = later(ask, againMilliseconds);
      };
      ask();
      later(finish, patience);
    }
  });
}

const roles = { start: 'renderer', protocol: 'protocol' };

if (!self.document) {
  const [name, from] = self.name.split(' ');
  const channel = new BroadcastChannel(name);
  // the other workers hear an answer too: only a question is answered, or two of them would answer each other for good
  channel.onmessage = ({ data }) => { if (data.round && !data.seen) channel.postMessage({ from, round: data.round, seen: told() }); };
  self.addEventListener('message', ({ data }) => { seen.thread = roles[data?.type] ?? seen.thread; });
  watch();
}
