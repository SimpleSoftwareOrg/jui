import { drawParts, notePictures } from './render_host.js';

export const shader = 'quad.glsl';

const stride = 88;
const vectors = 5;
const vectorBytes = 16;
const placeShift = 16;
const placeMask = 0xffff;

function rendererOf(gl) {
  const named = gl.getExtension('WEBGL_debug_renderer_info');
  return String(gl.getParameter(named ? named.UNMASKED_RENDERER_WEBGL : gl.RENDERER));
}

export async function requestDevice(options) {
  const probe = new OffscreenCanvas(1, 1).getContext('webgl2');
  if (!probe) throw new Error('no WebGPU and no WebGL2');
  const name = rendererOf(probe);
  const lose = probe.getExtension('WEBGL_lose_context');
  if (lose) lose.loseContext();
  if (options.expectAdapter && !name.toLowerCase().includes(options.expectAdapter)) {
    throw new Error(`refusing WebGL2 renderer ${name}: expected ${options.expectAdapter}`);
  }
  return { device: null, info: { vendor: 'webgl2', architecture: name } };
}

export const whenAble = (canvas, call) => canvas.addEventListener('webglcontextrestored', call, { once: true });

export function configure(canvas, device, options) {
  const gl = canvas.getContext('webgl2', { antialias: false, depth: false, stencil: false, preserveDrawingBuffer: options.readback === true });
  if (!gl || gl.isContextLost()) throw new Error('no WebGL2 context');
  // Only a page that says so gets the context back.
  const deviceLost = new Promise((resolve) => { canvas.addEventListener('webglcontextlost', (event) => { event.preventDefault(); resolve(); }, { once: true }); });
  const queue = { onSubmittedWorkDone: () => Promise.resolve() };
  return { gl, deviceLost, format: 'rgba8unorm', context: { canvas }, device: { queue }, viewport: gl.createBuffer(), instances: gl.createBuffer(),
    pictures: new Map(), parts: [], pipeline: null, height: null, count: 0, clear: 0 };
}

function compile(gl, type, text) {
  const stage = gl.createShader(type);
  gl.shaderSource(stage, text);
  gl.compileShader(stage);
  if (!gl.getShaderParameter(stage, gl.COMPILE_STATUS)) throw new Error(`WebGL2 shader: ${gl.getShaderInfoLog(stage)}`);
  return stage;
}

function link(gl, stages) {
  const program = gl.createProgram();
  gl.attachShader(program, compile(gl, gl.VERTEX_SHADER, stages[0]));
  gl.attachShader(program, compile(gl, gl.FRAGMENT_SHADER, stages[1]));
  gl.linkProgram(program);
  if (!gl.getProgramParameter(program, gl.LINK_STATUS)) throw new Error(`WebGL2 program: ${gl.getProgramInfoLog(program)}`);
  return program;
}

// WebGL2 has no first instance: the attributes point to it.
function pointAt(gl, first) {
  for (let location = 0; location < vectors + 2; location++) {
    const bytes = location >= vectors;
    const offset = bytes ? vectors * vectorBytes + (location - vectors) * 4 : location * vectorBytes;
    gl.vertexAttribPointer(location, 4, bytes ? gl.UNSIGNED_BYTE : gl.FLOAT, bytes, stride, first * stride + offset);
  }
}

function describeInstances(gl, gpu) {
  gl.bindVertexArray(gl.createVertexArray());
  gl.bindBuffer(gl.ARRAY_BUFFER, gpu.instances);
  for (let location = 0; location < vectors + 2; location++) {
    gl.enableVertexAttribArray(location);
    gl.vertexAttribDivisor(location, 1);
  }
  pointAt(gl, 0);
}

