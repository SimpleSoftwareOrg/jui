import { now, openReader, openWriter } from './channel.js';
import { configure, createPipeline, draw, requestDevice, writeAtlas, writeViewport } from './gpu.js';
import { RecordBatch, wholePrefix } from './records.js';

const acceptFailed = 0x80000000;
const frameDrew = 1;
const frameAgain = 2;
const frameRecordBytes = 64;

const decoder = new TextDecoder();

export async function createMemory(module, memoryConfig) {
  const wanted = WebAssembly.Module.imports(module).some((entry) => entry.kind === 'memory');
  if (!wanted) return null;
  const { initial, maximum, shared } = memoryConfig;
  return new WebAssembly.Memory({ initial, maximum, shared: shared === true && self.crossOriginIsolated === true });
}

function hostImports(state) {
  const bytes = (pointer, length) => new Uint8Array(state.memory.buffer, pointer, length);
  const post = (message) => state.post(message);
  return {
    jui_gpu: {
      create_pipeline: (pointer, length) => createPipeline(state.gpu, decoder.decode(bytes(pointer, length))),
      write_atlas: (pointer, width, height) => writeAtlas(state.gpu, bytes(pointer, width * height), width, height),
      write_viewport: (pointer) => writeViewport(state.gpu, bytes(pointer, 16)),
      draw: (pointer, count, clear) => draw(state.gpu, bytes(pointer, count * state.instanceBytes), count, clear),
    },
    jui_host: {
      ime_area: (x, y, width, height) => post({ type: 'ime', x, y, width, height }),
      selection: (pointer, length) => post({ type: 'selection', text: decoder.decode(bytes(pointer, length)) }),
      cursor: (code) => post({ type: 'cursor', code }),
      log: (pointer, length) => post({ type: 'log', text: decoder.decode(bytes(pointer, length)) }),
    },
  };
}

async function instantiateCore(state, config) {
  const module = await state.module;
  const memory = await createMemory(module, config.memory || {});
  const imports = hostImports(state);
  if (memory) imports.env = { memory };
  const instance = await WebAssembly.instantiate(module, imports);
  state.exports = instance.exports;
  state.memory = memory || instance.exports.memory;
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

function deliver(state) {
  const length = state.inboxUsed;
  if (!length) return;
  state.inboxUsed = 0;
  view(state, state.exports.jui_web_inbox(), state.capacity).set(state.inbox.subarray(0, length));
  const accepted = state.exports.jui_web_accept(length);
  if (accepted & acceptFailed) state.post({ type: 'rejected', accepted: accepted & ~acceptFailed, length });
}

function sendActions(state) {
  const length = state.exports.jui_web_outbox_take();
  if (length) state.actions.send(view(state, state.exports.jui_web_outbox(), length).slice());
}

function frame(state) {
  state.scheduled = false;
  const tick = now();
  state.sources.forEach((source) => collect(state, source));
  state.frames.frame(Math.round(performance.now() * 1000), Math.round(tick * 1000), ++state.frameCount);
  const own = state.frames.take();
  if (state.inboxUsed + own.length > state.capacity) deliver(state);
  state.inbox.set(own, state.inboxUsed);
  state.inboxUsed += own.length;
  deliver(state);
  sendActions(state);
  const result = state.exports.jui_web_frame();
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

export async function startRender(message, post, raf) {
  const started = now();
  const config = message.config;
  const state = { post, raf, debug: config.debug === true, instanceBytes: 88, inboxUsed: 0, frameCount: 0, drawn: 0, scheduled: false,
    frames: new RecordBatch(frameRecordBytes) };
  state.module = WebAssembly.compileStreaming(fetch(config.core));
  const { device, info } = await requestDevice(config);
  state.gpu = configure(message.canvas, device, config);
  await instantiateCore(state, config);
  state.capacity = state.exports.jui_web_inbox_capacity();
  state.inbox = new Uint8Array(state.capacity);
  state.records = openReader(message.records);
  state.input = openReader(message.input);
  state.sources = [state.records, state.input].map((reader) => ({ reader, buffer: new Uint8Array(state.capacity), used: 0 }));
  state.actions = openWriter(message.actions);
  state.exports.jui_web_start();
  state.adapter = info;
  post({ type: 'ready', adapter: info, started, at: now(), isolated: self.crossOriginIsolated === true, format: state.gpu.format });
  wake(state);
  return state;
}
