import assert from 'node:assert/strict';

const posted = [];
let gpuImpl = () => null;
let glImpl = () => null;
let offscreenCalls = 0;
let loseCalls = 0;

globalThis.self = {};
globalThis.onmessage = undefined;
globalThis.postMessage = (message) => posted.push(message);
Object.defineProperty(globalThis, 'navigator', {
  configurable: true,
  value: { gpu: { requestAdapter: () => gpuImpl() } },
});
globalThis.OffscreenCanvas = class OffscreenCanvas {
  constructor() { offscreenCalls++; }
  getContext(kind) { return kind === 'webgl2' ? glImpl() : null; }
};

const { reopenDevice } = await import('../js/render_host.js');

async function probe(webgl) {
  posted.length = 0;
  offscreenCalls = 0;
  loseCalls = 0;
  globalThis.onmessage({ data: { type: 'probe', webgl } });
  for (let i = 0; i < 20 && !posted.length; i++) await new Promise((resolve) => setImmediate(resolve));
  assert.equal(posted.length, 1, 'probe posts exactly one reply');
  assert.equal(posted[0].type, 'probe');
  return posted[0].gpu;
}

const healthyGl = () => ({
  isContextLost: () => false,
  getExtension: (name) => (name === 'WEBGL_lose_context' ? { loseContext: () => loseCalls++ } : null),
});

gpuImpl = async () => null;
glImpl = healthyGl;
assert.equal(await probe(undefined), true, 'WebGL2 on OffscreenCanvas enables worker rendering when WebGPU is absent');
assert.equal(loseCalls, 1, 'probe releases its temporary WebGL2 context');

assert.equal(await probe(false), false, 'webgl: false keeps worker probe false when WebGPU is absent');

glImpl = () => null;
assert.equal(await probe(undefined), false, 'falls back to main thread when neither WebGPU nor WebGL2 works');

glImpl = () => { throw new Error('blocked'); };
assert.equal(await probe(undefined), false, 'falls back to main thread when WebGL2 throws');

glImpl = () => ({ isContextLost: () => true, getExtension: () => null });
assert.equal(await probe(undefined), false, 'falls back to main thread when probe context is already lost');

gpuImpl = async () => { throw new Error('no adapter'); };
glImpl = healthyGl;
assert.equal(await probe(undefined), true, 'requestAdapter rejection still probes WebGL2');

gpuImpl = async () => ({ info: {} });
assert.equal(await probe(undefined), true, 'WebGPU adapter succeeds without probing WebGL2');
assert.equal(offscreenCalls, 0, 'WebGPU path does not touch OffscreenCanvas in probe');

const realFetch = globalThis.fetch;
globalThis.fetch = async (url) => ({ ok: true, status: 200, clone: () => ({ body: { pipeTo: async () => {} } }), text: async () => `glsl:${url}` });
try {
  const makeCase = ({ configure, createPipeline, shader = 'http://localhost/quad.wgsl' }) => {
    let primaryCalls = 0;
    let fallbackCalls = 0;
    const lostGpu = { tag: 'lost-webgpu' };
    const oldCanvas = { tag: 'old-canvas' };
    const newCanvas = { tag: 'new-canvas' };
    const primary = {
      requestDevice: async () => { primaryCalls++; throw new Error('no WebGPU'); },
    };
    const glDriver = { shader: 'quad.glsl', configure, createPipeline };
    const fallback = async () => { fallbackCalls++; return { driver: glDriver, device: null }; };
    const state = { driver: primary, wgslSource: 'wgsl-src', gpu: lostGpu, raf: null };
    const message = { config: { shader }, canvas: oldCanvas };
    const ask = async (type) => (type === 'canvas' ? newCanvas : 'raf-tick');
    return { state, message, primary, glDriver, fallback, ask, lostGpu, oldCanvas, newCanvas, counts: () => [primaryCalls, fallbackCalls] };
  };

  for (const [label, opts] of [
    ['configure throws', { configure: () => { throw new Error('no ctx'); }, createPipeline: () => {} }],
    ['createPipeline throws', { configure: () => ({ tag: 'gl-gpu' }), createPipeline: () => { throw new Error('compile failed'); } }],
    ['createPipeline returns error object', { configure: () => ({ tag: 'gl-gpu' }), createPipeline: () => ({ message: 'not a WebGL2 shader' }) }],
    ['config.shader is unset', { shader: '', configure: () => ({ tag: 'gl-gpu' }), createPipeline: () => {} }],
  ]) {
    const ctx = makeCase(opts);
    await assert.rejects(() => reopenDevice(ctx.state, ctx.message, ctx.primary, ctx.fallback, ctx.ask, true), label);
    assert.deepEqual(ctx.counts(), [1, 1], `${label}: primary.requestDevice called once before fallback`);
    assert.equal(ctx.state.driver, ctx.primary, `${label}: driver unchanged`);
    assert.equal(ctx.state.wgslSource, 'wgsl-src', `${label}: shader source unchanged`);
    assert.equal(ctx.state.gpu, ctx.lostGpu, `${label}: gpu unchanged`);
    assert.equal(ctx.message.canvas, ctx.oldCanvas, `${label}: canvas unchanged`);
  }

  const okCtx = makeCase({ configure: () => ({ tag: 'gl-gpu' }), createPipeline: () => {} });
  await reopenDevice(okCtx.state, okCtx.message, okCtx.primary, okCtx.fallback, okCtx.ask, true);
  assert.deepEqual(okCtx.counts(), [1, 1], 'success: primary.requestDevice called once before fallback');
  assert.equal(okCtx.state.driver, okCtx.glDriver, 'success: switches to gl driver');
  assert.equal(okCtx.state.wgslSource, 'glsl:http://localhost/quad.glsl', 'success: loads gl shader');
  assert.deepEqual(okCtx.state.gpu, { tag: 'gl-gpu' }, 'success: commits new gpu');
  assert.equal(okCtx.message.canvas, okCtx.newCanvas, 'success: switches canvas');
  assert.equal(await okCtx.state.raf((value) => value), 'raf-tick', 'success: switches raf to page');
} finally {
  globalThis.fetch = realFetch;
}

console.log('ok   render worker probe selects WebGPU, then WebGL2 on OffscreenCanvas, else main thread; reopenDevice falls back once without partial mutation');
