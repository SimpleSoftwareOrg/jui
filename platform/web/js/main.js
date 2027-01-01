import * as layout from './records_layout.js';

// Records and the channels (docs/web-driver.md).
export const layoutVersion = layout.layoutVersion;
export const layoutHash = layout.layoutHash;
export const kind = layout.kind;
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

export const headerBytes = layout.headerBytes;
const alignment = layout.alignment;
const sizes = layout.sizes;
const fields = layout.fields;
const encoder = new TextEncoder();
const setters = { u32: 'setUint32', i32: 'setInt32', u64: 'setBigUint64' };

export class RecordBatch {
  constructor(capacity) {
    this.batchBytes = new Uint8Array(capacity);
    this.dataView = new DataView(this.batchBytes.buffer);
    this.length = 0;
    this.sequence = 0;
  }

  begin(recordKind, size) {
    const start = this.length;
    if (start + size > this.batchBytes.length) return -1;
    this.batchBytes.fill(0, start, this.length += size);
    [size, recordKind, ++this.sequence].forEach((word, index) => this.dataView.setUint32(start + 4 * index, word, true));
    return start;
  }

  record(name, values, tail = 0) {
    const start = this.begin(kind[name], Math.ceil((sizes[name] + tail) / alignment) * alignment);
    if (start < 0) return -1;
    values.forEach((value, index) => {
      const [offset, type] = fields[name][index];
      this.dataView[setters[type]](start + offset, type === 'u64' ? BigInt(value) : value, true);
    });
    return start;
  }

  take() {
    const batch = this.batchBytes.slice(0, this.length);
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
    this.dataView.setUint32(start + offset, body.length ? sizes[name] : 0, true);
    this.dataView.setUint32(start + offset + 4, body.length, true);
    this.batchBytes.set(body, start + sizes[name]);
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

function isRing(end) {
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
    this.ringControl = new Int32Array(buffer, 0, controlBytes / 4);
    this.ringData = new Uint8Array(buffer, controlBytes);
    this.ringMask = this.ringData.length - 1;
  }
}

class RingWriter extends Ring {
  send(bytes) {
    const head = Atomics.load(this.ringControl, headSlot);
    const used = (head - Atomics.load(this.ringControl, tailSlot)) >>> 0;
    if (bytes.length > this.ringData.length - used) return false;
    const start = head & this.ringMask;
    const first = Math.min(bytes.length, this.ringData.length - start);
    this.ringData.set(bytes.subarray(0, first), start);
    this.ringData.set(bytes.subarray(first), 0);
    Atomics.store(this.ringControl, headSlot, (head + bytes.length) | 0);
    Atomics.notify(this.ringControl, headSlot);
    return true;
  }
}

class RingReader extends Ring {
  drain(target) {
    const head = Atomics.load(this.ringControl, headSlot);
    const tail = Atomics.load(this.ringControl, tailSlot);
    const length = Math.min((head - tail) >>> 0, target.length);
    const start = tail & this.ringMask;
    const first = Math.min(length, this.ringData.length - start);
    target.set(this.ringData.subarray(start, start + first), 0);
    target.set(this.ringData.subarray(0, length - first), first);
    Atomics.store(this.ringControl, tailSlot, (tail + length) | 0);
    return length;
  }

  arm(callback) {
    if (this.armed) return;
    this.armed = true;
    const wait = Atomics.waitAsync(this.ringControl, headSlot, Atomics.load(this.ringControl, tailSlot));
    Promise.resolve(wait.async ? wait.value : null).then(() => { this.armed = false; callback(); });
  }
}

// A port is slower than the worker's own messages: the page's frame came before the touches that the page had heard by then. So they go the frame's
// way (the port's `ownWay`, the worker) as soon as the port has brought all its buffers back. Not before: a worker that only starts would draw its
// first picture before it takes its messages, without the size of the page.
class PortWriter {
  constructor(port) {
    this.portEnd = port;
    this.away = 0;
    this.pool = [];
    port.onmessage = ({ data }) => {
      this.pool.push(data.portBuffer);
      if (!--this.away) this.portEnd = port.ownWay ?? port;
    };
  }

  send(bytes) {
    this.away++;
    const index = this.pool.findIndex((buffer) => buffer.byteLength >= bytes.length);
    const buffer = index < 0 ? new ArrayBuffer(Math.max(smallestTransfer, bytes.length)) : this.pool.splice(index, 1)[0];
    new Uint8Array(buffer).set(bytes);
    this.portEnd.postMessage({ portBuffer: buffer, portLength: bytes.length }, [buffer]);
    return true;
  }
}

class PortReader {
  constructor(port) {
    this.portEnd = port;
    this.portQueue = [];
    port.onmessage = ({ data }) => { this.portQueue.push(data); this.wake(); };
  }

  drain(target) {
    let length = 0;
    while (this.portQueue.length && length + this.portQueue[0].portLength <= target.length) {
      const message = this.portQueue.shift();
      target.set(new Uint8Array(message.portBuffer, 0, message.portLength), length);
      length += message.portLength;
      this.portEnd.postMessage({ portBuffer: message.portBuffer }, [message.portBuffer]);
    }
    return length;
  }

  arm(callback) {
    this.armCallback = callback;
    if (this.portQueue.length) this.wake();
  }

