import { now } from './channel.js';
import { link, startJui, transferables } from './main.js';

const scriptStart = now();

const cellWidth = 40;
const cellHeight = 25;
const columns = 16;
const benchSizes = [1, 16, 256];
const iterations = Number(new URLSearchParams(location.search).get('iterations') || 300);
const inbox = [];
const waiters = [];

function onMessage(source, data) {
  inbox.push({ source, ...data });
  for (const waiter of waiters.slice()) waiter();
}

function waitFor(predicate) {
  return new Promise((resolve, reject) => {
    const check = () => {
      const error = inbox.find((message) => message.type === 'error' || message.type === 'rejected');
      if (error) { reject(new Error(JSON.stringify(error))); return true; }
      const found = inbox.find(predicate);
      if (found) { resolve(found); return true; }
      return false;
    };
    if (check()) return;
    const waiter = () => { if (check()) waiters.splice(waiters.indexOf(waiter), 1); };
    waiters.push(waiter);
  });
}

function framesBetween(ticks, from, to) {
  return ticks.filter((tick) => tick > from && tick <= to).length;
}

async function streamAndDraw(jui, url, tag, count) {
  jui.protocol.postMessage({ type: 'stream', url, tag });
  const streamed = await waitFor((message) => message.type === 'streamed' && message.tag === tag);
  const frame = await waitFor((message) => message.type === 'frame' && message.count === count);
  return { firstByte: streamed.firstByte, lastRecord: streamed.lastRecord, failures: streamed.failures, read: frame.read,
    tick: frame.tick, submitted: frame.submitted, done: frame.done, milliseconds: frame.done - streamed.firstByte,
    rafTicksAfterFirstByte: framesBetween(frame.ticks, streamed.firstByte, frame.tick) };
}

async function click(expect) {
  const x = (expect.clickComponent % columns) * cellWidth + cellWidth / 2;
  const y = Math.floor(expect.clickComponent / columns) * cellHeight + Math.floor(cellHeight / 2);
  window.juiClickTarget = { x, y };
  const action = await waitFor((message) => message.type === 'action');
  const parsed = JSON.parse(action.json.trim());
  return { json: action.json.trim(), idMatches: parsed.action.sourceComponentId === expect.clickId,
    milliseconds: action.at - action.inputStamp };
}

async function bench(jui, mode) {
  const [producerEnd, consumerEnd] = link(mode !== 'transfer');
  jui.render.postMessage({ type: 'bench', mode, sizes: benchSizes, iterations, end: consumerEnd }, transferables(consumerEnd));
  jui.protocol.postMessage({ type: 'bench', mode, sizes: benchSizes, iterations, end: producerEnd }, transferables(producerEnd));
  const consumed = await waitFor((message) => message.type === 'bench-consumed' && message.mode === mode);
  const produced = await waitFor((message) => message.type === 'bench-produced' && message.mode === mode);
  return { mode, oneWay: consumed.samples, roundTrip: produced.roundTrips, rejected: consumed.rejected };
}

async function run() {
  const expect = await (await fetch('expect.json')).json();
  const navigationStart = performance.timeOrigin;
  const expectLoaded = now();
  const jui = startJui(document.getElementById('screen'), onMessage);
  const capabilities = { crossOriginIsolated: self.crossOriginIsolated === true, sharedArrayBuffer: typeof SharedArrayBuffer,
    waitAsync: typeof Atomics.waitAsync, timerProbe: timerResolution() };
  const protocolReady = await waitFor((message) => message.source === 'protocol' && message.type === 'ready');
  const cold = await streamAndDraw(jui, 'stream.jsonl', 'cold', expect.components);
  const renderReady = await waitFor((message) => message.source === 'render' && message.type === 'ready');
  jui.render.postMessage({ type: 'verify' });
  const verified = await waitFor((message) => message.type === 'verified');
  const action = await click(expect);
  const warm = await streamAndDraw(jui, 'update.jsonl', 'warm', expect.afterUpdate);
  const benches = [];
  for (const mode of jui.shared ? ['ring-wait', 'ring-async', 'transfer'] : ['transfer']) benches.push(await bench(jui, mode));
  return { capabilities, navigationStart, scriptStart, expectLoaded, protocolOrigin: protocolReady.origin, protocolReady: protocolReady.at, renderReady, cold, warm, verified, action, benches, expect };
}

function timerResolution() {
  let smallest = Infinity;
  for (let index = 0; index < 2000; index++) {
    const first = performance.now();
    let second = performance.now();
    while (second === first) second = performance.now();
    smallest = Math.min(smallest, second - first);
  }
  return smallest * 1000;
}

window.juiResult = run();
