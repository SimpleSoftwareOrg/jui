// node --experimental-websocket platform/web/protocol/tests/transport_test.mjs PROTOCOL_WASM [TRANSPORT_JS]: transport.js (or TRANSPORT_JS,
// e.g. its minified form) against the protocol wasm (//platform/web/protocol:protocol) and local servers on 127.0.0.1: HTTP JSONL and a
// minimal RFC 6455 server. Exit 0: every check holds.
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { layoutHash } from '../../js/records_layout.js';
import { pathToFileURL } from 'node:url';

const wasm = new WebAssembly.Module(readFileSync(process.argv[2]));
const { openTransport } = await import(process.argv[3] ? pathToFileURL(process.argv[3]).href : '../transport.js');
const encoder = new TextEncoder();
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));
const restart = Symbol('restart');
const kinds = { hello: 1, commit: 2, catalog: 3, create: 4, delete: 5, component: 6, action: 11, error: 12 };
let failed = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok || !detail ? '' : `: ${detail}`}`);
  if (!ok) failed++;
}

const catalog = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const surface = `{"version":"1.0","createSurface":{"surfaceId":"main","catalogId":"${catalog}"}}\n`;
const components = '{"version":"1.0","updateComponents":{"surfaceId":"main","components":[{"id":"root","component":"Column",'
  + '"children":["title","go"]},{"id":"title","component":"Text","text":"Grüße 👋 ünïcödé"},{"id":"go","component":"Button",'
  + '"child":"title","action":{"event":{"name":"press"}}}]}}\n';
const answer = '{"version":"1.0","updateComponents":{"surfaceId":"main","components":[{"id":"title","component":"Text","text":"Pressed"}]}}\n';
const screen = surface + components;
const late = '{"version":"1.0","updateComponents":{"surfaceId":"main","components":[{"id":"title","component":"Text","text":"Streamed"}]}}\n';
const cut = surface + components.slice(0, 90);
const expectedAction = '{"version":"1.0","action":{"name":"press","surfaceId":"main","sourceComponentId":"go",'
  + '"timestamp":"2024-12-19T00:24:50.123Z","context":{}}}';

function bigStream(messages) {
  const dividers = Array.from({ length: 50 }, (_, i) => `{"id":"c${i}","component":"Divider"}`).join(',');
  const line = `{"version":"1.0","updateComponents":{"surfaceId":"main","components":[${dividers}]}}\n`;
  return surface + line.repeat(messages);
}
const big = bigStream(400);

function engine() {
  const { exports } = new WebAssembly.Instance(wasm, {});
  exports.proto_start();
  return exports;
}

const view = (exports, pointer, length) => new Uint8Array(exports.memory.buffer, pointer, length);

function join(chunks) {
  const out = new Uint8Array(chunks.reduce((sum, chunk) => sum + chunk.length, 0));
  chunks.reduce((offset, chunk) => (out.set(chunk, offset), offset + chunk.length), 0);
  return out;
}

function feedAll(exports, text, out) {
  const bytes = encoder.encode(text);
  const capacity = exports.proto_json_inbox_capacity();
  for (let offset = 0; offset < bytes.length; offset += capacity) {
    const piece = bytes.subarray(offset, offset + capacity);
    view(exports, exports.proto_json_inbox_address(), piece.length).set(piece);
    for (let ready = exports.proto_feed(piece.length); ready; ready = exports.proto_feed(0)) {
      out.push(view(exports, exports.proto_outbox_address(), ready).slice());
    }
  }
}

function reference(...steps) {
  const exports = engine();
  const out = [];
  for (const step of steps) {
    if (step !== restart) feedAll(exports, step, out);
    const length = step === restart ? exports.proto_restart() : 0;
    if (length) out.push(view(exports, exports.proto_outbox_address(), length).slice());
  }
  return join(out);
}

function records(bytes) {
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const list = [];
  for (let offset = 0; offset + 16 <= bytes.length;) {
    const length = data.getUint32(offset, true);
    if (length < 16) break;
    list.push({ offset, length, kind: data.getUint32(offset + 4, true) });
    offset += length;
  }
  return list;
}

function componentSlot(bytes, ident) {
  const data = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  for (const { offset, kind } of records(bytes)) {
    if (kind !== kinds.component) continue;
    const start = offset + data.getUint32(offset + 40, true);
    const name = new TextDecoder().decode(bytes.subarray(start, start + data.getUint32(offset + 44, true)));
    if (name === ident) return data.getUint32(offset + 20, true);
  }
  return -1;
}

function actionRecords(component, count) {
  const pool = encoder.encode('namepresscontext');
  const ops = [[5, 0, 0, 0, 4], [5, 0, 0, 4, 5], [5, 0, 0, 9, 7], [7, 0, 0, 0, 0], [7, 2, 0, 0, 0]];
  const poolStart = 8 + ops.length * 20;
  const program = poolStart + pool.length;
  const actionBytes = (56 + program + 7) & ~7;
  const out = new Uint8Array(32 + count * actionBytes);
  const data = new DataView(out.buffer);
  [32, kinds.hello, 1, 0].forEach((value, i) => data.setUint32(i * 4, value, true));
  data.setBigUint64(16, layoutHash, true);
  data.setUint32(28, 2, true);
  for (let i = 0; i < count; i++) {
    const at = 32 + i * actionBytes;
    [actionBytes, kinds.action, 2 + i, 0, 0, component].forEach((value, j) => data.setUint32(at + j * 4, value, true));
    data.setBigUint64(at + 32, 1734567890123n, true);
    data.setUint32(at + 40, 56, true);
    data.setUint32(at + 44, program, true);
    data.setUint32(at + 56, ops.length, true);
    data.setUint32(at + 60, pool.length, true);
    ops.forEach((op, k) => op.forEach((value, j) => data.setUint32(at + 64 + k * 20 + j * 4, j === 3 && op[4] ? value + poolStart : value, true)));
    out.set(pool, at + 56 + poolStart);
  }
  return out;
}

const hits = new Map();
const posted = [];
const socketMessages = [];
const hit = (path) => { hits.set(path, (hits.get(path) || 0) + 1); return hits.get(path); };
const jsonl = { 'content-type': 'application/jsonl' };

async function writeSlowly(response, bytes, pieces) {
  for (let offset = 0, turn = 0; offset < bytes.length; turn++) {
    const size = pieces[turn % pieces.length];
    response.write(bytes.subarray(offset, offset + size));
    offset += size;
    await pause(1);
  }
}

const held = [];
const routes = {
  '/odd.jsonl': (request, response) => { response.writeHead(200, jsonl); writeSlowly(response, encoder.encode(screen), [7, 1, 13, 31, 2, 97]).then(() => response.end()); },
  '/tail.jsonl': (request, response) => response.writeHead(200, jsonl).end(screen.slice(0, -1)),
  '/bad.jsonl': (request, response) => response.writeHead(200, jsonl).end(`not json\n${surface}`),
  '/big.jsonl': (request, response) => response.writeHead(200, jsonl).end(big),
  '/act.jsonl': (request, response) => response.writeHead(200, jsonl).end(screen),
  '/fail.jsonl': (request, response) => response.writeHead(503).end(),
  '/hang.jsonl': () => {},
  '/cut.jsonl': (request, response, count) => {
    if (count > 1) return response.writeHead(200, jsonl).end(screen);
    response.writeHead(200, jsonl);
    response.write(cut);
    return pause(30).then(() => response.socket.destroy());
  },
  '/lost.jsonl': (request, response, count) => {
    response.writeHead(200, jsonl);
    if (count > 1) return response.end(screen);
    held.push(response.socket);
    return response.write(screen);
  },
  '/lost/actions': () => pause(30).then(() => { for (const socket of held.splice(0)) socket.destroy(); }),
  '/refused/actions': (request, response) => response.writeHead(500).end(),
  '/own.jsonl': (request, response) => {
    response.writeHead(200, jsonl);
    response.write(screen + late.slice(0, 50));
    pause(300).then(() => response.end(late.slice(50)));
  },
  '/own/actions': (request, response) => request.on('data', () => {}).on('end', () => response.writeHead(200, jsonl).end(answer)),
  '/act/actions': (request, response) => {
    let body = '';
    request.on('data', (chunk) => (body += chunk));
    request.on('end', () => { posted.push(body); response.writeHead(200, jsonl).end(answer); });
  },
};

function frame(opcode, payload, fin = true) {
  const body = Buffer.from(payload);
  const first = (fin ? 0x80 : 0) | opcode;
  const head = body.length < 126 ? Buffer.from([first, body.length]) : Buffer.from([first, 126, body.length >> 8, body.length & 255]);
  return Buffer.concat([head, body]);
}

function readFrames(socket, onFrame) {
  let buffer = Buffer.alloc(0);
  socket.on('data', (data) => {
    buffer = Buffer.concat([buffer, data]);
    for (;;) {
      if (buffer.length < 2) return;
      let length = buffer[1] & 127;
      let at = 2;
      if (length === 126) { if (buffer.length < 4) return; length = buffer.readUInt16BE(2); at = 4; }
      if (length === 127) { if (buffer.length < 10) return; length = Number(buffer.readBigUInt64BE(2)); at = 10; }
      if (buffer.length < at + 4 + length) return;
      const mask = buffer.subarray(at, at + 4);
      const payload = Buffer.from(buffer.subarray(at + 4, at + 4 + length).map((byte, i) => byte ^ mask[i & 3]));
      onFrame(buffer[0] & 15, payload, (buffer[1] & 128) !== 0);
      buffer = buffer.subarray(at + 4 + length);
    }
  });
}

const closeNormal = Buffer.from([0x03, 0xe8]);
const sendLines = (socket, text) => text.split('\n').filter(Boolean).forEach((line) => socket.write(frame(1, line)));
const sockets = {
  '/ws/odd': (socket) => {
    socket.write(frame(1, surface.trim()));
    const third = Math.floor(components.length / 3);
    socket.write(frame(1, components.slice(0, third), false));
    socket.write(frame(9, 'ping'));
    socket.write(frame(0, components.slice(third, 2 * third), false));
    socket.write(frame(0, components.slice(2 * third), true));
    socket.write(frame(8, closeNormal));
  },
  '/ws/act': (socket) => sendLines(socket, screen),
  '/ws/over': (socket) => {
    sendLines(socket, screen);
    socket.write(frame(8, closeNormal));
  },
  '/ws/cut': (socket, count) => {
    if (count > 1) {
      sendLines(socket, screen);
      socket.write(frame(8, closeNormal));
      return;
    }
    socket.write(frame(1, surface));
    socket.write(frame(1, components.slice(0, 90), false));
    pause(30).then(() => socket.destroy());
  },
};

function upgrade(request, socket) {
  const path = new URL(request.url, 'http://localhost').pathname;
  const count = hit(path);
  const accept = createHash('sha1').update(`${request.headers['sec-websocket-key']}258EAFA5-E914-47DA-95CA-C5AB0DC85B11`).digest('base64');
  socket.write(`HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: ${accept}\r\n\r\n`);
  socket.on('error', () => {});
  readFrames(socket, (opcode, payload) => {
    if (opcode === 8) socket.end(frame(8, payload.subarray(0, 2)));
    if (opcode !== 1) return;
    socketMessages.push(payload.toString());
    socket.write(frame(1, answer));
  });
  sockets[path](socket, count);
}

const server = createServer((request, response) => {
  const path = new URL(request.url, 'http://localhost').pathname;
  const count = hit(path);
  if (routes[path]) routes[path](request, response, count);
  else response.writeHead(404).end();
});
server.on('upgrade', upgrade);
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
const origin = `127.0.0.1:${server.address().port}`;

async function until(predicate, milliseconds = 10000) {
  const deadline = Date.now() + milliseconds;
  while (Date.now() < deadline) {
    if (predicate()) return true;
    await pause(5);
  }
  return false;
}

function start(url, options = {}) {
  const exports = engine();
  const chunks = [];
  const probe = { refusals: 0, blocked: false, feedsWhileBlocked: 0 };
  const born = Date.now();
  const watched = { ...exports, proto_feed: (length) => { probe.feedsWhileBlocked += probe.blocked ? 1 : 0; return exports.proto_feed(length); } };
  const states = [];
  const events = [];
  const send = (bytes) => {
    probe.blocked = Date.now() - born < (options.refuse || 0);
    probe.refusals += probe.blocked ? 1 : 0;
    if (!probe.blocked) chunks.push(bytes.slice());
    return !probe.blocked;
  };
  const transport = openTransport({ stream: url, actions: options.actions, exports: watched, send, retryFirst: 20, retryCap: 80,
    onStatus: (event) => (event.type === 'state' ? states : events).push(event), ...options.config });
  return { transport, probe, states, events, chunks, bytes: () => join(chunks), state: () => transport.status().state };
}

const same = (left, right) => left.length === right.length && left.every((byte, i) => byte === right[i]);
const kindList = (bytes) => records(bytes).map(({ kind }) => kind);

async function oddChunks() {
  const run = start(`http://${origin}/odd.jsonl`);
  check('http: odd chunks (inside UTF-8 sequences) end cleanly', await until(() => run.state() === 'ended'));
  check('http: odd chunks give the records of a one-shot feed', same(run.bytes(), reference(screen)));
  const status = run.transport.status();
  check('http: one session, no failure', status.sessions === 1 && status.failures === 0, JSON.stringify(status));
  await pause(100);
  check('http: no reconnect after a clean end', hits.get('/odd.jsonl') === 1);
  run.transport.close();
}

