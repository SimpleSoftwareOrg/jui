// Draws the probe's components sheet on WebGPU from GPU-form atlas tiles (one writeTexture per glyph) and returns the pixels next to
// the CPU raster of the same sheet from the CPU-form atlas. platform/web/tests/atlas/atlas_test.mjs compares them.
import { decodePicture } from '../js/pictures.js';
import { createAtlasPage, createPipeline, encode, requestDevice, writePicture, writeAtlasTile, writeViewport } from '../js/render_host.js';

const instanceBytes = 88;
const headerWords = 4;
const texelBytes = 4;
const rowAlignment = 256;
const imageSide = 8;
const pictureNumber = 1;

function tilesOf(memory, pointer, length) {
  const bytes = new Uint8Array(memory.buffer, pointer, length).slice();
  const tiles = [];
  for (let offset = 0; offset < length;) {
    const [left, top, width, height] = new Int32Array(bytes.buffer, offset, headerWords);
    offset += headerWords * 4;
    tiles.push({ left, top, width, height, texels: bytes.subarray(offset, offset + width * height * texelBytes) });
    offset += width * height * texelBytes;
  }
  return tiles;
}

async function loadProbe() {
  const { instance } = await WebAssembly.instantiateStreaming(fetch('../probe.wasm'), {});
  return instance.exports;
}

function sheetOf(probe) {
  const count = probe.probe_sheet(1);
  if (!count) throw new Error('the GPU-form sheet did not finish');
  const memory = probe.memory;
  const instances = new Uint8Array(memory.buffer, probe.probe_sheet_instances(), count * instanceBytes).slice();
  const tiles = tilesOf(memory, probe.probe_sheet_tiles(), probe.probe_sheet_tile_bytes());
  const size = probe.probe_sheet_size();
  const [width, height] = [size & 0xffff, size >>> 16];
  if (probe.probe_sheet(0) !== count) throw new Error('the CPU-form sheet differs in length');
  const expected = new Uint8Array(memory.buffer, probe.probe_sheet_pixels(), width * height * texelBytes).slice();
  return { count, instances, tiles, width, height, side: probe.probe_sheet_atlas_side(), expected };
}

function targetOf(device, width, height) {
  const texture = device.createTexture({ size: [width, height], format: 'rgba8unorm',
    usage: GPUTextureUsage.RENDER_ATTACHMENT | GPUTextureUsage.COPY_SRC });
  return { getCurrentTexture: () => texture };
}

async function drawSheet(device, sheet) {
  const sampler = device.createSampler({ magFilter: 'linear', minFilter: 'linear' });
  const viewport = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  const gpu = { device, format: 'rgba8unorm', context: targetOf(device, sheet.width, sheet.height), sampler, viewport, pictures: new Map(), parts: [], clear: 0, count: sheet.count };
  createPipeline(gpu, await (await fetch('../quad.wgsl')).text());
  createAtlasPage(gpu, sheet.side);
  sheet.tiles.forEach((tile) => writeAtlasTile(gpu, tile.texels, tile.left, tile.top, tile.width, tile.height, tile.width * texelBytes));
  writeViewport(gpu, new Float32Array([sheet.width, sheet.height, 1 / sheet.width, 1 / sheet.height]));
  gpu.instances = device.createBuffer({ size: sheet.instances.byteLength, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
  device.queue.writeBuffer(gpu.instances, 0, sheet.instances);
  const stride = Math.ceil(sheet.width * texelBytes / rowAlignment) * rowAlignment;
  const readback = device.createBuffer({ size: stride * sheet.height, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
  encode(gpu, (encoder, texture) => encoder.copyTextureToBuffer({ texture }, { buffer: readback, bytesPerRow: stride }, [sheet.width, sheet.height]));
  return { gpu, pixels: await rowsOf(readback, stride, sheet.width, sheet.height) };
}

async function rowsOf(readback, stride, width, height) {
  await readback.mapAsync(GPUMapMode.READ);
  const rows = new Uint8Array(readback.getMappedRange());
  const pixels = new Uint8Array(width * height * texelBytes);
  for (let row = 0; row < height; row++) {
    pixels.set(rows.subarray(row * stride, row * stride + width * texelBytes), row * width * texelBytes);
  }
  readback.unmap();
  return pixels;
}

async function image() {
  const canvas = new OffscreenCanvas(imageSide, imageSide);
  const context = canvas.getContext('2d');
  context.fillStyle = 'rgb(0, 128, 255)';
  context.fillRect(0, 0, imageSide, imageSide / 2);
  context.fillStyle = 'rgba(255, 0, 0, 0.5)';
  context.fillRect(0, imageSide / 2, imageSide, imageSide / 2);
  return canvas.convertToBlob({ type: 'image/png' });
}

async function pictureOf(gpu) {
  const picture = await decodePicture(await image(), imageSide, imageSide);
  writePicture(gpu, pictureNumber, picture);
  picture.bitmap.close();
  const readback = gpu.device.createBuffer({ size: rowAlignment * imageSide, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
  const encoder = gpu.device.createCommandEncoder();
  encoder.copyTextureToBuffer({ texture: gpu.pictures.get(pictureNumber).texture }, { buffer: readback, bytesPerRow: rowAlignment }, [imageSide, imageSide]);
  gpu.device.queue.submit([encoder.finish()]);
  const pixels = await rowsOf(readback, rowAlignment, imageSide, imageSide);
  const firstOf = (row) => Array.from(pixels.subarray(row * imageSide * texelBytes, row * imageSide * texelBytes + texelBytes));
  return { opaque: firstOf(0), half: firstOf(imageSide - 1) };
}

function compare(actual, expected) {
  let differing = 0;
  let largest = 0;
  for (let pixel = 0; pixel < actual.length; pixel += texelBytes) {
    let worst = 0;
    for (let channel = 0; channel < texelBytes; channel++) worst = Math.max(worst, Math.abs(actual[pixel + channel] - expected[pixel + channel]));
    differing += worst > 0 ? 1 : 0;
    largest = Math.max(largest, worst);
  }
  return { differing, largest };
}

async function run() {
  const { device, info } = await requestDevice({ expectAdapter: 'swiftshader' });
  const sheet = sheetOf(await loadProbe());
  const { gpu, pixels } = await drawSheet(device, sheet);
  const image = await pictureOf(gpu);
  const inked = sheet.expected.some((value, index) => index % texelBytes !== 3 && value < 128);
  return { adapter: info, image, tiles: sheet.tiles.length, instances: sheet.count, width: sheet.width, height: sheet.height, inked,
    ...compare(pixels, sheet.expected), pixels: Array.from(pixels), expected: Array.from(sheet.expected) };
}

window.atlasResult = run().catch((error) => ({ error: String(error && error.stack || error) }));
