import { keyCode, scrollProfile, startJui } from './js/main.js';
import { button, contrast, keyPhase, modifier, motion, pointerPhase, scheme, scroll, textPhase } from './js/main.js';
import { createAgent, respond } from './agent/agent.js';

const params = new URLSearchParams(location.search);
const view = params.get('view') || 'screen:gallery';
const element = (id) => document.getElementById(id);
const canvas = element('screen');
const logLimit = 200;
const stepLimit = 3;
const fontSizeToPercent = 6.25;
const pointerUnit = 64;
const inputGapMilliseconds = 16;
const longestGapMilliseconds = 1000;
const encoder = new TextEncoder();
const pause = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));
const microseconds = () => Math.round(performance.now() * 1000);
const jsonLines = (messages) => messages.map((message) => `${JSON.stringify(message)}\n`).join('');
const state = { jui: null, agent: null, feed: null, actions: 0, mode: params.get('mode') || 'system', viewport: null, buttons: 0, started: false };

function navigate(changes) {
  const next = new URLSearchParams(location.search);
  for (const [key, value] of Object.entries(changes)) next.set(key, value);
  return next;
}

function logLine(text, error = false) {
  const item = document.createElement('li');
  item.textContent = text;
  if (error) item.className = 'error';
  const list = element('log-list');
  list.prepend(item);
  while (list.children.length > logLimit) list.lastChild.remove();
  element('log-last').textContent = text;
}

function describeAction(action) {
  const context = action.context && Object.keys(action.context).length ? ` ${JSON.stringify(action.context)}` : '';
  return `${action.name} from ${action.sourceComponentId ?? '?'}${context}`;
}

function createFeed() {
  let jui = null;
  let pending = '';
  let busy = true;
  let tags = 0;
  const urls = new Map();
  const pump = () => {
    if (busy || !pending || !jui) return;
    busy = true;
    const tag = `site-${++tags}`;
    urls.set(tag, URL.createObjectURL(new Blob([pending], { type: 'application/jsonl' })));
    pending = '';
    jui.protocol.postMessage({ type: 'stream', url: urls.get(tag), tag });
  };
  return {
    attach: (started) => { jui = started; pump(); },
    send: (messages) => { pending += jsonLines(messages); pump(); },
    idle: async () => { while (busy || pending) await pause(inputGapMilliseconds); },
    streamed: (tag) => {
      if (urls.has(tag)) { URL.revokeObjectURL(urls.get(tag)); urls.delete(tag); }
      busy = false;
      pump();
    },
  };
}

function onAction(json) {
  for (const line of json.split('\n').filter(Boolean)) {
    const message = JSON.parse(line);
    const action = message.action ?? message;
    state.actions++;
    element('log-count').textContent = `Actions: ${state.actions}`;
    logLine(describeAction(action));
    if (state.agent) state.feed.send(respond(state.agent, message));
  }
}

function firstFrame() {
  window.firstFrame ??= Math.round(performance.now());
  element('loading').hidden = true;
}

function onMessage(source, data) {
  if (source === 'render' && ['a11y', 'error'].includes(data.type)) firstFrame();
  if (data.type === 'action' && data.json) onAction(data.json);
  else if (data.type === 'streamed' && state.feed) state.feed.streamed(data.tag);
  else if (data.type === 'protocol-error') logLine(`protocol: ${data.json}`, true);
  else if (data.type === 'error') { logLine(`${source}: ${data.error}`, true); if (data.lost) pageStopped(); else if (!state.started && noDevice.test(data.error)) noRenderer(data.error); }
  else if (data.type === 'ready' && source === 'render') { state.started = true; element('where').textContent = `drawn ${state.jui?.inWorker === false ? 'on the main thread' : 'in a worker'} with ${data.adapter?.vendor === 'webgl2' ? 'WebGL2' : 'WebGPU'}`; }
  else if (data.type === 'package' && !data.loaded) logLine(`package ${data.catalog}: ${data.reason}`, true);
}

// The graphics are given up (docs/web-driver.md, "A lost device"): the same things bring them back that main.js listens for.
function pageStopped() {
  sayLoading('This page has stopped. Tap here to bring it back.');
  const back = new AbortController();
  for (const type of ['pointerdown', 'visibilitychange', 'online']) {
    addEventListener(type, () => { back.abort(); element('loading').hidden = true; }, { signal: back.signal });
  }
}