  wake() {
    const callback = this.armCallback;
    this.armCallback = null;
    if (callback) queueMicrotask(callback);
  }
}

export const openWriter = (end) => (isRing(end) ? new RingWriter(end) : new PortWriter(end));
// One waiting line for a writer: what does not fit into a full channel stays, in its order, until the reader has made room.
// A line that is not empty has its timer already.
export function inLine(writer) {
  const queue = [];
  const pump = () => {
    while (queue.length && writer.send(queue[0])) queue.shift();
    if (queue.length) setTimeout(pump, 1);
  };
  return (bytes) => { if (queue.push(bytes) === 1) pump(); };
}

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
export const longestText = 16000;
const pointerUnit = 64;
// What the core's holds last (250 and 500 ms) and one more, since a timer drops the fraction of its delay.
const holdTimes = [251, 501];
// Before the core's long press, and after a tap; not at the edge, where the page's scrollbar may lie over the field.
const yieldTimes = [400];
const barReach = 24;
const lateMs = 20;
const graceMs = 300;
const graceTries = 3;
const answerMs = 5000;
const slop = 8;
const rests = (press, event) => Math.abs(event.clientX - press.clientX) <= slop && Math.abs(event.clientY - press.clientY) <= slop;
const scaleUnit = 1024;
const still = { preventScroll: true };
const maskedEdit = 1;
const numberEdit = 8;
const ownKeysEdit = 16;
const decoder = new TextDecoder();
export const bytesBefore = (text, units) => encoder.encode(text.slice(0, units)).length;
export const committed = (batch, time, text) => {
  batch.sent = batch.sequence + 1;
  const end = encoder.encode(text).length;
  return batch.text(time, textPhase.commit, end, end, text);
};

function modifiersOf(event) {
  const graph = event.key?.length === 1 && event.getModifierState('AltGraph'); // Windows: AltGr (@, €) is Ctrl+Alt (#1396)
  return (event.shiftKey ? modifier.shift : 0) | (event.ctrlKey && !graph ? modifier.control : 0)
    | (event.altKey && !graph ? modifier.alt : 0) | (event.metaKey ? modifier.meta : 0);
}

const microseconds = (event) => Math.round(event.timeStamp * 1000);
export const clock = () => Math.round(performance.now() * 1000);
const dpr = () => self.devicePixelRatio || 1;
const units = (css) => Math.round(css * dpr() * pointerUnit);

function createInput(canvas, send, { page, tabGoesRound }) {
  const fills = () => page ?? (self === top && canvas.clientWidth >= document.documentElement.clientWidth);
  const bits = () => deviceClass() | (fills() ? device.window : 0) | (tabGoesRound ? 0 : device.browser);
  const batch = new RecordBatch(batchCapacity);
  const state = {};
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
  let box;
  const resetBox = () => (box = null);
  const getBox = () => (box ??= canvas.getBoundingClientRect());
  const fingers = new Set();
  const input = { ownBatch: batch, inputState: state, addRecord: add, box: [getBox, resetBox],
    mark: (event, on) => { if (event.pointerType === 'touch') { fingers[on ? 'add' : 'delete'](event.pointerId); editor.sync?.(on ? 0 : 64); } } };
  const life = new AbortController();
  document.addEventListener('scroll', resetBox, { capture: true, passive: true, signal: life.signal });
  addEventListener('resize', resetBox, life);
  let come;
  const textInput = new Promise((resolve) => { come = resolve; });
  const listen = (target) => [listenPointer, listenKeys, listenClipboard].forEach((each) => each(target, input, canvas));
  const editor = input.editor = createEditor(canvas, (element) => {
    element.addEventListener('mousedown', () => editor.isEditing && element.focus(still));
    listen(element);
    return waitingText(textInput, element, batch, add, life);
  });
  editor.tabRound = tabGoesRound;
  textInput.then(() => editor.place?.());
  listen(canvas);
  canvas.addEventListener('mousedown', (event) => {
    event.preventDefault();
    if (document.activeElement !== editor.element && !editor.caught) canvas.focus(still);
  });
  canvas.addEventListener('focus', () => editor.isEditing && editor.element.focus(still));
  // Chrome glides after a flick even where nothing of its own scrolls, and a tap within that glide gives no mousedown: no focus, no keyboard. So the
  // moves of a finger that has left its place are ours. In a longer page tile.js decides. Not in Safari on iOS, which glides only where something
  // scrolls and may lose a tap by it: only WebKit for iOS, so every browser there, has this property.
  if (!('webkitTouchCallout' in canvas.style)) canvas.addEventListener('touchmove', (event) => state.lastPress || canvas.tile || event.preventDefault());
  return {
    editor,
    fills,
    textInput: come,
    listenHostKeys: (target) => listenKeys(target, input, canvas),
    inject: (write) => add(() => write(batch)),
    sendHello: () => add(() => batch.hello(role.platform)),
    sendViewport: (width, height) => add(() => batch.viewport(clock(), width, height, Math.round(dpr() * scaleUnit), bits())),
    sendPreferences: (prefs) => add(() => batch.preferences(clock(), ...Object.values(prefs))),
    sendA11y: (node, kindOfAction, argument) => add(() => batch.a11yAction(clock(), node, kindOfAction, argument)),
    sendSetValue: (node, value) => add(() => batch.setValue(clock(), node, value)),
    setSelection: (text) => (state.lastSelection = text),
    handleClipboard: (requests, text) => {
      // A scroll key that moved nothing here moves the page (#1756), by what browsers take for a line and a page. Each is a bit, by its number in
      // sdk_types.h: Home 7, End 8, Page Up 14, Page Down 15 (Space too), Up 16, Down 17.
      const box = requests > 99 && editor.around?.();
      if (box) box.scrollBy(0, (requests & 0x14080 ? -1 : 1) * (requests >> 16 ? 40 : requests >> 14 ? box.clientHeight * .875 : 1e9));
      if (requests & copyRequest) navigator.clipboard?.writeText(text).catch(() => {});
      if (requests & pasteRequest) navigator.clipboard?.readText().then((pasted) => pasted && add(() => committed(batch, clock(), pasted))).catch(() => {});
    },
    imeArea: (x, y, width, height, edit, seen) => {
      state.seen = seen;
      if (seen < editor.tabbed) return;
      editor.waitsUntil = 0;
      editor.place = () => placeEditor(editor, getBox(), dpr(), x, y, width, height, edit);
      const followed = follow(canvas, editor, edit);
      if (edit.text !== undefined) editor.textHelper.showEdit(edit, seen);
      if (followed) editor.place(); // the text is there: it can be scrolled to its line
    },
    sendRoute: (text) => add(() => batch.route(clock(), text)),
    stopInput: () => { life.abort(); editor.removeInput(); },
    box: input.box,
    fingers,
  };
}

// What stands for text_input.js until it is there (docs/web-driver.md): it keeps the core's last answer, and the typed letters go as on
// the canvas. The focus does not wait for the file, so a tap opens the keyboard all the same.
function waitingText(module, ...given) {
  const text = { isLate: true, showEdit: (...last) => { text.lastAnswer = last; }, forgetEdit() {}, composing() {}, mirrors() {} };
  module.then(({ createTextInput }) => Object.assign(text, createTextInput(...given, text.lastAnswer), { isLate: false }));
  return text;
}

function follow(canvas, editor, edit) {
  if (edit) editor.takeInput(edit.flags & maskedEdit);
  const { element } = editor;
  if (!edit && !editor.isEditing && element.readOnly) return;
  editor.isEditing = !!edit;
  element.readOnly = !edit;
  const mode = edit.flags & ownKeysEdit ? 'none' : edit.flags & numberEdit ? 'decimal' : 'text';
  const reopens = edit && element.inputMode !== mode && document.activeElement === element;
  element.inputMode = mode;
  if (reopens) element.blur();
  if (reopens || document.activeElement === (edit ? canvas : element)) (edit ? element : canvas).focus(still);
  return 1;
}

function createHidden(canvas, tag, more) {
  const element = Object.assign(document.createElement(tag), { spellcheck: false, readOnly: true, tabIndex: -1, className: 'jui-input' }, more);
  for (const name of ['autocorrect', 'autocapitalize']) element.setAttribute(name, 'off');
  element.style.cssText = 'position:fixed;left:0;top:0;width:1px;height:1px;padding:0;color:transparent;background:transparent;caret-color:transparent;touch-action:none;outline:none;font-size:16px;border:0;margin:0;resize:none;overflow:hidden;z-index:-1';
  canvas.after(element);
  return element;
}

// The hidden element that takes the keyboard: a textarea, and for an obscured field a password input (#1225), since nothing else keeps a
// keyboard from showing and learning the letters. `one-time-code` keeps a saved password from going in by itself; `off` does not.
function createEditor(canvas, listen) {
  document.head.append(Object.assign(document.createElement('style'), { textContent: '.jui-input::selection{background:transparent;color:transparent}' }));
  const made = (element) => ({ element, textHelper: listen(element) });
  const plain = made(createHidden(canvas, 'textarea', { autocomplete: 'off' }));
  let secret;
  const editor = { ...plain, removeInput: () => [plain, secret].forEach((each) => each?.element.remove()) };
  editor.takeInput = (masked) => {
    if (masked) secret ??= made(createHidden(canvas, 'input', { type: 'password', autocomplete: 'one-time-code' }));
    const [last, next] = [editor.element, masked ? secret : plain];
    if (next.element === last) return;
    const focused = document.activeElement === last;
    Object.assign(editor, next);
    next.element.readOnly = last.readOnly;
    next.element.setAttribute('aria-label', last.getAttribute('aria-label') ?? '');
    editor.place?.();
    if (focused) next.element.focus(still);
    if (masked) plain.textHelper.forgetEdit();
    last.readOnly = true;
    Object.assign(last.style, { pointerEvents: 'none', zIndex: '-1' });
  };
  return editor;
}

// The textarea's fonts are made by the renderer, and only for a page on which a finger edits a field.
function wantFaces(editor) {
  if (!editor.finger || !editor.textHelper.layText) return;
  editor.askFaces?.();
  editor.askFaces = null;
}

function placeEditor(editor, box, scale, x, y, width, height, edit) {
  const { element, isEditing, finger, fieldRect: over, textHelper } = editor;
  const high = Math.max(1, height / scale);
  const lowest = Math.max(0, box.height - high);
  const field = (finger ?? matchMedia('(pointer:coarse)').matches) && isEditing && y / scale <= lowest && over;
  const wide = Math.max(1, (field ? field[2] : width) / scale);
  const styles = { left: `${box.left + (field ? field[0] : x) / scale}px`, top: `${box.top + Math.min(y / scale, lowest)}px`,
    width: `${wide}px`, height: `${high}px`, pointerEvents: field ? 'auto' : 'none', zIndex: field ? '1' : '-1' };
  Object.assign(element.style, styles, textHelper.layText?.(editor, field ? (x - field[0]) / scale : null, wide, high, edit));
  textHelper.showLine?.();
  if (field) wantFaces(editor);
}

function listenPointer(target, input, canvas) {
  const { ownBatch: batch, addRecord: add, inputState: state, box: [getBox, resetBox], mark } = input;
  const byTouch = (event) => event.pointerType === 'touch';
  // The finger that comes down alone is number 0, on Android too: the core takes it even when it never heard the last one lift (#1873).
  // Whose finger it is says `whole`, the event the page was given: nothing is asked of the moves merged in it but place and time.
  const send = (phase, event, deltaX = 0, deltaY = 0, time = microseconds(event), whole = event, box = getBox()) => {
    add(() => batch.pointer(time, phase, whole.isPrimary ? 0 : whole.pointerId & 7 | 8, units(event.clientX - box.left), units(event.clientY - box.top), deltaX, deltaY,
      whole.buttons | (byTouch(whole) ? button.touch : 0), modifiersOf(whole)));
    if (!whole.isPrimary) return; // a turn of the wheel has none either
    if (phase === pointerPhase.down) state.press = state.lastPress = event;
    else state.lastPress = phase === pointerPhase.move && state.lastPress && rests(state.press, event) ? event : null;
  };
  // The core decides a long press only from what the page says: nothing but the page knows whether a release still waits here (#1125). A
  // timer that comes late says that the page was busy: what waited behind it comes first, and the browser hands over the end of a touch only
  // after the page has answered its start. A finger that has left its place drags or scrolls: a further record would only slow its flick.
  // One that comes too early by the clock the core reads says nothing: a test holds that clock while the timers run on.
  // A finger that rests on the field being edited is the browser's (#290): it answers with its own word and its own edit menu, and an answer of
  // the core as well would write over that selection, which closes the menu. So the core loses the press before it could call it a long one.
  const stillDown = (press, due, tries, phase) => {
    const now = performance.now();
    if (state.press !== press || !state.lastPress || now < due - lateMs) return;
    if (now - due < lateMs || tries === 0) send(phase, state.lastPress, 0, 0, clock(), press);
    else setTimeout(stillDown, graceMs, press, now + graceMs, tries - 1, phase);
  };
  target.addEventListener('pointerdown', (event) => {
    if (event.button === 1 || event.button === 3 || event.button === 4) return;
    target.setPointerCapture(event.pointerId);
    input.editor.caught = input.editor.word & 256;
    mark(event, true);
    resetBox();
    send(pointerPhase.down, event);
    const finger = input.editor.finger = event.pointerType !== 'mouse';
    if (target !== canvas) wantFaces(input.editor);
    const [times, phase] = finger && target !== canvas && event.clientX < target.getBoundingClientRect().right - barReach ? [yieldTimes, pointerPhase.cancel] : [holdTimes, pointerPhase.move];
    times.forEach((wait) => setTimeout(stillDown, wait + event.timeStamp - performance.now(), event, wait + event.timeStamp, graceTries, phase));
  });
  target.addEventListener('pointerup', (event) => { mark(event); send(pointerPhase.up, event); });
  // A busy page gets many of a finger's moves as one. The core needs each with its time: a flick of too few moves has no speed, and no glide.
  target.addEventListener('pointermove', (event) => {
    const merged = byTouch(event) && event.getCoalescedEvents?.();
    const box = getBox();
    (merged?.length ? merged : [event]).forEach((each) => send(pointerPhase.move, each, 0, 0, microseconds(each), event, box));
  });
  const cancel = (event) => { mark(event); send(pointerPhase.cancel, event); };
  target.addEventListener('pointercancel', cancel);
  target.addEventListener('pointerleave', (event) => byTouch(event) || cancel(event));
  target.addEventListener('wheel', (event) => {
    if (event.ctrlKey || input.editor.passes) return; // the browser's zoom, a pinch on a touchpad too (#1396)
    event.preventDefault();
    const unit = event.deltaMode === 1 ? wheelLineScale : 1;
    send(pointerPhase.scroll, event, units(event.deltaX * unit), units(event.deltaY * unit));
  });
  target.addEventListener(target === canvas ? 'contextmenu' : 'mousedown', (event) => event.preventDefault());
}

const copyRequest = 1;
const pasteRequest = 2;

function listenKeys(target, input, canvas) {
  const { ownBatch: batch, addRecord: add } = input;
  const plain = () => !('value' in target) || input.editor.textHelper.isLate; // nothing takes the letters
  const chord = (event) => modifiersOf(event) & (modifier.control | modifier.meta);
  const letter = (event) => (chord(event) && /^Key[A-Z]$/.test(event.code) && /^(?!\p{Script=Latin})\p{Letter}$/u.test(event.key) ? event.code[3] : event.key);
  const send = (phase, event) => add(() => batch.key(microseconds(event), phase, keyCode(letter(event)), modifiersOf(event), event.repeat ? 1 : 0));
  const typed = (event) => !chord(event) && [...event.key].length === 1;
  // The browser's own: clipboard, zoom and reload (#1396). On the mirror (#1630) also the menu keys, whose `contextmenu` it answers, and in a
  // text box everything but Tab, Page Up and Page Down.
  const own = (event) => event.key === 'F5' || chord(event) && /^[cvxr0+=-]$/i.test(letter(event))
    || (event.target.isContentEditable ? !/^(Tab|PageUp|PageDown)$/.test(event.key) : event.target !== target && /^(ContextMenu|F10)$/.test(event.key));
  target.addEventListener('keydown', (event) => {
    const { editor } = input;
    if (event.isComposing || editor.textHelper.composing() || own(event)) return;
    // After its last control the core lets go of the focus: the next Tab in that direction is the browser's, from the canvas (#1645). Not when
    // the focused element is gone: then Tab enters the app again. Nor while the core has not answered the Tab before (#1924): `waits`
    // is until when that may take. A core that gives no answer in that time, or is not there, does not keep the keyboard, whatever had the focus.
    const tab = event.key === 'Tab' ? 1 + event.shiftKey : 0;
    const leaves = tab && tab === editor.tab && (editor.waitsUntil ? event.timeStamp > editor.waitsUntil : !editor.nodeFocused?.());
    editor.tab = leaves ? 0 : tab;
    if (leaves) return canvas.focus(still);
    if (!typed(event) || plain()) event.preventDefault();
    send(keyPhase.down, event);
    if (tab) {
      editor.tabbed = batch.sequence;
      editor.ahead?.(tab);
      editor.waitsUntil ||= event.timeStamp + answerMs;
    }
    if (typed(event) && plain()) add(() => committed(batch, microseconds(event), event.key));
    if (!modifier[event.key.toLowerCase()]) batch.sent = batch.sequence;
  });
  target.addEventListener('keyup', (event) => {
    if (event.isComposing || input.editor.textHelper.composing() || own(event)) return;
    send(keyPhase.up, event);
  });
}

function listenClipboard(target, input, canvas) {
  const { ownBatch: batch, addRecord: add, inputState: state } = input;
  // In a textarea that holds the field's text the browser copies, cuts and pastes itself, and the `input` event tells the core: the textarea leads
  // there too, or the next key would meet the text from before the paste (#1199).
  const leads = () => target !== canvas && input.editor.textHelper.mirrors();
  const answer = (event) => {
    if (target.type === 'password' || leads()) return '';
    event.preventDefault();
    const part = target !== canvas && input.editor.textHelper.composing();
    if (part && event.type === 'cut' && part.base !== null) return '';
    const text = part ? target.value.slice(target.selectionStart, target.selectionEnd) : state.seen < batch.sent ? '' : state.lastSelection;
    if (text) event.clipboardData.setData('text/plain', text);
    return text;
  };
  target.addEventListener('copy', answer);
  target.addEventListener('cut', (event) => {
    const text = answer(event);
    if (target !== canvas && text) {
      [keyPhase.down, keyPhase.up].forEach((phase) => add(() => batch.key(microseconds(event), phase, keyCode('Delete'), 0, 0)));
      batch.sent = batch.sequence;
    }
  });
  target.addEventListener('paste', (event) => {
    if (leads()) return;
    event.preventDefault();
    const text = event.clipboardData.getData('text/plain').slice(0, longestText);
    if (text) add(() => committed(batch, microseconds(event), text));
  });
}

const flagNames = 'disabled checked mixed expanded hasExpanded selected hasSelected focused focusable readOnly required invalid busy hidden removed hasChecked livePolite liveAssertive current multiline active positioned protected drawnOrder shortened'.split(' ');
export const flag = Object.fromEntries(flagNames.map((name, index) => [name, 1 << index]));
const buttonRole = 2;
const dialogRole = 12;
const sliderRole = 23;
const stepKeys = { ArrowUp: 4, ArrowRight: 4, ArrowDown: 5, ArrowLeft: 5 };
const keyActions = { Escape: 6, PageDown: 7, PageUp: 8 };

const unwrap = (map, id) => { const entry = map.get(id); return entry?.a11yNode || entry; };

export function a11yParent(map, node, also) {
  const find = (key) => unwrap(map, key) || (also && unwrap(also, key));
  const above = node.parent && find(node.parent);
  if (!above || node.role !== dialogRole) return above?.id || 0;
  for (let cur = above; cur && cur.role !== dialogRole; cur = find(cur.parent)) {
    if (cur.role === buttonRole) return 0;
  }
  return above.id;
}

export function a11yDrop(map, id) {
  const gone = new Set([id]);
  for (let more = true; more;) {
    more = false;
    for (const raw of map.values()) {
      const node = raw.a11yNode || raw;
      if (!gone.has(node.id) && gone.has(a11yParent(map, node))) { gone.add(node.id); more = true; }
    }
  }
  gone.forEach((key) => map.delete(key));
  return gone;
}

const isInsideA11y = (map, child, top) => {
  for (let cur = child; cur; cur = unwrap(map, a11yParent(map, cur))) {
    if (cur === top) return true;
  }
  return false;
};

export function a11yCovered(map, target, [x, y, width, height] = target.rect) {
  for (const raw of map.values()) {
    const other = raw.a11yNode || raw;
    const [left, top, across, down] = other.rect;
    if (!(other.flags & flag.hidden) && left < x + width && x < left + across && top < y + height && y < top + down
      && !isInsideA11y(map, target, other) && !isInsideA11y(map, other, target)) return true;
  }
  return false;
}

export const actionForKey = (role, key, flags = 0) => (role === sliderRole && stepKeys[key]) || ((key === 'Escape' || !(flags & flag.focusable)) && keyActions[key]) || 0;

const nodeWords = 12;
const positionWords = 5;
export const roles = '  button group img checkbox textbox list listitem separator status alert dialog tablist tab tabpanel menu menuitem navigation heading link radio switch slider progressbar tooltip textbox grid row gridcell columnheader combobox listbox option tree treeitem radiogroup log'.split(' ');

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

function waitingA11y(load, ...given) {
  const [,, editor,,, boxOf] = given;
  let real, scale, loading, dead = false, moving = false, queue = [];
  const start = () => loading ??= load().then(({ createA11y }) => {
    if (dead) return;
    real = createA11y(...given);
    if (scale) real.applyScale(scale);
    real.setMoving(true);
    const waited = queue.splice(0);
    waited.forEach((item) => real.apply(item));
    real.setMoving(moving);
    if (waited.length) real.tell();
  });
  return {
    applyScale: (value) => (real ? real.applyScale(value) : (scale = value)),
    setMoving: (next, wait) => (real ? real.setMoving(next, wait) : (moving = next)),
    apply: (data) => (real ? real.apply(data) : data.length === 0 ? (boxOf[1](), editor.place?.()) : queue.push(data)),
    destroy: () => { dead = true; queue = []; real?.destroy(); },
    load: start,
  };
}

const defaults = { core: 'jui.wasm', recordingCore: 'jui.recording.wasm', renderIn: 'auto' };
const queries = {
  darkQuery: '(prefers-color-scheme: dark)',
  more: '(prefers-contrast: more)',
  forcedQuery: '(forced-colors: active)',
  reduceQuery: '(prefers-reduced-motion: reduce)',
  fine: '(pointer:fine)',
};

const touchApple = () => /iPhone|iPad/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1);

