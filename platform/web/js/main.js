import * as layout from './records_layout.js';

// Records and the channels (docs/web-driver.md).
export const { layoutVersion, layoutHash, kind } = layout;
export const role = layout.enum_role;
export const pointerPhase = layout.enum_pointer;
export const keyPhase = layout.enum_key;
export const textPhase = layout.enum_text;
export const scheme = layout.enum_scheme;
export const contrast = layout.enum_contrast;
export const motion = layout.enum_motion;
export const scroll = layout.enum_scroll;
export const device = layout.enum_device;
export const modifier = layout.enum_modifier;
export const button = layout.enum_button;
export const a11yKind = layout.enum_a11y;

const { headerBytes, alignment, sizes, fields } = layout;
const encoder = new TextEncoder();
const setters = { u32: 'setUint32', i32: 'setInt32', u64: 'setBigUint64' };

const alignedUp = (length) => Math.ceil(length / alignment) * alignment;

export class RecordBatch {
  constructor(capacity) {
    this.bytes = new Uint8Array(capacity);
    this.view = new DataView(this.bytes.buffer);
    this.length = 0;
    this.sequence = 0;
  }

  begin(recordKind, size) {
    if (this.length + size > this.bytes.length) return -1;
    const start = this.length;
    this.bytes.fill(0, start, start + size);
    this.view.setUint32(start, size, true);
    this.view.setUint32(start + 4, recordKind, true);
    this.view.setUint32(start + 8, ++this.sequence, true);
    this.length += size;
    return start;
  }

  record(name, values, tail = 0) {
    const start = this.begin(kind[name], alignedUp(sizes[name] + tail));
    if (start < 0) return -1;
    values.forEach((value, index) => {
      const [offset, type] = fields[name][index];
      this.view[setters[type]](start + offset, type === 'u64' ? BigInt(value) : value, true);
    });
    return start;
  }

  take() {
    const batch = this.bytes.slice(0, this.length);
    this.length = 0;
    return batch;
  }

  hello(selfRole) {
    return this.record('hello', [layoutHash, layoutVersion, selfRole]) >= 0;
  }

  spanned(name, values, string) {
    const body = encoder.encode(string);
    const start = this.record(name, values, body.length);
    if (start < 0) return false;
    const [offset] = fields[name].at(-1);
    this.view.setUint32(start + offset, body.length ? sizes[name] : 0, true);
    this.view.setUint32(start + offset + 4, body.length, true);
    this.bytes.set(body, start + sizes[name]);
    return true;
  }

  text(time, phase, cursorStart, cursorEnd, string) {
    return this.spanned('text', [time, phase, cursorStart, cursorEnd], string);
  }

  route(time, string) {
    return this.spanned('route', [time], string);
  }

  setValue(time, node, value) {
    const length = encoder.encode(value).length;
    return this.a11yAction(time, node, layout.enum_a11y.set_value, length) && this.text(time, textPhase.commit, length, length, value);
  }
}

// Plain records take their fields in layout order (records_layout.js); a field left out is zero: pointer(time, phase, id, x, y, deltaX,
// deltaY, buttons, modifiers), key(time, phase, code, modifiers, flags), viewport(time, width, height, scale, device),
// preferences(time, scheme, contrast, motion, textScale, scroll), a11yAction(time, node, action, argument), frame(time, wall, frame).
for (const [method, name = method] of [['pointer'], ['key'], ['viewport'], ['preferences'], ['frame'], ['a11yAction', 'a11y_action']]) {
  RecordBatch.prototype[method] = function (...values) { return this.record(name, values) >= 0; };
}

export function recordLength(bytes, offset) {
  return new DataView(bytes.buffer, bytes.byteOffset + offset, 4).getUint32(0, true);
}

export function wholePrefix(bytes, length) {
  let end = 0;
  const view = new DataView(bytes.buffer, bytes.byteOffset, length);
  while (end + headerBytes <= length) {
    const size = view.getUint32(end, true);
    if (size < headerBytes || size % alignment !== 0) return length;
    if (end + size > length) break;
    end += size;
  }
  return end;
}

// Channels (docs/web-driver.md): a SharedArrayBuffer ring when the page is cross-origin isolated, else a transfer port; same interface.
const headSlot = 0;
const tailSlot = 16;
const controlBytes = 256;
const smallestTransfer = 4096;

export function now() {
  return performance.timeOrigin + performance.now();
}

export function canShare() {
  return typeof SharedArrayBuffer === 'function' && self.crossOriginIsolated === true;
}

export function isRing(end) {
  return typeof SharedArrayBuffer === 'function' && end instanceof SharedArrayBuffer;
}

export function link(shared, capacity = 65536) {
  if (shared) {
    const ring = new SharedArrayBuffer(controlBytes + capacity);
    return [ring, ring];
  }
  const channel = new MessageChannel();
  return [channel.port1, channel.port2];
}

