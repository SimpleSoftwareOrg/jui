import { canShare, link, now, openWriter, transferables } from './channel.js';
import { createA11y, createInput } from './input.js';
import { contrast, motion, RecordBatch, role, scheme, scroll } from './records.js';

const defaults = { core: 'jui.wasm', renderIn: 'auto' };
const queries = {
  dark: '(prefers-color-scheme: dark)',
  more: '(prefers-contrast: more)',
  forced: '(forced-colors: active)',
  reduce: '(prefers-reduced-motion: reduce)',
};

const touchApple = () => /iPhone|iPad/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);

export const scrollProfile = () => (touchApple() ? scroll.ios : matchMedia('(pointer:fine)').matches ? scroll.desktop : scroll.android);

function createProbe() {
  const probe = document.createElement('div');
  probe.setAttribute('aria-hidden', 'true');
  Object.assign(probe.style, { position: 'fixed', left: '0', top: '0', width: '1px', height: '1rem', visibility: 'hidden', pointerEvents: 'none' });
  document.body.append(probe);
  return probe;
}

function readPreferences(lists, probe) {
  return {
    scheme: lists.dark.matches ? scheme.dark : scheme.light,
    contrast: lists.more.matches || lists.forced.matches ? contrast.high : contrast.normal,
    motion: lists.reduce.matches ? motion.reduced : motion.full,
    textScale: Math.round(probe.getBoundingClientRect().height * 6.25) || 100,
    scroll: scrollProfile(),
  };
}

function watchPreferences(report) {
  const probe = createProbe();
  const lists = Object.fromEntries(Object.entries(queries).map(([name, query]) => [name, matchMedia(query)]));
  let last = '';
  const check = () => {
    const current = readPreferences(lists, probe);
    const key = JSON.stringify(current);
    if (key === last) return;
    last = key;
    report(current);
  };
  Object.values(lists).forEach((list) => list.addEventListener('change', check));
  const observer = new ResizeObserver(check);
  observer.observe(probe);
  check();
  return { destroy: () => { observer.disconnect(); Object.values(lists).forEach((list) => list.removeEventListener('change', check)); probe.remove(); } };
}

function replayUrl(config) {
  const derived = /\/actions$/.test(config.actions) && config.actions.replace(/actions$/, 'replay');
  return config.replay === 'none' ? null : config.replay || derived;
}

function worker(name) {
  return new Worker(new URL(name, import.meta.url), { type: 'module' });
}

function once(target, type) {
  return new Promise((resolve) => {
    const handler = ({ data }) => { if (data.type === type) { target.removeEventListener('message', handler); resolve(data); } };
    target.addEventListener('message', handler);
  });
}

async function chooseRenderer(render) {
  render.postMessage({ type: 'probe' });
  const result = await Promise.race([once(render, 'probe'), new Promise((resolve) => setTimeout(resolve, 10000, { gpu: false }))]);
  return result.gpu === true;
}

function sizeOf(canvas) {
  const scale = self.devicePixelRatio || 1;
  return [Math.max(1, Math.round(canvas.clientWidth * scale)), Math.max(1, Math.round(canvas.clientHeight * scale))];
}

function connect(canvas, config, listener) {
  const shared = canShare();
  const [inputOut, inputIn] = link(shared);
  const [recordsOut, recordsIn] = link(shared);
  const [actionsOut, actionsIn] = link(shared);
  const sendInput = openWriter(inputOut);
  const queue = [];
  const pump = () => {
    while (queue.length && sendInput.send(queue[0])) queue.shift();
    if (queue.length) setTimeout(pump, 1);
  };
  const input = createInput(canvas, (bytes) => { queue.push(bytes); pump(); });
  return { shared, input, ends: { inputIn, recordsIn, actionsOut, recordsOut, actionsIn }, listener, config };
}

function hostMessage(session, data) {
  const { input, listener } = session;
  if (data.type === 'ime') input.imeArea(data.x, data.y, data.width, data.height, data.edit);
  else if (data.type === 'selection') input.selection(data.text);
  else if (data.type === 'clipboard') input.clipboard(data.requests, data.text);
  else if (data.type === 'cursor') input.cursor(data.code === 0 ? 'default' : 'pointer');
  else if (data.type === 'a11y' && session.a11y) session.a11y.apply(data.bytes);
  listener('render', data);
}