const phoneSide = 600;

const deviceClass = () => (matchMedia('(pointer:coarse)').matches && Math.min(screen.width, screen.height) < phoneSide ? device.phone : device.other);

export const scrollProfile = () => (touchApple() ? scroll.ios : matchMedia('(pointer:fine)').matches ? scroll.desktop : scroll.android);

function createProbe() {
  const probe = document.createElement('div');
  probe.setAttribute('aria-hidden', 'true');
  Object.assign(probe.style, { position: 'fixed', left: '0', top: '0', width: '1px', height: '1rem', visibility: 'hidden', pointerEvents: 'none' });
  document.body.append(probe);
  return probe;
}

// In the order of the record's fields.
function readPreferences(lists, probe, fixed) {
  return {
    prefScheme: scheme[fixed] >= 0 ? scheme[fixed] : lists.darkQuery.matches ? scheme.dark : scheme.light,
    prefContrast: lists.more.matches || lists.forcedQuery.matches ? contrast.high : contrast.normal,
    prefMotion: lists.reduceQuery.matches ? motion.reduced : motion.full,
    textScale: Math.round(probe.getBoundingClientRect().height * 6.25) || 100,
    prefScroll: scrollProfile(),
  };
}

function watchPreferences(report, life, fixed) {
  const probe = createProbe();
  const lists = Object.fromEntries(Object.entries(queries).map(([name, query]) => [name, matchMedia(query)]));
  let last = '';
  const check = () => {
    const current = readPreferences(lists, probe, fixed);
    const key = JSON.stringify(current);
    if (key === last) return;
    last = key;
    report(current);
  };
  Object.values(lists).forEach((list) => list.addEventListener('change', check, life));
  const observer = new ResizeObserver(check);
  observer.observe(probe);
  check();
  return { destroy: () => { observer.disconnect(); probe.remove(); } };
}