export function transferables(...ends) {
  return ends.filter((end) => !isRing(end));
}

class Ring {
  constructor(buffer) {
    this.control = new Int32Array(buffer, 0, controlBytes / 4);
    this.data = new Uint8Array(buffer, controlBytes);
    this.mask = this.data.length - 1;
  }
}

class RingWriter extends Ring {
  send(bytes) {
    const head = Atomics.load(this.control, headSlot);
    const used = (head - Atomics.load(this.control, tailSlot)) >>> 0;
    if (bytes.length > this.data.length - used) return false;
    const start = head & this.mask;
    const first = Math.min(bytes.length, this.data.length - start);
    this.data.set(bytes.subarray(0, first), start);
    this.data.set(bytes.subarray(first), 0);
    Atomics.store(this.control, headSlot, (head + bytes.length) | 0);
    Atomics.notify(this.control, headSlot);
    return true;
  }
}

class RingReader extends Ring {
  drain(target) {
    const head = Atomics.load(this.control, headSlot);
    const tail = Atomics.load(this.control, tailSlot);
    const length = Math.min((head - tail) >>> 0, target.length);
    const start = tail & this.mask;
    const first = Math.min(length, this.data.length - start);
    target.set(this.data.subarray(start, start + first), 0);
    target.set(this.data.subarray(0, length - first), first);
    Atomics.store(this.control, tailSlot, (tail + length) | 0);
    return length;
  }

  arm(callback) {
    if (this.armed) return;
    this.armed = true;
    const wait = Atomics.waitAsync(this.control, headSlot, Atomics.load(this.control, tailSlot));
    Promise.resolve(wait.async ? wait.value : null).then(() => { this.armed = false; callback(); });
  }
}

class PortWriter {
  constructor(port) {
    this.port = port;
    this.pool = [];
    port.onmessage = ({ data }) => this.pool.push(data.buffer);
  }

  send(bytes) {
    const index = this.pool.findIndex((buffer) => buffer.byteLength >= bytes.length);
    const buffer = index < 0 ? new ArrayBuffer(Math.max(smallestTransfer, bytes.length)) : this.pool.splice(index, 1)[0];
    new Uint8Array(buffer).set(bytes);
    this.port.postMessage({ buffer, length: bytes.length }, [buffer]);
    return true;
  }
}

class PortReader {
  constructor(port) {
    this.port = port;
    this.queue = [];
    port.onmessage = ({ data }) => { this.queue.push(data); this.wake(); };
  }

  drain(target) {
    let length = 0;
    while (this.queue.length && length + this.queue[0].length <= target.length) {
      const message = this.queue.shift();
      target.set(new Uint8Array(message.buffer, 0, message.length), length);
      length += message.length;
      this.port.postMessage({ buffer: message.buffer }, [message.buffer]);
    }
    return length;
  }

  arm(callback) {
    this.callback = callback;
    if (this.queue.length) this.wake();
  }

  wake() {
    const callback = this.callback;
    this.callback = null;
    if (callback) queueMicrotask(callback);
  }
}

export const openWriter = (end) => (isRing(end) ? new RingWriter(end) : new PortWriter(end));
export const openReader = (end) => (isRing(end) ? new RingReader(end) : new PortReader(end));

// Input and the hidden textarea, the accessibility mirror.
// Logical keys: a Unicode scalar, or 0x110000 plus the index of a named key (the table of platform/native/keys/keys.h).
const namedBase = 0x110000;
const named = 'Enter Backspace Delete Tab Escape ArrowLeft ArrowRight ArrowUp ArrowDown Home End PageUp PageDown Insert CapsLock Shift Control Alt Meta ContextMenu F1 F2 F3 F4 F5 F6 F7 F8 F9 F10 F11 F12'.split(' ');

export function keyCode(key) {
  const position = named.indexOf(key);
  if (position >= 0) return namedBase + position;
  const points = [...key];
  return points.length === 1 ? points[0].codePointAt(0) : 0;
}

const batchCapacity = 65536;
const wheelLineScale = 16;
const longestText = 16000;
const pointerUnit = 64;
const scaleUnit = 1024;
const still = { preventScroll: true };
const numberEdit = 8;
const ownKeysEdit = 16;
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
const clock = () => Math.round(performance.now() * 1000);
const dpr = () => self.devicePixelRatio || 1;
const units = (css) => Math.round(css * dpr() * pointerUnit);