export function createPipeline(gpu, source) {
  const stages = source.split(/(?=#version)/);
  if (stages.length !== 2) return { message: 'not a WebGL2 shader' };
  const gl = gpu.gl;
  const program = link(gl, stages);
  gl.useProgram(program);
  gl.uniformBlockBinding(program, gl.getUniformBlockIndex(program, 'Viewport_block_0Vertex'), 0);
  gl.bindBufferBase(gl.UNIFORM_BUFFER, 0, gpu.viewport);
  gl.uniform1i(gl.getUniformLocation(program, '_group_0_binding_1_fs'), 0);
  gpu.height = gl.getUniformLocation(program, 'jui_height');
  describeInstances(gl, gpu);
  gl.enable(gl.BLEND);
  gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);
  gpu.gpuPipeline = program;
  if (!gpu.atlasPage) createAtlasPage(gpu, 1);
}

export function createAtlasPage(gpu, width, height = width) {
  gpu.gl.deleteTexture(gpu.atlasPage ?? null);
  gpu.atlasPage = Object.assign(createPage(gpu.gl, width, height), { width, height });
}

// A clear page, bound: between two frames the atlas is the one that is bound.
function createPage(gl, width, height) {
  const page = gl.createTexture();
  gl.bindTexture(gl.TEXTURE_2D, page);
  gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, width, height);
  for (const [name, value] of [[gl.TEXTURE_MIN_FILTER, gl.LINEAR], [gl.TEXTURE_MAG_FILTER, gl.LINEAR], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE],
    [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.texParameteri(gl.TEXTURE_2D, name, value);
  return page;
}

function upload(gpu, left, top, width, height, source) {
  const gl = gpu.gl;
  gl.texSubImage2D(gl.TEXTURE_2D, 0, left, top, width, height, gl.RGBA, gl.UNSIGNED_BYTE, source);
}

export function writeAtlas(gpu, texels, width, height) {
  if (gpu.atlasPage?.width !== width || gpu.atlasPage.height !== height) createAtlasPage(gpu, width, height);
  if (texels) upload(gpu, 0, 0, width, height, texels.slice());
}

export function writeAtlasTile(gpu, texels, left, top, width, height) {
  if (gpu.atlasPage && width > 0 && height > 0) upload(gpu, left, top, width, height, texels.slice());
}

export function writePicture(gpu, number, { bitmap, left, top, width, height }) {
  gpu.pictures.set(number, createPage(gpu.gl, width, height));
  upload(gpu, left, top, bitmap.width, bitmap.height, bitmap);
  gpu.gl.bindTexture(gpu.gl.TEXTURE_2D, gpu.atlasPage);
}

export function forgetPicture(gpu, number) {
  gpu.gl.deleteTexture(gpu.pictures.get(number) ?? null);
  gpu.pictures.delete(number);
}

export function writeViewport(gpu, bytes) {
  const gl = gpu.gl;
  gl.bindBuffer(gl.UNIFORM_BUFFER, gpu.viewport);
  gl.bufferData(gl.UNIFORM_BUFFER, bytes.slice(), gl.DYNAMIC_DRAW);
}

export function draw(gpu, instances, count, clear, place = 0) {
  const gl = gpu.gl;
  const first = place & placeMask;
  const total = Math.max(place >>> placeShift, first + count);
  gl.bindBuffer(gl.ARRAY_BUFFER, gpu.instances);
  if (first === 0) gl.bufferData(gl.ARRAY_BUFFER, Math.max(total, 1) * stride, gl.DYNAMIC_DRAW);
  gl.bufferSubData(gl.ARRAY_BUFFER, first * stride, instances.slice());
  notePictures(gpu, instances, first);
  gpu.count = first + count;
  gpu.clear = clear;
  if (gpu.count >= total) encode(gpu);
}

export function encode(gpu) {
  if (!gpu.gpuPipeline) return;
  const gl = gpu.gl;
  const { width, height } = gpu.context.canvas;
  const unit = (shift) => ((gpu.clear >>> shift) & 255) / 255;
  gl.viewport(0, 0, width, height);
  gl.uniform1f(gpu.height, height);
  gl.clearColor(unit(0), unit(8), unit(16), unit(24));
  gl.clear(gl.COLOR_BUFFER_BIT);
  drawParts(gpu, (picture, first, count) => {
    gl.bindTexture(gl.TEXTURE_2D, picture ?? gpu.atlasPage);
    pointAt(gl, first);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, count);
  });
  gl.bindTexture(gl.TEXTURE_2D, gpu.atlasPage);
}

export function readPixels(gpu) {
  const gl = gpu.gl;
  const { width, height } = gpu.context.canvas;
  const rows = new Uint8Array(width * height * 4);
  gl.readPixels(0, 0, width, height, gl.RGBA, gl.UNSIGNED_BYTE, rows);
  const pixels = new Uint8Array(rows.length);
  for (let row = 0; row < height; row++) pixels.set(rows.subarray((height - 1 - row) * width * 4, (height - row) * width * 4), row * width * 4);
  return pixels;
}