// The files of the start (docs/web-driver.md): what does not come is asked for again after a pause, and not while the page is hidden or
// offline. A try ends when nothing new arrives for `quiet` ms; `alive` says that something did. A slow one that comes all the same is taken. An
// error with a `reason` is not tried again.
const quiet = 10000;
const tries = 5;
export const firstPause = 500;
const held = { backList: [] };

export function setAway(away) {
  held.isAway = away;
  if (!away) held.backList.splice(0).forEach((call) => call());
}

export const whenBack = (call) => held.backList.push(call);

export async function again(name, attempt) {
  let come;
  const first = new Promise((resolve) => { come = resolve; });
  for (let tried = 0;; tried++) {
    const control = new AbortController();
    const { signal } = control;
    let timer;
    const alive = () => { clearTimeout(timer); timer = setTimeout(() => control.abort(Error('no answer')), quiet); };
    alive();
    try {
      return await Promise.race([first, attempt(tried, alive, signal).then((got) => { come(got); return got; }), new Promise((resolve, reject) => { signal.onabort = () => reject(signal.reason); })]);
    } catch (error) {
      if (error.reason || tried > tries - 2) throw Object.assign(Error(`${name}: ${error.message}`), { reason: error.reason });
    } finally {
      clearTimeout(timer);
    }
    await new Promise((done) => setTimeout(done, firstPause << tried));
    if (held.isAway) await new Promise(whenBack);
  }
}

