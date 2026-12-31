// node --experimental-websocket platform/web/protocol/tests/transport_test.mjs PROTOCOL_WASM [TRANSPORT_JS]: transport.js (or TRANSPORT_JS,
// e.g. its minified form) against the protocol wasm (//platform/web/protocol:protocol) and local servers on 127.0.0.1: HTTP JSONL and a
// minimal RFC 6455 server. The transport's timers go by the test's time (own_timers.mjs), the connections are real. Exit 0: every check holds.
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { layoutHash } from '../../js/records_layout.js';
import { ownTimers, time, turn } from '../../tests/own_timers.mjs';
import { pathToFileURL } from 'node:url';

const wasm = new WebAssembly.Module(readFileSync(process.argv[2]));
const { openTransport, numberPresses, startProtocol } = await import(process.argv[3] ? pathToFileURL(process.argv[3]).href : '../transport.js');
const encoder = new TextEncoder();
const mostTries = 2000;
const longestPause = 1000; // of those the tests give the transport; a server has longer to answer
const answerWithin = 3000; // not the transport's own 5000
const timers = ownTimers();
timers.install();
const { fetch: ask } = globalThis;
const restart = Symbol('restart');
const kinds = { hello: 1, commit: 2, catalog: 3, create: 4, delete: 5, component: 6, action: 11, error: 12, agentCall: 23, functionResult: 21, answered: 27 };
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
const openHalf = late.slice(0, late.indexOf('"components"'));
const longScreen = screen.replaceAll('"main"', `"${'m'.repeat(200)}"`);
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

function actionRecords(component, count, seen = 0) {
  const pool = encoder.encode('namepresscontext');
  const ops = [[5, 0, 0, 0, 4], [5, 0, 0, 4, 5], [5, 0, 0, 9, 7], [7, 0, 0, 0, 0], [7, 2, 0, 0, 0]];
  const poolStart = 4 + ops.length * 8;
  const program = poolStart + pool.length;
  const actionBytes = (64 + program + 7) & ~7;
  const out = new Uint8Array(32 + count * actionBytes);
  const data = new DataView(out.buffer);
  [32, kinds.hello, 1, 0].forEach((value, i) => data.setUint32(i * 4, value, true));
  data.setBigUint64(16, layoutHash, true);
  data.setUint32(28, 2, true);
  for (let i = 0; i < count; i++) {
    const at = 32 + i * actionBytes;
    [actionBytes, kinds.action, 2 + i, 0, 0, component].forEach((value, j) => data.setUint32(at + j * 4, value, true));
    data.setBigUint64(at + 32, 1734567890123n, true);
    data.setUint32(at + 40, 64, true);
    data.setUint32(at + 44, program, true);
    data.setUint32(at + 56, seen, true);
    data.setUint16(at + 64, ops.length, true);
    data.setUint16(at + 66, pool.length, true);
    ops.forEach(([code, size, , offset, length], k) => {
      const place = at + 68 + k * 8;
      data.setUint8(place, code);
      [size, length ? offset + poolStart : 0, length].forEach((value, j) => data.setUint16(place + 2 + j * 2, value, true));
    });
    out.set(pool, at + 64 + poolStart);
  }
  return out;
}

function agentCallRecord(seen) {
  const [name, ident, program] = ['ask', 'c1', 40];
  const pool = 20;
  const length = pool + name.length;
  const out = new Uint8Array(72);
  const activated = 1;
  const words = [out.length, kinds.agentCall, 2, seen, 0, activated, program + length, ident.length, program, length,
    2 | name.length << 16, 7, 0, 0xffffff09, pool | name.length << 16];
  words.forEach((value, i) => new DataView(out.buffer).setUint32(i * 4, value, true));
  out.set(encoder.encode(name + ident), program + pool);
  return out;
}

const hits = new Map();
const posted = [];
const socketMessages = [];
const hit = (path) => { hits.set(path, (hits.get(path) || 0) + 1); return hits.get(path); };
const jsonl = { 'content-type': 'application/jsonl' };

async function writeSlowly(response, bytes, pieces) {
  for (let offset = 0, each = 0; offset < bytes.length; each++) {
    const size = pieces[each % pieces.length];
    response.write(bytes.subarray(offset, offset + size));
    offset += size;
    await turn();
  }
}