function preferencesFor(mode) {
  const dark = mode === 'dark' || (mode === 'system' && matchMedia('(prefers-color-scheme: dark)').matches);
  const textScale = Math.round(parseFloat(getComputedStyle(document.documentElement).fontSize) * fontSizeToPercent) || 100;
  const high = matchMedia('(prefers-contrast: more)').matches;
  const reduced = matchMedia('(prefers-reduced-motion: reduce)').matches;
  return [dark ? scheme.dark : scheme.light, high ? contrast.high : contrast.normal, reduced ? motion.reduced : motion.full, textScale, scrollProfile()];
}

function applyMode() {
  document.documentElement.style.colorScheme = state.mode === 'system' ? 'light dark' : state.mode;
  if (!state.jui || state.mode === 'system') return;
  const fields = preferencesFor(state.mode);
  state.jui.inject((batch) => batch.preferences(Math.round(performance.now() * 1000), ...fields));
}

const noDevice = /no WebGL2/;

function noRenderer(reason) {
  const notice = element('notice');
  notice.hidden = false;
  notice.innerHTML = '<h2>JUI cannot draw in this browser</h2><p>It needs WebGPU or WebGL2: any current Chrome, Edge, Firefox or Safari, '
    + 'on Android, iOS or desktop. This browser offers neither, or has them turned off.</p>'
    + '<p class="reason"></p>';
  notice.querySelector('.reason').textContent = `The driver said: ${String(reason).split('\n')[0]}`;
}

function parseScenario(text) {
  const entries = text.split('\n').filter((line) => line.trim() && !line.trimStart().startsWith('//')).map((line) => JSON.parse(line));
  const header = entries.find((entry) => entry.scenario)?.scenario ?? {};
  const agent = header.agent ? createAgent(header.agent) : null;
  const steps = [];
  let step = { messages: [], inputs: [], preferences: [] };
  let lastActions = [];
  let viewport = null;
  for (const entry of entries) {
    if (entry.scenario || entry.frame !== undefined) continue;
    if (entry.version !== undefined) step.messages.push(entry);
    else if (entry.agent !== undefined) step.messages.push(...(entry.agent === 'start' ? agent.start() : lastActions.flatMap((action) => agent.act(action))));
    else if (entry.viewport) viewport ??= entry.viewport;
    else if (entry.preferences) step.preferences.push(entry.preferences);
    else if (entry.expect) {
      lastActions = entry.expect.actions ?? [];
      step.expect = entry.expect;
      steps.push(step);
      step = { messages: [], inputs: [], preferences: [] };
    } else step.inputs.push(entry);
  }
  if (step.messages.length || step.inputs.length) steps.push(step);
  return { title: header.title ?? '', steps, viewport, finger: header.pointer === 'touch' || header.device === 'phone' };
}

function describeInput(entry) {
  const [kind, value] = Object.entries(entry)[0];
  return `${kind} ${typeof value === 'string' ? value : JSON.stringify(value)}`;
}

function describeStep(step) {
  const played = step.inputs.filter(playable).length;
  const byHand = step.inputs.filter((entry) => !playable(entry)).map(describeInput);
  const shown = byHand.slice(0, stepLimit).join(', ') + (byHand.length > stepLimit ? ` and ${byHand.length - stepLimit} more` : '');
  const actions = (step.expect?.actions ?? []).map((action) => action.name).join(', ');
  return `${step.messages.length} messages${played ? `, ${played} inputs played` : ''}${shown ? `; do by hand: ${shown}` : ''}`
    + `${actions ? `; expects actions: ${actions}` : ''}`;
}

const units = (css) => Math.round(css * (canvas.clientWidth / (state.viewport?.[0] ?? canvas.clientWidth)) * (self.devicePixelRatio || 1) * pointerUnit);
const modifierBits = (names) => names.reduce((bits, name) => bits | (modifier[name] ?? 0), 0);