// A script is asked for by another name each time: a request for the same one waits for the first, and a browser may keep that a module failed.
export const query = (tried) => (tried ? `?${tried}` : '');

// A worker whose script has come: one whose script fails would take the ports it is given with it.
async function worker() {
  const all = [];
  const taken = await again('render_host.js', (tried) => new Promise((resolve, reject) => {
    const one = new Worker(new URL(`render_host.js${query(tried)}`, import.meta.url), { type: 'module' });
    all.push(one);
    one.onmessage = () => resolve(one);
    one.onerror = () => reject(Error('no worker'));
    one.postMessage({ type: 'loaded' });
  }));
  all.forEach((one) => one === taken || one.terminate());
  return taken;
}

// Another canvas to draw on, over the page's own, which keeps the input, the focus and the place (#1370).
let covers = 0;

function coverCanvas(session, render) {
  const { ownCanvas: canvas } = session;
  const name = canvas.style.anchorName ||= `--jui${covers++}`;
  session.cover?.remove();
  session.cover = document.createElement('canvas');
  session.cover.style = `position:absolute;pointer-events:none;z-index:${getComputedStyle(canvas).zIndex};position-anchor:${name};left:anchor(left);top:anchor(top);width:anchor-size(width,0px);height:anchor-size(height,0px)`;
  canvas.after(session.cover);
  const drawn = session.cover.transferControlToOffscreen();
  render.postMessage({ type: 'canvas', canvas: drawn }, [drawn]);
}

