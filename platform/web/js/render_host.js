import { now, openReader, openWriter } from './channel.js';
import * as webgpu from './gpu.js';
import { RecordBatch, wholePrefix } from './records.js';

// Package windows and the package loader (docs/web-driver.md, Packages).
export const registerStatus = ['ok', 'slot', 'abi', 'catalog', 'bounds', 'shape'];

export function createWindows({ memoryPages, tableSlots }) {
  const memory = new WebAssembly.Memory({ initial: memoryPages, maximum: memoryPages });
  const table = new WebAssembly.Table({ initial: tableSlots, maximum: tableSlots, element: 'anyfunc' });
  return { memory, table, imports: { env: { memory, __indirect_function_table: table } } };
}

const fail = (reason, error) => Object.assign(error instanceof Error ? error : new Error(String(error)), { reason });

async function download(url, expected) {
  const response = await fetch(url, { cache: 'force-cache' }).catch((error) => { throw fail('fetch', error); });
  if (!response.ok) throw fail('fetch', response.status);
  try {
    if (!expected) return await WebAssembly.compileStreaming(response);
    const bytes = await response.arrayBuffer();
    const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
    if (!hash.reduce((text, byte) => text + byte.toString(16).padStart(2, '0'), '').startsWith(expected)) throw fail('integrity', 'digest');
    return await WebAssembly.compile(bytes);
  } catch (error) {
    throw error.reason ? error : fail('compile', error);
  }
}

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
    prefetch(catalog);
    try {
      if (compiled.has(catalog)) {
        const { exports } = await WebAssembly.instantiate(await compiled.get(catalog), { env: { ...core.exports, ...windows.imports.env } });
        const code = register(entry.slot, exports[`${entry.package}_package`]());
        reason = code === 0 ? 'ok' : registerStatus[code] || 'register';
      }
    } catch (error) {
      reason = error.reason || 'instantiate';
    }
    const result = { catalog, loaded: reason === 'ok', reason, milliseconds: performance.now() - startedAt };
    report(result);
    return result;
  };
  const load = (catalog) => loaded.get(catalog) || loaded.set(catalog, run(catalog)).get(catalog);
  return { prefetch: (catalogs) => catalogs.forEach(prefetch), load, loadAll: (catalogs) => Promise.all(catalogs.map(load)) };
}

const acceptFailed = 0x80000000;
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

function bytesOf(state, pointer, length) {
  return new Uint8Array(state.memory.buffer, pointer, length);
}

const commandTable = [
  null,
  (state, [pointer, length]) => state.driver.createPipeline(state.gpu, decoder.decode(bytesOf(state, pointer, length))),
  (state, [pointer, width, height]) => state.driver.writeAtlas(state.gpu, pointer ? bytesOf(state, pointer, width * height * texelBytes) : null, width, height),
  (state, [pointer]) => state.driver.writeViewport(state.gpu, bytesOf(state, pointer, viewportBytes)),
  (state, [pointer, count, clear, place]) => state.driver.draw(state.gpu, bytesOf(state, pointer, count * instanceBytes), count, clear, place),
  (state, [left, top, width, height]) => state.post({ type: 'ime', x: left | 0, y: top | 0, width: width | 0, height: height | 0, edit: editOf(state) }),
  (state, [pointer, length]) => state.post({ type: 'selection', text: decoder.decode(bytesOf(state, pointer, length)) }),
  (state, [code]) => state.post({ type: 'cursor', code }),
  (state, [pointer, length]) => state.post({ type: 'log', text: decoder.decode(bytesOf(state, pointer, length)) }),
  (state, [pointer, length]) => state.post({ type: 'a11y', bytes: bytesOf(state, pointer, length).slice() }),
  (state, [pointer, length]) => requestCatalog(state, decoder.decode(bytesOf(state, pointer, length))),
  (state, [pointer, origin, size]) => writeTile(state, pointer, origin, size),
  (state, [pointer, length, origin, size]) => loadImage(state, decoder.decode(bytesOf(state, pointer, length)), origin, size),
  (state, [requests, pointer, length]) => state.post({ type: 'clipboard', requests, text: decoder.decode(bytesOf(state, pointer, length)) }),
];

const editWords = 11;
const editHeight = 9;
const editFlags = 10;
const editLocked = 6;

function editOf(state) {
  const read = state.exports.jui_web_edit_state;
  const words = read && new Uint32Array(state.memory.buffer, read(), editWords);
  return !words || (words[0] | words[editHeight] | words[editFlags]) && !(words[editFlags] & editLocked) && { text: decoder.decode(bytesOf(state, words[0], words[1])), start: words[2], end: words[3], flags: words[editFlags] };
}