function startProtocol(session) {
  const protocol = worker('protocol_worker.js');
  const { recordsOut, actionsIn } = session.ends;
  protocol.onmessage = ({ data }) => session.listener('protocol', data);
  protocol.postMessage({ type: 'start', config: session.config, records: recordsOut, actions: actionsIn },
    transferables(recordsOut, actionsIn));
  return protocol;
}

async function startOnMainThread(session, canvas) {
  const { startRender } = await import('./render_host.js');
  const { inputIn, recordsIn, actionsOut } = session.ends;
  return startRender({ canvas, config: session.config, records: recordsIn, input: inputIn, actions: actionsOut },
    (data) => hostMessage(session, data), (callback) => requestAnimationFrame(callback));
}

function watchSize(canvas, session, resize) {
  const observer = new ResizeObserver(() => {
    const [width, height] = sizeOf(canvas);
    resize(width, height);
    session.input.viewport(width, height);
    if (session.a11y) session.a11y.scale(self.devicePixelRatio || 1);
  });
  observer.observe(canvas);
  return observer;
}

export async function startJui(canvas, options = {}) {
  const { onMessage, ...rest } = options;
  const config = { ...defaults, ...rest };
  for (const key of ['core', 'protocol', 'stream', 'actions', 'replay', 'packages', 'layout', 'fonts', 'shader']) if (config[key]) config[key] = new URL(config[key], document.baseURI).href;
  const listener = onMessage || (() => {});
  const session = connect(canvas, config, listener);
  const protocol = startProtocol(session);
  const render = worker('render_host.js');
  const inWorker = config.renderIn === 'worker' || (config.renderIn === 'auto' && await chooseRenderer(render));
  const { inputIn, recordsIn, actionsOut } = session.ends;
  let resize = () => {};
  let mainState = null;
  const waiting = new Map();
  let debugId = 0;
  const [width, height] = sizeOf(canvas);
  canvas.width = width;
  canvas.height = height;
  if (inWorker) {
    const offscreen = canvas.transferControlToOffscreen();
    render.onmessage = ({ data }) => (data.type === 'debug' || data.type === 'replay' ? waiting.get(data.id)(data) : hostMessage(session, data));
    render.postMessage({ type: 'start', canvas: offscreen, config, records: recordsIn, input: inputIn, actions: actionsOut },
      [offscreen, ...transferables(recordsIn, inputIn, actionsOut)]);
    resize = (w, h) => render.postMessage({ type: 'resize', width: w, height: h });
  } else {
    render.terminate();
    startOnMainThread(session, canvas).then((state) => { mainState = state; }).catch((error) => listener('render', { type: 'error', error: String(error.stack || error) }));
    resize = (w, h) => { canvas.width = w; canvas.height = h; };
  }
  session.input.hello();
  session.input.viewport(width, height);
  session.a11y = createA11y(canvas, session.input.a11yAction, session.input.textarea, session.input.setValue);
  session.a11y.scale(self.devicePixelRatio || 1);
  const preferences = watchPreferences((prefs) => session.input.preferences(prefs));
  const observer = watchSize(canvas, session, resize);
  const debug = async (message) => {
    if (inWorker) {
      return new Promise((resolve) => { const id = ++debugId; waiting.set(id, resolve); render.postMessage({ type: 'debug', id, ...message }); });
    }
    return (await import('./debug.js')).run(mainState, message);
  };
  const inject = (write) => session.input.inject(write);
  const uploadReplay = async (keepalive = false) => {
    if (inWorker) {
      return new Promise((resolve) => { const id = ++debugId; waiting.set(id, resolve); render.postMessage({ type: 'replay', id, url: replayUrl(config), keepalive }); });
    }
    return (await import('./render_host.js')).uploadReplay(mainState, replayUrl(config), keepalive);
  };
  const leave = () => { uploadReplay(true); };
  addEventListener('pagehide', leave);
  return { debug, inject, uploadReplay, shared: session.shared, inWorker, protocol, render: inWorker ? render : null, startedAt: now(),
    stop: () => { removeEventListener('pagehide', leave); observer.disconnect(); preferences.destroy(); session.a11y.destroy(); session.input.destroy(); protocol.terminate(); if (inWorker) render.terminate(); } };
}

export { RecordBatch, role };