function chooseRenderer(render, webgl) {
  return new Promise((resolve) => {
    render.onmessage = ({ data }) => { if (data.type === 'probe') resolve(data.gpu); };
    setTimeout(resolve, 10000, false);
    render.postMessage({ type: 'probe', webgl });
  });
}

function sizeOf(canvas) {
  return [canvas.clientWidth, canvas.clientHeight].map((side) => Math.max(1, Math.round(side * dpr())));
}

// A page that has no picture when its start fails, or after `patience` ms, says so where its canvas is (docs/web-driver.md, "A page that
// does not start"). The words are here, as they must stand when nothing more can be loaded; start_line.js gives them their look, the file's
// name and a button. What it gives back hears every message to the host: the line goes when the protocol is ready and a picture is drawn.
const patience = 10000;

function startLine(canvas, signal) {
  let missing = 2;
  const show = (text, reason) => {
    end();
    const line = canvas.ownLine = document.createElement('div');
    line.role = 'alert';
    line.textContent = `This page ${text}.`;
    canvas.before(line);
    import('./start_line.js').then(({ dress }) => dress(line, reason), () => {});
  };
  const timer = setInterval(() => document.hidden || show('is still loading'), patience);
  const end = signal.onabort = () => {
    clearInterval(timer);
    canvas.ownLine?.remove();
  };
  return (source, { type, start, error }) => {
    if (type === (source === 'render' ? 'drawn' : 'ready') && !--missing) end();
    if (start && missing > 0) show('could not start. Reload it', error);
  };
}

function connect(canvas, config, listener) {
  const shared = self.crossOriginIsolated === true;
  const [inputOut, inputIn] = link(shared);
  const [recordsOut, recordsIn] = link(shared);
  const [actionsOut, actionsIn] = link(shared);
  const input = createInput(canvas, inLine(openWriter(inputOut)), config);
  return { ownCanvas: canvas, isShared: shared, ownInput: input, inputOut, ends: [{ recordsOut, actionsIn }, { recordsIn, inputIn, actionsOut }], hostListener: listener, ownConfig: config };
}

