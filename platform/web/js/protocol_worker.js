import { now, openReader, openWriter } from './channel.js';
import { recordLength } from './records.js';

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

function feedJson(chunk) {
  const capacity = state.exports.proto_json_inbox_capacity();
  for (let offset = 0; offset < chunk.length; offset += capacity) {
    const piece = chunk.subarray(offset, offset + capacity);
    view(state.exports.proto_json_inbox_address(), piece.length).set(piece);
    const length = state.exports.proto_feed(piece.length);
    if (length) publish(view(state.exports.proto_outbox_address(), length).slice());
  }
}

async function feedStream(reader) {
  const feed = state.exports ? feedJson : forward;
  let firstByte = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    if (!firstByte) firstByte = now();
    feed(value);
  }
  return firstByte;
}

function advertise(url) {
  if (!state.catalogs) return url;
  const target = new URL(url);
  target.searchParams.set('a2uiRendererCapabilities', JSON.stringify({ '1.0': { supportedCatalogIds: state.catalogs } }));
  return target;
}

async function stream(url, tag) {
  const firstByte = await feedStream((await fetch(advertise(url))).body.getReader());
  postMessage({ type: 'streamed', tag, firstByte, lastRecord: now(), failures: state.exports ? state.exports.proto_failures() : 0 });
}

async function postAction(url, body) {
  const reply = await fetch(advertise(url), { method: 'POST', headers: { 'content-type': 'application/json' }, body });
  if (reply.ok && reply.body) await feedStream(reply.body.getReader());
}

function answerActions() {
  const length = state.actions.drain(state.actionInbox);
  if (length && state.exports) {
    view(state.exports.proto_record_inbox_address(), length).set(state.actionInbox.subarray(0, length));
    const jsonLength = state.exports.proto_actions(length);
    const json = decoder.decode(view(state.exports.proto_json_outbox_address(), jsonLength));
    postMessage({ type: 'action', json, at: now() });
    if (state.actionUrl) postAction(state.actionUrl, json);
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
  state.actions.arm(answerActions);
  postMessage({ type: 'ready', at: now(), json: state.exports !== undefined });
  if (message.config.stream) stream(message.config.stream, 'initial');
}

onmessage = ({ data }) => {
  if (data.type === 'start') start(data);
  if (data.type === 'stream') stream(data.url, data.tag);
};
