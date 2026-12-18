import { startJui } from './js/main.js';

const params = new URLSearchParams(location.search);
const settleMilliseconds = 60;
const messages = [];
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));

const writers = {
  pointer: (batch, time, fields) => batch.pointer(time, ...fields),
  key: (batch, time, fields) => batch.key(time, ...fields),
  text: (batch, time, [phase, start, end, string]) => batch.text(time, phase, start, end, string),
  viewport: (batch, time, fields) => batch.viewport(time, ...fields),
};

function replay(jui, entry) {
  const kind = Object.keys(writers).find((name) => name in entry);
  if (!kind) throw new Error(`unknown input entry ${JSON.stringify(entry)}`);
  jui.inject((batch) => writers[kind](batch, entry.time, entry[kind]));
}

async function waitFor(predicate, milliseconds) {
  const deadline = Date.now() + milliseconds;
  while (Date.now() < deadline) {
    if (messages.some(predicate)) return;
    await pause(20);
  }
  throw new Error('timeout');
}

async function run() {
  const scenario = await (await fetch(params.get('scenario'))).json();
  const base = new URL(params.get('scenario'), location.href);
  const resolve = (name) => (name ? new URL(name, base).href : null);
  const jui = await startJui(document.getElementById('screen'), {
    core: resolve(scenario.core || 'jui.wasm'), protocol: resolve(scenario.protocol), stream: resolve(scenario.stream),
    actions: resolve(scenario.actions), debug: true, readback: true, expectAdapter: 'swiftshader', renderIn: 'worker',
    onMessage: (source, data) => messages.push({ source, ...data }),
  });
  window.jui = jui;
  await waitFor((message) => message.source === 'render' && message.type === 'ready', 60000);
  if (scenario.stream) await waitFor((message) => message.type === 'streamed', 60000);
  await pause(settleMilliseconds);
  for (const entry of scenario.input || []) {
    replay(jui, entry);
    await pause(settleMilliseconds);
  }
  await pause(settleMilliseconds);
  const canvas = (await jui.debug({ command: 'canvas' })).canvas;
  const digest = (await jui.debug({ command: 'digest' })).digest;
  const actions = messages.filter((message) => message.type === 'action').map((message) => message.json ?? Array.from(message.records));
  const errors = messages.filter((message) => message.type === 'error' || message.type === 'rejected');
  return { name: scenario.name || params.get('scenario'), digest, canvas, actions, errors };
}

window.scenarioResult = run().catch((error) => ({ error: String(error.stack || error) }));