function createInput(canvas, send) {
  const batch = new RecordBatch(batchCapacity);
  const state = { scheduled: false, buttons: 0, selection: '', composing: false, mirror: '', mirrored: false, start: 0, end: 0, base: 0, tail: 0, before: '', word: '', update: null, writing: false, caret: [0, 0] };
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
  [canvas, textarea].forEach((target) => listenPointer(canvas, input, target));
  for (const target of [textarea, canvas]) {
    listenKeys(target, input);
    listenClipboard(target, input);
  }
  listenText(textarea, input);
  canvas.addEventListener('mousedown', (event) => {
    event.preventDefault();
    if (document.activeElement !== textarea && !textarea.caught) canvas.focus(still);
  });
  textarea.addEventListener('mousedown', () => textarea.editing && textarea.focus(still));
  canvas.addEventListener('focus', () => textarea.editing && textarea.focus(still));
  return {
    textarea,
    inject: (write) => add(() => write(batch)),
    hello: () => add(() => batch.hello(role.platform)),
    viewport: (width, height) => add(() => batch.viewport(clock(), width, height, Math.round(dpr() * scaleUnit), deviceClass())),
    preferences: (prefs) => add(() => batch.preferences(clock(), prefs.scheme, prefs.contrast, prefs.motion, prefs.textScale, prefs.scroll)),
    a11yAction: (node, kindOfAction, argument) => add(() => batch.a11yAction(clock(), node, kindOfAction, argument)),
    setValue: (node, value) => add(() => batch.setValue(clock(), node, value)),
    selection: (text) => { state.selection = text; },
    clipboard: (requests, text) => {
      if (requests & copyRequest) navigator.clipboard?.writeText(text).catch(() => {});
      if (requests & pasteRequest) navigator.clipboard?.readText().then((pasted) => pasted && add(() => committed(batch, clock(), pasted))).catch(() => {});
    },
    imeArea: (x, y, width, height, edit) => {
      follow(canvas, textarea, edit);
      textarea.place = () => placeTextarea(textarea, canvas, dpr(), x, y, width, height);
      textarea.place();
      if (edit.text !== undefined && (!state.composing || untouched(textarea, state))) mirror(textarea, state, edit);
    },
    route: (text) => add(() => batch.route(clock(), text)),
    destroy: () => textarea.remove(),
  };
}

function follow(canvas, textarea, edit) {
  const [from, to] = edit ? [canvas, textarea] : [textarea, canvas];
  textarea.editing = !!edit;
  textarea.readOnly = !edit;
  const mode = !edit ? 'text' : edit.flags & ownKeysEdit ? 'none' : edit.flags & numberEdit ? 'decimal' : 'text';
  const reopens = edit && textarea.inputMode !== mode && document.activeElement === textarea;
  textarea.inputMode = mode;
  if (reopens) textarea.blur();
  if (reopens || document.activeElement === from) to.focus(still);
}

function createTextarea(canvas) {
  const textarea = document.createElement('textarea');
  for (const name of ['autocomplete', 'autocorrect', 'autocapitalize']) textarea.setAttribute(name, 'off');
  textarea.spellcheck = false;
  textarea.readOnly = true;
  textarea.tabIndex = -1;
  Object.assign(textarea.style, { position: 'fixed', left: '0', top: '0', width: '1px', height: '1px', padding: '0',
    color: 'transparent', background: 'transparent', caretColor: 'transparent', touchAction: 'none', outline: 'none', fontSize: '16px', border: '0', margin: '0', resize: 'none', overflow: 'hidden', zIndex: '-1' });
  textarea.className = 'jui-input';
  document.head.append(Object.assign(document.createElement('style'), { textContent: '.jui-input::selection{background:transparent;color:transparent}' }));
  canvas.after(textarea);
  return textarea;
}

function placeTextarea(textarea, canvas, scale, x, y, width, height) {
  const box = canvas.getBoundingClientRect();
  const high = Math.max(1, height / scale);
  const lowest = Math.max(0, box.height - high);
  const field = matchMedia('(pointer:coarse)').matches && textarea.editing && y / scale <= lowest && textarea.field;
  Object.assign(textarea.style, { left: `${box.left + (field ? field[0] : x) / scale}px`, top: `${box.top + Math.min(y / scale, lowest)}px`,
    width: `${Math.max(1, (field ? field[2] : width) / scale)}px`, height: `${high}px`, pointerEvents: field ? 'auto' : 'none',
    zIndex: field ? '1' : '-1' });
}

// An Android keyboard marks the word at the caret as its composition before anything is typed, and gives it up when the caret moves (#1199).
// Until a letter changes there is nothing to commit, and the text and the selection go on both ways as without a composition.
const untouched = (textarea, state) => state.composing && state.base === null && (state.writing || textarea.value === state.before);

function mirror(textarea, state, edit) {
  const bytes = encoder.encode(edit.text);
  const unit = (offset) => decoder.decode(bytes.subarray(0, offset)).length;
  state.mirror = state.before = edit.text;
  state.mirrored = true;
  state.start = unit(Math.min(edit.start, edit.end));
  state.end = unit(Math.max(edit.start, edit.end));
  state.caret = [state.start, state.end];
  state.writing = true;
  if (textarea.value !== edit.text) textarea.value = edit.text;
  if (textarea.selectionStart !== state.start || textarea.selectionEnd !== state.end) textarea.setSelectionRange(state.start, state.end);
  state.writing = false;
}

