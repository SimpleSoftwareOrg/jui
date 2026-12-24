import { again, firstPause, headerBytes, inLine, kind, now, openReader, openWriter, query, RecordBatch, recordLength, setAway, whenBack, wholePrefix } from './main.js';

// A file of the start: `read` makes of the answer what is wanted, and may keep it, so that the browser can cache it compiled; a clone tells
// that bytes come. A second try goes past the cache, which can hold a refusal.
const passing = [408, 429];

const load = (url, read, cache = 'default', begin = () => {}) => again(url, async (tried, alive, signal) => {
  begin(tried);
  const response = await fetch(url, { cache: tried ? 'reload' : cache, signal });
  const { ok, status } = response;
  if (!ok) throw Object.assign(Error(status), { reason: status < 500 && !passing.includes(status) && 'fetch' });
  response.clone().body.pipeTo(new WritableStream({ write: alive })).catch(() => {});
  return read(response);
});

export function splitOpenUrls(bytes) {
  const urls = [];
  let kept = 0;
  let at = 0;
  for (let length; bytes.length - at >= headerBytes; at += length) {
    length = recordLength(bytes, at);
    if (!length) break;
    const view = new DataView(bytes.buffer, bytes.byteOffset + at);
    if (view.getUint32(4, true) === kind.open_url) {
      const start = at + view.getUint32(16, true);
      urls.push(decoder.decode(bytes.subarray(start, start + view.getUint32(20, true))));
    } else {
      bytes.copyWithin(kept, at, at + length);
      kept += length;
    }
  }
  bytes.copyWithin(kept, at);
  return { urls, rest: bytes.subarray(0, kept + Math.max(0, bytes.length - at)) };
}

// Package windows and the package loader (docs/web-driver.md, Packages).
export const registerStatus = ['ok', 'slot', 'abi', 'catalog', 'bounds', 'shape'];

export function createWindows({ memoryPages, tableSlots }) {
  const memory = new WebAssembly.Memory({ initial: memoryPages, maximum: memoryPages });
  const table = new WebAssembly.Table({ initial: tableSlots, maximum: tableSlots, element: 'anyfunc' });
  return { memory, table, imports: { env: { memory, __indirect_function_table: table } } };
}

const fail = (reason, error) => Object.assign(Error(error), { reason });

const download = (url, expected) => load(url, async (response) => {
  const bytes = await response.arrayBuffer();
  const hash = expected && new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  if (hash && !hash.reduce((text, byte) => text + byte.toString(16).padStart(2, '0'), '').startsWith(expected)) throw fail('integrity', 'digest');
  return WebAssembly.compile(bytes).catch((error) => { throw fail('compile', error); });
}, 'force-cache').catch((error) => { throw error.reason ? error : fail('fetch', error); });

export function createPackageLoader({ manifest, base, windows, core, register, report = () => {} }) {
  const compiled = new Map();
  const loaded = new Map();
  const prefetch = (catalog) => {
    const entry = manifest.catalogs[catalog];
    if (!entry || !manifest.packages[entry.package] || compiled.has(catalog)) return;
    const module = download(new URL(manifest.packages[entry.package], base), manifest.sha256 && manifest.sha256[entry.package]);
    module.catch(() => {});
    compiled.set(catalog, module);
  };
  const run = async (catalog) => {
    const startedAt = performance.now();
    const entry = manifest.catalogs[catalog];
    let reason = entry ? 'no-package' : 'unknown-catalog';
    let message = '';
    prefetch(catalog);
    try {
      if (compiled.has(catalog)) {
        const { exports } = await WebAssembly.instantiate(await compiled.get(catalog), { env: { ...core.exports, ...windows.imports.env } });
        const code = register(entry.slot, exports[`${entry.package}_package`]());
        reason = code === 0 ? 'ok' : registerStatus[code] || 'register';
      }
    } catch (error) {
      reason = error.reason || 'instantiate';
      message = error.message || String(error);
    }
    if (reason !== 'ok') console.warn(`jui: ${catalog} not loaded: ${reason} ${message}`);
    const result = { catalog, loaded: reason === 'ok', reason, milliseconds: performance.now() - startedAt };
    if (message) result.message = message;
    report(result);
    return result;
  };
  const load = (catalog) => loaded.get(catalog) || loaded.set(catalog, run(catalog)).get(catalog);
  return { prefetch: (catalogs) => catalogs.forEach(prefetch), load, loadAll: (catalogs) => Promise.all(catalogs.map(load)) };
}

const [acceptFailed, acceptMore] = [0x80000000, 0x40000000];
const frameDrew = 1;
const frameAgain = 2;
const framePart = 4;
const frameRecordBytes = 64;

const decoder = new TextDecoder();

const commandWords = 5;
const instanceBytes = 88;
const viewportBytes = 16;
const texelBytes = 4;
const areaShift = 16;
const areaMask = 0xffff;
const fitBits = 3;
const fitMask = (1 << fitBits) - 1;

