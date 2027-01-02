import { a11yCovered, a11yDrop, again, button, decodeUpdate, firstPause, flag, headerBytes, inLine, kind, now, openReader, openWriter, query, RecordBatch, recordLength, setAway, whenBack, wholePrefix } from './main.js';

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
const registerStatus = ['ok', 'slot', 'abi', 'catalog', 'bounds', 'shape'];

export function createWindows({ memoryPages, tableSlots }) {
  const memory = new WebAssembly.Memory({ initial: memoryPages, maximum: memoryPages });
  const table = new WebAssembly.Table({ initial: tableSlots, maximum: tableSlots, element: 'anyfunc' });
  return { memory, table, imports: { env: { memory, __indirect_function_table: table } } };
}

const fail = (reason, error) => Object.assign(Error(error), { reason });

const download = (url, expected, cache) => load(url, async (response) => {
  const bytes = await response.arrayBuffer();
  const hash = expected && new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  if (hash && !hash.reduce((text, byte) => text + byte.toString(16).padStart(2, '0'), '').startsWith(expected)) throw fail('integrity', 'digest');
  return WebAssembly.compile(bytes).catch((error) => { throw fail('compile', error); });
}, cache).catch((error) => { throw error.reason ? error : Object.assign(fail('fetch', error), { passes: true }); });