// The run that was started last, for a server that cuts it off once it has come so far.
let latest;
const cutOnce = async (socket, holds) => { while (!holds()) await turn(); socket.destroy(); };
const isOpen = () => latest.state() === 'open';
const held = [];
const pages = [];
const requests = [];
const signIns = [401, 403, 301, 302, 303, 307, 308].map((status) => `/sign/${status}`);
const noSignIns = ['/sign/300', '/sign/304'];
const refuseSignIn = (request, response) => response.writeHead(Number(request.url.slice(6, 9)), { location: '/sign/page' }).end();
const routes = {
  '/odd.jsonl': (request, response) => { response.writeHead(200, jsonl); writeSlowly(response, encoder.encode(screen), [7, 1, 13, 31, 2, 97]).then(() => response.end()); },
  '/tail.jsonl': (request, response) => response.writeHead(200, jsonl).end(screen.slice(0, -1)),
  '/bad.jsonl': (request, response) => response.writeHead(200, jsonl).end(`not json\n${surface}`),
  '/big.jsonl': (request, response) => response.writeHead(200, jsonl).end(big),
  '/act.jsonl': (request, response) => response.writeHead(200, jsonl).end(screen),
  '/fail.jsonl': (request, response) => response.writeHead(503).end(),
  '/drop.jsonl': (request, response) => {
    response.writeHead(200, jsonl);
    response.flushHeaders();
    cutOnce(response.socket, isOpen);
  },
  '/drop-then-open.jsonl': (request, response, count) => {
    response.writeHead(200, jsonl);
    if (count < 3) {
      response.flushHeaders();
      return cutOnce(response.socket, isOpen);
    }
    response.write(screen);
    pages.push(response);
  },
  '/drop-then-quiet.jsonl': (request, response, count) => {
    response.writeHead(200, jsonl);
    response.flushHeaders();
    if (count === 1) return cutOnce(response.socket, isOpen);
    pages.push(response);
  },
  '/hang.jsonl': () => {},
  '/cut.jsonl': (request, response, count) => {
    if (count > 1) return response.writeHead(200, jsonl).end(screen);
    response.writeHead(200, jsonl);
    response.write(cut);
    return cutOnce(response.socket, () => !latest.exports.proto_idle());
  },
  '/lost.jsonl': (request, response, count) => {
    response.writeHead(200, jsonl);
    if (count > 1) return response.end(screen);
    held.push(response.socket);
    return response.write(screen);
  },
  '/lost/actions': () => { for (const socket of held.splice(0)) socket.destroy(); },
  '/refused/actions': (request, response) => response.writeHead(500).end(),
  '/own.jsonl': (request, response) => {
    response.writeHead(200, jsonl);
    response.write(screen + late.slice(0, 50));
    pages.push(response);
  },
  '/own/actions': (request, response) => request.on('data', () => {}).on('end', () => response.writeHead(200, jsonl).end(answer)),
  '/act/actions': (request, response) => {
    let body = '';
    request.on('data', (chunk) => (body += chunk));
    request.on('end', () => { posted.push(body); response.writeHead(200, jsonl).end(answer); });
  },
  '/live.jsonl': (request, response) => {
    response.writeHead(200, jsonl).write(screen);
    pages.push(response);
  },
  '/live/actions': (request, response) => response.writeHead(200, jsonl).end(answer),
  '/live/waits': () => {},
  '/live/answers': (request, response) => {
    let body = '';
    request.on('data', (chunk) => (body += chunk));
    request.on('end', () => {
      const number = JSON.parse(body).action?.metadata?.extensions?.org_simplesoftware_jui_press;
      const told = number ? `{"version":"1.0","juiAnswered":{"press":"${number}"}}\n` : '';
      response.writeHead(200, jsonl).end(answer + told);
    });
  },
  '/live/empty': (request, response) => response.writeHead(200).end(),
  '/live/none': (request, response) => response.writeHead(204).end(),
  '/blank.jsonl': (request, response) => {
    response.writeHead(200, jsonl).write(`\n${surface}\n\n${components}`);
    writeSlowly(response, encoder.encode('\n'.repeat(60)), [1]).then(() => pages.push(response));
  },
  '/long.jsonl': (request, response) => response.writeHead(200, jsonl).end(longScreen),
  '/half.jsonl': (request, response) => {
    response.writeHead(200, jsonl).write(screen + late.slice(0, 50));
    pages.push(response);
  },
  ...Object.fromEntries([...signIns, ...noSignIns].map((path) => [path, refuseSignIn])),
  '/sign/page': (request, response) => response.writeHead(200).end(),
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
const closeGoingAway = Buffer.from([0x03, 0xe9]);
const sendLines = (socket, text) => text.split('\n').filter(Boolean).forEach((line) => socket.write(frame(1, line)));
const sockets = {
  '/ws/drop': (socket) => socket.end(frame(8, closeGoingAway)),
  '/ws/drop-then-open': (socket, count) => {
    if (count < 3) return socket.end(frame(8, closeGoingAway));
    sendLines(socket, screen);
    pages.push(socket);
  },
  '/ws/drop-then-quiet': (socket, count) => {
    if (count === 1) return socket.end(frame(8, closeGoingAway));
    pages.push(socket);
  },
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
  '/ws/halves': (socket, count) => {
    sendLines(socket, screen);
    if (count > 1) sendLines(socket, openHalf);
    pages.push(socket);
  },
  '/ws/cut': (socket, count) => {
    if (count > 1) {
      sendLines(socket, screen);
      socket.write(frame(8, closeNormal));
      return;
    }
    socket.write(frame(1, surface));
    socket.write(frame(1, components.slice(0, 90), false));
    cutOnce(socket, () => latest.bytes().length === reference(surface).length);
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
  if (request.url === '/trip') return response.end();
  const { pathname: path, searchParams } = new URL(request.url, 'http://localhost');
  const count = hit(path);
  const entry = { method: request.method, url: request.url, path, stream: searchParams.get('stream'), headers: request.headers, body: '' };
  requests.push(entry);
  request.on('data', (chunk) => (entry.body += chunk));
  if (routes[path]) routes[path](request, response, count);
  else response.writeHead(404).end();
});
server.on('upgrade', upgrade);
await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
const origin = `127.0.0.1:${server.address().port}`;

// All that was on its way over the connections has come, and what was sent back for it: the server and the page are in this one program.
async function trips(count = 3) {
  for (let trip = 0; trip < count; trip++) await (await ask(`http://${origin}/trip`)).text();
}

// So much of the test's time, with what it sets going.
async function rest(milliseconds) {
  const end = time.now + milliseconds;
  do await trips(); while (timers.next(end));
  time.now = end;
}

// A pause of the transport goes by when the page waits for nothing else, all of them together in `within` ms of the test's time; the time a server
// has to answer goes by in `rest` alone.
async function until(holds, within = 10000) {
  const end = time.now + within;
  for (let tries = 0; tries < mostTries; tries++) {
    if (holds()) return true;
    await trips(1);
    if (!holds()) timers.next(Math.min(end, time.now + longestPause));
  }
  return false;
}

function start(url, options = {}) {
  const exports = engine();
  const chunks = [];
  const probe = { refusals: 0, blocked: false, feedsWhileBlocked: 0 };
  const watched = { ...exports, proto_feed: (length) => { probe.feedsWhileBlocked += probe.blocked ? 1 : 0; return exports.proto_feed(length); }, ...options.wrap?.(exports) };
  const states = [];
  const events = [];
  const send = (bytes) => {
    probe.blocked = probe.refusals < (options.refuse || 0);
    probe.refusals += probe.blocked ? 1 : 0;
    if (!probe.blocked) chunks.push(bytes.slice());
    return !probe.blocked;
  };
  const run = { exports, probe, states, events, chunks, bytes: () => join(chunks), state: () => run.transport.status().state };
  latest = run;
  run.transport = openTransport({ stream: url, actions: options.actions, exports: watched, send, retryFirst: 20, retryCap: 80,
    onStatus: (event) => (event.type === 'state' ? states : events).push(event), ...options.config });
  return run;
}

const same = (left, right) => left.length === right.length && left.every((byte, i) => byte === right[i]);
const kindList = (bytes) => records(bytes).map(({ kind }) => kind);

async function oddChunks() {
  const run = start(`http://${origin}/odd.jsonl`);
  check('http: odd chunks (inside UTF-8 sequences) end cleanly', await until(() => run.state() === 'ended'));
  check('http: odd chunks give the records of a one-shot feed', same(run.bytes(), reference(screen)));
  const status = run.transport.status();
  check('http: one session, no failure', status.sessions === 1 && status.failures === 0, JSON.stringify(status));
  await rest(100);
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
  const refusals = 100;
  const run = start(`http://${origin}/big.jsonl`, { refuse: refusals, config: { sendLimit: 8192 } });
  check(`backpressure: a 1.5 MB stream ends after send has refused ${refusals} times`, await until(() => run.state() === 'ended', 30000));
  check('backpressure: send was refused', run.probe.refusals === refusals, `${run.probe.refusals}`);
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
  await until(() => hits.get('/own/actions') === 1);
  await settled();
  const alone = same(run.bytes(), reference(screen));
  pages.pop().end(late.slice(50));
  check('two sources: the answer waits for the message the stream left half-read', alone && await until(() => run.state() === 'ended'
    && run.transport.status().actionsSent === 1) && same(run.bytes(), reference(screen, late, answer)));
  run.transport.close();
}

async function socketStream() {
  const run = start(`ws://${origin}/ws/odd`);
  check('websocket: close 1000 is a clean end', await until(() => run.state() === 'ended'));
  check('websocket: fragments around a ping give the records of a one-shot feed', same(run.bytes(), reference(screen)));
  await rest(100);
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

async function more_lines_than_the_outbox_holds_go_out_at_once() {
  const run = start(`http://${origin}/long.jsonl`);
  await until(() => run.state() === 'ended');
  const count = 160;
  run.transport.sendActions(actionRecords(componentSlot(run.bytes(), 'go'), count));
  check('more_lines_than_the_outbox_holds_go_out_at_once', run.events.length === 1 && run.events[0].json.trim().split('\n').length === count
    && run.exports.proto_failures() === 0, `${run.events[0]?.json.length} bytes`);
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
  await rest(50);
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
  await rest(150);
  check('close: no connection after close', hits.get('/fail.jsonl') === count && run.state() === 'closed');
}

const dropOpen = () => {
  const page = pages.pop();
  (page.socket ?? page).destroy();
};

async function emptyConnectionsBackOff(url, label) {
  const run = start(url, { config: { retryFirst: 10, retryCap: 40 } });
  const waiting = () => run.states.filter((state) => state.state === 'waiting');
  await until(() => waiting().length >= 5);
  run.transport.close();
  const delays = waiting().slice(0, 5).map((state) => state.retryIn).join(' ');
  const failures = waiting().slice(0, 5).map((state) => state.failures).join(' ');
  check(`${label}: every attempt opened before ending`, run.transport.status().sessions >= 5, `${run.transport.status().sessions}`);
  check(`${label}: five connections before first byte grow to retryCap`, delays === '10 20 40 40 40' && failures === '1 2 3 4 5',
    `delays=${delays} failures=${failures}`);
}

async function firstBytesResetBackoff(url, label) {
  const run = start(url, { config: { retryFirst: 10, retryCap: 40 } });
  const waiting = () => run.states.filter((state) => state.state === 'waiting');
  await until(() => run.bytes().length === reference(screen).length);
  const before = waiting();
  check(`${label}: drops before bytes backed off`, before.map((state) => state.retryIn).join(' ') === '10 20'
    && before.map((state) => state.failures).join(' ') === '1 2', JSON.stringify(before));
  check(`${label}: first bytes reset failures while open`, run.state() === 'open' && run.transport.status().failures === 0,
    JSON.stringify(run.transport.status()));
  dropOpen();
  await until(() => waiting().length >= 3);
  run.transport.close();
  const after = waiting()[2];
  check(`${label}: disconnect after bytes retries after retryFirst`, after?.failures === 1 && after?.retryIn === 10, JSON.stringify(after));
}

async function quietStreamStaysOpen(url, label) {
  const run = start(url, { config: { openTimeout: answerWithin, retryFirst: 10, retryCap: 40 } });
  const waiting = () => run.states.filter((state) => state.state === 'waiting');
  await until(() => run.transport.status().sessions === 2 && run.state() === 'open');
  await rest(3 * answerWithin);
  const status = run.transport.status();
  check(`${label}: quiet stream stays open without disconnect`, status.state === 'open' && status.error === null && status.retryIn === 0
    && status.failures === 1 && waiting().length === 1, JSON.stringify(status));
  dropOpen();
  await until(() => waiting().length >= 2);
  run.transport.close();
  const after = waiting()[1];
  check(`${label}: dropping quiet stream keeps growing backoff`, after?.failures === 2 && after?.retryIn === 20, JSON.stringify(after));
}

async function openTimeout() {
  const run = start(`http://${origin}/hang.jsonl`, { config: { openTimeout: answerWithin } });
  await rest(answerWithin - 1);
  const before = run.state();
  await rest(1);
  check('open timeout: a server that never answers is a failure', before === 'connecting' && run.state() === 'waiting', before);
  check('open timeout: named', run.transport.status().error === 'timeout', run.transport.status().error);
  run.transport.close();
}

const at = (path) => `http://${origin}${path}`;
const live = (stream, actions, config, wrap) => start(at(stream), { actions: at(actions), config: { live: true, ...config }, wrap });
const seenIn = (run) => { const bytes = run.bytes(); return new DataView(bytes.buffer).getUint32(records(bytes).at(-1).offset + 8, true); };
const press = (run, count = 1, seen = seenIn(run)) => run.transport.sendActions(actionRecords(componentSlot(reference(screen), 'go'), count, seen));
const pagesBuilt = (run) => kindList(run.bytes()).filter((kind) => kind === kinds.create).length;
const stateNames = (run) => run.states.map(({ state }) => state).filter((state, i, all) => state !== all[i - 1]).join(' ');
const cutPage = () => pages.pop().socket.destroy();
const settled = () => rest(150);

async function every_action_names_the_stream_it_belongs_to() {
  const name = 'every_action_names_the_stream_it_belongs_to';
  const first = requests.length;
  const run = live('/live.jsonl?page=7', '/live/actions?page=7');
  const told = () => requests.slice(first);
  await until(() => run.bytes().length === reference(screen).length);
  press(run, 2);
  await until(() => run.transport.status().actionsSent === 2);
  cutPage();
  await until(() => run.transport.status().sessions === 2 && kindList(run.bytes()).filter((kind) => kind === kinds.create).length === 2);
  press(run);
  await until(() => run.transport.status().actionsSent === 3);
  const [stream, one, two, next, three] = told();
  check(`${name}: 32 hexadecimal digits`, told().length === 5 && told().every((entry) => /^[0-9a-f]{32}$/.test(entry.stream)), JSON.stringify(told().map(({ url }) => url)));
  check(`${name}: both actions name the stream`, one.stream === stream.stream && two.stream === stream.stream && one.method === 'POST');
  check(`${name}: after a cut, the new number`, next.path === '/live.jsonl' && next.stream !== stream.stream && three.stream === next.stream);
  check(`${name}: the address keeps its own words`, told().every(({ url }) => url.includes('?page=7&stream=')));
  check(`${name}: the line of the action goes on unchanged`, [one, two, three].every(({ body }) => body === `${expectedAction}\n`), one.body);
  const other = live('/live.jsonl', '/live/actions');
  await until(() => other.state() === 'open');
  check(`${name}: another page has another number`, told().at(-1).stream !== next.stream);
  other.transport.close();
  run.transport.close();
}

async function an_action_of_a_cut_stream_is_not_sent_again() {
  const name = 'an_action_of_a_cut_stream_is_not_sent_again';
  const first = requests.length;
  const run = live('/live.jsonl', '/live/waits');
  await until(() => run.bytes().length === reference(screen).length);
  press(run, 2);
  await until(() => hits.get('/live/waits') === 1);
  cutPage();
  await until(() => run.transport.status().sessions === 2);
  await settled();
  const [stream, action, next] = requests.slice(first);
  check(`${name}: one POST, with the old number`, requests.length === first + 3 && action.stream === stream.stream && next.path === '/live.jsonl');
  check(`${name}: both are lost and the core is told once`, run.transport.status().actionsLost === 2 && lostRecords(run) === 1, JSON.stringify(run.transport.status()));
  run.transport.close();
}

async function a_press_on_a_page_that_is_gone_never_reaches_the_new_one(config, label) {
  const name = `a_press_on_a_page_that_is_gone_never_reaches_the_new_one, ${label}`;
  const run = live('/live.jsonl', '/live/actions', { retryFirst: 100, ...config });
  await until(() => run.bytes().length === reference(screen).length);
  const old = seenIn(run);
  const first = requests.length;
  cutPage();
  await until(() => run.state() === 'waiting' && run.transport.status().failures === 1);
  await rest(20);
  press(run, 1, old);
  check(`${name}: before the new page, the core is told at once`, lostRecords(run) === 1 && pagesBuilt(run) === 1);
  await until(() => pagesBuilt(run) === 2);
  press(run, 2, old);
  check(`${name}: on the new page, the core is told of each`, lostRecords(run) === 3);
  await settled();
  check(`${name}: no action of the old page is sent`, requests.length === first + 1 && requests[first].path === '/live.jsonl');
  press(run);
  await until(() => run.transport.status().actionsSent === 1);
  check(`${name}: a press on the new page is`, requests.length === first + 2 && requests.at(-1).body === `${expectedAction}\n` && lostRecords(run) === 3);
  run.transport.close();
}

async function a_press_from_before_again_is_told_after_the_message() {
  const name = 'a_press_from_before_again_is_told_after_the_message';
  const run = live('/half.jsonl', '/live/actions');
  await until(() => run.bytes().length === reference(screen).length);
  const old = seenIn(run);
  pages.pop().end();
  await until(() => run.state() === 'ended');
  run.transport.again();
  await until(() => pagesBuilt(run) === 2);
  await rest(20);
  const first = requests.length;
  press(run, 1, old);
  await rest(20);
  check(`${name}: not inside it`, lostRecords(run) === 0);
  pages.pop().write(late.slice(50));
  check(`${name}: when it ends`, await until(() => lostRecords(run) === 1, 1000));
  check(`${name}: nothing is sent`, requests.length === first);
  run.transport.close();
}

async function a_call_from_before_again_takes_no_press_with_it(where) {
  const name = `a_call_from_before_again_takes_no_press_with_it, ${where}`;
  const run = live('/half.jsonl', '/live/actions');
  await until(() => run.bytes().length === reference(screen).length);
  const old = seenIn(run);
  pages.pop().end();
  await until(() => run.state() === 'ended');
  run.transport.again();
  await until(() => pagesBuilt(run) === 2);
  await rest(20);
  if (where === 'between messages') {
    pages.pop().write(late.slice(50));
    await until(() => run.exports.proto_idle() === 1);
  }
  const first = requests.length;
  const failed = run.exports.proto_failures();
  const pressed = actionRecords(componentSlot(reference(screen), 'go'), 1, seenIn(run));
  run.transport.sendActions(join([pressed.slice(0, 32), agentCallRecord(old), pressed.slice(32)]));
  await rest(20);
  if (where === 'inside a message') pages.pop().write(late.slice(50));
  if (where === 'inside a message that never ends') pages.pop().end(openHalf.slice(50));
  const sent = () => requests.slice(first).map(({ body }) => body).filter((body) => body.includes('"action":') || body.includes('callAgentFunction'));
  await until(() => sent().length > 0);
  await settled();
  check(`${name}: the press behind it is sent alone`, sent().join('') === `${expectedAction}\n`);
  check(`${name}: the call is told once`, lostRecords(run) === 1 && kindList(run.bytes()).filter((kind) => kind === kinds.functionResult).length === 1);
  check(`${name}: nothing is refused`, run.exports.proto_failures() === failed);
  run.transport.close();
}

const pressNumber = 'org_simplesoftware_jui_press';

async function pressWithNumbers(numbers) {
  const kept = Object.getOwnPropertyDescriptor(globalThis, 'crypto');
  const run = live('/live.jsonl', '/live/answers');
  await until(() => run.bytes().length === reference(screen).length);
  Object.defineProperty(globalThis, 'crypto', { configurable: true, value: numbers });
  numberPresses(run.exports);
  Object.defineProperty(globalThis, 'crypto', kept);
  const first = requests.length;
  press(run);
  await until(() => run.transport.status().actionsSent === 1);
  await settled();
  return { run, body: requests.slice(first).map(({ body }) => body).join('') };
}

async function whoever_writes_a_number_understands_the_answer() {
  const name = 'whoever_writes_a_number_understands_the_answer';
  const { run, body } = await pressWithNumbers(crypto);
  const [sent, ...others] = body.trim().split('\n');
  const number = JSON.parse(sent).action.metadata?.extensions?.[pressNumber];
  check(`${name}: the first action has a number`, /^(?!0{16})[0-9a-f]{16}-0$/.test(number), body);
  check(`${name}: the answer comes after the changes, before its commit`, kindList(run.bytes()).slice(-4).join(' ') === [kinds.component + 1, kinds.commit, kinds.answered, kinds.commit].join(' '), kindList(run.bytes()).join(' '));
  check(`${name}: no error line`, others.length === 0 && run.exports.proto_failures() === 0 && lostRecords(run) === 0, others.join(' '));
  run.transport.close();
}

function the_start_numbers_the_presses_and_says_what_the_page_can_do() {
  const name = 'the_start_numbers_the_presses_and_says_what_the_page_can_do';
  const { exports } = new WebAssembly.Instance(wasm, {});
  const own = startProtocol(exports);
  check(`${name}: what it can do`, JSON.stringify(own).includes('org_simplesoftware_jui_limits'), JSON.stringify(own));
  const out = [];
  feedAll(exports, screen, out);
  const pressed = actionRecords(componentSlot(join(out), 'go'), 1, records(join(out)).length);
  view(exports, exports.proto_record_inbox_address(), pressed.length).set(pressed);
  const length = exports.proto_actions(pressed.length);
  const line = new TextDecoder().decode(view(exports, exports.proto_json_outbox_address(), length));
  check(`${name}: a press has its number`, line.includes(`"${pressNumber}":"`) && !line.includes(`"${pressNumber}":"${'0'.repeat(16)}`), line);
}

async function the_number_of_the_session_is_the_random_one_of_the_browser() {
  const name = 'the_number_of_the_session_is_the_random_one_of_the_browser';
  const asked = [];
  const given = (...words) => ({ getRandomValues: (out) => { asked.push(out.length * out.BYTES_PER_ELEMENT); out.set(words); return out; } });
  const known = await pressWithNumbers(given(0x01234567, 0x89abcdef));
  check(`${name}: all 64 bits`, known.body.includes(`"${pressNumber}":"0123456789abcdef-0"`) && asked.join() === '8', known.body);
  known.run.transport.close();
  for (const [without, numbers] of Object.entries({ 'no random numbers': undefined, 'no function for them': {}, 'zero is no number': given(0, 0) })) {
    const plain = await pressWithNumbers(numbers);
    check(`${name}: ${without}, the action as before`, plain.body === `${expectedAction}\n`, plain.body);
    check(`${name}: ${without}, the page goes on`, plain.run.transport.status().actionsLost === 0 && plain.run.exports.proto_failures() === 0 && !kindList(plain.run.bytes()).includes(kinds.answered));
    plain.run.transport.close();
  }
}

async function records_held_at_the_close_of_a_socket_are_told() {
  const name = 'records_held_at_the_close_of_a_socket_are_told';
  const run = start(at('/ws/halves').replace('http', 'ws'), { config: { retryFirst: 50 } });
  await until(() => run.bytes().length === reference(screen).length);
  const old = seenIn(run);
  pages.pop().destroy();
  await until(() => pagesBuilt(run) === 2);
  await settled();
  const pressed = actionRecords(componentSlot(reference(screen), 'go'), 1, seenIn(run));
  run.transport.sendActions(join([pressed.slice(0, 32), agentCallRecord(old), pressed.slice(32)]));
  await settled();
  check(`${name}: not before`, lostRecords(run) === 0 && run.state() === 'open');
  pages.pop().write(frame(8, closeNormal));
  await until(() => run.state() === 'ended');
  await settled();
  check(`${name}: the call and the press`, lostRecords(run) === 2 && run.transport.status().actionsLost === 1, `${lostRecords(run)}`);
  run.transport.close();
}

async function an_action_without_a_stream_is_not_sent() {
  const name = 'an_action_without_a_stream_is_not_sent';
  const run = live('/live.jsonl', '/live/actions', { retryFirst: 300, retryCap: 300 });
  await until(() => run.bytes().length === reference(screen).length);
  const first = requests.length;
  cutPage();
  await until(() => run.state() === 'waiting');
  await rest(20);
  press(run);
  await rest(50);
  check(`${name}: no request while the page waits`, run.state() === 'waiting' && requests.length === first);
  await until(() => run.state() === 'open');
  await settled();
  check(`${name}: nothing goes with the new number`, requests.length === first + 1 && requests[first].path === '/live.jsonl');
  run.transport.close();
}

async function a_refused_sign_in_is_not_tried_again() {
  const name = 'a_refused_sign_in_is_not_tried_again';
  for (const path of signIns) {
    const first = requests.length;
    const run = live(path, '/live/actions');
    check(`${name}: ${path} for the stream`, await until(() => run.state() === 'signin', 1000), run.state());
    await settled();
    check(`${name}: ${path} for the stream, one request`, requests.length === first + 1, JSON.stringify(requests.slice(first).map(({ url }) => url)));
    check(`${name}: ${path} for the stream, no lost connection`, stateNames(run) === 'connecting signin' && run.transport.status().failures === 0
      && run.transport.status().error === `status ${path.slice(6)}` && lostRecords(run) === 0, JSON.stringify(run.transport.status()));
    run.transport.close();
  }
  for (const path of signIns) {
    const run = live('/live.jsonl', path);
    await until(() => run.bytes().length === reference(screen).length);
    const first = requests.length;
    const page = pages.pop();
    press(run, 2);
    check(`${name}: ${path} for an action`, await until(() => run.state() === 'signin', 1000), run.state());
    await settled();
    check(`${name}: ${path} for an action, one request, and the stream is let go`, requests.length === first + 1 && page.destroyed);
    check(`${name}: ${path} for an action, both are lost and the core is told once`, run.transport.status().actionsLost === 2 && lostRecords(run) === 1);
    check(`${name}: ${path} for an action, the page stays`, !kindList(run.bytes()).includes(kinds.delete));
    press(run);
    await settled();
    check(`${name}: ${path} for an action, the next one is lost without a request`, requests.length === first + 1
      && run.transport.status().actionsLost === 3 && lostRecords(run) === 2);
    run.transport.close();
  }
}

async function a_300_and_a_304_are_no_sign_in() {
  const name = 'a_300_and_a_304_are_no_sign_in';
  for (const path of noSignIns) {
    const refused = live(path, '/live/actions');
    check(`${name}: ${path} for the stream is a cut`, await until(() => refused.transport.status().failures === 2, 1000) && !stateNames(refused).includes('signin'), stateNames(refused));
    refused.transport.close();
    const run = live('/live.jsonl', path);
    await until(() => run.bytes().length === reference(screen).length);
    press(run);
    check(`${name}: ${path} for an action loses it, the stream stays`, await until(() => lostRecords(run) === 1, 1000) && run.state() === 'open' && run.transport.status().actionsLost === 1);
    run.transport.close();
  }
}

async function a_sign_in_inside_a_message_is_told() {
  const name = 'a_sign_in_inside_a_message_is_told';
  const run = live('/half.jsonl', '/sign/401');
  await until(() => run.bytes().length === reference(screen).length && !run.exports.proto_idle());
  press(run);
  await until(() => run.state() === 'signin');
  check(`${name}: the core is told of the lost action`, await until(() => lostRecords(run) === 1, 1000) && run.transport.status().actionsLost === 1);
  check(`${name}: nothing of the half message`, same(run.bytes().slice(0, reference(screen).length), reference(screen)) && run.exports.proto_idle() === 1);
  run.transport.close();
}

async function a_redirect_as_a_browser_tells_it() {
  const own = globalThis.fetch;
  let calls = 0;
  globalThis.fetch = async (url, { redirect }) => { calls++; return { type: 'opaqueredirect', ok: false, status: 0, body: null, redirect }; };
  const run = live('/live.jsonl', '/live/actions');
  await until(() => run.state() === 'signin', 1000);
  await settled();
  check('a_redirect_as_a_browser_tells_it: status 0 asks for a sign-in, one request', run.state() === 'signin' && calls === 1, `${run.state()} ${calls}`);
  run.transport.close();
  globalThis.fetch = own;
}

async function a_204_with_a_body_as_chrome_gives_it() {
  const own = globalThis.fetch;
  globalThis.fetch = async (url, init) => {
    const reply = await own(url, init);
    return reply.status === 204 ? { ok: true, status: 204, body: new Blob([]).stream() } : reply;
  };
  const run = live('/act.jsonl', '/live/none');
  await until(() => run.state() === 'ended');
  press(run);
  check('a_204_with_a_body_as_chrome_gives_it: loses the action', await until(() => lostRecords(run) === 1, 1000) && run.transport.status().actionsLost === 1);
  run.transport.close();
  const before = live('/act.jsonl', '/live/none', { live: undefined });
  await until(() => before.state() === 'ended');
  press(before);
  await until(() => before.transport.status().actionsSent + before.transport.status().actionsLost === 1);
  await rest(50);
  check('a_204_with_a_body_as_chrome_gives_it: without live it is taken like 200, as before', before.transport.status().actionsSent === 1
    && before.transport.status().actionsLost === 0 && lostRecords(before) === 0, JSON.stringify(before.transport.status()));
  before.transport.close();
  globalThis.fetch = own;
}

async function only_the_own_server_hears_of_the_page() {
  const name = 'only_the_own_server_hears_of_the_page';
  const word = async (page) => {
    globalThis.location = page && new URL(page);
    const first = requests.length;
    const run = live('/live.jsonl', '/live/actions');
    await until(() => run.bytes().length === reference(screen).length);
    press(run);
    await until(() => run.transport.status().actionsSent === 1);
    run.transport.close();
    delete globalThis.location;
    return requests.slice(first).map(({ headers }) => headers['x-requested-with']).join(' ');
  };
  check(`${name}: same origin`, await word(at('/index.html')) === 'XMLHttpRequest XMLHttpRequest');
  check(`${name}: another origin`, await word('http://localhost:1/index.html') === ' ');
}

async function empty_lines_change_nothing() {
  const name = 'empty_lines_change_nothing';
  const run = live('/blank.jsonl', '/live/actions');
  const waiting = pages.length;
  await until(() => pages.length > waiting);
  await rest(50);
  check(`${name}: no record`, same(run.bytes(), reference(screen)));
  check(`${name}: no error line, still open`, run.events.length === 0 && run.state() === 'open' && run.transport.status().linesDropped === 0);
  press(run);
  check(`${name}: an answer is not held up`, await until(() => same(run.bytes(), reference(screen, answer)), 1000));
  run.transport.close();
}

async function an_answer_without_a_body() {
  for (const config of [{}, { live: true }]) {
    const name = `an_answer_without_a_body${config.live ? ', live' : ''}`;
    const empty = live('/act.jsonl', '/live/empty', { live: false, ...config });
    await until(() => empty.state() === 'ended');
    press(empty);
    await until(() => empty.transport.status().actionsSent === 1, 1000);
    check(`${name}: 200 without a byte loses no action`, empty.transport.status().actionsSent === 1 && empty.transport.status().actionsLost === 0 && lostRecords(empty) === 0);
    empty.transport.close();
    const none = live('/act.jsonl', '/live/none', { live: false, ...config });
    await until(() => none.state() === 'ended');
    press(none);
    check(`${name}: 204 does`, await until(() => lostRecords(none) === 1, 1000) && none.transport.status().actionsLost === 1 && none.state() === 'ended');
    none.transport.close();
  }
}

async function a_file_that_ends_is_as_before() {
  const name = 'a_file_that_ends_is_as_before';
  const own = globalThis.fetch;
  const asked = [];
  globalThis.fetch = (url, { signal, ...init }) => { asked.push([url, init]); return own(url, { signal, ...init }); };
  const run = live('/act.jsonl', '/live/actions', { live: undefined });
  await until(() => run.state() === 'ended');
  press(run);
  await until(() => run.transport.status().actionsSent === 1);
  run.transport.again?.();
  await settled();
  check(`${name}: the same requests`, JSON.stringify(asked) === JSON.stringify([[at('/act.jsonl'), { headers: { accept: 'application/jsonl' } }],
    [at('/live/actions'), { method: 'POST', headers: { 'content-type': 'application/json' }, body: `${expectedAction}\n` }]]), JSON.stringify(asked));
  check(`${name}: the same states`, run.states.map(({ state }) => state).join(' ') === 'connecting open ended', stateNames(run));
  check(`${name}: the same bytes`, same(run.bytes(), reference(screen, answer)));
  run.transport.close();
  const refused = start(at('/sign/401'), { config: { retryFirst: 10 } });
  check(`${name}: 401 is tried again`, await until(() => refused.transport.status().failures === 3, 1000));
  refused.transport.close();
  globalThis.fetch = own;
}

async function an_end_is_told_and_no_cut() {
  const first = requests.length;
  const run = live('/live.jsonl', '/live/actions');
  await until(() => run.bytes().length === reference(screen).length);
  pages.pop().end();
  await until(() => run.state() === 'ended');
  await settled();
  check('an_end_is_told_and_no_cut: told once, no new connection', stateNames(run) === 'connecting open ended' && requests.length === first + 1);
  press(run);
  await until(() => run.transport.status().actionsSent === 1);
  check('an_end_is_told_and_no_cut: an action after it names the stream that ended', requests.at(-1).stream === requests[first].stream);
  run.transport.close();
}

async function again_starts_one_new_session() {
  const name = 'again_starts_one_new_session';
  const run = live('/live.jsonl', '/sign/401');
  await until(() => run.bytes().length === reference(screen).length);
  const creates = () => kindList(run.bytes()).filter((kind) => kind === kinds.create).length;
  const first = requests.length;
  run.transport.again();
  await settled();
  check(`${name}: nothing while the stream is open`, run.state() === 'open' && requests.length === first);
  press(run);
  await until(() => run.state() === 'signin');
  run.transport.again();
  run.transport.again();
  await until(() => creates() === 2);
  await settled();
  const [, second] = requests.slice(first);
  check(`${name}: from signin, called twice`, run.state() === 'open' && requests.length === first + 2 && run.transport.status().sessions === 2);
  const order = kindList(run.bytes());
  check(`${name}: from signin, the old page goes first`, order.indexOf(kinds.delete) < order.lastIndexOf(kinds.create) && order.filter((kind) => kind === kinds.delete).length === 1);
  pages.pop().end();
  await until(() => run.state() === 'ended');
  run.transport.again();
  run.transport.again();
  await until(() => creates() === 3);
  await settled();
  check(`${name}: from ended, called twice`, run.state() === 'open' && requests.length === first + 3 && run.transport.status().sessions === 3);
  check(`${name}: a new number`, requests.at(-1).stream !== second.stream);
  run.transport.close();
  run.transport.again();
  await settled();
  check(`${name}: nothing after close`, run.state() === 'closed' && requests.length === first + 3);
}

async function again_from_the_program_that_is_told() {
  let run;
  const states = [];
  const onStatus = ({ type, state }) => {
    if (type !== 'state') return;
    states.push(state);
    if (state === 'signin') run.transport.again();
  };
  run = live('/live.jsonl', '/sign/403', { onStatus });
  await until(() => run.bytes().length === reference(screen).length);
  const first = requests.length;
  press(run);
  await until(() => run.transport.status().sessions === 2);
  await settled();
  const order = kindList(run.bytes());
  check('again_from_the_program_that_is_told: one new session, the lost action is told before it', requests.length === first + 2 && run.state() === 'open'
    && lostRecords(run) === 1 && order.indexOf(kinds.error) < order.lastIndexOf(kinds.create), `${states.join(' ')}, ${order.join(' ')}`);
  run.transport.close();
}

// The protocol has no room for the end of the old page at once: until then it takes no lost action either.
function withoutRoom(exports) {
  let turns = 5;
  return {
    proto_restart: () => (turns-- > 0 ? 0 : exports.proto_restart()),
    proto_idle: () => (turns < 5 && turns >= 0 ? 0 : exports.proto_idle()),
    proto_act_lost: () => (turns < 5 && turns >= 0 ? 0 : exports.proto_act_lost()),
  };
}

async function a_lost_action_is_told_after_a_restart_that_waits() {
  const name = 'a_lost_action_is_told_after_a_restart_that_waits';
  const cutOff = live('/live.jsonl', '/live/waits', {}, withoutRoom);
  await until(() => cutOff.bytes().length === reference(screen).length);
  const before = hits.get('/live/waits');
  press(cutOff);
  await until(() => hits.get('/live/waits') > before);
  cutPage();
  await until(() => cutOff.transport.status().sessions === 2);
  await settled();
  check(`${name}: after a cut`, cutOff.transport.status().actionsLost === 1 && lostRecords(cutOff) === 1, `${lostRecords(cutOff)}`);
  cutOff.transport.close();
  let run;
  const onStatus = ({ state }) => state === 'signin' && run.transport.again();
  run = live('/live.jsonl', '/sign/401', { onStatus }, withoutRoom);
  await until(() => run.bytes().length === reference(screen).length);
  press(run);
  await until(() => run.transport.status().sessions === 2);
  await settled();
  check(`${name}: after again() at once`, run.transport.status().actionsLost === 1 && lostRecords(run) === 1, `${lostRecords(run)}`);
  run.transport.close();
}

async function again_with_an_action_in_flight() {
  const run = live('/act.jsonl', '/live/waits');
  await until(() => run.state() === 'ended');
  const before = hits.get('/live/waits');
  press(run);
  await until(() => hits.get('/live/waits') > before);
  run.transport.again();
  await until(() => run.state() === 'ended' && run.transport.status().sessions === 2);
  check('again_with_an_action_in_flight: it is lost and told, not sent again', run.transport.status().actionsLost === 1 && lostRecords(run) === 1
    && hits.get('/live/waits') === before + 1);
  run.transport.close();
}

async function a_page_can_close_while_it_asks_for_a_sign_in() {
  const run = live('/sign/401', '/live/actions');
  await until(() => run.state() === 'signin');
  const first = requests.length;
  run.transport.close();
  run.transport.again();
  await settled();
  check('a_page_can_close_while_it_asks_for_a_sign_in', stateNames(run) === 'connecting signin closed' && requests.length === first);
}

for (const test of [every_action_names_the_stream_it_belongs_to, an_action_of_a_cut_stream_is_not_sent_again, an_action_without_a_stream_is_not_sent,
  () => a_press_on_a_page_that_is_gone_never_reaches_the_new_one({}, 'live'),
  () => a_press_on_a_page_that_is_gone_never_reaches_the_new_one({ live: undefined }, 'without live'),
  () => a_call_from_before_again_takes_no_press_with_it('between messages'),
  () => a_call_from_before_again_takes_no_press_with_it('inside a message'),
  () => a_call_from_before_again_takes_no_press_with_it('inside a message that never ends'),
  records_held_at_the_close_of_a_socket_are_told,
  whoever_writes_a_number_understands_the_answer,
  the_start_numbers_the_presses_and_says_what_the_page_can_do, the_number_of_the_session_is_the_random_one_of_the_browser,
  a_press_from_before_again_is_told_after_the_message, a_refused_sign_in_is_not_tried_again, a_300_and_a_304_are_no_sign_in, a_sign_in_inside_a_message_is_told, a_redirect_as_a_browser_tells_it, a_204_with_a_body_as_chrome_gives_it, only_the_own_server_hears_of_the_page, empty_lines_change_nothing,
  an_answer_without_a_body, a_file_that_ends_is_as_before, an_end_is_told_and_no_cut, again_starts_one_new_session, again_from_the_program_that_is_told,
  a_lost_action_is_told_after_a_restart_that_waits, again_with_an_action_in_flight, a_page_can_close_while_it_asks_for_a_sign_in,
  oddChunks, finalLine, errorLines, backpressure, httpActions, oneSourceAtATime, socketStream, socketActions, lostActions, refusedActions, more_lines_than_the_outbox_holds_go_out_at_once, actionsAfterTheEnd,
  () => disconnect(`http://${origin}/cut.jsonl`, 'http disconnect inside a message'),
  () => disconnect(`ws://${origin}/ws/cut`, 'websocket disconnect inside a message'), backoff,
  () => emptyConnectionsBackOff(`http://${origin}/drop.jsonl`, 'http empty connections'),
  () => emptyConnectionsBackOff(`ws://${origin}/ws/drop`, 'websocket empty connections'),
  () => firstBytesResetBackoff(`http://${origin}/drop-then-open.jsonl`, 'http first bytes'),
  () => firstBytesResetBackoff(`ws://${origin}/ws/drop-then-open`, 'websocket first bytes'),
  () => quietStreamStaysOpen(`http://${origin}/drop-then-quiet.jsonl`, 'http quiet stream'),
  () => quietStreamStaysOpen(`ws://${origin}/ws/drop-then-quiet`, 'websocket quiet stream'),
  openTimeout]) {
  await test();
}
server.closeAllConnections();
server.close();
console.log(failed ? `${failed} failed` : 'all passed');
process.exit(failed ? 1 : 0);
