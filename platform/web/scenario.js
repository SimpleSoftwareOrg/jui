import { decodeUpdate, roles, startJui } from './js/main.js';

const params = new URLSearchParams(location.search);
const settleMilliseconds = 60;
const removedFlag = 1 << 14;
const messages = [];
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));
const microseconds = () => Math.round(performance.now() * 1000);
const realNow = performance.now.bind(performance);
const realStamp = Object.getOwnPropertyDescriptor(Event.prototype, 'timeStamp').get;
const clock = { at: null, anchor: null, behind: 0 };

const writers = {
  pointer: (batch, time, fields) => batch.pointer(time, ...fields),
  key: (batch, time, fields) => batch.key(time, ...fields),
  text: (batch, time, [phase, start, end, string]) => batch.text(time, phase, start, end, string),
  viewport: (batch, time, fields) => batch.viewport(time, ...fields),
  preferences: (batch, time, fields) => batch.preferences(time, ...fields),
};

function replay(jui, entry) {
  const kind = Object.keys(writers).find((name) => name in entry);
  if (!kind) throw new Error(`unknown input entry ${JSON.stringify(entry)}`);
  jui.inject((batch) => writers[kind](batch, entry.time ?? microseconds(), entry[kind]));
}

async function waitFor(predicate, milliseconds, what = 'a message') {
  const deadline = Date.now() + milliseconds;
  while (Date.now() < deadline) {
    if (messages.some(predicate)) return;
    await pause(20);
  }
  throw new Error(`timeout waiting for ${what}; seen ${JSON.stringify(messages.slice(-8))}`);
}

async function open(scenario, base) {
  const resolve = (name) => (name ? new URL(name, base).href : null);
  const jui = await startJui(document.getElementById('screen'), {
    core: resolve(scenario.core || 'jui.wasm'), protocol: resolve(scenario.protocol), stream: resolve(scenario.stream),
    actions: resolve(scenario.actions), fonts: resolve(scenario.fonts), shader: resolve(scenario.shader),
    layout: resolve(scenario.layout), packages: resolve(scenario.packages), replay: resolve(scenario.replay), recordingCore: resolve(scenario.recordingCore || 'jui.recording.wasm'), debug: true,
    theme: scenario.theme, density: scenario.density, page: scenario.page ?? false, tabGoesRound: !scenario.browser,
    readback: true, expectAdapter: scenario.expectAdapter ?? 'swiftshader', renderIn: scenario.renderIn ?? 'worker', onMessage: (source, data) => messages.push({ source, ...data }),
  });
  window.jui = jui;
  window.renderReady = () => messages.some((message) => message.source === 'render' && message.type === 'ready');
  await waitFor((message) => message.source === 'render' && message.type === 'ready', 60000, 'the render worker');
  if (scenario.fonts) await waitFor((message) => message.type === 'fonts', 60000, 'the fonts');
  if (scenario.stream) await waitFor((message) => message.type === 'streamed', 60000, 'the stream');
  return jui;
}