const inputWriters = {
  pointer: ([phase, x, y, ...names], batch, time) => {
    const finger = state.finger && !names.length && (phase !== 'move' || state.buttons) ? button.touch : 0;
    state.buttons = phase === 'down' ? 1 : phase === 'up' ? 0 : state.buttons;
    return batch.pointer(time, pointerPhase[phase], 1, units(x), units(y), 0, 0, state.buttons | finger, modifierBits(names));
  },
  scroll: ([x, y, delta], batch, time) => batch.pointer(time, pointerPhase.scroll, 1, units(x), units(y), 0, units(delta), 0, 0),
  key: (value, batch, time) => {
    const [name, ...names] = [].concat(value);
    const code = keyCode(name === 'Space' ? ' ' : name);
    return batch.key(time, keyPhase.down, code, modifierBits(names), 0) && batch.key(time, keyPhase.up, code, modifierBits(names), 0);
  },
  type: (text, batch, time) => {
    const end = encoder.encode(text).length;
    return batch.text(time, textPhase.commit, end, end, text);
  },
  ime: ({ phase, text = '', start = 0, end = 0 }, batch, time) => batch.text(time, textPhase[phase], start, end, text),
  leave: (value, batch, time) => batch.pointer(time, pointerPhase.cancel, 1, 0, 0, 0, 0, 0, 0),
};

const playable = (entry) => Object.keys(entry).some((kind) => kind in inputWriters);

async function playInputs(inputs) {
  let clock = null;
  for (const entry of inputs.filter(playable)) {
    const kind = Object.keys(entry).find((name) => name in inputWriters);
    const gap = entry.time !== undefined && clock !== null ? (entry.time - clock) / 1000 : inputGapMilliseconds;
    clock = entry.time ?? (clock ?? 0) + inputGapMilliseconds * 1000;
    await pause(Math.min(longestGapMilliseconds, Math.max(1, gap)));
    state.jui.inject((batch) => inputWriters[kind](entry[kind], batch, microseconds()));
  }
}

function playPreferences(list) {
  for (const value of list) {
    const fields = [scheme[value.scheme ?? 'light'], contrast[value.contrast ?? 'normal'], motion[value.motion ?? 'full'], value.textScale ?? 100, scrollProfile()];
    state.jui.inject((batch) => batch.preferences(Math.round(performance.now() * 1000), ...fields));
  }
}

function scenarioControls(plan) {
  state.finger = plan.finger;
  let index = 0;
  const text = element('step-text');
  const show = () => {
    const last = index >= plan.steps.length - 1;
    text.textContent = `${plan.title} — step ${index + 1} of ${plan.steps.length}: ${describeStep(plan.steps[index] ?? { messages: [], inputs: [] })}`;
    element('next').disabled = last;
    element('all').disabled = last;
  };
  let running = Promise.resolve();
  const play = (step) => {
    running = running.then(async () => {
      playPreferences(step.preferences);
      if (step.messages.length) state.feed.send(step.messages);
      await state.feed.idle();
      await playInputs(step.inputs);
    });
    return running;
  };
  element('next').onclick = () => { index++; play(plan.steps[index]); show(); };
  element('all').onclick = () => { while (index < plan.steps.length - 1) play(plan.steps[++index]); show(); };
  element('steps').hidden = false;
  show();
  return { first: () => play({ ...plan.steps[0], messages: [] }) };
}

function sizeCanvas(viewport) {
  if (!viewport) return;
  state.viewport = viewport;
  const [width, height] = viewport;
  element('stage').classList.add('sized');
  Object.assign(canvas.style, { width: `${width}px`, height: `${height}px`, maxWidth: 'calc(100% - 18px)' });
}

function setChoice(name, wanted) {
  const choice = element(name);
  if (wanted && [...choice.options].some((option) => option.value === wanted)) choice.value = wanted;
  return choice;
}

async function fillChoices() {
  for (const name of ['theme', 'density']) {
    const choice = setChoice(name, params.get(name));
    choice.onchange = () => { location.search = navigate({ [name]: choice.value }).toString(); };
  }
  const mode = setChoice('mode', state.mode);
  state.mode = mode.value;
  mode.onchange = () => {
    state.mode = mode.value;
    history.replaceState(null, '', `?${navigate({ mode: state.mode })}`);
    applyMode();
  };
  matchMedia('(prefers-color-scheme: dark)').addEventListener('change', () => setTimeout(applyMode, 0));
  const select = element('view');
  const scenarios = await fetch('scenarios/index.json').then((reply) => reply.json()).catch(() => []);
  const groups = new Map();
  for (const { path, title } of scenarios) {
    const value = `scenario:${path}`;
    if ([...select.options].some((option) => option.value === value)) continue;
    const group = path.split('/')[0];
    if (!groups.has(group)) groups.set(group, document.createElement('optgroup'));
    groups.get(group).label = `Scenarios: ${group}`;
    const option = new Option(path.split('/')[1], value);
    option.title = title;
    groups.get(group).append(option);
  }
  select.append(...groups.values());
  select.value = view;
  select.onchange = () => { location.search = navigate({ view: select.value }).toString(); };
}