function listenPointer(canvas, input, target) {
  const { batch, add, state } = input;
  const send = (phase, event, deltaX, deltaY) => {
    const box = canvas.getBoundingClientRect();
    add(() => batch.pointer(microseconds(event), phase, event.pointerId & 0xf, units(event.clientX - box.left), units(event.clientY - box.top), deltaX, deltaY,
      state.buttons | (event.pointerType === 'touch' ? button.touch : 0), modifiersOf(event)));
  };
  target.addEventListener('pointerdown', (event) => {
    target.setPointerCapture(event.pointerId);
    state.buttons = event.buttons;
    input.textarea.caught = input.textarea.gliding;
    send(pointerPhase.down, event, 0, 0);
  });
  target.addEventListener('pointerup', (event) => { state.buttons = event.buttons; send(pointerPhase.up, event, 0, 0); });
  target.addEventListener('pointermove', (event) => send(pointerPhase.move, event, units(event.movementX), units(event.movementY)));
  const cancel = (event) => send(pointerPhase.cancel, event, 0, 0);
  target.addEventListener('pointercancel', cancel);
  target.addEventListener('pointerleave', (event) => event.pointerType === 'touch' || cancel(event));
  target.addEventListener('wheel', (event) => {
    event.preventDefault();
    const unit = event.deltaMode === 1 ? wheelLineScale : 1;
    send(pointerPhase.scroll, event, units(event.deltaX * unit), units(event.deltaY * unit));
  }, { passive: false });
  target.addEventListener(target === canvas ? 'contextmenu' : 'mousedown', (event) => event.preventDefault());
}

const clipboardLetters = new Set(['c', 'v', 'x']);
const copyRequest = 1;
const pasteRequest = 2;

function listenKeys(target, input) {
  const { batch, add, state } = input;
  const send = (phase, event) => add(() => batch.key(microseconds(event), phase, keyCode(event.key), modifiersOf(event), event.repeat ? 1 : 0));
  const chord = (event) => event.ctrlKey || event.metaKey;
  const typed = (event) => !chord(event) && [...event.key].length === 1;
  const clip = (event) => chord(event) && clipboardLetters.has(event.key.toLowerCase());
  target.addEventListener('keydown', (event) => {
    if (event.isComposing || state.composing || clip(event)) return;
    if (!typed(event) || target !== input.textarea) event.preventDefault();
    send(keyPhase.down, event);
    if (typed(event) && target !== input.textarea) add(() => committed(batch, microseconds(event), event.key));
  });
  target.addEventListener('keyup', (event) => {
    if (event.isComposing || state.composing || clip(event)) return;
    send(keyPhase.up, event);
  });
}

function regionOf(text, word, start, end) {
  for (let at = Math.max(0, end - word.length); word && at <= start; at++) if (text.startsWith(word, at)) return [at, at + word.length];
  return [start, end];
}

const keeps = (before, value, from, to) => value.length >= from + before.length - to && value.startsWith(before.slice(0, from)) && value.endsWith(before.slice(to));

function changedRegion(before, value, start, end) {
  let [head, tail] = [0, 0];
  while (head < start && before[head] === value[head]) head++;
  while (tail < before.length - end && tail < value.length - head && before.at(-1 - tail) === value.at(-1 - tail)) tail++;
  return [head, before.length - tail];
}