async function finalLine() {
  const run = start(`http://${origin}/tail.jsonl`);
  await until(() => run.state() === 'ended');
  check('http: a final line without a newline is still a message', same(run.bytes(), reference(screen)));
  run.transport.close();
}

async function errorLines() {
  const run = start(`http://${origin}/bad.jsonl`);
  await until(() => run.state() === 'ended');
  check('http: an error line reaches onStatus', run.events.length === 1 && run.events[0].type === 'error' && run.events[0].json.includes('"VALIDATION_FAILED"'),
    JSON.stringify(run.events));
  check('http: the records after the bad line arrive', same(run.bytes(), reference(`not json\n${surface}`)));
  check('http: without an action URL the error line is dropped and counted', run.transport.status().linesDropped === 1);
  run.transport.close();
}

async function backpressure() {
  const run = start(`http://${origin}/big.jsonl`, { refuse: 400, config: { sendLimit: 8192 } });
  check('backpressure: a 1.5 MB stream ends while send refuses for 400 ms', await until(() => run.state() === 'ended', 30000));
  check('backpressure: send was refused', run.probe.refusals > 0, `${run.probe.refusals}`);
  const whole = run.chunks.every((chunk) => chunk.length <= 8192 && records(chunk).reduce((sum, { length }) => sum + length, 0) === chunk.length);
  check('backpressure: each send is whole records within sendLimit', whole && run.chunks.length > 100, `${run.chunks.length} sends`);
  check('backpressure: nothing is fed while records wait for send', run.probe.feedsWhileBlocked === 0, `${run.probe.feedsWhileBlocked}`);
  const expected = reference(big);
  check('backpressure: nothing is lost (records of a one-shot feed)', same(run.bytes(), expected), `${run.bytes().length} of ${expected.length} bytes`);
  run.transport.close();
}

