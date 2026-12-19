import { keyCode } from './keys.js';
import { keyPhase, modifier, pointerPhase, RecordBatch, role, textPhase } from './records.js';

const batchCapacity = 65536;
const wheelLineScale = 16;
const longestText = 16000;
const pointerUnit = 64;
const scaleUnit = 1024;
const encoder = new TextEncoder();
const bytesBefore = (text, units) => encoder.encode(text.slice(0, units)).length;
const committed = (batch, time, text) => {
  const end = bytesBefore(text, text.length);
  return batch.text(time, textPhase.commit, end, end, text);
};

function modifiersOf(event) {
  return (event.shiftKey ? modifier.shift : 0) | (event.ctrlKey ? modifier.control : 0)
    | (event.altKey ? modifier.alt : 0) | (event.metaKey ? modifier.meta : 0);
}

const microseconds = (event) => Math.round(event.timeStamp * 1000);
const dpr = () => self.devicePixelRatio || 1;
const units = (css) => Math.round(css * dpr() * pointerUnit);

export function createInput(canvas, send) {
  const batch = new RecordBatch(batchCapacity);
  const state = { scheduled: false, buttons: 0, selection: '', composing: false };
  const flush = () => {
    state.scheduled = false;
    if (batch.length) send(batch.take());
  };
  const schedule = () => {
    if (state.scheduled) return;
    state.scheduled = true;
    queueMicrotask(flush);
  };
  const add = (write) => {
    if (!write()) { flush(); write(); }
    schedule();
  };
  const textarea = createTextarea(canvas);
  const input = { batch, textarea, state, add, flush };
  listenPointer(canvas, input);
  listenKeys(textarea, input);
  listenText(textarea, input);
  listenClipboard(textarea, input);
  const focus = () => textarea.focus({ preventScroll: true });
  canvas.addEventListener('mousedown', (event) => { event.preventDefault(); focus(); });
  canvas.addEventListener('focus', focus);
  return {
    textarea,
    inject: (write) => add(() => write(batch)),
    hello: () => add(() => batch.hello(role.platform)),
    viewport: (width, height) => add(() => batch.viewport(Math.round(performance.now() * 1000), width, height, Math.round(dpr() * scaleUnit))),
    preferences: (prefs) => add(() => batch.preferences(Math.round(performance.now() * 1000), prefs.scheme, prefs.contrast, prefs.motion, prefs.textScale)),
    a11yAction: (node, kindOfAction, argument) => add(() => batch.a11yAction(Math.round(performance.now() * 1000), node, kindOfAction, argument)),
    setValue: (node, value) => add(() => batch.setValue(Math.round(performance.now() * 1000), node, value)),
    selection: (text) => { state.selection = text; },
    imeArea: (x, y, width, height) => placeTextarea(textarea, canvas, dpr(), x, y, width, height),
    cursor: (name) => { canvas.style.cursor = name; },
    destroy: () => textarea.remove(),
  };
}

function createTextarea(canvas) {
  const textarea = document.createElement('textarea');
  textarea.setAttribute('autocomplete', 'off');
  textarea.setAttribute('autocorrect', 'off');
  textarea.setAttribute('autocapitalize', 'off');
  textarea.setAttribute('spellcheck', 'false');
  textarea.tabIndex = -1;
  Object.assign(textarea.style, { position: 'fixed', left: '0', top: '0', width: '1px', height: '1px', opacity: '0', padding: '0',
    border: '0', margin: '0', resize: 'none', overflow: 'hidden', zIndex: '-1' });
  canvas.after(textarea);
  return textarea;
}

function placeTextarea(textarea, canvas, scale, x, y, width, height) {
  const box = canvas.getBoundingClientRect();
  Object.assign(textarea.style, { left: `${box.left + x / scale}px`, top: `${box.top + y / scale}px`, width: `${Math.max(1, width / scale)}px`,
    height: `${Math.max(1, height / scale)}px` });
}

function listenPointer(canvas, input) {
  const { batch, add, state } = input;
  const send = (phase, event, deltaX, deltaY) => add(() => batch.pointer(microseconds(event), phase, event.pointerId & 0xf,
    units(event.offsetX), units(event.offsetY), deltaX, deltaY, state.buttons, modifiersOf(event)));
  const buttonsOf = (event) => event.buttons;
  canvas.addEventListener('pointerdown', (event) => {
    canvas.setPointerCapture(event.pointerId);
    state.buttons = buttonsOf(event);
    send(pointerPhase.down, event, 0, 0);
  });
  canvas.addEventListener('pointerup', (event) => { state.buttons = buttonsOf(event); send(pointerPhase.up, event, 0, 0); });
  canvas.addEventListener('pointermove', (event) => send(pointerPhase.move, event, units(event.movementX), units(event.movementY)));
  canvas.addEventListener('pointercancel', (event) => send(pointerPhase.cancel, event, 0, 0));
  canvas.addEventListener('wheel', (event) => {
    event.preventDefault();
    const unit = event.deltaMode === 1 ? wheelLineScale : 1;
    send(pointerPhase.scroll, event, units(event.deltaX * unit), units(event.deltaY * unit));
  }, { passive: false });
  canvas.addEventListener('contextmenu', (event) => event.preventDefault());
}

const clipboardLetters = new Set(['c', 'v', 'x']);

function listenKeys(textarea, input) {
  const { batch, add, state } = input;
  const send = (phase, event) => add(() => batch.key(microseconds(event), phase, keyCode(event.key), modifiersOf(event), event.repeat ? 1 : 0));
  const chord = (event) => event.ctrlKey || event.metaKey;
  const browserOwns = (event) => (chord(event) && clipboardLetters.has(event.key.toLowerCase())) || (!chord(event) && [...event.key].length === 1);
  textarea.addEventListener('keydown', (event) => {
    if (event.isComposing || state.composing) return;
    if (!browserOwns(event)) event.preventDefault();
    send(keyPhase.down, event);
  });
  textarea.addEventListener('keyup', (event) => {
    if (event.isComposing || state.composing) return;
    send(keyPhase.up, event);
  });
}

function listenText(textarea, input) {
  const { batch, add, state } = input;
  const time = (event) => microseconds(event);
  const commit = (event, text) => {
    const kept = text.slice(0, longestText);
    if (kept) add(() => committed(batch, time(event), kept));
  };
  textarea.addEventListener('compositionstart', () => { state.composing = true; });
  textarea.addEventListener('compositionend', (event) => {
    state.composing = false;
    add(() => batch.text(time(event), textPhase.preedit, 0, 0, ''));
    commit(event, event.data);
    textarea.value = '';
  });
  textarea.addEventListener('input', (event) => {
    if (state.composing || event.isComposing) {
      const { value, selectionStart, selectionEnd } = textarea;
      add(() => batch.text(time(event), textPhase.preedit, bytesBefore(value, selectionStart), bytesBefore(value, selectionEnd), value));
      return;
    }
    commit(event, textarea.value);
    textarea.value = '';
  });
}

function listenClipboard(textarea, input) {
  const { batch, add, state } = input;
  const answer = (event) => {
    event.clipboardData.setData('text/plain', state.selection);
    event.preventDefault();
  };
  textarea.addEventListener('copy', answer);
  textarea.addEventListener('cut', answer);
  textarea.addEventListener('paste', (event) => {
    event.preventDefault();
    const text = event.clipboardData.getData('text/plain').slice(0, longestText);
    if (text) add(() => committed(batch, microseconds(event), text));
  });
}
