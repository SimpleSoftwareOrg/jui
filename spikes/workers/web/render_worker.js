import { now, openReader, openWriter } from './channel.js';
import { encodeFrame, startDriver } from './gpu_driver.js';

const state = { scheduled: false, ticks: [] };
const tickHistory = 32;

function view(pointer, length) {
  return new Uint8Array(state.exports.memory.buffer, pointer, length);
}

function requireSwiftShader(adapter) {
  const info = adapter && adapter.info;
  if (!info || info.architecture !== 'swiftshader') throw new Error('refusing: adapter is not SwiftShader');
  state.adapter = { vendor: info.vendor, architecture: info.architecture, fallback: info.isFallbackAdapter, at: now() };
}

function accept(reader) {
  const length = reader.drain(state.inbox);
  if (!length) return 0;
  const accepted = state.exports.render_accept(length);
  if (accepted >>> 31) postMessage({ type: 'rejected', accepted: accepted & 0x7fffffff });
  return now();
}

function sendActions() {
  const length = state.exports.render_outbox_take();
  if (length) state.actions.send(view(state.exports.render_outbox_address(), length), state.input.stamp);
}

function present(tick, read) {
  const submitted = now();
  const commit = state.exports.render_last_commit();
  const count = state.exports.render_instance_count();
  const ticks = state.ticks.slice();
  state.gpu.device.queue.onSubmittedWorkDone().then(() =>
    postMessage({ type: 'frame', commit, count, tick, read, submitted, done: now(), ticks }));
}

function frame() {
  state.scheduled = false;
  const tick = now();
  state.ticks.push(tick);
  if (state.ticks.length > tickHistory) state.ticks.shift();
  const read = accept(state.records);
  accept(state.input);
  sendActions();
  if (state.exports.render_frame()) present(tick, read);
  state.records.arm(wake);
  state.input.arm(wake);
}

function wake() {
  if (state.scheduled) return;
  state.scheduled = true;
  requestAnimationFrame(frame);
}

async function start(message) {
  const started = now();
  const hooks = { checkAdapter: requireSwiftShader, usage: GPUTextureUsage.COPY_SRC };
  const { gpu, exports } = await startDriver(message.canvas, 'render.wasm', hooks);
  Object.assign(state, { gpu, exports });
  state.inbox = view(exports.render_inbox_address(), exports.render_inbox_capacity());
  state.records = openReader(message.records);
  state.input = openReader(message.input);
  state.actions = openWriter(message.actions);
  exports.render_start();
  postMessage({ type: 'ready', origin: performance.timeOrigin, started, adapter: state.adapter, device: now(), format: gpu.format,
    isolated: self.crossOriginIsolated === true });
  wake();
}

async function verify() {
  const { readback } = await import('./bench.js');
  postMessage(await readback(state, encodeFrame));
}

async function bench(message) {
  const { consume } = await import('./bench.js');
  postMessage(await consume(state.exports, state.inbox, message));
}

onmessage = ({ data }) => {
  if (data.type === 'start') start(data).catch((error) => postMessage({ type: 'error', error: String(error.stack || error) }));
  if (data.type === 'verify') verify();
  if (data.type === 'bench') bench(data);
};