async function httpActions() {
  const run = start(`http://${origin}/act.jsonl`, { actions: `http://${origin}/act/actions` });
  await until(() => run.state() === 'ended');
  const slot = componentSlot(run.bytes(), 'go');
  check('http actions: the button has a slot', slot >= 0);
  run.transport.sendActions(actionRecords(slot, 2));
  await until(() => posted.length === 2 && run.transport.status().actionsSent === 2);
  check('http actions: one POST per action line, in order', posted.length === 2 && posted.every((body) => body === `${expectedAction}\n`), JSON.stringify(posted));
  check('http actions: onStatus shows the action JSON', run.events.length === 1 && run.events[0].type === 'actions'
    && run.events[0].json === `${expectedAction}\n${expectedAction}\n`, JSON.stringify(run.events));
  check('http actions: the answers are fed after the stream ended', await until(() => same(run.bytes(), reference(screen, answer, answer))));
  run.transport.close();
}

async function oneSourceAtATime() {
  const run = start(`http://${origin}/own.jsonl`, { actions: `http://${origin}/own/actions` });
  await until(() => same(run.bytes(), reference(screen)));
  run.transport.sendActions(actionRecords(componentSlot(run.bytes(), 'go'), 1));
  check('two sources: the answer waits for the message the stream left half-read', await until(() => run.state() === 'ended'
    && run.transport.status().actionsSent === 1) && same(run.bytes(), reference(screen, late, answer)));
  run.transport.close();
}

