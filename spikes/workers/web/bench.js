import { now, openReader, openWriter } from './channel.js';

const gapMilliseconds = 2;
const canvasWidth = 640;
const canvasHeight = 400;
const instanceFloats = 14;

function sleeper() {
  if (typeof SharedArrayBuffer !== 'function') return () => new Promise((resolve) => setTimeout(resolve, gapMilliseconds));
  const cell = new Int32Array(new SharedArrayBuffer(4));
  return async () => Atomics.wait(cell, 0, 0, gapMilliseconds);
}

async function receive(reader, inbox, mode) {
  let length = reader.drain(inbox);
  while (!length) {
    if (mode === 'ring-wait') reader.waitSync(1000);
    else if (mode === 'ring-async') await reader.waitAsync();
    else await new Promise((resolve) => reader.arm(resolve));
    length = reader.drain(inbox);
  }
  return length;
}

export async function consume(exports, inbox, setup) {
  const reader = openReader(setup.end);
  const samples = {};
  let rejected = 0;
  for (const size of setup.sizes) {
    const latencies = [];
    for (let iteration = 0; iteration < setup.iterations; iteration++) {
      const length = await receive(reader, inbox, setup.mode);
      const accepted = exports.render_accept(length);
      latencies.push((now() - reader.stamp) * 1000);
      if (accepted !== size) rejected++;
      if (reader.acknowledge) reader.acknowledge();
    }
    samples[size] = latencies;
  }
  return { type: 'bench-consumed', mode: setup.mode, samples, rejected };
}

function acknowledged(writer, mode) {
  if (mode !== 'transfer') {
    const seen = writer.acknowledged();
    return () => writer.waitForAck(seen);
  }
  const returned = writer.returned;
  return () => new Promise((resolve) => {
    if (writer.returned > returned) resolve();
    else writer.onReturn = () => { writer.onReturn = null; resolve(); };
  });
}

export async function produce(exports, setup) {
  const writer = openWriter(setup.end);
  const sleep = sleeper();
  const roundTrips = {};
  for (const size of setup.sizes) {
    const trips = [];
    for (let iteration = 0; iteration < setup.iterations; iteration++) {
      await sleep();
      const length = exports.proto_bench(size, iteration * size);
      const bytes = new Uint8Array(exports.memory.buffer, exports.proto_outbox_address(), length);
      const ack = acknowledged(writer, setup.mode);
      const stamp = now();
      writer.send(bytes, stamp);
      await ack();
      trips.push((now() - stamp) * 1000);
    }
    roundTrips[size] = trips;
  }
  return { type: 'bench-produced', mode: setup.mode, roundTrips };
}

function pixelAt(pixels, x, y, bgra) {
  const offset = (y * canvasWidth + x) * 4;
  const colour = [pixels[offset], pixels[offset + 1], pixels[offset + 2]];
  return bgra ? colour.reverse() : colour;
}

function checkCentres(pixels, instances, count, bgra) {
  let matched = 0;
  for (let index = 0; index < count; index++) {
    const base = index * instanceFloats;
    const x = Math.floor(instances.getFloat32(base * 4, true) + instances.getFloat32(base * 4 + 8, true) / 2);
    const y = Math.floor(instances.getFloat32(base * 4 + 4, true) + instances.getFloat32(base * 4 + 12, true) / 2);
    const fill = instances.getUint32(base * 4 + 16, true);
    const expected = [fill & 255, (fill >>> 8) & 255, (fill >>> 16) & 255];
    const actual = pixelAt(pixels, x, y, bgra);
    if (expected.every((value, channel) => Math.abs(value - actual[channel]) <= 2)) matched++;
  }
  return matched;
}

export async function readback(state, encodeFrame) {
  const { gpu, exports } = state;
  const buffer = gpu.device.createBuffer({ size: canvasWidth * canvasHeight * 4, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
  encodeFrame(gpu, (encoder, texture) =>
    encoder.copyTextureToBuffer({ texture }, { buffer, bytesPerRow: canvasWidth * 4 }, [canvasWidth, canvasHeight]));
  await buffer.mapAsync(GPUMapMode.READ);
  const pixels = new Uint8Array(buffer.getMappedRange());
  const count = exports.render_instance_count();
  const instances = new DataView(exports.memory.buffer, exports.render_instances_address(), count * instanceFloats * 4);
  const matched = checkCentres(pixels, instances, count, gpu.format.startsWith('bgra'));
  const clear = pixelAt(pixels, canvasWidth - 1, canvasHeight - 1, gpu.format.startsWith('bgra'));
  buffer.unmap();
  return { type: 'verified', count, matched, clear, format: gpu.format };
}
