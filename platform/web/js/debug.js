import { encode } from './gpu.js';

const rowAlignment = 256;
const bytesPerPixel = 4;

async function pixels(state, points) {
  const canvas = state.gpu.context.canvas;
  const width = canvas.width;
  const height = canvas.height;
  const rowBytes = Math.ceil(width * bytesPerPixel / rowAlignment) * rowAlignment;
  const buffer = state.gpu.device.createBuffer({ size: rowBytes * height, usage: GPUBufferUsage.COPY_DST | GPUBufferUsage.MAP_READ });
  encode(state.gpu, (encoder, texture) => encoder.copyTextureToBuffer({ texture }, { buffer, bytesPerRow: rowBytes }, [width, height]));
  await buffer.mapAsync(GPUMapMode.READ);
  const bytes = new Uint8Array(buffer.getMappedRange());
  const swapped = state.gpu.format.startsWith('bgra');
  const read = ([x, y]) => {
    const at = y * rowBytes + x * bytesPerPixel;
    return swapped ? [bytes[at + 2], bytes[at + 1], bytes[at], bytes[at + 3]] : [bytes[at], bytes[at + 1], bytes[at + 2], bytes[at + 3]];
  };
  const result = points.map(read);
  buffer.unmap();
  buffer.destroy();
  return result;
}

export async function run(state, message) {
  const reply = { type: 'debug', id: message.id };
  if (message.command === 'stats') {
    reply.stats = Array.from({ length: message.count }, (_, index) => state.exports.jui_web_stat(index));
  }
  if (message.command === 'pixels') reply.pixels = await pixels(state, message.points);
  if (message.command === 'adapter') reply.adapter = state.adapter;
  return reply;
}
