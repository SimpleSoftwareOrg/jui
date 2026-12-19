import { keyCode } from './keys.js';
import { keyPhase, modifier, pointerPhase, RecordBatch, role, textPhase } from './records.js';

const batchCapacity = 65536;
const wheelLineScale = 16;
const longestText = 16000;
const pointerUnit = 64;
const scaleUnit = 1024;
const encoder = new TextEncoder();
const decoder = new TextDecoder();
const bytesBefore = (text, units) => encoder.encode(text.slice(0, units)).length;
const committed = (batch, time, text) => {
  const end = encoder.encode(text).length;
  return batch.text(time, textPhase.commit, end, end, text);
};

function modifiersOf(event) {
  return (event.shiftKey ? modifier.shift : 0) | (event.ctrlKey ? modifier.control : 0)
    | (event.altKey ? modifier.alt : 0) | (event.metaKey ? modifier.meta : 0);
}

const microseconds = (event) => Math.round(event.timeStamp * 1000);
const now = () => Math.round(performance.now() * 1000);
const dpr = () => self.devicePixelRatio || 1;
const units = (css) => Math.round(css * dpr() * pointerUnit);

export function createInput(canvas, send) {
  const batch = new RecordBatch(batchCapacity);
  const state = { scheduled: false, buttons: 0, selection: '', composing: false, mirror: '', start: 0, end: 0, base: 0, tail: 0 };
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
    viewport: (width, height) => add(() => batch.viewport(now(), width, height, Math.round(dpr() * scaleUnit))),
    preferences: (prefs) => add(() => batch.preferences(now(), prefs.scheme, prefs.contrast, prefs.motion, prefs.textScale)),
    a11yAction: (node, kindOfAction, argument) => add(() => batch.a11yAction(now(), node, kindOfAction, argument)),
    setValue: (node, value) => add(() => batch.setValue(now(), node, value)),
    selection: (text) => { state.selection = text; },
    imeArea: (x, y, width, height, edit) => {
      placeTextarea(textarea, canvas, dpr(), x, y, width, height);
      editable(textarea, edit);
      if (edit.text !== undefined && !state.composing) mirror(textarea, state, edit);
    },
    cursor: (name) => { canvas.style.cursor = name; },
    destroy: () => textarea.remove(),
  };
}

export function editable(textarea, typing) {
  if (textarea.readOnly !== !typing) {
    textarea.readOnly = !typing;
    if (document.activeElement === textarea) {
      textarea.blur();
      textarea.focus();
    }
  }
}

function createTextarea(canvas) {
  const textarea = document.createElement('textarea');
  for (const name of ['autocomplete', 'autocorrect', 'autocapitalize']) textarea.setAttribute(name, 'off');
  textarea.spellcheck = false;
  textarea.readOnly = true;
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

function mirror(textarea, state, edit) {
  const bytes = encoder.encode(edit.text);
  const unit = (offset) => decoder.decode(bytes.subarray(0, offset)).length;
  state.mirror = textarea.value = edit.text;
  state.start = unit(Math.min(edit.start, edit.end));
  state.end = unit(Math.max(edit.start, edit.end));
  textarea.setSelectionRange(state.start, state.end);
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
    if (textarea.readOnly && !chord(event) && [...event.key].length === 1) add(() => committed(batch, microseconds(event), event.key));
  });
  textarea.addEventListener('keyup', (event) => {
    if (event.isComposing || state.composing) return;
    send(keyPhase.up, event);
  });
}

function listenText(textarea, input) {
  const { batch, add, state } = input;
  const commit = (event, text) => {
    const kept = text.slice(0, longestText);
    if (kept) add(() => committed(batch, microseconds(event), kept));
  };
  textarea.addEventListener('compositionstart', () => {
    state.composing = true;
    state.base = textarea.selectionStart;
    state.tail = textarea.value.length - textarea.selectionEnd;
  });
  textarea.addEventListener('compositionend', (event) => {
    state.composing = false;
    add(() => batch.text(microseconds(event), textPhase.preedit, 0, 0, ''));
    commit(event, event.data);
    textarea.value = state.mirror;
  });
  textarea.addEventListener('input', (event) => {
    const { value, selectionStart, selectionEnd } = textarea;
    if (state.composing || event.isComposing) {
      const composed = value.slice(state.base, value.length - state.tail);
      const at = (index) => bytesBefore(composed, index - state.base);
      add(() => batch.text(microseconds(event), textPhase.preedit, at(selectionStart), at(selectionEnd), composed));
      return;
    }
    const before = state.mirror;
    let [head, tail] = [state.start, before.length - state.end];
    if (!value.startsWith(before.slice(0, head)) || !value.endsWith(before.slice(state.end)) || value.length < head + tail) {
      [head, tail] = [0, 0];
      add(() => batch.text(microseconds(event), textPhase.selection, 0, encoder.encode(before).length, ''));
    }
    commit(event, value.slice(head, value.length - tail));
    textarea.value = before;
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
