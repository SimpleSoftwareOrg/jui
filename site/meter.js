// The demo page's meter (?meter=1, #1089): what JUI does while the page rests and while a finger moves, read on the phone itself.
// Loaded before the driver starts, it counts in the page and in the driver's workers (each worker loads this module first) and shows,
// at most once a second and outside the canvas: frames drawn, those equal to the frame before, animation frames asked for, timers run,
// the processor time of the last frames and the time since the last one. The driver knows nothing of it; without the parameter none of
// this is loaded. Its own timer and the time of its comparing are left out. Not counted: the work of the GPU.
const refreshMilliseconds = 1000;
const timesKept = 120;
const seen = { drawn: 0, equal: 0, asked: 0, timers: 0, times: [], same: [], last: 0, renderer: '' };
const later = self.setTimeout.bind(self);
const now = () => performance.now();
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

function watchCalls() {
  const ask = self.requestAnimationFrame?.bind(self);
  if (ask) self.requestAnimationFrame = (callback) => { seen.asked++; return ask(timed(callback)); };
  for (const name of ['setTimeout', 'setInterval']) {
    const real = self[name].bind(self);
    self[name] = (callback, ...given) => real((...passed) => { seen.timers++; callback(...passed); }, ...given);
  }
}

function watchWorkers(channel) {
  const Real = self.Worker;
  self.Worker = class extends Real {
    constructor(url, options) {
      const modules = [import.meta.url, String(url)].map((each) => `import ${JSON.stringify(each)};`).join('');
      super(URL.createObjectURL(new Blob([modules], { type: 'text/javascript' })), { ...options, name: channel });
    }
  };
}

const sum = (threads, key) => threads.reduce((total, thread) => total + thread[key], 0);
const row = (name, last, all) => `${name.padEnd(18)}${String(last).padStart(8)}${String(all).padStart(10)}`;
// From 100 ms on without a decimal: the line must fit a phone's width.
const rounded = (value) => (Number.isFinite(value) ? String(value < 100 ? Math.round(value * 10) / 10 : Math.round(value)) : '-');

export function timesLine(times) {
  const sorted = [...times].sort((one, other) => one - other);
  const mean = times.reduce((total, time) => total + time, 0) / times.length;
  return `ms a frame: median ${rounded(sorted[(sorted.length - 1) >> 1])} mean ${rounded(mean)} max ${rounded(sorted.at(-1))}`;
}

function report(threads, last) {
  const [place, drawing] = [...threads].find(([, thread]) => thread.drawn) ?? [];
  const since = drawing && Math.max(0, Math.floor((performance.timeOrigin + now() - drawing.last) / 1000));
  const totals = Object.fromEntries(['drawn', 'equal', 'asked', 'timers'].map((key) => [key, sum([...threads.values()], key)]));
  const line = (name, key) => row(name, totals[key] - (last[key] ?? 0), totals[key]);
  const text = [
    drawing ? `${drawing.renderer} ${place === 'page' ? 'on the page' : 'in a worker'}, last frame ${since} s ago` : 'no frame yet',
    row('', '/second', 'all'), line('frames drawn', 'drawn'), line('equal to the last', 'equal'), line('frames asked for', 'asked'), line('timers', 'timers'),
    timesLine(drawing?.times ?? []),
  ].join('\n');
  return { totals, text };
}

export function startMeter(place) {
  const name = `jui-meter-${Math.random().toString(36).slice(2)}`;
  const channel = new BroadcastChannel(name);
  const threads = new Map([['page', seen]]);
  let last = {};
  channel.onmessage = ({ data }) => threads.set(data.from, data.seen);
  watchFrames();
  watchCalls();
  watchWorkers(name);
  const refresh = () => {
    const { totals, text } = report(threads, last);
    last = totals;
    place.textContent = text;
    channel.postMessage('ask');
    later(refresh, refreshMilliseconds);
  };
  place.hidden = false;
  refresh();
  return () => [...threads.values()];
}

if (!self.document) {
  const channel = new BroadcastChannel(self.name);
  const from = Math.random();
  channel.onmessage = ({ data }) => { if (data === 'ask') channel.postMessage({ from, seen }); };
  watchFrames();
  watchCalls();
}