function writeTile(state, pointer, origin, size) {
  const [width, height] = [size & areaMask, size >>> areaShift];
  state.driver.writeAtlasTile(state.gpu, bytesOf(state, pointer, width * height * texelBytes), origin & areaMask, origin >>> areaShift, width, height, width * texelBytes);
}

function loadImage(state, url, origin, size) {
  const [left, top, width, height] = [origin & areaMask, origin >>> areaShift, size & areaMask, size >>> areaShift];
  webgpu.decodeImage(url, width, height).then((bitmap) => {
    state.driver.writeAtlasImage(state.gpu, bitmap, left, top, width, height);
    bitmap.close();
    return true;
  }, () => false).then((loaded) => {
    if (state.exports.jui_web_image_ready) state.exports.jui_web_image_ready(origin, size, loaded ? 1 : 0);
    wake(state);
  });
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

function requestCatalog(state, catalog) {
  if (!state.packages) return;
  state.packages.load(catalog).then((result) => {
    state.post({ type: 'package', ...result });
    wake(state);
  });
}

const importsMemory = (module) => WebAssembly.Module.imports(module).some((entry) => entry.kind === 'memory');

async function openWindows(state, config) {
  if (!importsMemory(await state.module)) return null;
  const layout = config.layout || config.packages;
  if (!layout) throw new Error('the core imports the shared memory: name a release manifest (layout or packages)');
  const manifest = await (await fetch(layout)).json();
  state.windows = createWindows(manifest.layout);
  return config.packages ? manifest : null;
}

function startPackages(state, manifest) {
  if (!manifest) return;
  const register = (slot, descriptor) => state.exports.jui_web_package_register(slot, descriptor);
  state.packages = createPackageLoader({ manifest, base: state.packagesBase, windows: state.windows, core: state, register });
}

async function instantiateCore(state) {
  const instance = await WebAssembly.instantiate(await state.module, state.windows ? state.windows.imports : {});
  state.exports = instance.exports;
  state.memory = state.windows ? state.windows.memory : instance.exports.memory;
}

function view(state, pointer, length) {
  return new Uint8Array(state.memory.buffer, pointer, length);
}

function stage(state, source, length) {
  const whole = wholePrefix(source.buffer, source.used);
  if (state.inboxUsed + whole > state.capacity) deliver(state);
  state.inbox.set(source.buffer.subarray(0, whole), state.inboxUsed);
  state.inboxUsed += whole;
  source.buffer.copyWithin(0, whole, source.used);
  source.used -= whole;
  return length > 0;
}

function collect(state, source) {
  let more = true;
  while (more) {
    const length = source.reader.drain(source.buffer.subarray(source.used));
    source.used += length;
    more = stage(state, source, length);
  }
}

function refused(state, accepted, length) {
  state.post({ type: 'rejected', accepted: accepted & ~acceptFailed, length });
  if (!state.refusalTold) console.warn('jui: the core refused a record; the agent gets an error');
  state.refusalTold = true;
}

function deliver(state) {
  const length = state.inboxUsed;
  if (!length) return;
  state.inboxUsed = 0;
  view(state, state.exports.jui_web_inbox(), state.capacity).set(state.inbox.subarray(0, length));
  const accepted = state.exports.jui_web_accept(length);
  if (accepted & acceptFailed) refused(state, accepted, length);
  runCommands(state);
}

function sendActions(state) {
  const length = state.exports.jui_web_outbox_take();
  if (length) state.actions.send(view(state, state.exports.jui_web_outbox(), length).slice());
}

function frame(state) {
  state.scheduled = false;
  const tick = now();
  state.sources.forEach((source) => collect(state, source));
  state.frames.frame(Math.round(performance.now() * 1000), Math.round(tick), ++state.frameCount);
  const own = state.frames.take();
  if (state.inboxUsed + own.length > state.capacity) deliver(state);
  state.inbox.set(own, state.inboxUsed);
  state.inboxUsed += own.length;
  deliver(state);
  sendActions(state);
  let result = framePart;
  while (result & framePart) {
    result = state.exports.jui_web_frame();
    runCommands(state);
  }
  if (result & frameDrew) present(state, tick);
  if (result & frameAgain) wake(state);
  state.records.arm(() => wake(state));
  state.input.arm(() => wake(state));
}

function present(state, tick) {
  state.drawn++;
  if (!state.debug) return;
  const submitted = now();
  state.gpu.device.queue.onSubmittedWorkDone().then(() => state.post({ type: 'frame', tick, submitted, done: now(), drawn: state.drawn }));
}

function wake(state) {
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

async function fetchBytes(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(`font ${url}: ${response.status}`);
  return new Uint8Array(await response.arrayBuffer());
}

function handOne(state, file, bytes) {
  const exports = state.exports;
  const address = exports.jui_web_font_reserve(file, bytes.length);
  if (!address) return { file, status: refused };
  new Uint8Array(state.memory.buffer, address, bytes.length).set(bytes);
  return { file, status: exports.jui_web_font_commit(file) };
}

export async function handFonts(state, config) {
  if (!config.fonts || !state.exports.jui_web_font_reserve) return [];
  const base = new URL(config.fonts, self.location.href);
  const manifest = await (await fetch(base)).json();
  const files = manifest.families[config.fontFamily || themes[config.theme]?.[1] || manifest.default] || [];
  const loads = files.map((file) => fetchBytes(new URL(manifest.files[file], base)).catch(() => null));
  const results = [];
  for (let index = 0; index < files.length; index++) {
    const bytes = await loads[index];
    results.push(bytes ? handOne(state, files[index], bytes) : { file: files[index], status: 'fetch' });
  }
  return results;
}

// Replay ring (#26): the core's ring as jui_replay_export writes it, read through the inbox a slice at a time, POSTed to the agent.
function exportReplay(state) {
  const { jui_web_replay_size: size, jui_web_replay_export: take } = state.exports;
  if (!size || !take) return null;
  const bytes = new Uint8Array(size());
  for (let offset = 0, count = 1; offset < bytes.length && count > 0; offset += count) {
    count = take(offset);
    bytes.set(view(state, state.exports.jui_web_inbox(), count), offset);
  }
  return bytes;
}

export async function uploadReplay(state, url, keepalive = false) {
  const bytes = url ? exportReplay(state) : null;
  if (!bytes) return { type: 'replay', uploaded: false, reason: url ? 'core' : 'url', bytes: 0 };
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
    const driver = await import('./gl.js');
    return { driver, ...(await driver.requestDevice(config)) };
  }
}

export async function startRender(message, post, raf) {
  const started = now();
  const config = message.config;
  const state = { post, raf, debug: config.debug === true, inboxUsed: 0, frameCount: 0, drawn: 0, scheduled: false,
    frames: new RecordBatch(frameRecordBytes) };
  state.module = WebAssembly.compileStreaming(fetch(config.core));
  const { driver, device, info } = await openDriver(config);
  state.driver = driver;
  state.gpu = driver.configure(message.canvas, device, config);
  const manifest = await openWindows(state, config);
  state.packagesBase = config.packages;
  if (config.shader) driver.createPipeline(state.gpu, await (await fetch(new URL(driver.shader || config.shader, config.shader))).text());
  await instantiateCore(state);
  startPackages(state, manifest);
  state.capacity = state.exports.jui_web_inbox_capacity();
  state.inbox = new Uint8Array(state.capacity);
  state.records = openReader(message.records);
  state.input = openReader(message.input);
  state.sources = [state.records, state.input].map((reader) => ({ reader, buffer: new Uint8Array(state.capacity), used: 0 }));
  state.actions = openWriter(message.actions);
  state.exports.jui_web_start();
  state.exports.jui_web_theme?.((themes[config.theme] || themes.ant)[0], densities[config.density] ?? 1);
  runCommands(state);
  handFonts(state, config).then((results) => {
    if (results.length) state.post({ type: 'fonts', results });
    wake(state);
  });
  state.adapter = info;
  post({ type: 'ready', adapter: info, started, at: now(), isolated: self.crossOriginIsolated === true, format: state.gpu.format });
  wake(state);
  return state;
}

// The render worker (main.js starts this module as one): probe, start, resize, debug and replay messages. On the main thread
// (renderIn 'main') the module is imported for startRender only.
let worker = null;
let canvas = null;
async function probe() {
  const adapter = navigator.gpu ? await navigator.gpu.requestAdapter() : null;
  postMessage({ type: 'probe', gpu: adapter !== null });
}

async function debugCommand(message) {
  postMessage(await (await import('./debug.js')).run(worker, message));
}

if (!self.document) onmessage = ({ data }) => {
  if (data.type === 'probe') probe();
  if (data.type === 'start') {
    canvas = data.canvas;
    startRender(data, (message) => postMessage(message), (callback) => requestAnimationFrame(callback)).then((started) => { worker = started; })
      .catch((error) => postMessage({ type: 'error', error: String(error.stack || error) }));
  }
  if (data.type === 'resize' && canvas) {
    canvas.width = data.width;
    canvas.height = data.height;
  }
  if (data.type === 'debug') debugCommand(data);
  if (data.type === 'replay' && worker) uploadReplay(worker, data.url, data.keepalive).then((result) => postMessage({ ...result, id: data.id }));
};
