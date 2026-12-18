import { now, openReader, openWriter } from './channel.js';

const decoder = new TextDecoder();
const state = {};

function view(pointer, length) {
  return new Uint8Array(state.exports.memory.buffer, pointer, length);
}

function publish(length) {
  const bytes = view(state.exports.proto_outbox_address(), length);
  while (!state.records.send(bytes)) state.records.waitForRoom(1);
}

function feed(chunk) {
  const capacity = state.exports.proto_json_inbox_capacity();
  for (let offset = 0; offset < chunk.length; offset += capacity) {
    const piece = chunk.subarray(offset, offset + capacity);
    view(state.exports.proto_json_inbox_address(), piece.length).set(piece);
    const length = state.exports.proto_feed(piece.length);
    if (length) publish(length);
  }
}

async function stream(url, tag) {
  const reader = (await fetch(url)).body.getReader();
  let firstByte = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    if (!firstByte) firstByte = now();
    feed(value);
  }
  postMessage({ type: 'streamed', tag, firstByte, lastRecord: now(), failures: state.exports.proto_failures() });
}

function answerActions() {
  const inbox = view(state.exports.proto_record_inbox_address(), state.exports.proto_record_inbox_capacity());
  const length = state.actions.drain(inbox);
  if (length) {
    const jsonLength = state.exports.proto_actions(length);
    const json = decoder.decode(view(state.exports.proto_json_outbox_address(), jsonLength));
    postMessage({ type: 'action', json, inputStamp: state.actions.stamp, at: now() });
  }
  state.actions.arm(answerActions);
}

async function start(message) {
  const { instance } = await WebAssembly.instantiateStreaming(fetch('protocol.wasm'));
  state.exports = instance.exports;
  state.exports.proto_start();
  state.records = openWriter(message.records);
  state.actions = openReader(message.actions);
  state.actions.arm(answerActions);
  postMessage({ type: 'ready', origin: performance.timeOrigin, at: now(), isolated: self.crossOriginIsolated === true });
}

async function bench(message) {
  const { produce } = await import('./bench.js');
  postMessage(await produce(state.exports, message));
}

onmessage = ({ data }) => {
  if (data.type === 'start') start(data);
  if (data.type === 'stream') stream(data.url, data.tag);
  if (data.type === 'bench') bench(data);
};