// WebGPU (docs/web-driver.md): one instanced quad pipeline over an rgba8unorm atlas page.
const vectors = 5;
const instanceAttributes = [0, 16, 32, 48, 64, 80, 84].map((offset, shaderLocation) => ({ shaderLocation, offset, format: shaderLocation < vectors ? 'float32x4' : 'unorm8x4' }));
const premultiplied = { srcFactor: 'one', dstFactor: 'one-minus-src-alpha', operation: 'add' };

export async function requestDevice(options) {
  const adapter = await navigator.gpu?.requestAdapter();
  if (!adapter) throw new Error('no WebGPU');
  const info = adapter.info || {};
  if (options.expectAdapter && info.architecture !== options.expectAdapter) throw new Error(`adapter ${info.vendor}/${info.architecture}`);
  return { device: await adapter.requestDevice(), info: { vendor: info.vendor, architecture: info.architecture } };
}

export function configure(canvas, device, options) {
  const format = navigator.gpu.getPreferredCanvasFormat();
  const context = canvas.getContext('webgpu');
  const usage = GPUTextureUsage.RENDER_ATTACHMENT | (options.readback ? GPUTextureUsage.COPY_SRC : 0);
  context.configure({ device, format, alphaMode: 'opaque', usage });
  const sampler = device.createSampler({ magFilter: 'linear', minFilter: 'linear' });
  const viewport = device.createBuffer({ size: viewportBytes, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  return { device, lost: device.lost, format, context, sampler, viewport, pictures: new Map(), parts: [], pipeline: null, bindGroup: null, instances: null, count: 0, clear: 0 };
}

// Gives the promise of what is wrong with the shader: WebGPU says it only to those who ask.
export function createPipeline(gpu, source) {
  gpu.device.pushErrorScope('validation');
  const module = gpu.device.createShaderModule({ code: source });
  const blend = { color: premultiplied, alpha: premultiplied };
  gpu.pipeline = gpu.device.createRenderPipeline({
    layout: 'auto',
    vertex: { module, entryPoint: 'quad_vertex', buffers: [{ arrayStride: instanceBytes, stepMode: 'instance', attributes: instanceAttributes }] },
    fragment: { module, entryPoint: 'quad_fragment', targets: [{ format: gpu.format, blend }] },
    primitive: { topology: 'triangle-strip' },
  });
  if (!gpu.atlas) createAtlasPage(gpu, 1);
  gpu.bindGroup = null;
  return gpu.device.popErrorScope();
}

const createPage = (gpu, width, height) => gpu.device.createTexture({ size: [width, height], format: 'rgba8unorm',
  usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST | GPUTextureUsage.COPY_SRC | GPUTextureUsage.RENDER_ATTACHMENT });

export function createAtlasPage(gpu, width, height = width) {
  gpu.atlas?.destroy();
  gpu.atlas = createPage(gpu, width, height);
  gpu.bindGroup = null;
}

export function writeAtlas(gpu, texels, width, height) {
  if (gpu.atlas?.width !== width || gpu.atlas.height !== height) createAtlasPage(gpu, width, height);
  if (!texels) return;
  gpu.device.queue.writeTexture({ texture: gpu.atlas }, texels, { bytesPerRow: width * texelBytes }, [width, height]);
}

export function writeAtlasTile(gpu, texels, left, top, width, height, stride) {
  if (!gpu.atlas || width === 0 || height === 0) return;
  gpu.device.queue.writeTexture({ texture: gpu.atlas, origin: [left, top] }, texels, { bytesPerRow: stride }, [width, height]);
}

// A picture has a texture of its own (docs/images.md): what the browser decoded lies in it at `left`, `top`, the rest is clear.
export function writePicture(gpu, number, { bitmap, left, top, width, height }) {
  const texture = createPage(gpu, width, height);
  gpu.device.queue.copyExternalImageToTexture({ source: bitmap }, { texture, origin: [left, top], premultipliedAlpha: true }, [bitmap.width, bitmap.height]);
  gpu.pictures.set(number, { texture, group: groupOf(gpu, texture) });
}

export function forgetPicture(gpu, number) {
  gpu.pictures.get(number)?.texture.destroy();
  gpu.pictures.delete(number);
}

const fits = { contain: 1, cover: 2, none: 4, scaleDown: 5 };
const bitmapOptions = { resizeQuality: 'high', premultiplyAlpha: 'premultiply', colorSpaceConversion: 'none' };

function scaleOf(fit, width, height, source, perPixel) {
  const contained = Math.min(width / source.width, height / source.height);
  if (fit === fits.contain) return contained;
  if (fit === fits.cover) return Math.max(width / source.width, height / source.height);
  return fit === fits.none ? perPixel : Math.min(perPixel, contained);
}

// One side of a picture: `length` texels are wanted, the source has `own`, `scale` texels for each of its pixels. The texture never has more
// texels than the source gives it; a picture smaller than its place stands in the middle, of a larger one the middle is taken.
function sideOf(length, own, scale) {
  const least = Math.min(scale, 1);
  const side = Math.max(Math.round(length / Math.max(scale, 1)), 1);
  const shown = Math.min(side, own * least);
  const taken = Math.max(shown / least, 1);
  return { side, at: Math.floor((side - shown) / 2), from: (own - taken) / 2, taken, texels: Math.max(Math.round(shown), 1) };
}

export async function decodePicture(blob, width, height, fit = 0, perPixel = 1) {
  const source = await createImageBitmap(blob, bitmapOptions);
  const scale = fit && scaleOf(fit, width, height, source, perPixel);
  const across = sideOf(width, source.width, scale || width / source.width);
  const down = sideOf(height, source.height, scale || height / source.height);
  const bitmap = await createImageBitmap(source, across.from, down.from, across.taken, down.taken, { ...bitmapOptions, resizeWidth: across.texels, resizeHeight: down.texels });
  source.close();
  return { bitmap, left: across.at, top: down.at, width: across.side, height: down.side };
}

const groupOf = (gpu, texture) => gpu.device.createBindGroup({ layout: gpu.pipeline.getBindGroupLayout(0), entries: [
  { binding: 0, resource: { buffer: gpu.viewport } },
  { binding: 1, resource: texture.createView() },
  { binding: 2, resource: gpu.sampler },
] });

function reserve(gpu, count) {
  const size = Math.max(count, 1) * instanceBytes;
  if (!gpu.instances || gpu.instances.size < size) {
    if (gpu.instances) gpu.instances.destroy();
    gpu.instances = gpu.device.createBuffer({ size, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  }
}

export function writeViewport(gpu, bytes) {
  gpu.device.queue.writeBuffer(gpu.viewport, 0, bytes);
}

const placeShift = 16;
const placeMask = 0xffff;
const instanceFloats = instanceBytes / 4;
const kindFloat = 8;
const pictureFloat = 11;
const pictureKind = 3;

// The instances of a frame that are pictures: [place, number].
export function notePictures(gpu, instances, first) {
  if (!first) gpu.parts = [];
  if (!gpu.pictures.size) return;
  const floats = new Float32Array(instances.buffer, instances.byteOffset, instances.length / 4);
  for (let at = 0; at < floats.length; at += instanceFloats) {
    if (floats[at + kindFloat] === pictureKind && floats[at + pictureFloat]) gpu.parts.push([first + at / instanceFloats, floats[at + pictureFloat]]);
  }
}

// Draws the instances in their order: `run(picture, first, count)`, with no picture for those that read the atlas page.
export function drawParts(gpu, run) {
  let from = 0;
  for (const [at, number] of [...gpu.parts, [gpu.count]]) {
    if (at > from) run(null, from, at - from);
    if (number) run(gpu.pictures.get(number), at, 1);
    from = at + 1;
  }
}

export function draw(gpu, instances, count, clear, place = 0) {
  const first = place & placeMask;
  const total = Math.max(place >>> placeShift, first + count);
  if (first === 0) reserve(gpu, total);
  notePictures(gpu, instances, first);
  gpu.device.queue.writeBuffer(gpu.instances, first * instanceBytes, instances);
  gpu.count = first + count;
  gpu.clear = clear;
  if (gpu.count >= total) encode(gpu);
}

export function encode(gpu, afterPass) {
  if (!gpu.pipeline) return;
  const texture = gpu.context.getCurrentTexture();
  const encoder = gpu.device.createCommandEncoder();
  const unit = (shift) => ((gpu.clear >>> shift) & 255) / 255;
  const pass = encoder.beginRenderPass({ colorAttachments: [{ view: texture.createView(), loadOp: 'clear', storeOp: 'store',
    clearValue: { r: unit(0), g: unit(8), b: unit(16), a: unit(24) } }] });
  pass.setPipeline(gpu.pipeline);
  pass.setVertexBuffer(0, gpu.instances);
  gpu.bindGroup ??= groupOf(gpu, gpu.atlas);
  drawParts(gpu, (picture, first, count) => {
    pass.setBindGroup(0, picture ? picture.group : gpu.bindGroup);
    pass.draw(4, count, 0, first);
  });
  pass.end();
  if (afterPass) afterPass(encoder, texture);
  gpu.device.queue.submit([encoder.finish()]);
}

const webgpu = { requestDevice, configure, createPipeline, writeAtlas, writeAtlasTile, writePicture, forgetPicture, writeViewport, draw };

export function bytesOf(state, pointer, length) {
  return new Uint8Array(state.memory.buffer, pointer, length);
}

export const textOf = (state, pointer, length) => decoder.decode(bytesOf(state, pointer, length));

const commandTable = [
  null,
  (state, [pointer, length]) => state.driver.createPipeline(state.gpu, textOf(state, pointer, length)),
  (state, [pointer, width, height]) => state.driver.writeAtlas(state.gpu, pointer ? bytesOf(state, pointer, width * height * texelBytes) : null, width, height),
  (state, [pointer]) => state.driver.writeViewport(state.gpu, bytesOf(state, pointer, viewportBytes)),
  (state, [pointer, count, clear, place]) => state.driver.draw(state.gpu, bytesOf(state, pointer, count * instanceBytes), count, clear, place),
  (state, area) => { state.area = area.slice(0, 4); answer(state); },
  (state, [pointer, length]) => state.post({ type: 'selection', text: textOf(state, pointer, length) }),
  (state, [code]) => state.post({ type: 'cursor', code }),
  (state, [pointer, length]) => state.post({ type: 'log', text: textOf(state, pointer, length) }),
  (state, [pointer, length]) => state.post({ type: 'a11y', bytes: bytesOf(state, pointer, length).slice() }),
  (state, [pointer, length]) => requestCatalog(state, textOf(state, pointer, length)),
  (state, [pointer, origin, size]) => writeTile(state, pointer, origin, size),
  (state, [pointer, placed, number, size]) => (pointer ? loadPicture(state, textOf(state, pointer, placed & areaMask), number, size, placed >>> areaShift) : forget(state, number)),
  (state, [requests, pointer, length]) => state.post({ type: 'clipboard', requests, text: textOf(state, pointer, length) }),
  (state, [mime, pointer, length]) => state.post({ type: 'save', mime, name: textOf(state, pointer, length) }),
  (state, [end, pointer, length]) => state.post({ type: 'save', end, bytes: bytesOf(state, pointer, length).slice() }),
  (state, [how, pointer, length]) => state.post({ type: 'route', how, route: textOf(state, pointer, length) }),
  (state, words) => (state.sign ?? loadSigns)(state, words),
];

// Where the caret is and what the field holds, with the number of the last input record the core had seen by then (`seen`): the page leaves an
// answer alone that is older than its own edits.
function answer(state) {
  const [x, y, width, height] = new Int32Array(state.area.buffer);
  state.unanswered = false;
  state.post({ type: 'ime', x, y, width, height, edit: editOf(state), seen: state.seen });
}

const editWords = 11;
const editHeight = 9;
const editFlags = 10;
const editLocked = 6;

function editOf(state) {
  const read = state.exports.jui_web_edit_state;
  const words = read && new Uint32Array(state.memory.buffer, read(), editWords);
  return !words || (words[0] | words[editHeight] | words[editFlags]) && !(words[editFlags] & editLocked) && { text: textOf(state, words[0], words[1]), start: words[2], end: words[3], flags: words[editFlags] };
}

function writeTile(state, pointer, origin, size) {
  const [width, height] = [size & areaMask, size >>> areaShift];
  state.driver.writeAtlasTile(state.gpu, bytesOf(state, pointer, width * height * texelBytes), origin & areaMask, origin >>> areaShift, width, height, width * texelBytes);
}

// Emoji: the first one loads the file that draws them (docs/web-driver.md, Signs in colour).
const loadSigns = (state) => {
  state.sign = () => {};
  again('signs.js', (tried) => import(`./signs.js${query(tried)}`)).then(({ open }) => open(state));
};

// Every file is fetched at once, but at most two are decoded at a time: a photo of 12 megapixels is 46 MiB until it has its size.
const decoding = [Promise.resolve(), Promise.resolve()];

function forget(state, number) {
  state.wanted.delete(number);
  state.driver.forgetPicture(state.gpu, number);
}

const pictureAgain = 2;

async function loadPicture(state, url, number, size, placement) {
  const [width, height] = [size & areaMask, size >>> areaShift];
  const [fit, boxWidth] = [placement & fitMask, placement >>> fitBits];
  state.wanted.add(number);
  const tell = (loaded) => { state.exports.jui_web_image_ready?.(number, loaded); wake(state); };
  let loaded = 0;
  try {
    const blob = await load(url, (response) => response.blob());
    const lane = number % decoding.length;
    await (decoding[lane] = decoding[lane].catch(() => {}).then(async () => {
      if (!state.wanted.has(number)) return;
      const picture = await decodePicture(blob, width, height, fit, width / Math.max(boxWidth, 1));
      if (state.wanted.has(number)) state.driver.writePicture(state.gpu, number, picture);
      picture.bitmap.close();
      loaded = 1;
    }));
  } catch (error) {
    // Asked for in vain a few times: it stays grey until the person comes back to the page, then the core asks anew.
    if (!error.reason) whenBack(() => tell(pictureAgain));
  }
  tell(loaded);
}

export function runCommands(state) {
  const count = state.exports.jui_web_commands_take();
  if (!count) return;
  const words = new Uint32Array(state.memory.buffer, state.exports.jui_web_commands(), count * commandWords);
  for (let row = 0; row < count; row++) {
    const at = row * commandWords;
    const handler = commandTable[words[at]];
    if (handler) handler(state, words.subarray(at + 1, at + commandWords));
  }
}

// A page without packages still loads the core's own late file, its regular expressions, from the release that its layout names.
function requestCatalog(state, catalog) {
  if (!state.packages || (state.partsOnly && catalog !== 'regex')) return;
  state.packages.load(catalog).then((result) => {
    state.post({ type: 'package', ...result });
    wake(state);
  });
}

const importsMemory = (module) => WebAssembly.Module.imports(module).some((entry) => entry.kind === 'memory');

async function openWindows(state, config, manifest) {
  if (!importsMemory(await state.module)) return null;
  if (!manifest) throw new Error('jui: no layout');
  state.windows = createWindows((await manifest).layout);
  return manifest;
}

function startPackages(state, manifest, base) {
  if (!manifest) return;
  const register = (slot, descriptor) => state.exports.jui_web_package_register(slot, descriptor);
  state.packages = createPackageLoader({ manifest, base, windows: state.windows, core: state, register });
}

async function instantiateCore(state) {
  const instance = await WebAssembly.instantiate(await state.module, state.windows ? state.windows.imports : {});
  state.exports = instance.exports;
  state.memory = state.windows ? state.windows.memory : instance.exports.memory;
}

const sourceOf = (reader, capacity) => ({ reader, buffer: new Uint8Array(capacity), used: 0 });

// What reaches the core in a frame, in this order: the person's pointer up to their first other record, which meant the picture they saw
// (#1283); the agent's records; the rest of the person's, so a key lands in the newest text and their own order never changes.
export const sourcesOf = ({ records, input, capacity }) => [records, input].map((reader) => sourceOf(reader, capacity));

const wholeOf = ({ buffer, used }) => wholePrefix(buffer, used);

function fill(state, source) {
  for (let length = 1; length; source.used += length) {
    const { buffer, used } = source;
    if (buffer.length < used + state.capacity) (source.buffer = new Uint8Array(2 * buffer.length)).set(buffer);
    length = source.reader.drain(source.buffer.subarray(used));
    if (length) source.at = now();
  }
}

// `see(kind, sequence, end)` for each whole record.
function each(source, see) {
  const view = new DataView(source.buffer.buffer);
  const whole = wholeOf(source);
  for (let at = 0, end = 0; end < whole; at = end) {
    end += Math.max(headerBytes, view.getUint32(at, true));
    see(view.getUint32(at + 4, true), view.getUint32(at + 8, true), end);
  }
}

function put(state, bytes) {
  bytesOf(state, state.exports.jui_web_inbox(), state.capacity).set(bytes, state.inboxUsed);
  state.inboxUsed += bytes.length;
}

function drop(source, length) {
  source.buffer.copyWithin(0, length, source.used);
  source.used -= length;
}

function hand(state, source, length = wholeOf(source)) {
  for (let from = 0; from < length;) {
    const part = wholePrefix(source.buffer.subarray(from), Math.min(length - from, state.capacity - state.inboxUsed));
    put(state, source.buffer.subarray(from, from += part));
    if (!part && !state.inboxUsed) break;
    if (from < length) deliver(state);
  }
  drop(source, length);
}

// The core gets a message of the agent only with its commit: it would draw the first half of a long one (#1263). A part that nothing
// follows for a while goes in as it is.
const partWait = 250;

function collect(state) {
  const [agent, person] = state.sources;
  let [pointers, messages, others] = [0, 0, false];
  state.sources.forEach((source) => fill(state, source));
  each(person, (is, sequence, end) => {
    state.seen = sequence;
    state.unanswered ||= is === kind.text || is === kind.key;
    others ||= is !== kind.pointer;
    if (!others) pointers = end;
  });
  each(agent, (is, sequence, end) => { if (is === kind.commit) messages = end; });
  const left = agent.at + partWait - now();
  hand(state, person, pointers);
  hand(state, agent, left > 0 ? messages : undefined);
  hand(state, person);
  clearTimeout(state.waiting);
  if (agent.used && left > 0) state.waiting = setTimeout(() => wake(state), left);
}

function refusalSeen(state, accepted, length) {
  state.post({ type: 'rejected', accepted: accepted & (acceptMore - 1), length });
  if (!state.refusalTold) console.warn('jui: core refused a record');
  state.refusalTold = true;
}

// The core stops after a record that sent an action while others wait: the next one finds the outbox empty (#1450).
function deliver(state) {
  const length = state.inboxUsed;
  state.inboxUsed = 0;
  for (let accepted = length && acceptMore; accepted & acceptMore;) {
    accepted = state.exports.jui_web_accept(length);
    if (accepted & acceptFailed) refusalSeen(state, accepted, length);
    runCommands(state);
    sendActions(state);
  }
}

function sendActions(state) {
  const length = state.exports.jui_web_outbox_take();
  if (!length) return;
  const { urls, rest } = splitOpenUrls(bytesOf(state, state.exports.jui_web_outbox(), length).slice());
  if (rest.length) state.actions(rest);
  urls.forEach((url) => state.post({ type: 'open_url', url }));
}

function frame(state) {
  state.scheduled = false;
  if (state.fontsPending) return;
  const tick = now();
  state.frames.frame(Math.round(performance.now() * 1000) + state.shift, Math.round(tick), ++state.frameCount);
  put(state, state.frames.take());
  collect(state);
  deliver(state);
  let result = framePart;
  while (result & framePart) {
    result = state.exports.jui_web_frame();
    runCommands(state);
  }
  if (state.unanswered && state.area) answer(state);
  // After the frame: it too can write messages (a long press selects a row, whose routed calls leave the frame), and nothing else
  // would send them before the next input.
  sendActions(state);
  if (result & frameDrew) present(state, tick);
  if (result & frameAgain) wake(state);
  else armWake(state);
  state.records.arm(() => wake(state));
  state.input.arm(() => wake(state));
}

function present(state, tick) {
  // A frame with a broken shader counts, and shows nothing.
  if (!state.drawn++) Promise.resolve(state.fault).then((wrong) => wrong || state.post({ type: 'drawn' }));
  if (!state.debug) return;
  const submitted = now();
  state.gpu.device.queue.onSubmittedWorkDone().then(() => state.post({ type: 'frame', tick, submitted, done: now(), drawn: state.drawn }));
}

const wakeTimerCap = 0x7fffffff;

function armWake(state) {
  if (state.wakeTimer) clearTimeout(state.wakeTimer);
  state.wakeTimer = 0;
  const wait = state.exports.jui_web_wake_ms?.() ?? 0;
  if (!wait) return;
  state.wakeTimer = setTimeout(() => {
    state.wakeTimer = 0;
    wake(state);
  }, Math.min(wait, wakeTimerCap));
}

export function wake(state) {
  if (state.wakeTimer) {
    clearTimeout(state.wakeTimer);
    state.wakeTimer = 0;
  }
  if (state.scheduled) return;
  state.scheduled = true;
  state.raf(() => frame(state));
}

// Theme (docs/web-driver.md): config.theme (ant, material) and config.density (touch, comfortable, compact), before the first record.
const themes = { ant: [0, 'noto'], material: [1, 'roboto'] };
const densities = { touch: 0, comfortable: 1, compact: 2 };

// Fonts (docs/web-driver.md): the theme family's chunks are fetched at once, then copied into the core's font window in the manifest's
// order with jui_web_font_reserve / _commit. One { file, status } per chunk: 0 committed, 1 nothing reserved, 2 not a font,
// 'refused' no room or already present, 'fetch' not served.
const refused = 'refused';

const json = (response) => response.json();
const readBytes = async (response) => new Uint8Array(await response.arrayBuffer());

function handOne(state, file, bytes) {
  const exports = state.exports;
  const address = exports.jui_web_font_reserve(file, bytes.length);
  if (!address) return { file, status: refused };
  new Uint8Array(state.memory.buffer, address, bytes.length).set(bytes);
  return { file, status: exports.jui_web_font_commit(file) };
}

// `late` comes true when a font or their list needs a third try: the page does not wait for it any longer.
function loadFonts(config) {
  const base = new URL(config.fonts, self.location.href);
  let give;
  const late = new Promise((resolve) => { give = resolve; });
  const begin = (tried) => { if (tried > 1) give(); };
  const files = load(base, json, 'default', begin).then((manifest) => (manifest.families[config.fontFamily || themes[config.theme]?.[1] || manifest.default] || [])
    .map((file) => [file, load(new URL(manifest.files[file], base), readBytes, 'default', begin).catch(() => null)]));
  return { files, late };
}

export async function handFonts(state, config, { files, late } = loadFonts(config)) {
  const results = [];
  const hand = (file, bytes) => (bytes ? handOne(state, file, bytes) : { file, status: 'fetch' });
  for (const [file, load] of await files) {
    const bytes = await Promise.race([load, late]);
    results.push(bytes === undefined ? { file, status: 'late' } : hand(file, bytes));
    if (bytes === undefined) load.then((come) => tellFonts(state, [hand(file, come)]));
  }
  return results;
}

function tellFonts(state, results) {
  state.post({ type: 'fonts', results });
  wake(state);
}

// Replay ring (#26): the core's ring as jui_replay_export writes it, read through the inbox a slice at a time, POSTed to the agent; with
// the URL '' it comes back as `ring` instead (the site's Save session button, #277), and with no URL it is not read at all.
function exportReplay(state) {
  const { jui_web_replay_size: size, jui_web_replay_export: take } = state.exports;
  const bytes = new Uint8Array(size());
  for (let offset = 0, count = 1; offset < bytes.length && count > 0; offset += count) {
    count = take(offset);
    bytes.set(bytesOf(state, state.exports.jui_web_inbox(), count), offset);
  }
  return bytes;
}

export async function uploadReplay(state, url, keepalive = false) {
  const records = state.exports.jui_web_replay_size;
  const bytes = records && url != null ? exportReplay(state) : null;
  if (!bytes || !url) return { type: 'replay', uploaded: false, reason: bytes ? 'kept' : records ? 'url' : 'off', bytes: bytes ? bytes.length : 0, ring: bytes };
  try {
    const response = await fetch(url, { method: 'POST', body: bytes, keepalive });
    return { type: 'replay', uploaded: response.ok, reason: response.ok ? 'ok' : `http ${response.status}`, bytes: bytes.length };
  } catch {
    return { type: 'replay', uploaded: false, reason: 'fetch', bytes: bytes.length };
  }
}

async function openDriver(config) {
  try {
    return { driver: webgpu, ...(await webgpu.requestDevice(config)) };
  } catch (error) {
    if (config.webgl === false) throw error;
    const driver = await again('gl.js', (tried) => import(`./gl.js${query(tried)}`));
    return { driver, ...(await driver.requestDevice(config)) };
  }
}

// The browser may take the graphics device at any time (#1370). The core has the whole page and gives a new device its letters, its pictures
// and the frame. A device that keeps dying gets a few tries with growing pauses; then the host hears of it, and nothing goes on until the
// person comes back to the page or taps it. In a worker WebGPU needs a new canvas as well: when its graphics process has ended, Chrome shows nothing
// of the old one any more (seen in Chrome 159).
const deviceTries = 5;
const lasting = 60000;

async function followDevice(state, message) {
  const { config } = message;
  for (let [tried, since] = [0, 0];; tried++) {
    await state.gpu.lost;
    // What is pressed from here on, on a page that shows nothing, counts for nothing (#1414).
    state.exports.jui_web_device_lost(performance.now() + state.shift / 1000);
    if (now() - since > lasting) tried = 0;
    if (tried === deviceTries) state.post({ type: 'error', error: 'graphics: lost', lost: true });
    await new Promise((done) => {
      whenBack(() => { tried = 0; done(); });
      state.driver.whenAble?.(message.canvas, done);
      if (tried < deviceTries) setTimeout(done, tried && firstPause << tried);
    });
    try {
      const { device } = await state.driver.requestDevice(config);
      if (canvas && device) {
        message.canvas = await fromPage('canvas');
        state.raf = (call) => fromPage('raf').then(call);
      }
      state.gpu = state.driver.configure(message.canvas, device, config);
      state.driver.createPipeline(state.gpu, state.shader);
      since = now();
      state.exports.jui_web_device_returned();
      // A frame that was asked for on the old canvas may never come.
      state.scheduled = false;
      wake(state);
    } catch {}
  }
}

export async function startRender(message, post, raf) {
  const started = now();
  const config = message.config;
  const state = { post, raf, debug: config.debug === true, inboxUsed: 0, frameCount: 0, drawn: 0, scheduled: false, seen: 0, unanswered: false, area: null, wakeTimer: 0, wanted: new Set(),
    shift: Math.round((performance.timeOrigin - (config.origin ?? performance.timeOrigin)) * 1000),
    frames: new RecordBatch(frameRecordBytes) };
  state.module = load(config.core, WebAssembly.compileStreaming);
  const layout = config.packages || config.layout;
  const fonts = config.fonts && loadFonts(config);
  const windows = layout && load(layout, json);
  const { driver, device, info } = await openDriver(config);
  state.driver = driver;
  state.gpu = driver.configure(message.canvas, device, config);
  const file = config.shader && new URL(driver.shader || config.shader, config.shader);
  const shader = file && load(file, (response) => response.text());
  const manifest = await openWindows(state, config, windows);
  state.partsOnly = !config.packages;
  state.shader = await shader;
  state.fault = file && (async () => driver.createPipeline(state.gpu, state.shader))().catch((error) => error);
  await instantiateCore(state);
  startPackages(state, manifest, layout);
  state.capacity = state.exports.jui_web_inbox_capacity();
  state.records = openReader(message.records);
  state.input = openReader(message.input);
  state.sources = sourcesOf(state);
  state.actions = inLine(openWriter(message.actions));
  state.exports.jui_web_start();
  state.exports.jui_web_theme?.((themes[config.theme] || themes.ant)[0], densities[config.density] ?? 1);
  runCommands(state);
  if (state.exports.jui_web_device_lost) followDevice(state, message);
  if (fonts && state.exports.jui_web_font_reserve) {
    state.fontsPending = true;
    const handed = handFonts(state, config, fonts).then((results) => tellFonts(state, results), (error) => post({ type: 'error', error: String(error) }));
    Promise.race([handed, fonts.late]).then(() => {
      state.fontsPending = false;
      wake(state);
    });
  }
  state.adapter = info;
  const wrong = await state.fault;
  if (wrong) throw Error(`${file}: ${wrong.message}`);
  post({ type: 'ready', adapter: info, started, at: now(), isolated: self.crossOriginIsolated === true, format: state.gpu.format });
  wake(state);
  return state;
}

// The protocol worker (docs/web-driver.md): the only party that touches JSON; streams a source into binary records, turns action
// records back out.
const wire = {};
const chunkBytes = 32768;

function view(pointer, length) {
  return new Uint8Array(wire.exports.memory.buffer, pointer, length);
}

function advertise(url) {
  if (!wire.capabilities) return url;
  const target = new URL(url);
  target.searchParams.set('a2uiRendererCapabilities', wire.capabilities);
  return target;
}

function stream(url, tag) {
  if (wire.transport) wire.transport.close();
  let firstByte = 0;
  wire.transport = wire.openTransport({
    stream: String(advertise(url)), actions: wire.actionUrl ? String(advertise(wire.actionUrl)) : null, exports: wire.exports,
    send: (bytes) => { firstByte = firstByte || now(); return wire.records.send(bytes); },
    onStatus: (status) => {
      if (status.type === 'actions') postMessage({ ...status, type: 'action', at: now() });
      else postMessage({ ...status, type: status.type === 'error' ? 'protocol-error' : 'transport', tag });
      if (status.state === 'ended') postMessage({ type: 'streamed', tag, firstByte, lastRecord: now(), failures: wire.exports?.proto_failures() ?? 0 });
    },
  });
  return wire.transport;
}

// The ring is read up to the buffer's end, which can lie in the middle of a record: the rest of that one waits for the next turn.
function answerActions() {
  const { actions } = wire;
  actions.used += actions.reader.drain(actions.buffer.subarray(actions.used));
  const length = wholeOf(actions);
  const bytes = actions.buffer.subarray(0, length);
  if (length && wire.transport) {
    wire.transport.sendActions(bytes);
  } else if (length && wire.exports) {
    view(wire.exports.proto_record_inbox_address(), length).set(bytes);
    const json = decoder.decode(view(wire.exports.proto_json_outbox_address(), wire.exports.proto_actions(length)));
    postMessage({ type: 'action', json, at: now() });
  } else if (length) {
    postMessage({ type: 'action', records: bytes.slice(), at: now() });
  }
  drop(actions, length);
  actions.reader.arm(answerActions);
}

async function startProtocol(message) {
  wire.records = openWriter(message.records);
  wire.actions = sourceOf(openReader(message.actions), chunkBytes);
  wire.actionUrl = message.config.actions;
  const { packages, protocol } = message.config;
  const carrier = protocol ? 'transport.js' : 'record_stream.js';
  // Asked for at once: one after the other they are three rounds of the network before the stream is asked for.
  const [catalogs, transport, compiled] = await Promise.all([
    packages ? load(packages, json).then((manifest) => manifest.supportedCatalogIds).catch(() => null) : undefined,
    again(carrier, (tried) => import(`./${carrier}${query(tried)}`)),
    protocol ? load(protocol, WebAssembly.instantiateStreaming) : undefined,
  ]);
  wire.catalogs = catalogs;
  wire.openTransport = transport.openTransport;
  if (protocol) {
    wire.exports = compiled.instance.exports;
    wire.exports.proto_start();
  }
  const own = wire.exports && JSON.parse(decoder.decode(view(wire.exports.proto_json_inbox_address(), wire.exports.proto_capabilities())));
  wire.capabilities = wire.catalogs && JSON.stringify({ ...own, '1.0': { supportedCatalogIds: wire.catalogs } });
  wire.actions.reader.arm(answerActions);
  postMessage({ type: 'ready', at: now(), json: wire.exports !== undefined });
  if (message.config.stream) stream(message.config.stream, 'initial');
}

// The render worker (main.js starts this module as one): probe, start, resize, debug and replay messages. On the main thread
// (renderIn 'main') the module is imported for startRender only.
let start = null;
let canvas = null;
const asked = {};

// What only the page can give: another canvas, and then the animation frames too, since the worker's own may stay away after the loss.
const fromPage = (type) => new Promise((resolve) => {
  asked[type] = resolve;
  postMessage({ type });
});

async function probe() {
  const adapter = navigator.gpu ? await navigator.gpu.requestAdapter() : null;
  postMessage({ type: 'probe', gpu: adapter !== null });
}

// Only Chrome's stack begins with the message, and the message names the file.
const broken = (error) => postMessage({ type: 'error', start: true, error: `${error}\n${error.stack}` });

// The page's commands may come while the start still waits for the device, drawing by then: each waits for the start, in the order they came.
// One with an id is answered also by an error, or the page's promise would stay open for good (#1705).
const reply = (data, command) => start.then(command).catch((error) => ({ type: data.type, error })).then((result) => postMessage({ ...result, id: data.id }));

// gl.js, signs.js and debug.js import './render_host.js', which after a failed first try is not the name the worker runs under: that second
// copy of this module must not take the messages (#1751).
if (!self.document && !onmessage) onmessage = ({ data }) => {
  if (data.type === 'probe') probe();
  if (data.type === 'loaded') postMessage(data);
  if (data.type === 'start') {
    canvas = data.canvas;
    start = startRender(data, (message) => postMessage(message), (callback) => requestAnimationFrame(callback));
    start.catch(broken);
  }
  if (data.type === 'canvas') {
    [data.canvas.width, data.canvas.height] = [canvas.width, canvas.height];
    canvas = data.canvas;
  }
  asked[data.type]?.(canvas);
  if (data.type === 'resize' && canvas) {
    canvas.width = data.width;
    canvas.height = data.height;
    start.then((state) => {
      state.exports.jui_web_redraw?.();
      wake(state);
    }, () => {}); // a start that failed has said so
  }
  if (data.type === 'debug') reply(data, async (state) => (await import('./debug.js')).run(state, data));
  if (data.type === 'replay') reply(data, (state) => uploadReplay(state, data.url, data.keepalive));
  if (data.type === 'away') setAway(data.away);
  if (data.type === 'protocol') {
    wire.started = startProtocol(data);
    wire.started.catch(broken);
  }
  if (data.type === 'stream') wire.started.then(() => stream(data.url, data.tag));
};