export function openLink(host, url) {
  try {
    host.open(url, '_blank', 'noopener,noreferrer');
  } catch (error) {
    console.warn(error);
  }
}

// Asked for until it comes: five times, and five times more whenever the person comes back, each time by a name that has not failed yet. Pages
// that ask at the same time share the tries.
const brought = {};
let asks = 0;
const bring = (name, failed) => (brought[name] ??= again(name, () => import(new URL(name + query(asks++), import.meta.url)))).catch((error) => {
  brought[name] = null;
  failed?.(error);
  return new Promise(whenBack).then(() => bring(name, failed));
});

const bringLate = (session, name) => bring(name, (error) => session.hostListener('render', { type: 'error', error: error.message }));

function hostMessage(session, data) {
  const { ownCanvas: canvas, ownInput: input, hostListener: listener } = session;
  const { type } = data;
  if (type === 'faces') return input.editor.showFaces(data.faces);
  if (data.changed) input.setSelection();
  if (type === 'ime') input.imeArea(data.x, data.y, data.width, data.height, data.edit, data.seen);
  else if (type === 'selection') input.setSelection(data.text);
  else if (type === 'clipboard') input.handleClipboard(data.requests, data.text);
  else if (type === 'cursor') {
    if ((input.editor.word ^ data.code) & 255) canvas.style.cursor = ['', 'pointer', 'text', 'col-resize'][data.code & 255];
    input.editor.word = data.code;
    input.editor.sync?.();
    // A direction is closed: the canvas stands inside a longer page (#1738). Until the file is there, and without it, JUI keeps every turn and swipe.
    if (data.code > 1023) (session.tileLoader ??= bring('tile.js')).then(({ tile }) => tile(session));
  }
  else if (type === 'a11y') session.a11yMirror?.apply(data);
  // Nobody types before the first picture stands: the code for it comes right after.
  else if (type === 'drawn') {
    input.textInput(bringLate(session, 'text_input.js'));
    session.a11yMirror?.load?.();
  }
  else if (data.lost) addEventListener('pointerdown', session.follow, { once: true });
  else if (type === 'save') save(session, data);
  else if (type === 'open_url') openLink(window, data.url);
  else if (type === 'route' && data.how > 1) { session.popping = true; history.back(); }
  else if (type === 'route') history[data.how ? 'replaceState' : 'pushState'](data.route, '', `#${encodeURIComponent(data.route)}`);
  listener('render', data);
}

// Host calls (docs/web-driver.md): a save's chunks become one Blob, downloaded under its name; a route change is a history entry, and
// the way back (popstate) a route record.
const mimes = ['text/csv', 'text/plain', 'application/json', 'application/octet-stream'];

function save(session, { mime, name, bytes, end }) {
  if (name !== undefined) session.saving = { saveName: name, saveType: mimes[mime], saveParts: [] };
  const saving = session.saving;
  if (bytes) saving?.saveParts.push(bytes);
  if (!end || !saving) return;
  session.saving = null;
  const link = Object.assign(document.createElement('a'), { download: saving.saveName, href: URL.createObjectURL(new Blob(saving.saveParts, { type: saving.saveType })) });
  link.click();
  setTimeout(() => URL.revokeObjectURL(link.href), 60000);
}

function startProtocol(session, protocol) {
  protocol.onmessage = ({ data }) => session.hostListener('protocol', data);
  const [ends] = session.ends;
  protocol.postMessage({ type: 'protocol', config: session.ownConfig, ...ends }, transferables(...Object.values(ends)));
}

// The browser can fail to give the frame asked for, and only one is asked for at a time (#1980): after 40 ms it is taken without the browser.
// Out of sight none comes and no timer waits: the wait starts again when the page is shown. A frame that comes after all does nothing.
function nextFrame(call, now) {
  let late;
  const give = (own) => call?.(own, clearTimeout(late), call = null); // the function is read before it is cleared
  const wait = (run) => call && (document.hidden ? whenBack(wait) : run ? give(wait) : (late = setTimeout(wait, 40, 1), requestAnimationFrame(give)));
  wait(now);
}

async function startOnMainThread(session, canvas) {
  const { startRender, uploadReplay, sendFaces } = await import('./render_host.js');
  return Object.assign(await startRender({ canvas, config: session.ownConfig, ...session.ends[1] }, (data) => hostMessage(session, data), nextFrame), { uploadReplayFn: uploadReplay, sendFaces });
}

// The canvas is measured in device pixels, so it follows its CSS box and the device pixel ratio. A change of the ratio alone (a window
// moved to another screen) resizes no box: a media query on the current ratio reports it, and is asked anew for the next one.
function watchSize(canvas, session, resize) {
  const apply = () => {
    session.ownInput.box[1]();
    const [width, height] = sizeOf(canvas);
    resize(width, height);
    session.ownInput.sendViewport(width, height);
    session.a11yMirror?.applyScale(dpr());
  };
  const observer = new ResizeObserver(apply);
  observer.observe(canvas);
  const follow = () => matchMedia(`(resolution: ${dpr()}dppx)`).addEventListener('change', () => { follow(); apply(); }, { once: true, signal: session.life.signal });
  follow();
  return observer;
}

