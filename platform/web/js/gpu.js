const instanceStride = 88;
const instanceAttributes = [
  { shaderLocation: 0, offset: 0, format: 'float32x4' },
  { shaderLocation: 1, offset: 16, format: 'float32x4' },
  { shaderLocation: 2, offset: 32, format: 'float32x4' },
  { shaderLocation: 3, offset: 48, format: 'float32x4' },
  { shaderLocation: 4, offset: 64, format: 'float32x4' },
  { shaderLocation: 5, offset: 80, format: 'unorm8x4' },
  { shaderLocation: 6, offset: 84, format: 'unorm8x4' },
];
const premultiplied = { srcFactor: 'one', dstFactor: 'one-minus-src-alpha', operation: 'add' };
const viewportBytes = 16;

export async function requestDevice(options) {
  if (!self.navigator || !navigator.gpu) throw new Error('no WebGPU');
  const adapter = await navigator.gpu.requestAdapter();
  if (!adapter) throw new Error('no WebGPU adapter');
  const info = adapter.info || {};
  if (options.expectAdapter && info.architecture !== options.expectAdapter) {
    throw new Error(`refusing adapter ${info.vendor}/${info.architecture}: expected ${options.expectAdapter}`);
  }
  return { device: await adapter.requestDevice(), info: { vendor: info.vendor, architecture: info.architecture } };
}

export function configure(canvas, device, options) {
  const format = navigator.gpu.getPreferredCanvasFormat();
  const context = canvas.getContext('webgpu');
  const usage = GPUTextureUsage.RENDER_ATTACHMENT | (options.readback ? GPUTextureUsage.COPY_SRC : 0);
  context.configure({ device, format, alphaMode: 'opaque', usage });
  const sampler = device.createSampler({ magFilter: 'linear', minFilter: 'linear' });
  const viewport = device.createBuffer({ size: viewportBytes, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  return { device, format, context, sampler, viewport, pipeline: null, bindGroup: null, instances: null, count: 0, clear: 0 };
}

export function createPipeline(gpu, source) {
  const module = gpu.device.createShaderModule({ code: source });
  const blend = { color: premultiplied, alpha: premultiplied };
  gpu.pipeline = gpu.device.createRenderPipeline({
    layout: 'auto',
    vertex: { module, entryPoint: 'quad_vertex', buffers: [{ arrayStride: instanceStride, stepMode: 'instance', attributes: instanceAttributes }] },
    fragment: { module, entryPoint: 'quad_fragment', targets: [{ format: gpu.format, blend }] },
    primitive: { topology: 'triangle-strip' },
  });
  if (!gpu.atlas) createAtlasPage(gpu, 1);
  gpu.bindGroup = null;
}

const texelBytes = 4;

export function createAtlasPage(gpu, side) {
  if (gpu.atlas) gpu.atlas.destroy();
  gpu.atlas = gpu.device.createTexture({ size: [side, side], format: 'rgba8unorm',
    usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST | GPUTextureUsage.COPY_SRC | GPUTextureUsage.RENDER_ATTACHMENT });
  gpu.atlasSide = side;
  gpu.bindGroup = null;
}

export function writeAtlas(gpu, texels, width, height) {
  if (!gpu.atlas || gpu.atlasSide !== width || width !== height) createAtlasPage(gpu, Math.max(width, height));
  if (!texels) return;
  gpu.device.queue.writeTexture({ texture: gpu.atlas }, texels, { bytesPerRow: width * texelBytes }, [width, height]);
}

export function writeAtlasTile(gpu, texels, left, top, width, height, stride) {
  if (!gpu.atlas || width === 0 || height === 0) return;
  gpu.device.queue.writeTexture({ texture: gpu.atlas, origin: [left, top] }, texels, { bytesPerRow: stride }, [width, height]);
}

export function writeAtlasImage(gpu, source, left, top, width, height) {
  if (!gpu.atlas || width === 0 || height === 0) return;
  gpu.device.queue.copyExternalImageToTexture({ source }, { texture: gpu.atlas, origin: [left, top], premultipliedAlpha: true }, [width, height]);
}

export async function decodeImage(url, width, height) {
  const blob = await (await fetch(url)).blob();
  return createImageBitmap(blob, { resizeWidth: width, resizeHeight: height, resizeQuality: 'high', premultiplyAlpha: 'premultiply',
    colorSpaceConversion: 'none' });
}

function bindGroupOf(gpu) {
  if (!gpu.bindGroup) {
    gpu.bindGroup = gpu.device.createBindGroup({ layout: gpu.pipeline.getBindGroupLayout(0), entries: [
      { binding: 0, resource: { buffer: gpu.viewport } },
      { binding: 1, resource: gpu.atlas.createView() },
      { binding: 2, resource: gpu.sampler },
    ] });
  }
  return gpu.bindGroup;
}

function reserve(gpu, count) {
  const size = Math.max(count, 1) * instanceStride;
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

export function draw(gpu, instances, count, clear, place = 0) {
  const first = place & placeMask;
  const total = Math.max(place >>> placeShift, first + count);
  if (first === 0) reserve(gpu, total);
  gpu.device.queue.writeBuffer(gpu.instances, first * instanceStride, instances);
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
  pass.setBindGroup(0, bindGroupOf(gpu));
  pass.setVertexBuffer(0, gpu.instances);
  pass.draw(4, gpu.count);
  pass.end();
  if (afterPass) afterPass(encoder, texture);
  gpu.device.queue.submit([encoder.finish()]);
}
