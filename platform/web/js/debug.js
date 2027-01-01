import { encode, wake } from './render_host.js';

const rowAlignment = 256;
// From the prototype: a test player replaces performance.now on the page, and this module may be loaded after that (the renderer on the
// page loads it in the same global), so the object's own now is not the real clock.
const realNow = Performance.prototype.now.bind(performance);
const bytesPerPixel = 4;
const frameTries = 400;
const frameWait = 5;
const headerBytes = 16;
const kindAt = 4;
const [headSlot, tailSlot] = [0, 16]; // of the ring in main.js

async function readTexture(state) {
  const { width, height } = state.gpu.context.canvas;
  if (state.gpu.gl) {
    state.driver.encode(state.gpu);
    return { packed: state.driver.readPixels(state.gpu), width, height };
  }
  const rowBytes = Math.ceil(width * bytesPerPixel / rowAlignment) * rowAlignment;
  const buffer = state.gpu.device.createBuffer({ size: rowBytes * height, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
  encode(state.gpu, (encoder, texture) => encoder.copyTextureToBuffer({ texture }, { buffer, bytesPerRow: rowBytes }, [width, height]));
  await buffer.mapAsync(GPUMapMode.READ);
  const packed = new Uint8Array(width * height * bytesPerPixel);
  const mapped = new Uint8Array(buffer.getMappedRange());
  const swapped = state.gpu.format.startsWith('bgra');
  for (let y = 0; y < height; y++) packed.set(mapped.subarray(y * rowBytes, y * rowBytes + width * bytesPerPixel), y * width * bytesPerPixel);
  if (swapped) for (let at = 0; at < packed.length; at += bytesPerPixel) [packed[at], packed[at + 2]] = [packed[at + 2], packed[at]];
  buffer.unmap();
  buffer.destroy();
  return { packed, width, height };
}

async function pixels(state, points) {
  const { packed, width } = await readTexture(state);
  return points.map(([x, y]) => Array.from(packed.subarray((y * width + x) * bytesPerPixel, (y * width + x + 1) * bytesPerPixel)));
}

function digestOf(state) {
  const read = state.exports.jui_web_digest;
  return read ? [read(1), read(0)].map((word) => (word >>> 0).toString(16).padStart(8, '0')).join('') : null;
}

// The records given to the core since the last drawn frame, by name.
function watchRecords(state, kinds) {
  const { jui_web_accept: accept, jui_web_inbox: inbox } = state.exports;
  let known = false; // the core stopped after an action and is asked again for the rest of the same records
  const taken = (length) => {
    const view = new DataView(state.memory.buffer, inbox(), length);
    for (let at = known ? length : 0; at + headerBytes <= length && view.getUint32(at, true) >= headerBytes; at += view.getUint32(at, true)) kinds.push(view.getUint32(at + kindAt, true));
    const accepted = accept(length);
    known = (accepted & 0x40000000) !== 0;
    return accepted;
  };
  state.exports = { ...state.exports, jui_web_accept: taken };
}

// fling_test.mjs: per drawn frame its wall time, the core's display digest, its records and the clock of the last frame record.
function traceFrames(state) {
  if (state.trace) return state.trace;
  const trace = { frames: [], clock: null };
  const kinds = [];
  watchRecords(state, kinds);
  const record = state.frameBatch.frame;
  state.frameBatch.frame = (time, wall, count) => { trace.clock = { time, wall }; return record.call(state.frameBatch, time, wall, count); };
  const raf = state.raf;
  state.raf = (callback) => raf((stamp) => {
    const drawn = state.drawnCount;
    callback(stamp);
    if (state.drawnCount !== drawn) {
      trace.frames.push({ wall: performance.timeOrigin + performance.now(), time: trace.clock?.time, digest: digestOf(state), records: kinds.splice(0) });
    }
  });
  state.trace = trace;
  return trace;
}

async function canvasHash(state) {
  const { packed, width, height } = await readTexture(state);
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', packed));
  return { hash: Array.from(digest, (byte) => byte.toString(16).padStart(2, '0')).join(''), width, height };
}

// device_lost_test.mjs: the browser takes the graphics device away (#1370). WebGL2 gives its context back a moment later, or with
// `keep` when the command `restore` comes.
function loseDevice(state, keep) {
  const { gpu } = state;
  if (!gpu.gl) return gpu.device.destroy();
  state.taken = gpu.gl.getExtension('WEBGL_lose_context');
  state.taken.loseContext();
  if (!keep) setTimeout(() => state.taken.restoreContext(), frameWait);
}

// The reply comes when the page draws again: until then Chrome goes on showing the lost context's last picture and frames are counted,
// so neither says that a press counts again (#1768).
async function restoreDevice(state) {
  const { gpu } = state;
  state.taken?.restoreContext();
  for (let tries = 0; tries < frameTries && state.gpu === gpu; tries++) await new Promise((resolve) => setTimeout(resolve, frameWait));
  if (state.gpu === gpu) throw new Error('the graphics did not come back');
  await nextFrame(state);
}

function setClock(state, { at, behind = 0, origin }) {
  const shift = performance.timeOrigin - origin;
  state.clockShift = 0;
  performance.now = () => at ?? realNow() + shift - behind;
  if (!state.clockRaf) {
    const raf = state.clockRaf = state.raf;
    state.raf = (callback) => raf((stamp) => callback(stamp > 0 ? 0 : stamp));
  }
}

// A frame tick of the scenario ({"frame": wall}): the core draws one frame now, at the clock the runner holds, as the native runner
// does, even when nothing else would wake the loop (a press held still until the core's long press).
async function nextFrame(state) {
  const seen = state.framesRun;
  state.exports.jui_web_redraw?.();
  wake(state);
  for (let tries = 0; tries < frameTries && state.framesRun === seen; tries++) await new Promise((resolve) => setTimeout(resolve, frameWait));
  return state.framesRun > seen;
}

// A scenario's burst: no frame while `on`, then one with all that came in, whose records it answers with. A frame that was asked for before
// the burst is drawn first.
async function still(state, { on, wall }) {
  if (on) {
    if (!state.still) watchRecords(state, (state.still = { kinds: [] }).kinds);
    const waiting = [];
    Object.assign(state.still, { raf: state.raf, waiting });
    state.raf = (callback) => waiting.push(callback);
    for (let tries = 0; tries < frameTries && state.scheduled && !waiting.length; tries++) await new Promise((resolve) => setTimeout(resolve, frameWait));
    state.still.kinds.length = 0;
    return [];
  }
  const { kinds, raf, waiting } = state.still;
  if (wall !== undefined) pinWall(state, wall);
  state.exports.jui_web_redraw?.();
  wake(state);
  state.raf = raf;
  return new Promise((resolve) => raf((stamp) => {
    waiting.forEach((callback) => callback(stamp));
    resolve(kinds.slice());
  }));
}

// The wall clock a scenario pins ({"frame": wall}): every frame record from then on carries it, as the native runner's do until the
// next such line, so a figure read from the wall (an Elapsed clock, today in a calendar) is the native one.
function pinWall(state, wall) {
  if (state.pinnedWall === undefined) {
    const record = state.frameBatch.frame;
    state.frameBatch.frame = (time, own, count) => record.call(state.frameBatch, time, state.pinnedWall, count);
  }
  state.pinnedWall = wall;
}

// The live runner's late packages (a scenario's "packages": "late"): while held, a catalog the core asks for waits; release starts
// the waiting loads and answers how many there were (the runner's next expect waits for the bound frame).
function holdPackages(state, hold) {
  const packages = state.packages;
  if (hold) {
    const load = packages.load;
    const waiting = [];
    packages.load = (catalog) => new Promise((resolve) => waiting.push(() => load(catalog).then(resolve)));
    state.heldPackages = { load, waiting };
    return 0;
  }
  const { load, waiting } = state.heldPackages;
  packages.load = load;
  waiting.forEach((start) => start());
  return waiting.length;
}

// Package loads in flight, for the live runner's `busy`: a load the core asked for redraws when it lands, so a page is not settled
// while one is still compiling, nor until the frame the landing wakes has run (and the one that frame asks for, if it asks).
function watchPackages(state) {
  const packages = state.packages;
  if (!packages || packages.pending !== undefined) return;
  const load = packages.load;
  packages.pending = 0;
  packages.load = (catalog) => {
    packages.pending++;
    return load(catalog).finally(() => {
      packages.pending--;
      packages.landed = state.framesRun;
    });
  };
}

// Input that the page has sent and no frame has taken: until one does, the picture stands still and is not yet the answer to it.
const untaken = ({ ringControl: ring, portQueue: queue }) => (ring ? Atomics.load(ring, headSlot) !== Atomics.load(ring, tailSlot) : queue.length > 0);

function busy(state) {
  if (untaken(state.inputReader)) return true;
  const packages = state.packages;
  if (!packages || packages.landed === undefined) return packages?.pending > 0;
  const settling = state.framesRun <= packages.landed || (state.framesRun === packages.landed + 1 && state.scheduled);
  return packages.pending > 0 || settling;
}

// The live runner leaves a page only once its GPU work is done: no frame starts after this and the queue's submitted work has
// finished, so the page's teardown drops no WebGPU instance while a callback of it is still pending (#528).
async function quiet(state) {
  if (state.wakeTimer) clearTimeout(state.wakeTimer);
  state.wakeTimer = 0;
  state.raf = () => {};
  for (let tries = 0; tries < frameTries && state.scheduled; tries++) await new Promise((resolve) => setTimeout(resolve, frameWait));
  await state.gpu.device?.queue.onSubmittedWorkDone();
  return true;
}

// The scenarios name pictures `pattern:600x800` and `broken:...`, which only the native runner knows (tools/scenario/src/pictures.c).
// For the live player this context's fetch answers them: a picture of that natural size with the runner's gradient and checker, or nothing.
const patternSide = 2048;

function patternTint(url) {
  let hash = 2166136261;
  for (let i = 0; i < url.length; i++) hash = Math.imul(hash ^ url.charCodeAt(i), 16777619) >>> 0;
  return hash & 255;
}

async function patternPicture(url) {
  const [width, height] = (/^pattern:(\d+)x(\d+)/.exec(url)?.slice(1).map(Number) ?? [16, 16]).map((side) => Math.min(Math.max(side, 1), patternSide));
  const canvas = new OffscreenCanvas(width, height);
  const context = canvas.getContext('2d');
  const picture = context.createImageData(width, height);
  const tint = patternTint(url);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      const shade = ((x >> 3) + (y >> 3)) & 1 ? 0.75 : 1;
      picture.data.set([x * 255 / Math.max(width - 1, 1) * shade, y * 255 / Math.max(height - 1, 1) * shade, tint * shade, 255], (y * width + x) * 4);
    }
  }
  context.putImageData(picture, 0, 0);
  return new Response(await canvas.convertToBlob());
}

