const newline = 10;
const lineEnd = new Uint8Array([newline]);
const nothing = new Uint8Array(0);
const defaults = { retryFirst: 250, retryCap: 8000, openTimeout: 5000, sendRetry: 4, sendLimit: 32768 };
const encoder = new TextEncoder();
const decoder = new TextDecoder();
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));
const linesOf = (text) => text.split('\n').filter((line) => line.length > 0);
const cleanClose = (code) => code === 1000 || code === 1005;
// A redirect that is not followed: a browser gives the type 'opaqueredirect' and status 0, Node the answer itself.
const signInStatus = [301, 302, 303, 307, 308, 401, 403];
const wantsSignIn = ({ type, status }) => type === 'opaqueredirect' || signInStatus.includes(status);
const bodyless = ({ status }) => status === 204 || status === 205; // Chrome gives these a body too, an empty one
// The number of the session, which makes a press unique and gives no right. Without the browser's random numbers there is none: 0 is no number.
export const numberPresses = (exports) => exports.proto_press_session(...(globalThis.crypto?.getRandomValues?.(new Uint32Array(2)) ?? []));

// Starts the protocol and gives what it can do (docs/limits.md, "Advertising the caps").
export function startProtocol(exports) {
  exports.proto_start();
  numberPresses(exports);
  const length = exports.proto_capabilities();
  return JSON.parse(decoder.decode(new Uint8Array(exports.memory.buffer, exports.proto_json_inbox_address(), length)));
}

const freshNumber = () => Array.from(crypto.getRandomValues(new Uint8Array(16)), (byte) => byte.toString(16).padStart(2, '0')).join('');

function recordsEnd(bytes, offset, capacity) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  let end = offset;
  while (end + 8 <= bytes.length) {
    const length = view.getUint32(end, true);
    if (length < 8 || end + length > bytes.length || (end > offset && end + length - offset > capacity)) break;
    end += length;
  }
  return end;
}