async function showVersion() {
  const version = await fetch('version.json').then((reply) => reply.json()).catch(() => null);
  if (!version?.sha) return;
  state.version = version.sha;
  const link = element('commit');
  link.textContent = `@ ${version.sha.slice(0, 7)}`;
  link.href = `https://github.com/SimpleSoftwareOrg/jui/commit/${version.sha}`;
}

function deviceClass() {
  const agent = navigator.userAgent;
  if (/iPhone|iPad|iPod/.test(agent) || (/Macintosh/.test(agent) && navigator.maxTouchPoints > 1)) return 'ios';
  return /Android/.test(agent) ? 'android' : 'desktop';
}

async function saveSession() {
  const reply = await state.jui.uploadReplay(false, '');
  if (!reply.ring) { logLine(`Save session: the core gave no ring (${reply.reason})`, true); return; }
  const [kind, name] = view.split(':');
  const dark = preferencesFor(state.mode)[0] === scheme.dark;
  const session = {
    version: state.version ?? 'unknown', [kind === 'scenario' ? 'scenario' : 'screen']: name,
    matrix: `${element('theme').value}-${dark ? 'dark' : 'light'}-${element('density').value}`, device: deviceClass(),
    viewport: [canvas.clientWidth, canvas.clientHeight], scale: self.devicePixelRatio || 1,
    scroll: Object.keys(scroll).find((profile) => scroll[profile] === scrollProfile()),
  };
  const time = new Date().toISOString().replace(/[-:]|\.\d+/g, '');
  const file = new File([reply.ring, JSON.stringify(session)], `jui-session-${session.version.slice(0, 7)}-${time}.bin`, { type: 'application/octet-stream' });
  if (!('download' in HTMLAnchorElement.prototype) && navigator.canShare?.({ files: [file] })) {
    await navigator.share({ files: [file] }).catch(() => null);
  } else {
    const link = Object.assign(document.createElement('a'), { href: URL.createObjectURL(file), download: file.name });
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
  }
  logLine(`Saved ${file.name} (${file.size} bytes): attach it to a bug report`);
}

async function firstMessages() {
  const [kind, name] = view.split(':');
  if (kind === 'scenario') {
    const plan = parseScenario(await fetch(`scenarios/${name}.jsonl`).then((reply) => (reply.ok ? reply.text() : Promise.reject(new Error(`${name}: ${reply.status}`)))));
    sizeCanvas(plan.viewport);
    return { messages: plan.steps[0]?.messages ?? [], plan };
  }
  state.agent = createAgent(name);
  return { messages: state.agent.start(), plan: null };
}

async function start() {
  if (params.get('meter') === '1') (await import('./meter.js')).startMeter(element('meter'));
  showVersion();
  const choices = fillChoices();
  applyMode();
  const { messages, plan } = await firstMessages();
  const controls = plan ? scenarioControls(plan) : null;
  endWait(false);
  state.feed = createFeed();
  const stream = URL.createObjectURL(new Blob([jsonLines(messages)], { type: 'application/jsonl' }));
  state.jui = await startJui(canvas, {
    core: 'jui.wasm', protocol: 'protocol.wasm', stream, packages: 'catalogs/site.json', layout: 'catalogs/site.json',
    shader: 'quad.wgsl', fonts: 'fonts/fonts.json', replay: 'none', theme: element('theme').value, density: element('density').value, renderIn: params.get('render') || 'auto', onMessage,
  });
  state.feed.attach(state.jui);
  window.jui = state.jui;
  element('save').onclick = saveSession;
  applyMode();
  if (controls) controls.first();
  await choices;
}

window.siteReady = start().then(() => true, (error) => {
  logLine(String(error.stack || error), true);
  if (!state.feed) endWait(true);
  return false;
});