function listenText(textarea, input) {
  const { batch, add, state } = input;
  const commit = (event, text) => {
    const kept = text.slice(0, longestText);
    if (kept) add(() => committed(batch, microseconds(event), kept));
  };
  const follow = () => {
    const { selectionStart, selectionEnd, selectionDirection } = textarea;
    if (state.writing || document.activeElement !== textarea || (selectionStart === state.start && selectionEnd === state.end)) return;
    state.caret = [state.start, state.end] = [selectionStart, selectionEnd];
    const [anchor, caret] = [selectionStart, selectionEnd].map((units) => bytesBefore(state.mirror, units));
    add(() => batch.text(clock(), textPhase.selection, ...(selectionDirection === 'backward' ? [caret, anchor] : [anchor, caret]), ''));
  };
  document.addEventListener('selectionchange', () => {
    if (!state.composing || untouched(textarea, state)) follow();
  });
  const restore = () => {
    textarea.value = state.mirror;
    textarea.setSelectionRange(state.start, state.end);
  };
  const settle = (event, value) => {
    const { before, word, caret: [start, end] } = state;
    let [from, to] = regionOf(before, word, start, end);
    if (!keeps(before, value, from, to)) [from, to] = changedRegion(before, value, start, end);
    [state.base, state.tail] = [from, before.length - to];
    if (to > from) add(() => batch.text(microseconds(event), textPhase.compose_region, bytesBefore(before, from), bytesBefore(before, to), ''));
  };
  textarea.addEventListener('compositionstart', (event) => {
    state.composing = true;
    Object.assign(state, { before: textarea.value, word: event.data || '', update: null, caret: [textarea.selectionStart, textarea.selectionEnd], base: null });
  });
  textarea.addEventListener('compositionupdate', (event) => {
    if (state.base === null) [state.word, state.update] = [state.update ?? state.word, event.data];
  });
  textarea.addEventListener('compositionend', (event) => {
    const idle = untouched(textarea, state);
    state.composing = false;
    if (idle) return;
    if (state.base === null) settle(event, textarea.value);
    add(() => batch.text(microseconds(event), textPhase.preedit, 0, 0, ''));
    commit(event, textarea.value.slice(state.base, textarea.value.length - state.tail));
    restore();
  });
  textarea.addEventListener('input', (event) => {
    const { value, selectionStart, selectionEnd } = textarea;
    if (state.composing || event.isComposing) {
      if (state.base === null) settle(event, value);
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
    restore();
  });
}

function listenClipboard(target, input) {
  const { batch, add, state, textarea } = input;
  const answer = (event) => {
    const text = target === textarea && state.mirrored && !state.composing ? textarea.value.slice(textarea.selectionStart, textarea.selectionEnd) : state.selection;
    event.clipboardData.setData('text/plain', text);
    event.preventDefault();
    return text;
  };
  target.addEventListener('copy', answer);
  target.addEventListener('cut', (event) => {
    const text = answer(event);
    if (target === textarea && text) [keyPhase.down, keyPhase.up].forEach((phase) => add(() => batch.key(microseconds(event), phase, keyCode('Delete'), 0, 0)));
  });
  target.addEventListener('paste', (event) => {
    event.preventDefault();
    const text = event.clipboardData.getData('text/plain').slice(0, longestText);
    if (text) add(() => committed(batch, microseconds(event), text));
  });
}

const flagNames = 'disabled checked mixed expanded hasExpanded selected hasSelected focused focusable readOnly required invalid busy hidden removed hasChecked livePolite liveAssertive current multiline active positioned protected drawnOrder shortened'.split(' ');
export const flag = Object.fromEntries(flagNames.map((name, index) => [name, 1 << index]));
const action = { focus: 1, activate: 2, longPress: 9 };
const textboxRole = 6;
const sliderRole = 23;
const stepKeys = { ArrowUp: 4, ArrowRight: 4, ArrowDown: 5, ArrowLeft: 5 };
const keyActions = { Escape: 6, PageDown: 7, PageUp: 8 };

export const actionForKey = (role, key) => (role === sliderRole && stepKeys[key]) || keyActions[key] || 0;

const nodeWords = 12;
const positionWords = 5;
export const roles = '  button group img checkbox textbox list listitem separator status alert dialog tablist tab tabpanel menu menuitem navigation heading link radio switch slider progressbar tooltip textbox grid row gridcell columnheader combobox listbox option tree treeitem radiogroup log'.split(' ');
const nameFromContent = new Set([1, 2, 10, 11, 14, 17, 19, 20]);
const liveText = new Set([1, 10, 11]);
const boxStyle = { position: 'absolute', margin: '0', padding: '0', border: '0', overflow: 'clip', color: 'transparent', pointerEvents: 'none', whiteSpace: 'pre' };
const attributes = 'disabled readOnly required invalid busy hidden current multiline'.split(' ').map((name) => [`aria-${name.toLowerCase()}`, flag[name]]);
const tristate = [['aria-checked', flag.checked, flag.hasChecked], ['aria-expanded', flag.expanded, flag.hasExpanded], ['aria-selected', flag.selected, flag.hasSelected]];

export function decodeUpdate(bytes) {
  const words = new Int32Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + (bytes.length & ~3)));
  const read = (start, length) => decoder.decode(bytes.subarray(start, start + length));
  const nodes = [];
  let at = 1;
  for (let index = 0; index < words[0] && at + nodeWords <= words.length; index++) {
    const [id, parent, order, role, flags, ...rect] = words.subarray(at, at + 9);
    const [nameLength, valueLength, describedLength] = words.subarray(at + 9, at + nodeWords);
    const position = [...words.subarray(at + nodeWords, at + nodeWords + (flags & flag.positioned ? positionWords : 0))];
    const text = (at + nodeWords + position.length) * 4;
    nodes.push({ id, parent, order, role, flags, rect, position, name: read(text, nameLength),
      value: read(text + nameLength, valueLength), description: read(text + nameLength + valueLength, describedLength) });
    at += nodeWords + position.length + Math.ceil((nameLength + valueLength + describedLength) / 4);
  }
  return nodes;
}

function toggle(element, name, value) {
  if (value === null) element.removeAttribute(name); else element.setAttribute(name, value);
}

const isText = (child) => child.nodeType === 3;

function writeOwnText(element, text) {
  const own = [...element.childNodes].find(isText);
  if (own) own.data = text; else if (text) element.prepend(text);
}