export function createPackageLoader({ manifest, base, windows, core, register, reportResult: report = () => {}, anew = () => {} }) {
  const compiled = new Map();
  const loaded = new Map();
  // The cache keeps a refusal too, and would answer the next round with it.
  let cache = 'force-cache';
  const prefetch = (catalog) => {
    const entry = manifest.catalogs[catalog];
    if (!entry || !manifest.packages[entry.package] || compiled.has(catalog)) return;
    const module = download(new URL(manifest.packages[entry.package], base), manifest.sha256?.[entry.package], cache);
    module.catch(({ passes }) => passes && whenBack(() => { cache = 'default'; compiled.delete(catalog); loaded.delete(catalog); anew(catalog); }));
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

const acceptFailed = 0x80000000;
const acceptMore = 0x40000000;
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

// WebGPU (docs/web-driver.md): one instanced quad pipeline over an rgba8unorm atlas page.
const vectors = 5;
const instanceAttributes = [0, 16, 32, 48, 64, 80, 84].map((offset, shaderLocation) => ({ shaderLocation, offset, format: shaderLocation < vectors ? 'float32x4' : 'unorm8x4' }));
const premultiplied = { srcFactor: 'one', dstFactor: 'one-minus-src-alpha', operation: 'add' };

export async function requestDevice(options) {
  const adapter = await navigator.gpu?.requestAdapter();
  if (!adapter) throw new Error('no WebGPU');
  const { vendor, architecture } = adapter.info || {};
  if (options.expectAdapter && architecture !== options.expectAdapter) throw new Error(`adapter ${vendor}/${architecture}`);
  return { device: await adapter.requestDevice(), info: { vendor, architecture } };
}

export function configure(canvas, device, options) {
  const format = navigator.gpu.getPreferredCanvasFormat();
  const context = canvas.getContext('webgpu');
  const usage = GPUTextureUsage.RENDER_ATTACHMENT | (options.readback && GPUTextureUsage.COPY_SRC);
  context.configure({ device, format, alphaMode: 'opaque', usage });
  const sampler = device.createSampler({ magFilter: 'linear', minFilter: 'linear' });
  const viewport = device.createBuffer({ size: viewportBytes, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  return { device, deviceLost: device.lost, format, context, sampler, viewport, pictures: new Map(), parts: [] };
}

// Gives the promise of what is wrong with the shader: WebGPU says it only to those who ask.
export function createPipeline(gpu, source) {
  gpu.device.pushErrorScope('validation');
  const module = gpu.device.createShaderModule({ code: source });
  const blend = { color: premultiplied, alpha: premultiplied };
  gpu.gpuPipeline = gpu.device.createRenderPipeline({
    layout: 'auto',
    vertex: { module, entryPoint: 'quad_vertex', buffers: [{ arrayStride: instanceBytes, stepMode: 'instance', attributes: instanceAttributes }] },
    fragment: { module, entryPoint: 'quad_fragment', targets: [{ format: gpu.format, blend }] },
    primitive: { topology: 'triangle-strip' },
  });
  if (!gpu.atlasPage) createAtlasPage(gpu, 1);
  gpu.bindGroup = null;
  return gpu.device.popErrorScope();
}

const createPage = (gpu, width, height) => gpu.device.createTexture({ size: [width, height], format: 'rgba8unorm',
  usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST | GPUTextureUsage.COPY_SRC | GPUTextureUsage.RENDER_ATTACHMENT });

export function createAtlasPage(gpu, width, height = width) {
  gpu.atlasPage?.destroy();
  gpu.atlasPage = createPage(gpu, width, height);
  gpu.bindGroup = null;
}

export function writeAtlas(gpu, texels, width, height) {
  if (gpu.atlasPage?.width !== width || gpu.atlasPage.height !== height) createAtlasPage(gpu, width, height);
  if (!texels) return;
  gpu.device.queue.writeTexture({ texture: gpu.atlasPage }, texels, { bytesPerRow: width * texelBytes }, [width, height]);
}

export function writeAtlasTile(gpu, texels, left, top, width, height, stride) {
  if (!gpu.atlasPage || width === 0 || height === 0) return;
  gpu.device.queue.writeTexture({ texture: gpu.atlasPage, origin: [left, top] }, texels, { bytesPerRow: stride }, [width, height]);
}

// A picture has a texture of its own (docs/images.md): what the browser decoded lies in it at `left`, `top`, the rest is clear.
export function writePicture(gpu, number, { bitmap, left, top, width, height }) {
  const texture = createPage(gpu, width, height);
  gpu.device.queue.copyExternalImageToTexture({ source: bitmap }, { texture, origin: [left, top], premultipliedAlpha: true }, [bitmap.width, bitmap.height]);
  gpu.pictures.set(number, { texture, bindGroup: groupOf(gpu, texture) });
}

function forgetPicture(gpu, number) {
  gpu.pictures.get(number)?.texture.destroy();
  gpu.pictures.delete(number);
}

const groupOf = (gpu, texture) => gpu.device.createBindGroup({ layout: gpu.gpuPipeline.getBindGroupLayout(0), entries: [
  { binding: 0, resource: { buffer: gpu.viewport } },
  { binding: 1, resource: texture.createView() },
  { binding: 2, resource: gpu.sampler },
] });

function reserve(gpu, count) {
  const size = Math.max(count, 1) * instanceBytes;
  if (!gpu.instances || gpu.instances.size < size) {
    gpu.instances?.destroy();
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
  if (!gpu.gpuPipeline) return;
  const texture = gpu.context.getCurrentTexture();
  const encoder = gpu.device.createCommandEncoder();
  const unit = (shift) => ((gpu.clear >>> shift) & 255) / 255;
  const pass = encoder.beginRenderPass({ colorAttachments: [{ view: texture.createView(), loadOp: 'clear', storeOp: 'store',
    clearValue: { r: unit(0), g: unit(8), b: unit(16), a: unit(24) } }] });
  pass.setPipeline(gpu.gpuPipeline);
  pass.setVertexBuffer(0, gpu.instances);
  gpu.bindGroup ??= groupOf(gpu, gpu.atlasPage);
  drawParts(gpu, (picture, first, count) => {
    pass.setBindGroup(0, picture ? picture.bindGroup : gpu.bindGroup);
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

const sameList = (first, second) => first.length === second.length && first.every((value, index) => value === second[index]);
const sameNode = (first, second) => first.parent === second.parent && first.order === second.order && first.role === second.role
  && first.flags === second.flags && sameList(first.rect, second.rect) && sameList(first.position, second.position)
  && first.name === second.name && first.value === second.value && first.description === second.description;

function diffA11y(state, bytes) {
  const a11y = state.a11y ??= { nodes: new Map(), focused: 0 };
  const changed = [];
  for (const node of decodeUpdate(bytes)) {
    if (node.flags & flag.removed) {
      a11yDrop(a11y.nodes, node.id);
      if (a11y.focused && !a11y.nodes.has(a11y.focused)) a11y.focused = 0;
      changed.push(node);
    } else {
      const prior = a11y.nodes.get(node.id);
      if (prior && sameNode(prior, node)) continue;
      a11y.nodes.set(node.id, node);
      if (node.flags & flag.focused) a11y.focused = node.id;
      changed.push(node);
    }
  }
  if (!changed.length) return null;
  const field = a11y.nodes.get(a11y.focused);
  return { type: 'a11y', nodes: changed, focused: a11y.focused, covered: !!(field && (field.flags & flag.focused) && field.role === 6 && a11yCovered(a11y.nodes, field)) };
}

const commandTable = [
  null,
  (state, [pointer, length]) => state.driver.createPipeline(state.gpu, textOf(state, pointer, length)),
  (state, [pointer, width, height]) => state.driver.writeAtlas(state.gpu, pointer ? bytesOf(state, pointer, width * height * texelBytes) : null, width, height),
  (state, [pointer]) => state.driver.writeViewport(state.gpu, bytesOf(state, pointer, viewportBytes)),
  (state, [pointer, count, clear, place]) => state.driver.draw(state.gpu, bytesOf(state, pointer, count * instanceBytes), count, clear, place),
  (state, area) => { state.area = area.slice(0, 4); answer(state, true); },
  (state, [pointer, length]) => state.post({ type: 'selection', text: textOf(state, pointer, length) }),
  (state, [code]) => state.post({ type: 'cursor', code }),
  (state, [pointer, length]) => state.post({ type: 'log', text: textOf(state, pointer, length) }),
  (state, [pointer, length]) => {
    const update = diffA11y(state, bytesOf(state, pointer, length));
    if (update) state.post(update);
    state.shown = true;
  },
  (state, [pointer, length]) => requestCatalog(state, textOf(state, pointer, length)),
  (state, [pointer, origin, size]) => writeTile(state, pointer, origin, size),
  (state, [pointer, placed, number, size]) => (pointer ? loadPicture(state, textOf(state, pointer, placed & 0x1ffff), number, size, placed >>> 17) : forget(state, number)),
  (state, [requests, pointer, length]) => state.post({ type: 'clipboard', requests, text: textOf(state, pointer, length) }),
  (state, [mime, pointer, length]) => state.post({ type: 'save', mime, name: textOf(state, pointer, length) }),
  (state, [end, pointer, length]) => state.post({ type: 'save', end, bytes: bytesOf(state, pointer, length).slice() }),
  (state, [how, pointer, length]) => state.post({ type: 'route', how, route: textOf(state, pointer, length) }),
  (state, words) => (state.signHandler ?? loadSigns)(state, words),
];

// Where the caret is and what the field holds, with the number of the last input record the core had seen by then (`seen`): the page leaves an
// answer alone that is older than its own edits.
function answer(state, changed) {
  const [x, y, width, height] = new Int32Array(state.area.buffer);
  state.unanswered = false;
  state.post({ type: 'ime', x, y, width, height, edit: editOf(state), seen: state.seenSeq, changed });
}

const editWords = 15;
const editHeight = 9;
const editFlags = 10;
const editLocked = 6;

function editOf(state) {
  const read = state.exports.jui_web_edit_state;
  const words = read && new Uint32Array(state.memory.buffer, read(), editWords);
  return !words || (words[0] | words[editHeight] | words[editFlags]) && !(words[editFlags] & editLocked) && { text: textOf(state, words[0], words[1]), start: words[2], end: words[3], flags: words[editFlags], inside: [...words.subarray(12)] };
}

function writeTile(state, pointer, origin, size) {
  const width = size & areaMask;
  const height = size >>> areaShift;
  state.driver.writeAtlasTile(state.gpu, bytesOf(state, pointer, width * height * texelBytes), origin & areaMask, origin >>> areaShift, width, height, width * texelBytes);
}

// Emoji: the first one loads the file that draws them (docs/web-driver.md, Signs in colour).
const tellSigns = (state, value) => state.post({ type: 'signs', state: value });
const loadSigns = (state) => {
  state.signHandler = () => {};
  bringSigns(state).then(({ open }) => { open(state); tellSigns(state, 'ready'); })
    .catch(() => { tellSigns(state, 'failed'); whenBack(() => loadSigns(state)); });
};

function forget(state, number) {
  state.wanted.delete(number);
  state.driver.forgetPicture(state.gpu, number);
}

const pictureAgain = 2;
let asks = 0;

// A file that only some pages need. One that does not come is told once for all that wait for it; the next time it is asked for by a name that
// has not failed yet.
const late = (name) => {
  let file;
  return (state) => file ??= again(name, () => import(`./${name}${query(asks++)}`)).catch((error) => {
    file = null;
    state.post({ type: 'error', error: error.message });
    throw error;
  });
};

const bringSigns = late('signs.js');

// The first picture loads the file that decodes them (docs/images.md), and is asked for at the same moment.
const loadPictures = late('pictures.js');

async function loadPicture(state, url, number, size, placement) {
  state.wanted.add(number);
  const tell = (loaded) => { state.exports.jui_web_image_ready?.(number, loaded); wake(state); };
  let loaded = 0;
  try {
    const [{ show }, blob] = await Promise.all([loadPictures(state), load(url, (response) => response.blob())]);
    loaded = await show(state, blob, number, size, placement);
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
    commandTable[words[at]]?.(state, words.subarray(at + 1, at + commandWords));
  }
}

// A page without packages still loads the core's own late file, its regular expressions, from the release that its layout names.
function requestCatalog(state, catalog) {
  if (!state.packages || (state.partsOnly && catalog !== 'regex')) return;
  state.coming++;
  state.packages.load(catalog).then((result) => {
    state.post({ type: 'package', ...result });
    if (!--state.coming) state.holdsFrame = false;
    wake(state);
  });
}

// The first picture with something on it (the empty page before it does not count) waits for the packages it names, so that nothing moves
// when they come, but no longer than this. Meanwhile what the agent and the person send stays in its ring, as it does while the fonts come.
const longestHold = 200;

function resume(state) {
  state.holdsFrame = false;
  wake(state);
}

const importsMemory = (module) => WebAssembly.Module.imports(module).some((entry) => entry.kind === 'memory');

async function openWindows(state, config, manifest) {
  if (!importsMemory(await state.coreModule)) return null;
  if (!manifest) throw new Error('jui: no layout');
  state.wasmWindows = createWindows((await manifest).layout);
  return manifest;
}

function startPackages(state, manifest, base) {
  if (!manifest) return;
  const register = (slot, descriptor) => state.exports.jui_web_package_register(slot, descriptor);
  state.packages = createPackageLoader({ manifest, base, windows: state.wasmWindows, core: state, register, anew: (catalog) => requestCatalog(state, catalog) });
}

async function instantiateCore(state) {
  state.exports = (await WebAssembly.instantiate(await state.coreModule, state.wasmWindows?.imports ?? {})).exports;
  state.memory = (state.wasmWindows ?? state.exports).memory;
}

const sourceOf = (reader, capacity) => ({ reader, sourceBuffer: new Uint8Array(capacity), used: 0 });

// What reaches the core in a frame, in this order: the person's pointer up to their first other record, which meant the picture they saw
// (#1283); the agent's records; the rest of the person's, so a key lands in the newest text and their own order never changes.
export const sourcesOf = ({ recordsReader, inputReader, capacity }) => [recordsReader, inputReader].map((reader) => sourceOf(reader, capacity));

const wholeOf = ({ sourceBuffer: buffer, used }) => wholePrefix(buffer, used);

function fill(state, source) {
  for (let length = 1; length; source.used += length) {
    const { sourceBuffer: buffer, used } = source;
    if (buffer.length < used + state.capacity) (source.sourceBuffer = new Uint8Array(2 * buffer.length)).set(buffer);
    length = source.reader.drain(source.sourceBuffer.subarray(used));
    if (length) source.sourceAt = now();
  }
}

// `see(kind, sequence, end)` for each whole record.
function each(source, see) {
  const view = new DataView(source.sourceBuffer.buffer);
  const whole = wholeOf(source);
  for (let at = 0, end = 0; end < whole; at = end) {
    end += Math.max(headerBytes, view.getUint32(at, true));
    if (see(view.getUint32(at + 4, true), view.getUint32(at + 8, true), end, at)) return;
  }
}

function put(state, bytes) {
  bytesOf(state, state.exports.jui_web_inbox(), state.capacity).set(bytes, state.inboxUsed);
  state.inboxUsed += bytes.length;
}

function drop(source, length) {
  source.sourceBuffer.copyWithin(0, length, source.used);
  source.used -= length;
}

function hand(state, source, length = wholeOf(source)) {
  for (let from = 0; from < length;) {
    const part = wholePrefix(source.sourceBuffer.subarray(from), Math.min(length - from, state.capacity - state.inboxUsed));
    put(state, source.sourceBuffer.subarray(from, from += part));
    if (!part && !state.inboxUsed) break;
    if (from < length) deliver(state);
  }
  drop(source, length);
}

// The core gets a message of the agent only with its commit: it would draw the first half of a long one (#1263). A part that nothing
// follows for a while goes in as it is.
const partWait = 250;

// On one line of time with the frame (`behind`): a finger that has left its place is given to the core up to the frame's time, and there between the
// two touches around it; what comes later waits for the next frame. So the lines go as the finger does, whatever the beat in which the browser hears
// it, and a glide goes on from the picture of the last touch. A press and a tap never wait. Nothing is guessed beyond the last touch: the core
// would take the guess for a touch, and the glide would have another speed.
const leaves = 1024; // in the units of a record: 16 pixels, 5 points at 3x and 8 at 2x, where a list does not follow yet and a tap is still one
let finger; // when and where the core has it, where it came down, and whether it has left that place
let heldBack; // something is later than the frame

// Whether this pointer's record (records_layout.js) is later than the frame: then it waits, and for a move there is one for the frame's time.
function isLater(time, bytes) {
  const when = new BigUint64Array(bytes.buffer, 16);
  const words = new Int32Array(bytes.buffer, 16);
  const [, , phase, id, x, y, , , buttons] = words;
  if (id) return;
  const touch = [Number(when[0]), x, y];
  if (phase < 2) finger = buttons & button.touch && [...touch, x, y];
  if (!finger) return;
  const part = (finger[5] ||= Math.hypot(x - finger[3], y - finger[4]) > leaves) && touch[0] > time ? (time - finger[0]) / (touch[0] - finger[0]) : 1;
  if (part <= 0) return true;
  touch.forEach((to, index) => { finger[index] += Math.round(part * (to - finger[index])); });
  when[0] = BigInt(finger[0]);
  [, words[4], words[5]] = finger;
  words[7] = -(part < 1); // no touch of its own: a glide in the iOS feel does not count its speed
  if (phase % 2) return part < 1 && bytes;
  if (part < 1) return true;
  finger = 0; // up or cancel: what comes now may be a mouse
}

function collect(state, time, goesOn) {
  const [agent, person] = state.recordSources;
  let others, pointers = 0, messages = 0, until = 0;
  fill(state, agent);
  fill(state, person);
  state.felt?.hear(person);
  each(person, (is, sequence, end, at) => {
    heldBack = behind && is === kind.pointer && isLater(time, person.sourceBuffer.slice(at, end));
    if (heldBack === true) return true;
    if (heldBack) {
      person.sourceBuffer.copyWithin(end, at);
      person.sourceBuffer.set(heldBack, at);
      person.used += end - at;
    }
    until = end;
    state.seenSeq = sequence;
    state.unanswered ||= is === kind.text || is === kind.key;
    others ||= is !== kind.pointer;
    if (!others) pointers = end;
  });
  each(agent, (is, sequence, end) => { if (is === kind.commit) messages = end; });
  const left = agent.sourceAt + partWait - now();
  // Before the frame's time, or a press would catch a glide that the same frame has moved on already; but out of a rest the clock comes first.
  const clock = () => put(state, state.frameBatch.take());
  if (!goesOn) clock();
  hand(state, person, pointers);
  if (goesOn) {
    deliver(state);
    clock();
  }
  hand(state, agent, left > 0 ? messages : undefined);
  hand(state, person, until - pointers);
  clearTimeout(state.partTimer);
  if (agent.used && left > 0) state.partTimer = setTimeout(() => wake(state), left);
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
  if (rest.length) state.actionWriter(rest);
  urls.forEach((url) => state.post({ type: 'open_url', url }));
}

function frame(state, stamp) {
  state.scheduled = false;
  if (state.holdsFrame) return;
  const tick = now();
  // The browser's time, unless it is far off or not a millisecond past the last frame, which may have gone by the clock: the glide would stand still.
  const clock = performance.now();
  const last = state.framedAt;
  stamp -= behind;
  state.framedAt = stamp <= clock && stamp > Math.max(last + 1, clock - 100) ? stamp : clock - behind;
  const time = Math.round(state.framedAt * 1000) + state.clockShift;
  state.frameBatch.frame(time, Math.round(tick - clock + state.framedAt), ++state.framesRun);
  // Out of a rest the clock comes first: what begins with the press would begin long ago.
  collect(state, time, behind && clock - last < 100);
  deliver(state);
  if (state.coming && !state.shown) {
    state.holdsFrame = state.shown = setTimeout(resume, longestHold, state);
    return;
  }
  let result;
  do {
    result = state.exports.jui_web_frame();
    runCommands(state);
  } while (result & framePart);
  if (state.unanswered) answer(state);
  // After the frame: it too can write messages (a long press selects a row, whose routed calls leave the frame), and nothing else
  // would send them before the next input.
  sendActions(state);
  if (result & frameDrew) present(state, tick);
  if (result & frameAgain || heldBack) wake(state);
  else armWake(state);
  state.recordsReader.arm(() => wake(state));
  state.inputReader.arm(() => wake(state));
}

function present(state, tick) {
  // A frame with a broken shader counts, and shows nothing.
  if (!state.drawnCount++) Promise.resolve(state.fault).then((wrong) => wrong || state.post({ type: 'drawn' }));
  state.felt?.drawn();
  if (!state.debugMode) return;
  const submitted = now();
  state.gpu.device.queue.onSubmittedWorkDone().then(() => state.post({ type: 'frame', tick, submitted, done: now(), drawn: state.drawnCount }));
}

const wakeTimerCap = 0x7fffffff;

function armWake(state) {
  clearTimeout(state.wakeTimer);
  const wait = state.exports.jui_web_wake_ms?.();
  if (wait) state.wakeTimer = setTimeout(wake, Math.min(wait, wakeTimerCap), state);
}

export function wake(state) {
  clearTimeout(state.wakeTimer);
  if (state.scheduled) return;
  state.scheduled = true;
  state.raf((stamp) => !stamp || stamp > 0 ? frame(state, stamp) : drained(state).then(frame));
}

// The browser holds its animation frames back while the graphics chip is behind: a frame taken without it waits for those already handed over,
// or they would pile up. Not for longer than 500 ms: the answer too can fail to come.
const drained = (state) => new Promise((resolve) => {
  const late = setTimeout(resolve, 500, state);
  Promise.resolve(state.gpu.device?.queue.onSubmittedWorkDone()).then(() => resolve(state, clearTimeout(late)));
});

// Theme (docs/web-driver.md): config.theme (ant, material, work) and config.density (touch, comfortable, compact), before the first record.
const themes = { ant: [0, 'noto'], material: [1, 'roboto'], work: [2, 'noto'] };
const densities = { touch: 0, comfortable: 1, compact: 2 };

// Fonts (docs/web-driver.md): the theme family's chunks are fetched at once, then copied into the core's font window in the manifest's
// order with jui_web_font_reserve / _commit. One { file, status } per chunk: 0 committed, 1 nothing reserved, 2 not a font,
// 'refused' no room or already present, 'fetch' not served.
const refused = 'refused';
// A family has three files for each of its two weights; what a field shows is regular.
const [scripts, weightFiles, iconFont] = [3, 6, 12];

const json = (response) => response.json();
const readBytes = async (response) => new Uint8Array(await response.arrayBuffer());

function handOne(state, file, bytes) {
  const exports = state.exports;
  const address = exports.jui_web_font_reserve(file, bytes.length);
  if (!address) return { file, status: refused };
  bytesOf(state, address, bytes.length).set(bytes);
  const status = exports.jui_web_font_commit(file);
  if (!status && file < iconFont && file % weightFiles < scripts) (state.faces ??= []).push([address, bytes.length]);
  if (state.faced) sendFaces(state);
  return { file, status };
}

// The page asks when a finger edits a field for the first time; a chunk that comes later follows by itself.
const loadFaces = late('faces.js');

export function sendFaces(state) {
  state.faced = true;
  loadFaces(state).then(({ send }) => state.faces && send(state), () => whenBack(() => sendFaces(state)));
}

// `late` comes true when a font or their list needs a third try: the page does not wait for it any longer.
function loadFonts(config) {
  const base = new URL(config.fonts, self.location.href);
  let give;
  const late = new Promise((resolve) => { give = resolve; });
  const begin = (tried) => { if (tried > 1) give(); };
  const files = load(base, json, 'default', begin).then((manifest) => (manifest.families[config.fontFamily || themes[config.theme]?.[1] || manifest.default] || [])
    .map((file) => {
      const bring = () => load(new URL(manifest.files[file], base), readBytes, 'default', begin).catch((error) => error);
      return [file, bring, bring()];
    }));
  return { fontFiles: files, fontsLate: late };
}

export async function handFonts(state, config, { fontFiles: files, fontsLate: late } = loadFonts(config)) {
  const results = [];
  const hand = (file, bring, bytes) => {
    if (bytes.length) return handOne(state, file, bytes);
    if (!bytes.reason) whenBack(() => tell(file, bring, bring()));
    return { file, status: 'fetch' };
  };
  const tell = (file, bring, coming) => coming.then((bytes) => tellFonts(state, [hand(file, bring, bytes)]));
  for (const [file, bring, coming] of await files) {
    const bytes = await Promise.race([coming, late]);
    results.push(bytes ? hand(file, bring, bytes) : { file, status: 'late' });
    if (!bytes) tell(file, bring, coming);
  }
  return results;
}

function tellFonts(state, results) {
  state.post({ type: 'fonts', results });
  wake(state);
}

// Replay ring (#26): only the recording core has one. The file that sends it comes at the start (startRender): a page that is left loads nothing.
const loadReplay = late('replay.js');

export const uploadReplay = (state, ...rest) => loadReplay(state).then(({ send }) => send(state, ...rest), () => ({ type: 'replay', uploaded: false, reason: 'fetch', bytes: 0 }));

async function openGl(config, error) {
  if (config.webgl === false) throw error;
  const driver = await again('gl.js', (tried) => import(`./gl.js${query(tried)}`));
  return { driver, ...(await driver.requestDevice(config)) };
}

const openDriver = (config) => webgpu.requestDevice(config).then((got) => ({ driver: webgpu, ...got }), (error) => openGl(config, error));

export async function reopenDevice(state, message, primary = webgpu, fallback = openGl, ask = fromPage, hasCanvas = canvas) {
  const { config } = message;
  const next = await state.driver.requestDevice(config).catch((error) => (hasCanvas && state.driver === primary ? fallback(config, error) : Promise.reject(error)));
  const driver = next.driver || state.driver;
  const moved = driver !== state.driver;
  const src = moved ? await readShader(driver, config) : state.wgslSource;
  if (moved && !src) throw new Error('no shader');
  const target = hasCanvas && (moved || next.device) ? await ask('canvas') : message.canvas;
  const gpu = driver.configure(target, next.device, config);
  const fault = driver.createPipeline(gpu, src);
  if (fault?.message) throw Error(fault.message);
  message.canvas = target;
  if (hasCanvas && !behind && (moved || next.device)) state.raf = (call) => ask('raf').then(call);
  [state.driver, state.wgslSource, state.gpu] = [driver, src, gpu];
}

// The browser may take the graphics device at any time (#1370). The core has the whole page and gives a new device its letters, its pictures
// and the frame. A device that keeps dying gets a few tries with growing pauses; then the host hears of it, and nothing goes on until the
// person comes back to the page or taps it. In a worker WebGPU needs a new canvas as well: when its graphics process has ended, Chrome shows nothing
// of the old one any more (seen in Chrome 159).
const deviceTries = 5;
const lasting = 60000;

async function followDevice(state, message) {
  for (let tried = 0;; tried++) {
    await state.gpu.deviceLost;
    // What is pressed from here on, on a page that shows nothing, counts for nothing (#1414).
    state.exports.jui_web_device_lost(performance.now() + state.clockShift / 1000);
    if (tried === deviceTries) state.post({ type: 'error', error: 'graphics: lost', lost: true });
    await new Promise((done) => {
      whenBack(() => { tried = 0; done(); });
      state.driver.whenAble?.(message.canvas, done);
      if (tried < deviceTries) setTimeout(done, tried && firstPause << tried);
    });
    try {
      await reopenDevice(state, message);
      const since = now();
      state.exports.jui_web_device_returned();
      // A frame that was asked for on the old canvas may never come.
      state.scheduled = false;
      wake(state);
      // The tries begin anew once, after a device that lasted, not in each round of a loss.
      await state.gpu.deviceLost;
      if (now() - since > lasting) tried = -1;
    } catch {}
  }
}

const readShader = (driver, config) => config.shader && load(new URL(driver.shader || config.shader, config.shader), (response) => response.text());

export async function startRender(message, post, raf) {
  const started = now();
  const config = message.config;
  const state = { post, raf, debugMode: config.debug === true, inboxUsed: 0, framesRun: 0, drawnCount: 0, seenSeq: 0, area: new Int32Array(4), coming: 0, wanted: new Set(),
    clockShift: Math.round((performance.timeOrigin - (config.origin ?? performance.timeOrigin)) * 1000),
    frameBatch: new RecordBatch(frameRecordBytes) };
  state.coreModule = load(config.core, WebAssembly.compileStreaming);
  const layout = config.packages || config.layout;
  const fonts = config.fonts && loadFonts(config);
  const windows = layout && load(layout, json);
  const { driver, device, info } = await openDriver(config);
  state.driver = driver;
  state.gpu = driver.configure(message.canvas, device, config);
  const shader = readShader(driver, config);
  const manifest = await openWindows(state, config, windows);
  state.partsOnly = !config.packages;
  state.wgslSource = await shader;
  state.fault = shader && (async () => driver.createPipeline(state.gpu, state.wgslSource))().catch((error) => error);
  await instantiateCore(state);
  if (state.exports.jui_web_replay_size) loadReplay(state).catch(() => {});
  startPackages(state, manifest, layout);
  state.capacity = state.exports.jui_web_inbox_capacity();
  state.recordsReader = openReader(message.recordsIn);
  state.inputReader = openReader(message.inputIn);
  state.recordSources = sourcesOf(state);
  state.actionWriter = inLine(openWriter(message.actionsOut));
  state.exports.jui_web_start();
  state.exports.jui_web_theme?.((themes[config.theme] || themes.ant)[0], densities[config.density] ?? 1);
  runCommands(state);
  if (state.exports.jui_web_device_lost) followDevice(state, message);
  if (fonts && state.exports.jui_web_font_reserve) {
    state.holdsFrame = true;
    const hand = (asked) => handFonts(state, config, asked).then((results) => tellFonts(state, results), (error) => {
      post({ type: 'error', error: String(error) });
      if (!error.reason) whenBack(hand);
    });
    const handed = hand(fonts);
    Promise.race([handed, fonts.fontsLate]).then(() => resume(state));
  }
  state.gpuAdapter = info;
  const wrong = await state.fault;
  if (wrong) throw Error(`${driver.shader || config.shader}: ${wrong.message}`);
  post({ type: 'ready', adapter: info, started, at: now(), isolated: self.crossOriginIsolated === true, format: state.gpu.format });
  wake(state);
  if (config.felt) import('./felt.js').then(({ open }) => open(state, each)).catch(() => {}); // a page that cannot measure works all the same
  return state;
}

// The protocol worker (docs/web-driver.md): the only party that touches JSON; streams a source into binary records, turns action
// records back out.
const wire = {};
const chunkBytes = 32768;

function view(pointer, length) {
  return new Uint8Array(wire.protoExports.memory.buffer, pointer, length);
}

function advertise(url) {
  if (!wire.capabilities) return url;
  const target = new URL(url);
  target.searchParams.set('a2uiRendererCapabilities', wire.capabilities);
  return target;
}

function stream(url, tag) {
  wire.wireTransport?.close();
  let firstByte = 0;
  wire.wireTransport = wire.transportOpen({
    stream: String(advertise(url)), actions: wire.actionUrl ? String(advertise(wire.actionUrl)) : null, live: wire.wireLive, exports: wire.protoExports,
    send: (bytes) => { firstByte ||= now(); return wire.wireRecords.send(bytes); },
    onStatus: (status) => {
      if (status.type === 'actions') postMessage({ ...status, type: 'action', at: now() });
      else postMessage({ ...status, type: status.type === 'error' ? 'protocol-error' : 'transport', tag });
      if (status.state === 'ended') postMessage({ type: 'streamed', tag, firstByte, lastRecord: now(), failures: wire.protoExports?.proto_failures() ?? 0 });
    },
  });
  return wire.wireTransport;
}

// The ring is read up to the buffer's end, which can lie in the middle of a record: the rest of that one waits for the next turn.
function answerActions() {
  const { wireActions: actions } = wire;
  actions.used += actions.reader.drain(actions.sourceBuffer.subarray(actions.used));
  const length = wholeOf(actions);
  const bytes = actions.sourceBuffer.subarray(0, length);
  if (length && wire.wireTransport) wire.wireTransport.sendActions(bytes);
  else if (length) {
    if (wire.protoExports) view(wire.protoExports.proto_record_inbox_address(), length).set(bytes);
    postMessage({ type: 'action', at: now(), ...(wire.protoExports ? { json: decoder.decode(view(wire.protoExports.proto_json_outbox_address(), wire.protoExports.proto_actions(length))) } : { records: bytes.slice() }) });
  }
  drop(actions, length);
  actions.reader.arm(answerActions);
}

async function startProtocol(message) {
  wire.wireRecords = openWriter(message.recordsOut);
  wire.wireActions = sourceOf(openReader(message.actionsIn), chunkBytes);
  wire.actionUrl = message.config.actions;
  wire.wireLive = message.config.live;
  const { packages, protocol } = message.config;
  const carrier = protocol ? 'transport.js' : 'record_stream.js';
  // Asked for at once: one after the other they are three rounds of the network before the stream is asked for.
  const [catalogs, transport, compiled] = await Promise.all([
    packages ? load(packages, json).then((manifest) => manifest.supportedCatalogIds).catch(() => null) : undefined,
    again(carrier, (tried) => import(`./${carrier}${query(tried)}`)),
    protocol ? load(protocol, WebAssembly.instantiateStreaming) : undefined,
  ]);
  wire.wireCatalogs = catalogs;
  wire.transportOpen = transport.openTransport;
  wire.protoExports = compiled?.instance.exports;
  const own = protocol && transport.startProtocol(wire.protoExports);
  wire.capabilities = wire.wireCatalogs && JSON.stringify({ ...own, '1.0': { supportedCatalogIds: wire.wireCatalogs } });
  wire.wireActions.reader.arm(answerActions);
  postMessage({ type: 'ready', at: now(), json: !!wire.protoExports });
  if (message.config.stream) stream(message.config.stream, 'initial');
}

// The render worker (main.js starts this module as one): probe, start, resize, debug and replay messages. On the main thread
// (renderIn 'main') the module is imported for startRender only.
let start;
let canvas;
const asked = {};

// Safari since 26.4 (WebKit 7624, https://bugs.webkit.org/show_bug.cgi?id=301665): a worker that gets a message after a rest can stand still for a
// second, when a timer of the engine's own is late by a second or more. Each round of its loop runs those that are due, and a timer that does nothing
// makes it go round: every 500 ms, so that one which comes late itself is still in time. Goes once Safari is cured (docs/web-driver.md, "Kept awake").
let beat;

// What only the page can give: another canvas, and then the animation frames too, since the worker's own may stay away after the loss.
const fromPage = (type, now) => {
  postMessage({ type, now });
  return new Promise((resolve) => { asked[type] = resolve; });
};

// The browser can fail to give a worker the frame it asked for, and as `wake` asks for one at a time the page would stand still for good (#1700).
// So the page answers at once once `frameOwed` ms have passed (seen on phones), and then on its own frames until the worker's come again. Out of sight neither comes.
const frameOwed = 40;
let owed;

// In Safari a worker's animation frames are a timer of 15 ms of its own (WebKit, WorkerAnimationController): of a screen's 60 pictures a second every
// tenth is never shown, and what glides makes a double step. There the page's frames are the worker's, and its own only the way out. The next
// one is asked for before this one is drawn: a picture that takes long misses no more than itself.
// And each shows the page as it was `behind` ms before the frame began: the newest touch is as old by then, so a finger is seen no later for it.
let behind = 0;
const touchAge = 12;
let waits;
let pageAsked;

// Low Power Mode halves the page's frames but not the worker's: after eleven steps in a row of half the speed the worker goes by its own, and back
// after eleven whole ones. A page busy for once makes one long step, and so does a rest.
let halved = false;
let [against, before, evened] = [0, 0, 0];

function askPage() {
  pageAsked ??= fromPage('raf').then((stamp) => {
    pageAsked = null;
    against = stamp - before < 25 === halved ? against + 1 : 0; // without a stamp it is not
    if (against > 10) halved = !halved, against = 0;
    before = stamp;
    owed = halved;
    if (!waits) return;
    askPage();
    // The touch for this frame can be right behind it. Before the press the core has no finger: its frame does not wait.
    if (finger) setTimeout(() => waits?.(stamp), 1);
    else waits(stamp);
  });
}

// Safari's stamps are whole milliseconds: of 16 and 17 a glide is not even. They go on by whole steps of a screen of 120 Hz, and follow slowly.
const screenStep = 25 / 3;

function even(stamp) {
  const past = stamp - performance.timeOrigin - evened;
  const near = Math.round(past / screenStep) * screenStep;
  return evened += past < 100 ? near + (past - near) / 16 : past;
}

function nextFrame(call) {
  let late;
  const give = (page) => call?.(page, clearTimeout(late), call = waits = null); // a stamp, or the page's message
  if (behind) {
    if (owed) requestAnimationFrame(give);
    else late = setTimeout(() => requestAnimationFrame(give, owed = true), frameOwed);
    waits = (stamp) => {
      if (!(stamp > 0)) give(stamp); // the page got no frame either
      else if (!owed || call.due) give(even(stamp));
      else call.due = true; // its own frame did not come between two of the page
    };
    askPage();
    return;
  }
  late = owed ? fromPage('raf').then(give) : setTimeout(() => fromPage('raf', owed = true).then(give), frameOwed);
  requestAnimationFrame((stamp) => give(stamp, owed = false));
}

async function probe(webgl) {
  let gpu = !!(await navigator.gpu?.requestAdapter().catch(() => null));
  if (!gpu && webgl !== false) {
    try { // without such a canvas or its WebGL2 this fails, and there is none
      const ctx = new OffscreenCanvas(1, 1).getContext('webgl2');
      gpu = !ctx.isContextLost();
      ctx.getExtension('WEBGL_lose_context')?.loseContext();
    } catch {}
  }
  postMessage({ type: 'probe', gpu });
}

// Only Chrome's stack begins with the message, and the message names the file.
const broken = (error) => postMessage({ type: 'error', start: true, error: `${error}\n${error.stack}` });

// The page's commands may come while the start still waits for the device, drawing by then: each waits for the start, in the order they came.
// One with an id is answered also by an error, or the page's promise would stay open for good (#1705).
const reply = (data, command) => start.then(command).catch((error) => ({ type: data.type, error })).then((result) => postMessage({ ...result, id: data.id }));

// gl.js, signs.js and debug.js import './render_host.js', which after a failed first try is not the name the worker runs under: that second
// copy of this module must not take the messages (#1751).
if (!self.document && !onmessage) onmessage = ({ data }) => {
  if (data.portBuffer) start.then((state) => state.inputReader.portEnd.onmessage({ data }));
  if (data.type === 'probe') probe(data.webgl);
  if (data.type === 'loaded') postMessage(data);
  if (data.type === 'start') {
    canvas = data.canvas;
    start = startRender(data, (message, moved) => postMessage(message, moved), nextFrame);
    start.catch(broken);
  }
  if (data.type === 'canvas') {
    [data.canvas.width, data.canvas.height] = [canvas.width, canvas.height];
    canvas = data.canvas;
  }
  asked[data.type]?.(behind && data.stamp || canvas);
  asked[data.type] = null;
  if (data.type === 'resize' && canvas) {
    [canvas.width, canvas.height] = [data.width, data.height];
    start.then((state) => {
      state.exports.jui_web_redraw?.();
      wake(state);
    }, () => {}); // a start that failed has said so
  }
  if (data.type === 'debug') reply(data, async (state) => (await import('./debug.js')).run(state, data));
  if (data.type === 'replay') reply(data, (state) => uploadReplay(state, data.url, data.keepalive));
  if (data.type === 'faces') start.then(sendFaces, () => {});
  if (data.type === 'away') {
    setAway(data.away);
    if (data.awake) behind = touchAge;
    clearInterval(beat);
    beat = data.awake && setInterval(() => {}, 500);
  }
  if (data.type === 'protocol') {
    wire.wireStarted = startProtocol(data);
    wire.wireStarted.catch(broken);
  }
  if (data.type === 'stream') wire.wireStarted.then(() => stream(data.url, data.tag));
};