async function run() {
  const scenario = await (await fetch(params.get('scenario'))).json();
  const jui = await open(scenario, new URL(params.get('scenario'), location.href));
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

// The live runner's clock (scenario_live.mjs): while it holds a pointer sequence (from a press to the first check after it, or the first
// step that is not a pointer, tap or frame line), input stamps and frame times on the page and in the render worker read the runner's time, the sequence's start
// plus the scenario time since, not the wall; the worker keeps the document's time base. A released clock runs on from the held time:
// a jump by what the player lagged would end every animation's allowance at once (the invariant `settles`).
function controlClock() {
  performance.now = () => clock.at ?? realNow() - clock.behind;
  Object.defineProperty(Event.prototype, 'timeStamp', { get() { return clock.at ?? realStamp.call(this) - clock.behind; } });
}

const tellWorker = (jui) => jui.debug({ command: 'clock', at: clock.at, behind: clock.behind, origin: performance.timeOrigin });

async function hold(jui, elapsed) {
  const starts = elapsed !== null && clock.anchor === null;
  if (elapsed === null && clock.at !== null) clock.behind = realNow() - clock.at;
  clock.anchor = elapsed === null ? null : clock.anchor ?? realNow() - clock.behind;
  clock.at = elapsed === null ? null : clock.anchor + elapsed;
  await tellWorker(jui);
  if (!starts) return true;
  // The worker may have drawn a frame after that moment, before it heard of it. The held time begins after that frame: the core's never goes back.
  clock.anchor = realNow() - clock.behind;
  clock.at = clock.anchor + elapsed;
  await tellWorker(jui);
  return true;
}

async function live() {
  const plan = await (await fetch(params.get('plan'))).json();
  const base = new URL(params.get('plan'), location.href);
  controlClock();
  const jui = await open(plan, base);
  await hold(jui, plan.timed ? 0 : null);
  await jui.debug({ command: 'patterns' });
  if (plan.late) await jui.debug({ command: 'packages', hold: true });
  let streams = 0;
  return {
    hold: (elapsed) => hold(jui, elapsed),
    frame: async (wall) => (await jui.debug({ command: 'frame', wall })).framed,
    still: async (on, wall) => (await jui.debug({ command: 'still', on, wall })).kinds,
    packages: async () => (await jui.debug({ command: 'packages', hold: false })).loaded,
    messages: async (name) => {
      const tag = `group-${++streams}`;
      jui.protocol.postMessage({ type: 'stream', url: new URL(name, base).href, tag });
      await waitFor((message) => message.type === 'streamed' && message.tag === tag, 20000, tag);
      return true;
    },
    inject: (entry) => { replay(jui, entry); return true; },
    digest: async () => (await jui.debug({ command: 'digest' })).digest,
    busy: async () => (await jui.debug({ command: 'busy' })).busy,
    quiet: async () => (await jui.debug({ command: 'quiet' })).quiet,
    upload: () => jui.uploadReplay(),
    actions: () => messages.filter((message) => message.type === 'action').map((message) => message.json),
    errors: () => messages.filter((message) => ['error', 'rejected', 'protocol-error'].includes(message.type)),
    a11y: () => {
      const rects = new Map();
      for (const message of messages.filter((entry) => entry.type === 'a11y')) {
        for (const node of message.nodes ?? decodeUpdate(message.bytes)) if (node.flags & removedFlag) rects.delete(node.id); else rects.set(node.id, node);
      }
      const present = (id) => id === 0 || (rects.has(id) && present(rects.get(id).parent));
      const canvas = document.getElementById('screen').getBoundingClientRect();
      const scale = self.devicePixelRatio || 1;
      const wrong = [];
      const roled = [];
      for (const [id, { role, name, value, description, rect: [x, y, width, height] }] of [...rects].filter(([id]) => present(id))) {
        const element = document.getElementById(`jui-node-${id}`);
        const want = roles[role] === 'group' && !(name || value || description) ? null : roles[role] || null;
        if (element && element.getAttribute('role') !== want) roled.push({ id, got: element.getAttribute('role'), want });
        const box = element?.getBoundingClientRect();
        const place = [canvas.left + x / scale, canvas.top + y / scale, Math.max(1, width / scale), Math.max(1, height / scale)];
        const got = box ? [box.left, box.top, box.width, box.height] : [];
        if (!box || got.some((at, index) => Math.abs(at - place[index]) > 1)) wrong.push({ id, got: got.map(Math.round), want: place.map(Math.round) });
      }
      return { nodes: rects.size, wrong, roled };
    },
    progress: () => messages.length,
    drawn: () => messages.filter((message) => message.type === 'frame').length,
    adapter: () => messages.find((message) => message.source === 'render' && message.type === 'ready').adapter,
    focus: () => {
      const ime = messages.filter((message) => message.type === 'ime').at(-1);
      const active = document.activeElement;
      const textarea = active.matches('.jui-input') ? active : document.querySelector('.jui-input');
      const typing = active && (active.matches('textarea, input') || active.isContentEditable) && active.inputMode !== 'none' && !active.readOnly;
      const box = (rect) => [rect.left, rect.top, rect.width, rect.height];
      const canvas = document.getElementById('screen').getBoundingClientRect();
      const scale = self.devicePixelRatio || 1;
      const { offsetLeft, offsetTop, width, height } = window.visualViewport;
      return {
        editing: Boolean(ime && ime.edit), textarea: active === textarea, keyboard: Boolean(typing), flags: ime?.edit?.flags ?? 0,
        field: box(textarea.getBoundingClientRect()), caret: ime ? [canvas.left + ime.x / scale, canvas.top + ime.y / scale, ime.width / scale, ime.height / scale] : null,
        visible: [offsetLeft, offsetTop, width, height], scroll: [window.scrollX, window.scrollY],
        inputMode: textarea.inputMode, type: textarea.type, autocomplete: textarea.getAttribute('autocomplete'),
      };
    },
  };
}

if (params.has('plan')) window.runner = live().catch((error) => ({ error: `${error}\n${error.stack}` }));
else window.scenarioResult = run().catch((error) => ({ error: String(error.stack || error) }));