// The name of a role in nameFromContent is the element's own text. Beside child elements only a text or a live region keeps it there (a
// screen reader announces a changed text, not a changed label); a button's or a link's name becomes its label, so it is not read twice.
function applyName(element, { name, value, role }) {
  const parent = element.children.length > 0;
  const content = nameFromContent.has(role) && !(parent && !liveText.has(role));
  const shown = role === textboxRole ? value : content ? name : '';
  if (parent) writeOwnText(element, shown); else if (element.textContent !== shown && document.activeElement !== element) element.textContent = shown;
  toggle(element, 'aria-label', !content && name ? name : null);
}

function applyState(element, node) {
  const { flags, value, role, description } = node;
  toggle(element, 'aria-description', description || null);
  toggle(element, 'aria-roledescription', flags & flag.protected ? 'protected text' : null);
  attributes.forEach(([attribute, bit]) => toggle(element, attribute, flags & bit ? 'true' : null));
  tristate.forEach(([attribute, on, has]) => toggle(element, attribute, flags & has ? String(!!(flags & on)) : null));
  if (flags & flag.mixed) element.setAttribute('aria-checked', 'mixed');
  toggle(element, 'aria-live', flags & flag.liveAssertive ? 'assertive' : flags & flag.livePolite ? 'polite' : null);
  toggle(element, 'tabindex', flags & flag.focusable ? '-1' : null);
  toggle(element, 'contenteditable', role === textboxRole && !(flags & flag.shortened) ? 'plaintext-only' : null);
  applyName(element, node);
  toggle(element, 'aria-valuetext', value && role !== textboxRole ? value : null);
}

function applyPosition(element, { flags, role, position: [row, rows, column, columns, level] }) {
  const set = (target, values) => Object.entries(values).forEach(([name, word]) => toggle(target, `aria-${name}`, word || null));
  const owner = element.parentElement.closest('[tabindex]');
  const grid = role > 27 && role < 31 && element.parentElement.closest('[role=grid]');
  set(element, grid ? { rowindex: row, colindex: column, level } : { posinset: row, setsize: rows, level });
  if (grid) set(grid, { rowcount: rows, colcount: columns });
  if (owner && (flags & flag.active || owner.getAttribute('aria-activedescendant') === element.id)) set(owner, { activedescendant: flags & flag.active && element.id });
}

function place(element, [x, y, width, height], scale, [left, top] = [0, 0]) {
  Object.assign(element.style, { left: `${(x - left) / scale}px`, top: `${(y - top) / scale}px`, width: `${Math.max(1, width / scale)}px`, height: `${Math.max(1, height / scale)}px` });
}

function createElement(role) {
  const element = document.createElement(role === 1 ? 'span' : 'div');
  if (roles[role]) element.setAttribute('role', roles[role]);
  Object.assign(element.style, boxStyle);
  return element;
}

