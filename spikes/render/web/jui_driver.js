const instanceStride = 56;
const instanceAttributes = [
  { shaderLocation: 0, offset: 0, format: 'float32x4' },
  { shaderLocation: 1, offset: 16, format: 'unorm8x4' },
  { shaderLocation: 2, offset: 20, format: 'unorm8x4' },
  { shaderLocation: 3, offset: 24, format: 'float32x4' },
  { shaderLocation: 4, offset: 40, format: 'float32x4' },
];
const premultiplied = { srcFactor: 'one', dstFactor: 'one-minus-src-alpha', operation: 'add' };

export async function startJui(canvas, wasmUrl, hooks = {}) {
  const module = WebAssembly.compileStreaming(fetch(wasmUrl));
  const adapter = await navigator.gpu.requestAdapter();
  if (hooks.checkAdapter) hooks.checkAdapter(adapter);
  const device = await adapter.requestDevice();
  const format = navigator.gpu.getPreferredCanvasFormat();
  const context = canvas.getContext('webgpu');
  context.configure({ device, format, alphaMode: 'opaque', usage: GPUTextureUsage.RENDER_ATTACHMENT | (hooks.usage || 0) });
  const gpu = { device, format, context, hooks, memory: null, pipeline: null, bindGroup: null };
  const bytes = (pointer, length) => new Uint8Array(gpu.memory.buffer, pointer, length);
  gpu.viewport = device.createBuffer({ size: 16, usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST });
  gpu.sampler = device.createSampler({ magFilter: 'nearest', minFilter: 'nearest' });
  const imports = {
    jui_gpu: {
      create_pipeline: (pointer, length) => createPipeline(gpu, new TextDecoder().decode(bytes(pointer, length))),
      write_atlas: (pointer, width, height) => writeAtlas(gpu, bytes(pointer, width * height), width, height),
      write_viewport: (pointer) => device.queue.writeBuffer(gpu.viewport, 0, bytes(pointer, 16)),
      draw_quads: (pointer, count, clear) => drawQuads(gpu, bytes(pointer, count * instanceStride), count, clear, hooks),
    },
  };
  const instance = await WebAssembly.instantiate(await module, imports);
  gpu.memory = instance.exports.memory;
  if (hooks.ready) hooks.ready();
  instance.exports.jui_start();
  return { gpu, exports: instance.exports };
}

function createPipeline(gpu, source) {
  const module = gpu.device.createShaderModule({ code: source });
  if (gpu.hooks.shader) gpu.hooks.shader(module);
  gpu.pipeline = gpu.device.createRenderPipeline({
    layout: 'auto',
    vertex: { module, entryPoint: 'quad_vertex',
      buffers: [{ arrayStride: instanceStride, stepMode: 'instance', attributes: instanceAttributes }] },
    fragment: { module, entryPoint: 'quad_fragment',
      targets: [{ format: gpu.format, blend: { color: premultiplied, alpha: premultiplied } }] },
    primitive: { topology: 'triangle-strip' },
  });
}

function writeAtlas(gpu, texels, width, height) {
  gpu.atlas = gpu.device.createTexture({ size: [width, height], format: 'r8unorm',
    usage: GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST });
  gpu.device.queue.writeTexture({ texture: gpu.atlas }, texels, { bytesPerRow: width }, [width, height]);
  gpu.bindGroup = gpu.device.createBindGroup({ layout: gpu.pipeline.getBindGroupLayout(0), entries: [
    { binding: 0, resource: { buffer: gpu.viewport } },
    { binding: 1, resource: gpu.atlas.createView() },
    { binding: 2, resource: gpu.sampler },
  ] });
}

function ensureInstanceBuffer(gpu, size) {
  if (gpu.instances && gpu.instances.size >= size) return;
  gpu.instances = gpu.device.createBuffer({ size, usage: GPUBufferUsage.VERTEX | GPUBufferUsage.COPY_DST });
}

function drawQuads(gpu, instances, count, clear, hooks) {
  ensureInstanceBuffer(gpu, Math.max(instances.byteLength, instanceStride));
  gpu.device.queue.writeBuffer(gpu.instances, 0, instances);
  const texture = gpu.context.getCurrentTexture();
  const encoder = gpu.device.createCommandEncoder();
  const unit = (shift) => ((clear >>> shift) & 255) / 255;
  const pass = encoder.beginRenderPass({ colorAttachments: [{ view: texture.createView(), loadOp: 'clear', storeOp: 'store',
    clearValue: { r: unit(0), g: unit(8), b: unit(16), a: unit(24) } }] });
  pass.setPipeline(gpu.pipeline);
  pass.setBindGroup(0, gpu.bindGroup);
  pass.setVertexBuffer(0, gpu.instances);
  pass.draw(4, count);
  pass.end();
  if (hooks.encoded) hooks.encoded(encoder, texture, gpu.device);
  gpu.device.queue.submit([encoder.finish()]);
}
