// Runs the real core (//catalogs/core:wasm, linked into its window of the shared memory) on WebGPU in this page: hands in the Ant fonts, replays a native scenario run's log (records
// in, a frame where the native runner drew one) and returns each frame digest next to the native one, then the last frame's pixels
// next to the native CPU raster golden. platform/web/tests/core/core_test.mjs writes the log as ops and judges the result.
// With ?gl the page draws through the WebGL2 fallback backend (js/gl.js, #73) instead.
import * as webgpu from '../js/render_host.js';
import { createWindows, handFonts, runCommands } from '../js/render_host.js';

const params = new URLSearchParams(location.search);
const backend = params.has('gl') ? await import('../js/gl.js') : webgpu;
const tiles = { drawn: false, late: 0 };
const driver = { ...backend,
  draw: (...rest) => { tiles.drawn = true; return backend.draw(...rest); },
  writeAtlasTile: (...rest) => { tiles.late += tiles.drawn ? 1 : 0; return backend.writeAtlasTile(...rest); } };
const acceptFailed = 0x80000000;
const frameAgain = 2;
const framePart = 4;
const settleLimit = 400;
const texelBytes = 4;
const rowAlignment = 256;
const headerBytes = 16;

function encodeBase64(bytes) {
  let text = '';
  for (let start = 0; start < bytes.length; start += 8192) text += String.fromCharCode(...bytes.subarray(start, start + 8192));
  return btoa(text);
}

const decode = (text) => Uint8Array.from(atob(text), (character) => character.charCodeAt(0));

function chunksOf(bytes, capacity) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const chunks = [];
  let start = 0;
  let offset = 0;
  while (offset + headerBytes <= bytes.length) {
    const length = view.getUint32(offset, true);
    if (offset + length - start > capacity) {
      chunks.push(bytes.subarray(start, offset));
      start = offset;
    }
    offset += length;
  }
  if (offset > start) chunks.push(bytes.subarray(start, offset));
  return chunks;
}

function deliver(state, bytes) {
  const exports = state.exports;
  let refused = 0;
  for (const chunk of chunksOf(bytes, exports.jui_web_inbox_capacity())) {
    new Uint8Array(state.memory.buffer, exports.jui_web_inbox(), chunk.length).set(chunk);
    refused += exports.jui_web_accept(chunk.length) & acceptFailed ? 1 : 0;
    runCommands(state);
  }
  return refused;
}

function frame(state) {
  tiles.drawn = false;
  let result = framePart;
  while (result & framePart) {
    result = state.exports.jui_web_frame();
    runCommands(state);
  }
  return result;
}

function digestOf(state) {
  const low = BigInt(state.exports.jui_web_digest(0) >>> 0);
  const high = BigInt(state.exports.jui_web_digest(1) >>> 0);
  return ((high << 32n) | low).toString(16).padStart(16, '0');
}

async function openCore(device, [width, height]) {
  const canvas = document.getElementById('screen');
  canvas.width = width;
  canvas.height = height;
  const gpu = driver.configure(canvas, device, { readback: true });
  driver.createPipeline(gpu, await (await fetch(`../${driver.shader || 'quad.wgsl'}`)).text());
  const module = await WebAssembly.compileStreaming(fetch(`../${params.get('core') ?? 'jui.wasm'}`));
  const windows = createWindows((await (await fetch('../catalogs/manifest.json')).json()).layout);
  const instance = await WebAssembly.instantiate(module, windows.imports);
  const messages = [];
  const state = { exports: instance.exports, memory: windows.memory, gpu, driver, post: (message) => messages.push(message), raf: () => {} };
  state.exports.jui_web_start();
  runCommands(state);
  return { state, messages };
}

async function readCanvas(gpu, width, height) {
  if (gpu.gl) {
    driver.encode(gpu);
    return driver.readPixels(gpu);
  }
  const stride = Math.ceil(width * texelBytes / rowAlignment) * rowAlignment;
  const readback = gpu.device.createBuffer({ size: stride * height, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
  driver.encode(gpu, (encoder, texture) => encoder.copyTextureToBuffer({ texture }, { buffer: readback, bytesPerRow: stride }, [width, height]));
  await readback.mapAsync(GPUMapMode.READ);
  const rows = new Uint8Array(readback.getMappedRange());
  const pixels = new Uint8Array(width * height * texelBytes);
  const swap = gpu.format.startsWith('bgra');
  for (let row = 0; row < height; row++) {
    for (let column = 0; column < width; column++) {
      const from = row * stride + column * texelBytes;
      const to = (row * width + column) * texelBytes;
      pixels.set([rows[from + (swap ? 2 : 0)], rows[from + 1], rows[from + (swap ? 0 : 2)], rows[from + 3]], to);
    }
  }
  return pixels;
}

async function goldenPixels(url, width, height) {
  const bitmap = await createImageBitmap(await (await fetch(url)).blob(), { colorSpaceConversion: 'none', premultiplyAlpha: 'none' });
  const canvas = new OffscreenCanvas(width, height);
  const context = canvas.getContext('2d', { colorSpace: 'srgb' });
  context.drawImage(bitmap, 0, 0);
  return context.getImageData(0, 0, width, height).data;
}

function compare(actual, expected) {
  let differing = 0;
  let largest = 0;
  for (let pixel = 0; pixel < actual.length; pixel += texelBytes) {
    let worst = 0;
    for (let channel = 0; channel < 3; channel++) worst = Math.max(worst, Math.abs(actual[pixel + channel] - expected[pixel + channel]));
    differing += worst > 2 ? 1 : 0;
    largest = Math.max(largest, worst);
  }
  return { differing, largest };
}

function settle(state) {
  let rounds = 0;
  while (rounds < settleLimit && frame(state) & frameAgain) rounds++;
  return rounds;
}

async function run() {
  const { device, info } = await driver.requestDevice({ expectAdapter: 'swiftshader' });
  const ops = await (await fetch(params.get('ops'))).json();
  const { state, messages } = await openCore(device, ops.size);
  const fonts = await handFonts(state, { fonts: '../fonts/fonts.json' });
  const frames = [];
  let refused = 0;
  for (const op of ops.ops) {
    if (op.records) refused += deliver(state, decode(op.records));
    else {
      const start = performance.now();
      frame(state);
      frames.push({ expected: op.frame, actual: digestOf(state), ms: performance.now() - start });
    }
  }
  const rounds = settle(state);
  const [width, height] = ops.size;
  const pixels = await readCanvas(state.gpu, width, height);
  const image = compare(pixels, await goldenPixels(ops.golden, width, height));
  const errors = messages.filter((message) => message.type === 'error' || message.type === 'rejected');
  return { adapter: info, rings: 'jui_web_replay_size' in state.exports, fonts, frames, refused, rounds, late: tiles.late, image, errors, pixels: encodeBase64(pixels) };
}

window.coreResult = run().catch((error) => ({ error: String(error.stack || error) }));
