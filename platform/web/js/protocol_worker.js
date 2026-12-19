import { now, openReader, openWriter } from './channel.js';
import { recordLength } from './records.js';
import { openTransport } from './transport.js';

const decoder = new TextDecoder();
const state = { pending: [], carry: new Uint8Array(0) };
const chunkBytes = 32768;

function view(pointer, length) {
  return new Uint8Array(state.exports.memory.buffer, pointer, length);
}

function publish(bytes) {
  state.pending.push(bytes);
  flush();
}

function flush() {
  while (state.pending.length && state.records.send(state.pending[0])) state.pending.shift();
  if (state.pending.length) setTimeout(flush, 1);
}

function wholeRecords(bytes) {
  const joined = new Uint8Array(state.carry.length + bytes.length);
  joined.set(state.carry);
  joined.set(bytes, state.carry.length);
  let end = 0;
  while (end + 4 <= joined.length && end + recordLength(joined, end) <= joined.length) end += recordLength(joined, end);
  state.carry = joined.slice(end);
  return joined.subarray(0, end);
}

function forward(bytes) {
  const whole = wholeRecords(bytes);
  for (let offset = 0; offset < whole.length;) {
    let end = offset;
    while (end < whole.length && end - offset + recordLength(whole, end) <= chunkBytes) end += recordLength(whole, end);
    publish(whole.slice(offset, end));
    offset = end;
  }
}

async function feedStream(reader) {
  let firstByte = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    if (!firstByte) firstByte = now();
    forward(value);
  }
  return firstByte;
}

function advertise(url) {
  if (!state.capabilities) return url;
  const target = new URL(url);
  target.searchParams.set('a2uiRendererCapabilities', state.capabilities);
  return target;
}

async function streamRecords(url, tag) {
  const firstByte = await feedStream((await fetch(advertise(url))).body.getReader());
  postMessage({ type: 'streamed', tag, firstByte, lastRecord: now(), failures: 0 });
}

function stream(url, tag) {
  if (!state.exports) return streamRecords(url, tag);
  if (state.transport) state.transport.close();
  let firstByte = 0;
  state.transport = openTransport({
    stream: String(advertise(url)), actions: state.actionUrl ? String(advertise(state.actionUrl)) : null, exports: state.exports,
    send: (bytes) => { firstByte = firstByte || now(); return state.records.send(bytes); },
    onStatus: (status) => {
      if (status.type === 'actions') postMessage({ type: 'action', json: status.json, at: now() });
      else postMessage({ ...status, type: status.type === 'error' ? 'protocol-error' : 'transport', tag });
      if (status.state === 'ended') postMessage({ type: 'streamed', tag, firstByte, lastRecord: now(), failures: state.exports.proto_failures() });
    },
  });
  return state.transport;
}

function answerActions() {
  const length = state.actions.drain(state.actionInbox);
  if (length && state.transport) {
    state.transport.sendActions(state.actionInbox.subarray(0, length));
  } else if (length && state.exports) {
    view(state.exports.proto_record_inbox_address(), length).set(state.actionInbox.subarray(0, length));
    const json = decoder.decode(view(state.exports.proto_json_outbox_address(), state.exports.proto_actions(length)));
    postMessage({ type: 'action', json, at: now() });
  } else if (length) {
    postMessage({ type: 'action', records: state.actionInbox.slice(0, length), at: now() });
  }
  state.actions.arm(answerActions);
}

async function start(message) {
  state.records = openWriter(message.records);
  state.actions = openReader(message.actions);
  state.actionInbox = new Uint8Array(chunkBytes);
  state.actionUrl = message.config.actions;
  if (message.config.packages) state.catalogs = await fetch(message.config.packages).then((reply) => reply.json()).then((manifest) => manifest.supportedCatalogIds).catch(() => null);
  if (message.config.protocol) {
    const { instance } = await WebAssembly.instantiateStreaming(fetch(message.config.protocol));
    state.exports = instance.exports;
    state.exports.proto_start();
  }
  const own = state.exports && JSON.parse(decoder.decode(view(state.exports.proto_json_inbox_address(), state.exports.proto_capabilities())));
  state.capabilities = state.catalogs && JSON.stringify({ ...own, '1.0': { supportedCatalogIds: state.catalogs } });
  state.actions.arm(answerActions);
  postMessage({ type: 'ready', at: now(), json: state.exports !== undefined });
  if (message.config.stream) stream(message.config.stream, 'initial');
}

onmessage = ({ data }) => {
  if (data.type === 'start') start(data);
  if (data.type === 'stream') stream(data.url, data.tag);
};