function answerPatterns(scope) {
  const real = scope.fetch.bind(scope);
  scope.fetch = (input, init) => {
    const url = String(input?.url ?? input);
    if (url.startsWith('pattern:')) return patternPicture(url);
    return url.startsWith('broken:') ? Promise.resolve(new Response('', { status: 404 })) : real(input, init);
  };
  return true;
}

export async function run(state, message) {
  const reply = { type: 'debug', id: message.id };
  watchPackages(state);
  if (message.command === 'busy') reply.busy = busy(state);
  if (message.command === 'clock') setClock(state, message);
  if (message.command === 'frame') {
    if (message.wall !== undefined) pinWall(state, message.wall);
    reply.framed = await nextFrame(state);
  }
  if (message.command === 'still') reply.kinds = await still(state, message);
  if (message.command === 'stats') {
    reply.stats = Array.from({ length: message.count }, (_, index) => state.exports.jui_web_stat(index));
  }
  if (message.command === 'lose') loseDevice(state, message.keep);
  if (message.command === 'restore') await restoreDevice(state);
  if (message.command === 'pixels') reply.pixels = await pixels(state, message.points);
  if (message.command === 'canvas') reply.canvas = await canvasHash(state);
  if (message.command === 'digest') reply.digest = digestOf(state);
  if (message.command === 'trace') {
    const trace = traceFrames(state);
    reply.frames = trace.frames.splice(0, trace.frames.length);
    reply.clock = trace.clock;
  }
  if (message.command === 'quiet') reply.quiet = await quiet(state);
  if (message.command === 'patterns') reply.patterns = answerPatterns(globalThis);
  if (message.command === 'adapter') reply.adapter = state.gpuAdapter;
  if (message.command === 'packages') reply.loaded = await holdPackages(state, message.hold);
  if (message.command === 'memory') {
    Object.assign(reply, { imported: Boolean(state.wasmWindows), bytes: state.memory.buffer.byteLength, tableSlots: state.wasmWindows ? state.wasmWindows.table.length : 0 });
  }
  return reply;
}