async function socketStream() {
  const run = start(`ws://${origin}/ws/odd`);
  check('websocket: close 1000 is a clean end', await until(() => run.state() === 'ended'));
  check('websocket: fragments around a ping give the records of a one-shot feed', same(run.bytes(), reference(screen)));
  await pause(100);
  check('websocket: no reconnect after a clean end', hits.get('/ws/odd') === 1);
  run.transport.close();
}

async function socketActions() {
  const run = start(`ws://${origin}/ws/act`);
  await until(() => same(run.bytes(), reference(screen)));
  const slot = componentSlot(run.bytes(), 'go');
  run.transport.sendActions(actionRecords(slot, 1));
  await until(() => socketMessages.length === 1);
  check('websocket actions: the action line goes over the socket as one text message', socketMessages[0] === expectedAction, socketMessages[0]);
  check('websocket actions: the answer is fed', await until(() => same(run.bytes(), reference(screen, answer))));
  check('websocket actions: still open', run.state() === 'open');
  run.transport.close();
}

async function disconnect(url, label) {
  const run = start(url);
  check(`${label}: reconnects and ends cleanly`, await until(() => run.state() === 'ended'));
  const bytes = run.bytes();
  const kinds_ = kindList(bytes);
  const deleted = kinds_.indexOf(kinds.delete);
  check(`${label}: no partial records, the delete batch, then the new session`, same(bytes, reference(cut, restart, screen)), kinds_.join(' '));
  check(`${label}: the batch comes before any record of the new session`, deleted > 0 && kinds_.slice(0, deleted).every((kind) => kind !== kinds.component)
    && kinds_.slice(deleted + 1).includes(kinds.component));
  const waiting = run.states.find((state) => state.state === 'waiting');
  check(`${label}: one failure, then a second session`, waiting && waiting.failures === 1 && waiting.retryIn === 20 && run.transport.status().sessions === 2,
    JSON.stringify(waiting));
  run.transport.close();
}