export function createA11y(canvas, send, textarea, setValue) {
  const host = document.createElement('div');
  host.setAttribute('data-jui-a11y', '');
  Object.assign(host.style, { position: 'fixed', margin: '0', padding: '0', border: '0', overflow: 'clip', pointerEvents: 'none' });
  canvas.after(host);
  const entries = new Map();
  const state = { scale: 1 };
  const covered = ({ node, element }, [x, y, width, height] = node.rect) => [...entries.values()].some(({ node: { flags, rect: [left, top, across, down] }, element: other }) =>
    !(flags & flag.hidden) && left < x + width && x < left + across && top < y + height && y < top + down && !other.contains(element) && !element.contains(other));
  const alignHost = () => {
    const box = canvas.getBoundingClientRect();
    Object.assign(host.style, { left: `${box.left}px`, top: `${box.top}px`, width: `${box.width}px`, height: `${box.height}px` });
  };
  const answer = (event, id, kindOfAction) => {
    event.preventDefault();
    event.stopPropagation();
    send(id, kindOfAction, 0);
  };
  const connect = (element, id) => {
    element.id = `jui-node-${id}`;
    element.addEventListener('click', (event) => answer(event, id, action.activate));
    element.addEventListener('focus', () => {
      if (element.isContentEditable) getSelection().selectAllChildren(element);
      else if (entries.get(id).node.role === textboxRole) canvas.focus(still);
      send(id, action.focus, 0);
    });
    element.addEventListener('contextmenu', (event) => answer(event, id, action.longPress));
    element.addEventListener('keydown', (event) => {
      const kindOfAction = actionForKey(entries.get(id)?.node.role, event.key);
      if (kindOfAction) answer(event, id, kindOfAction);
    });
    element.addEventListener('input', (event) => { event.stopPropagation(); setValue?.(id, element.textContent); });
  };
  const parentElement = (node) => (node.parent && entries.get(node.parent)?.element) || host;
  const placeEntry = ({ element, node }) => place(element, node.rect, state.scale, entries.get(Number(element.parentElement.dataset.id))?.node.rect);
  const reorder = (parent) => {
    const children = [...parent.children].sort((first, second) => entries.get(Number(first.dataset.id)).node.order - entries.get(Number(second.dataset.id)).node.order);
    children.forEach((child, index) => { if (parent.children[index] !== child) parent.insertBefore(child, parent.children[index] || null); });
  };
  const remove = (id) => {
    const element = entries.get(id)?.element;
    element?.querySelectorAll('[data-id]').forEach((child) => entries.delete(Number(child.dataset.id)));
    const owner = entries.get(Number(element?.parentElement.dataset.id));
    element?.remove();
    entries.delete(id);
    if (owner) applyName(owner.element, owner.node);
  };
  const build = ({ id, role }) => {
    const element = createElement(role);
    element.dataset.id = String(id);
    connect(element, id);
    return element;
  };
  const rebuild = (entry, node) => {
    const element = build(node);
    element.append(...entry.element.childNodes);
    entry.element.replaceWith(element);
    entry.element = element;
  };
  const upsert = (node) => {
    let entry = entries.get(node.id);
    if (!entry) {
      entry = { element: build(node), node };
      entries.set(node.id, entry);
    } else if (entry.node.role !== node.role) rebuild(entry, node);
    entry.node = node;
    const parent = parentElement(node);
    if (entry.element.parentElement !== parent) {
      parent.append(entry.element);
      const owner = entries.get(node.parent);
      if (owner) applyName(owner.element, owner.node);
    }
    applyState(entry.element, node);
    applyPosition(entry.element, node);
    [entry.element, ...entry.element.querySelectorAll(':scope>[data-id]')].forEach((element) => placeEntry(entries.get(Number(element.dataset.id))));
    return parent;
  };
  canvas.addEventListener('mousedown', ({ offsetX, offsetY }) => {
    const [column, row] = [offsetX * state.scale, offsetY * state.scale];
    for (const entry of entries.values()) {
      const { role, flags, rect: [x, y, width, height] } = entry.node;
      if (roles[role] === 'textbox' && !textarea.caught && !(flags & (flag.disabled | flag.readOnly)) && column - x < width && row - y < height && column >= x && row >= y
        && !covered(entry, [column, row, 1, 1])) {
        textarea.readOnly = false;
        textarea.focus(still);
      }
    }
  });
  return {
    scale: (value) => { state.scale = value; alignHost(); entries.forEach(placeEntry); },
    apply: (bytes) => {
      alignHost();
      const nodes = decodeUpdate(bytes);
      const touched = new Set();
      nodes.forEach((node) => { if (node.flags & flag.removed) remove(node.id); else touched.add(upsert(node)); });
      touched.forEach(reorder);
      const focused = nodes.find((node) => node.flags & flag.focused);
      if (focused) {
        [textarea, canvas].forEach((element) => element.setAttribute('aria-label', focused.name));
        state.focused = focused.id;
      }
      const field = entries.get(state.focused);
      textarea.field = field?.node.flags & flag.focused && roles[field.node.role] === 'textbox' && !covered(field) && field.node.rect;
      textarea.place?.();
    },
    destroy: () => host.remove(),
  };
}

const defaults = { core: 'jui.wasm', renderIn: 'auto' };
const queries = {
  dark: '(prefers-color-scheme: dark)',
  more: '(prefers-contrast: more)',
  forced: '(forced-colors: active)',
  reduce: '(prefers-reduced-motion: reduce)',
};

const touchApple = () => /iPhone|iPad/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);

const phoneSide = 600;

export const deviceClass = () => (matchMedia('(pointer:coarse)').matches && Math.min(screen.width, screen.height) < phoneSide ? device.phone : device.other);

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
  return config.replay || null;
}

function worker() {
  return new Worker(new URL('render_host.js', import.meta.url), { type: 'module' });
}

function chooseRenderer(render) {
  return new Promise((resolve) => {
    render.onmessage = ({ data }) => { if (data.type === 'probe') resolve(data.gpu === true); };
    setTimeout(resolve, 10000, false);
    render.postMessage({ type: 'probe' });
  });
}

function sizeOf(canvas) {
  return [canvas.clientWidth, canvas.clientHeight].map((side) => Math.max(1, Math.round(side * dpr())));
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
  return { canvas, shared, input, ends: { inputIn, recordsIn, actionsOut, recordsOut, actionsIn }, listener, config };
}

export function openLink(host, url) {
  try {
    host.open(url, '_blank', 'noopener,noreferrer');
  } catch (error) {
    console.warn(error);
  }
}