export function openTransport(options) {
  const config = { ...defaults, ...options };
  const { stream, actions, exports, send, onStatus = () => {} } = config;
  const websocket = /^wss?:/i.test(stream);
  const numbered = config.live && !websocket;
  const status = { state: 'connecting', error: null, failures: 0, sessions: 0, retryIn: 0, actionsSent: 0, actionsFailed: 0, actionsLost: 0, linesDropped: 0 };
  const outgoing = [];
  const undelivered = [];
  const waiters = [];
  const links = new Set();
  let generation = 0;
  let number = '';
  let owner = null;
  let socket = null;
  let posting = false;
  let flying = null;
  let untold = false;
  let closed = false;
  let wake = null;

  const memory = (pointer, length) => new Uint8Array(exports.memory.buffer, pointer, length);
  const live = (session) => session === generation && !closed;
  const hasStream = () => status.state === 'open' || status.state === 'ended';
  const report = () => onStatus({ type: 'state', ...status });

  function setState(state, error = status.error) {
    status.state = state;
    status.error = error;
    report();
  }

  function sleep(milliseconds) {
    return new Promise((resolve) => {
      const timer = setTimeout(resolve, milliseconds);
      wake = () => { clearTimeout(timer); resolve(); };
    });
  }

  function pushRecords() {
    while (undelivered.length && send(undelivered[0])) undelivered.shift();
  }

  async function deliver(bytes) {
    let run = bytes;
    for (let offset = 0, end = 0; offset < bytes.length; offset = end) {
      end = recordsEnd(bytes, offset, config.sendLimit);
      if (end === offset) end = bytes.length;
      run = bytes.subarray(offset, end);
      undelivered.push(run);
    }
    pushRecords();
    while (!closed && undelivered.includes(run)) {
      await pause(config.sendRetry);
      pushRecords();
    }
  }

  // What the person did and the agent may never have got: counted, and told to the core as soon as the protocol is between two messages.
  function lose(lines) {
    const lost = lines.filter((line) => line?.includes('"action":{"name"')).length;
    status.actionsLost += lost;
    untold ||= lost > 0;
  }

  function dropLines(wanted) {
    status.linesDropped += outgoing.length;
    const lines = outgoing.splice(0);
    if (wanted) lose([flying, ...lines]);
    flying = null;
  }

  function flushLines() {
    if (closed) return;
    if (websocket && socket && socket.readyState === 1) {
      status.actionsSent += outgoing.length;
      for (const line of outgoing.splice(0)) socket.send(line);
    } else if (websocket ? status.state === 'ended' : !actions) {
      dropLines(websocket);
      tellLost(generation);
    } else if (numbered && !hasStream()) {
      dropLines(true);
      tellWhenIdle();
    } else if (!websocket && !posting && outgoing.length) {
      post(outgoing.shift());
    }
  }

  const takeJson = (length) => decoder.decode(memory(exports.proto_json_outbox_address(), length));

  function takeErrors() {
    const lines = linesOf(takeJson(exports.proto_json_take()));
    outgoing.push(...lines);
    flushLines();
    for (const json of lines) onStatus({ type: 'error', json });
  }

  function setOwner(source) {
    owner = source;
    if (source === null) for (const resolve of waiters.splice(0)) resolve();
  }

  async function acquire(source, session) {
    while (live(session) && owner !== null && owner !== source) await new Promise((resolve) => waiters.push(resolve));
    if (live(session)) owner = source;
    return live(session);
  }

  function release(source) {
    if (owner !== source) return;
    exports.proto_discard();
    setOwner(null);
  }

  async function tellLost(session) {
    if (!untold || !(await acquire('lost', session)) || !untold) return;
    untold = false;
    const length = exports.proto_act_lost();
    await deliver(memory(exports.proto_outbox_address(), length).slice());
    release('lost');
  }

  // A restart that still waits for room tells the core itself when it is done.
  function tellWhenIdle() {
    if (exports.proto_idle()) tellLost(generation);
  }

  async function settle(length, session) {
    for (let ready = length; ready;) {
      const records = memory(exports.proto_outbox_address(), ready).slice();
      takeErrors();
      await deliver(records);
      if (!live(session)) return false;
      ready = exports.proto_feed(0);
    }
    takeErrors();
    return true;
  }

  async function feed(source, bytes, session) {
    if (!(await acquire(source, session))) return false;
    if (source === 'stream' && bytes.length) status.failures = 0;
    const capacity = exports.proto_json_inbox_capacity();
    for (let offset = 0; offset < bytes.length; offset += capacity) {
      const piece = bytes.subarray(offset, offset + capacity);
      memory(exports.proto_json_inbox_address(), piece.length).set(piece);
      if (!(await settle(exports.proto_feed(piece.length), session))) return false;
    }
    setOwner(exports.proto_idle() ? null : source);
    if (owner === null) sendActions(nothing);
    return true;
  }

  async function readBody(source, body, session) {
    const reader = body.getReader();
    let last = newline;
    for (;;) {
      const { done, value } = await reader.read();
      if (done) break;
      if (value.length) last = value[value.length - 1];
      if (!(await feed(source, value, session))) {
        reader.cancel().catch(() => {});
        return false;
      }
    }
    if (last !== newline && !(await feed(source, lineEnd, session))) return false;
    release(source);
    sendActions(nothing);
    return live(session);
  }

  function named(url, init) {
    if (!numbered) return [url, init];
    const page = globalThis.location;
    const target = new URL(url, page?.href);
    target.searchParams.set('stream', number);
    const headers = target.origin === page?.origin ? { ...init.headers, 'x-requested-with': 'XMLHttpRequest' } : init.headers;
    return [target, { ...init, headers, redirect: 'manual' }];
  }

  async function request(url, init, read) {
    const control = new AbortController();
    links.add(control);
    const timer = setTimeout(() => control.abort(new Error('timeout')), config.openTimeout);
    try {
      const reply = await fetch(...named(url, { ...init, signal: control.signal }));
      clearTimeout(timer);
      if (!reply.ok || !reply.body || (numbered && bodyless(reply))) throw Object.assign(new Error(`status ${reply.status}`), { signIn: numbered && wantsSignIn(reply) });
      return await read(reply.body);
    } finally {
      clearTimeout(timer);
      links.delete(control);
    }
  }

  async function post(line) {
    posting = true;
    flying = line;
    const session = generation;
    try {
      await request(actions, { method: 'POST', headers: { 'content-type': 'application/json' }, body: `${line}\n` },
        (body) => { flying = null; return readBody('action', body, session); });
      status.actionsSent++;
    } catch (error) {
      release('action');
      if (live(session)) {
        status.actionsFailed++;
        lose([flying]);
        flying = null;
        if (error.signIn) askSignIn(error);
        else setState(status.state, error.message);
        await tellLost(session);
      }
    }
    posting = false;
    flushLines();
  }

  // What the protocol does not take yet (a message is half read) stays in its inbox, and is offered again when the message ends.
  function offer(length) {
    let json = '';
    for (let ready = exports.proto_actions(length); ready; ready = exports.proto_actions(0)) json += takeJson(ready);
    return json;
  }

  function sendActions(bytes) {
    if (closed) return;
    let json = offer(0);
    for (let offset = 0, end = 0; offset < bytes.length; offset = end) {
      const room = exports.proto_record_inbox_capacity();
      end = recordsEnd(bytes, offset, room);
      if (end === offset) break;
      if (end - offset <= room) memory(exports.proto_record_inbox_address(), end - offset).set(bytes.subarray(offset, end));
      json += offer(end - offset);
    }
    outgoing.push(...linesOf(json));
    const told = exports.proto_feed(0);
    deliver(memory(exports.proto_outbox_address(), told).slice());
    flushLines();
    if (json) onStatus({ type: 'actions', json });
  }

  function opened() {
    status.sessions++;
    status.retryIn = 0;
    setState('open', null);
  }

  function streamHttp(session) {
    if (numbered) number = freshNumber();
    return request(stream, { headers: { accept: 'application/jsonl' } }, (body) => {
      opened();
      return readBody('stream', body, session);
    });
  }

  function streamSocket(session) {
    return new Promise((resolve, reject) => {
      const ws = new WebSocket(stream);
      const timer = setTimeout(() => fail(new Error('timeout')), config.openTimeout);
      let chain = Promise.resolve(true);
      let open = false;
      const fail = (error) => {
        clearTimeout(timer);
        ws.onmessage = ws.onclose = null;
        ws.close();
        reject(error);
      };
      socket = ws;
      ws.binaryType = 'arraybuffer';
      ws.onopen = () => {
        clearTimeout(timer);
        open = true;
        opened();
        flushLines();
      };
      ws.onmessage = ({ data }) => {
        if (typeof data !== 'string') return fail(new Error('binary message'));
        const bytes = encoder.encode(data.endsWith('\n') ? data : `${data}\n`);
        chain = chain.then((alive) => alive && feed('stream', bytes, session));
        return undefined;
      };
      ws.onclose = ({ code }) => {
        if (!open || !cleanClose(code)) return fail(new Error(`close ${code}`));
        clearTimeout(timer);
        socket = null;
        return chain.then((alive) => {
          if (alive) release('stream');
          sendActions(nothing);
          resolve(alive && live(session));
        });
      };
    });
  }

  async function restart() {
    setOwner(null);
    for (;;) {
      const length = exports.proto_restart();
      if (length) await deliver(memory(exports.proto_outbox_address(), length).slice());
      if (closed || exports.proto_idle()) return tellLost(generation);
      await pause(config.sendRetry);
    }
  }

  function stopLinks() {
    for (const control of links) control.abort(new Error('closed'));
    links.clear();
    if (socket) socket.close(1000);
    socket = null;
  }

  function disown() {
    if (owner !== null) exports.proto_discard();
    setOwner(null);
  }

  function askSignIn(error) {
    generation++;
    stopLinks();
    disown();
    status.failures = 0;
    status.retryIn = 0;
    dropLines(true);
    setState('signin', error.message);
    tellWhenIdle();
  }

  async function disconnected(error) {
    generation++;
    stopLinks();
    dropLines(true);
    status.failures++;
    status.retryIn = Math.min(config.retryCap, config.retryFirst * 2 ** (status.failures - 1));
    setState('waiting', error.message);
    await restart();
    await sleep(status.retryIn);
  }

  async function run() {
    while (!closed) {
      const session = generation;
      setState('connecting');
      try {
        const ended = await (websocket ? streamSocket(session) : streamHttp(session));
        if (!live(session)) return;
        if (ended) {
          setState('ended');
          flushLines();
          return;
        }
      } catch (error) {
        if (!live(session)) return;
        if (error.signIn) return askSignIn(error);
        await disconnected(error);
      }
    }
  }

  async function again() {
    if (!numbered || (status.state !== 'signin' && status.state !== 'ended')) return;
    generation++;
    status.state = 'connecting';
    stopLinks();
    dropLines(true);
    await restart();
    run();
  }

  function close() {
    if (closed) return;
    closed = true;
    generation++;
    stopLinks();
    if (wake) wake();
    undelivered.length = 0;
    outgoing.length = 0;
    disown();
    setState('closed');
  }

  run();
  return { sendActions, again, close, status: () => ({ ...status }) };
}