const lostRecords = (run) => kindList(run.bytes()).filter((kind) => kind === kinds.error).length;

async function lostActions() {
  const run = start(`http://${origin}/lost.jsonl`, { actions: `http://${origin}/lost/actions` });
  await until(() => same(run.bytes(), reference(screen)));
  run.transport.sendActions(actionRecords(componentSlot(run.bytes(), 'go'), 2));
  await until(() => run.state() === 'ended');
  check('cut between tap and answer: the POST in flight and the one behind it are lost', run.transport.status().actionsLost === 2, JSON.stringify(run.transport.status()));
  const order = kindList(run.bytes());
  check('cut between tap and answer: the core is told once, after the old page and before the new one', lostRecords(run) === 1
    && order.indexOf(kinds.delete) < order.indexOf(kinds.error) && order.indexOf(kinds.error) < order.lastIndexOf(kinds.component), order.join(' '));
  run.transport.close();
}

async function refusedActions() {
  const run = start(`http://${origin}/act.jsonl`, { actions: `http://${origin}/refused/actions` });
  await until(() => run.state() === 'ended');
  run.transport.sendActions(actionRecords(componentSlot(run.bytes(), 'go'), 1));
  check('a refused POST: the core is told', await until(() => lostRecords(run) === 1), JSON.stringify(run.transport.status()));
  check('a refused POST: lost and failed', run.transport.status().actionsLost === 1 && run.transport.status().actionsFailed === 1);
  run.transport.close();
}

async function actionsAfterTheEnd() {
  const run = start(`ws://${origin}/ws/over`);
  await until(() => run.state() === 'ended');
  const slot = componentSlot(run.bytes(), 'go');
  run.transport.sendActions(actionRecords(slot, 1));
  check('websocket, after the end: an action is lost and the core is told', await until(() => lostRecords(run) === 1) && run.transport.status().actionsLost === 1);
  run.transport.close();
  const mute = start(`http://${origin}/act.jsonl`);
  await until(() => mute.state() === 'ended');
  mute.transport.sendActions(actionRecords(slot, 1));
  await pause(50);
  check('http without an action URL: the page takes the actions, none is lost', mute.transport.status().actionsLost === 0 && lostRecords(mute) === 0);
  mute.transport.close();
}

async function backoff() {
  const run = start(`http://${origin}/fail.jsonl`, { config: { retryFirst: 10, retryCap: 40 } });
  const delays = () => run.states.filter((state) => state.state === 'waiting').map((state) => state.retryIn);
  await until(() => delays().length >= 5);
  run.transport.close();
  check('backoff: doubles and is capped', delays().slice(0, 5).join(' ') === '10 20 40 40 40', delays().join(' '));
  check('backoff: the error names the status', run.states.some((state) => state.error === 'status 503'));
  const count = hits.get('/fail.jsonl');
  await pause(150);
  check('close: no connection after close', hits.get('/fail.jsonl') === count && run.state() === 'closed');
}

async function openTimeout() {
  const run = start(`http://${origin}/hang.jsonl`, { config: { openTimeout: 50, retryFirst: 1000 } });
  check('open timeout: a server that never answers is a failure', await until(() => run.state() === 'waiting'));
  check('open timeout: named', run.transport.status().error === 'timeout', run.transport.status().error);
  run.transport.close();
}

for (const test of [oddChunks, finalLine, errorLines, backpressure, httpActions, oneSourceAtATime, socketStream, socketActions, lostActions, refusedActions, actionsAfterTheEnd,
  () => disconnect(`http://${origin}/cut.jsonl`, 'http disconnect inside a message'),
  () => disconnect(`ws://${origin}/ws/cut`, 'websocket disconnect inside a message'), backoff, openTimeout]) {
  await test();
}
server.closeAllConnections();
server.close();
console.log(failed ? `${failed} failed` : 'all passed');
process.exit(failed ? 1 : 0);