function hostMessage(session, data) {
  const { canvas, input, listener } = session;
  if (data.type === 'ime') input.imeArea(data.x, data.y, data.width, data.height, data.edit);
  else if (data.type === 'selection') input.selection(data.text);
  else if (data.type === 'clipboard') input.clipboard(data.requests, data.text);
  else if (data.type === 'cursor') {
    canvas.style.cursor = ['', 'pointer', 'text', 'col-resize'][data.code & 255];
    session.input.textarea.gliding = data.code > 255;
  }
  else if (data.type === 'a11y') session.a11y?.apply(data.bytes);
  else if (data.type === 'save') save(session, data);
  else if (data.type === 'open_url') openLink(window, data.url);
  else if (data.type === 'route' && data.how > 1) { session.popping = true; history.back(); }
  else if (data.type === 'route') history[data.how ? 'replaceState' : 'pushState'](data.route, '', `#${encodeURIComponent(data.route)}`);
  listener('render', data);
}

// Host calls (docs/web-driver.md): a save's chunks become one Blob, downloaded under its name; a route change is a history entry, and
// the way back (popstate) a route record.
const mimes = ['text/csv', 'text/plain', 'application/json', 'application/octet-stream'];

function save(session, { mime, name, bytes, end }) {
  if (name !== undefined) session.saving = { name, type: mimes[mime], parts: [] };
  const saving = session.saving;
  if (bytes) saving?.parts.push(bytes);
  if (!end || !saving) return;
  session.saving = null;
  const link = Object.assign(document.createElement('a'), { download: saving.name, href: URL.createObjectURL(new Blob(saving.parts, { type: saving.type })) });
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

function startProtocol(session) {
  const protocol = worker();
  const { recordsOut, actionsIn } = session.ends;
  protocol.onmessage = ({ data }) => session.listener('protocol', data);
  protocol.postMessage({ type: 'protocol', config: session.config, records: recordsOut, actions: actionsIn },
    transferables(recordsOut, actionsIn));
  return protocol;
}

async function startOnMainThread(session, canvas) {
  const { startRender, uploadReplay } = await import('./render_host.js');
  const { inputIn, recordsIn, actionsOut } = session.ends;
  const state = await startRender({ canvas, config: session.config, records: recordsIn, input: inputIn, actions: actionsOut },
    (data) => hostMessage(session, data), (callback) => requestAnimationFrame(callback));
  return Object.assign(state, { upload: uploadReplay });
}

// The canvas is measured in device pixels, so it follows its CSS box and the device pixel ratio. A change of the ratio alone (a window
// moved to another screen) resizes no box: a media query on the current ratio reports it, and is asked anew for the next one.
function watchSize(canvas, session, resize) {
  const apply = () => {
    const [width, height] = sizeOf(canvas);
    resize(width, height);
    session.input.viewport(width, height);
    session.a11y?.scale(dpr());
  };
  const observer = new ResizeObserver(apply);
  observer.observe(canvas);
  let ratio = null;
  const changed = () => { follow(); apply(); };
  const follow = () => {
    ratio = matchMedia(`(resolution: ${dpr()}dppx)`);
    ratio.addEventListener('change', changed, { once: true });
  };
  follow();
  return { disconnect: () => { observer.disconnect(); ratio.removeEventListener('change', changed); } };
}

export async function startJui(canvas, options = {}) {
  const { onMessage, ...rest } = options;
  const config = { ...defaults, ...rest, origin: performance.timeOrigin };
  if (config.replay === 'none') delete config.replay;
  for (const key of ['core', 'protocol', 'stream', 'actions', 'replay', 'packages', 'layout', 'fonts', 'shader']) if (config[key]) config[key] = new URL(config[key], document.baseURI).href;
  const listener = onMessage || (() => {});
  const session = connect(canvas, config, listener);
  const protocol = startProtocol(session);
  const render = worker();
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
  session.a11y.scale(dpr());
  const preferences = watchPreferences(session.input.preferences);
  const observer = watchSize(canvas, session, resize);
  const ask = (message) => new Promise((resolve) => { const id = ++debugId; waiting.set(id, resolve); render.postMessage({ id, ...message }); });
  const debug = async (message) => {
    if (inWorker) return ask({ type: 'debug', ...message });
    return (await import('./debug.js')).run(mainState, message);
  };
  const uploadReplay = async (keepalive = false, url = replayUrl(config)) => {
    if (inWorker) return ask({ type: 'replay', url, keepalive });
    return mainState?.upload(mainState, url, keepalive);
  };
  const leave = () => { uploadReplay(true); };
  addEventListener('pagehide', leave);
  const back = (event) => session.popping ? (session.popping = false) : session.input.route(event.state ?? decodeURIComponent(location.hash.slice(1)));
  addEventListener('popstate', back);
  return { debug, inject: session.input.inject, uploadReplay, shared: session.shared, inWorker, protocol, render: inWorker ? render : null, startedAt: now(),
    stop: () => { removeEventListener('pagehide', leave); removeEventListener('popstate', back); observer.disconnect(); preferences.destroy(); session.a11y.destroy(); session.input.destroy(); protocol.terminate(); if (inWorker) render.terminate(); } };
}