// A phone's keyboard lies over the page: only the visual viewport gets shorter (#1848). A canvas that is the page then takes the part of its
// place that can still be seen, and the core lays out for that; not where the page around it can scroll by as much as the keyboard covers.
// Two fingers that zoom shorten that viewport too, but by the scale they give it: that is no keyboard. 40 CSS px are more than rounding and
// less than any keyboard or its bar.
function watchKeyboard({ ownCanvas: canvas, ownInput: input, a11yMirror, life }) {
  const view = visualViewport;
  const put = (maxHeight, translate) => Object.assign(canvas.style, { maxHeight, translate });
  const fit = () => {
    const { offsetTop, height, scale } = view;
    const page = document.scrollingElement;
    const covered = page.clientHeight - height * scale;
    if (covered > 40 && scale > 1) return;
    put('', '');
    input.box[1]();
    if (covered > 40 && input.fills() && page.scrollHeight - page.clientHeight < covered) {
      const { top, bottom } = input.box[0]();
      const from = Math.max(top, offsetTop);
      put(`${Math.min(bottom, offsetTop + height) - from}px`, `0 ${from - top}px`);
      input.box[1]();
    }
    a11yMirror.apply(new Uint8Array());
  };
  for (const type of ['resize', 'scroll']) view.addEventListener(type, fit, life);
  life.signal.addEventListener('abort', () => put('', ''));
  fit();
}

export async function startJui(canvas, options = {}) {
  const { onMessage, ...rest } = options;
  const config = { ...defaults, ...rest, origin: performance.timeOrigin };
  // A page records only when its host gives `replay`, 'none' included: then it loads the core that has the ring.
  if (config.replay) config.core = config.recordingCore;
  if (config.replay === 'none') delete config.replay;
  for (const key of ['core', 'protocol', 'stream', 'actions', 'replay', 'packages', 'layout', 'fonts', 'shader']) if (config[key]) config[key] = new URL(config[key], document.baseURI).href;
  const life = new AbortController();
  const tell = config.startLine !== false && startLine(canvas, life.signal);
  const listener = (source, data) => {
    if (tell) tell(source, data);
    onMessage?.(source, data);
  };
  const failed = (error) => listener('render', { type: 'error', start: true, error: String(error.stack || error) });
  const session = connect(canvas, config, listener);
  let helpers = [];
  // Only the workers of WebKit for iOS and macOS are kept awake (render_host.js): no other browser knows this font, nor does WebKit on Linux.
  const follow = session.follow = () => {
    setAway(document.hidden || !navigator.onLine);
    helpers.forEach((each) => each.postMessage({ type: 'away', away: held.isAway, awake: !document.hidden && CSS.supports('font:-apple-system-body') }));
  };
  session.life = life;
  for (const type of ['visibilitychange', 'online', 'offline']) addEventListener(type, follow, life);
  follow();
  helpers = await Promise.all([worker(), worker()]).catch((error) => { failed(error); throw error; });
  follow();
  const [protocol, render] = helpers;
  startProtocol(session, protocol);
  const inWorker = config.renderIn === 'worker' || (config.renderIn === 'auto' && await chooseRenderer(render, config.webgl));
  let resize = (w, h) => { canvas.width = w; canvas.height = h; };
  let mainState;
  const waiting = [];
  const [width, height] = sizeOf(canvas);
  resize(width, height);
  if (inWorker) {
    const offscreen = canvas.transferControlToOffscreen();
    render.onmessage = ({ data }) => (data.type === 'canvas' ? coverCanvas(session, render) : data.type === 'raf' ? nextFrame((stamp) => render.postMessage({ ...data, stamp: +stamp + performance.timeOrigin }), data.now) : data.id ? waiting[data.id - 1](data) : hostMessage(session, data));
    const ends = session.ends[1];
    render.postMessage({ type: 'start', canvas: offscreen, config, ...ends }, [offscreen, ...transferables(...Object.values(ends))]);
    session.inputOut.ownWay = render;
    resize = (w, h) => render.postMessage({ type: 'resize', width: w, height: h });
  } else {
    render.terminate();
    mainState = startOnMainThread(session, canvas);
    mainState.catch(failed);
  }
  session.ownInput.sendHello();
  session.ownInput.sendViewport(width, height);
  session.a11yMirror = waitingA11y(() => bringLate(session, 'a11y.js'), canvas, session.ownInput.sendA11y, session.ownInput.editor, session.ownInput.sendSetValue, session.ownInput.listenHostKeys, session.ownInput.box,
    () => listener('render', { type: 'a11y', nodes: [] }));
  session.ownInput.editor.sync = (wait) => session.a11yMirror.setMoving(session.ownInput.fingers.size > 0 || !!(session.ownInput.editor.word & 256), wait);
  // Without a worker the page makes them itself: after the field's first frame.
  session.ownInput.editor.askFaces = () => (inWorker ? render.postMessage({ type: 'faces' })
    : mainState.then((state) => requestAnimationFrame(() => setTimeout(state.sendFaces, 0, state))));
  session.a11yMirror.applyScale(dpr());
  const preferences = watchPreferences(session.ownInput.sendPreferences, life, config.scheme);
  const observer = watchSize(canvas, session, resize);
  watchKeyboard(session);
  const ask = (message) => new Promise((resolve) => { render.postMessage({ id: waiting.push(resolve), ...message }); });
  const debug = async (message) => {
    if (inWorker) return ask({ type: 'debug', ...message });
    return (await import('./debug.js')).run(await mainState, message);
  };
  const uploadReplay = async (keepalive = false, url = config.replay) => {
    if (inWorker) return ask({ type: 'replay', url, keepalive });
    return mainState.then((state) => state.uploadReplayFn(state, url, keepalive));
  };
  if (config.replay) addEventListener('pagehide', () => { uploadReplay(true); }, life);
  const back = (event) => session.popping ? (session.popping = false) : session.ownInput.sendRoute(event.state ?? decodeURIComponent(location.hash.slice(1)));
  addEventListener('popstate', back, life);
  return { debug, inject: session.ownInput.inject, uploadReplay, shared: session.isShared, inWorker, protocol, render: inWorker ? render : null, startedAt: now(),
    // Its wheel listener stays on the canvas: a stopped one inside a longer page leaves the wheel to that page.
    stop: () => { life.abort(); session.ownInput.editor.passes = session.tileLoader; observer.disconnect(); preferences.destroy(); session.a11yMirror.destroy(); session.ownInput.stopInput(); session.cover?.remove(); protocol.terminate(); if (inWorker) render.terminate(); } };
}
