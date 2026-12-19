import { keyPhase, modifier, pointerPhase, RecordBatch, role, textPhase } from './records.js';

// Logical keys: a Unicode scalar, or 0x110000 plus the index of a named key (the table of platform/native/keys/keys.h).
const namedBase = 0x110000;
const named = ['Enter', 'Backspace', 'Delete', 'Tab', 'Escape', 'ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End',
  'PageUp', 'PageDown', 'Insert', 'CapsLock', 'Shift', 'Control', 'Alt', 'Meta', 'ContextMenu',
  'F1', 'F2', 'F3', 'F4', 'F5', 'F6', 'F7', 'F8', 'F9', 'F10', 'F11', 'F12'];

export const unidentified = 0;

export function keyCode(key) {
  const position = named.indexOf(key);
  if (position >= 0) return namedBase + position;
  const points = [...key];
  return points.length === 1 ? points[0].codePointAt(0) : unidentified;
}

export function keyName(code) {
  return code >= namedBase && code - namedBase < named.length ? named[code - namedBase] : String.fromCodePoint(code);
}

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
  for (const target of [textarea, canvas]) {
    listenKeys(target, input);
    listenClipboard(target, input);
  }
  listenText(textarea, input);
  canvas.addEventListener('mousedown', (event) => {
    event.preventDefault();
    if (document.activeElement !== textarea) canvas.focus();
  });
  canvas.addEventListener('focus', () => textarea.editing && textarea.focus());
  return {
    textarea,
    inject: (write) => add(() => write(batch)),
    hello: () => add(() => batch.hello(role.platform)),
    viewport: (width, height) => add(() => batch.viewport(now(), width, height, Math.round(dpr() * scaleUnit))),
    preferences: (prefs) => add(() => batch.preferences(now(), prefs.scheme, prefs.contrast, prefs.motion, prefs.textScale, prefs.scroll)),
    a11yAction: (node, kindOfAction, argument) => add(() => batch.a11yAction(now(), node, kindOfAction, argument)),
    setValue: (node, value) => add(() => batch.setValue(now(), node, value)),
    selection: (text) => { state.selection = text; },
    clipboard: (requests, text) => {
      if (requests & copyRequest) navigator.clipboard?.writeText(text).catch(() => {});
      if (requests & pasteRequest) navigator.clipboard?.readText().then((pasted) => pasted && add(() => committed(batch, now(), pasted))).catch(() => {});
    },
    imeArea: (x, y, width, height, edit) => {
      follow(canvas, textarea, edit);
      placeTextarea(textarea, canvas, dpr(), x, y, width, height);
      if (edit.text !== undefined && !state.composing) mirror(textarea, state, edit);
    },
    cursor: (name) => { canvas.style.cursor = name; },
    destroy: () => textarea.remove(),
  };
}

function follow(canvas, textarea, edit) {
  const [from, to] = edit ? [canvas, textarea] : [textarea, canvas];
  textarea.editing = !!edit;
  textarea.readOnly = !edit;
  if (document.activeElement === from) to.focus();
}

function createTextarea(canvas) {
  const textarea = document.createElement('textarea');
  for (const name of ['autocomplete', 'autocorrect', 'autocapitalize']) textarea.setAttribute(name, 'off');
  textarea.spellcheck = false;
  textarea.readOnly = true;
  textarea.tabIndex = -1;
  Object.assign(textarea.style, { position: 'fixed', left: '0', top: '0', width: '1px', height: '1px', padding: '0',
    color: 'transparent', background: 'transparent', caretColor: 'transparent', outline: 'none', fontSize: '16px', border: '0', margin: '0', resize: 'none', overflow: 'hidden', zIndex: '-1' });
  canvas.after(textarea);
  return textarea;
}

function placeTextarea(textarea, canvas, scale, x, y, width, height) {
  const box = canvas.getBoundingClientRect();
  const field = matchMedia('(pointer: coarse)').matches && textarea.editing && textarea.field;
  Object.assign(textarea.style, { left: `${box.left + (field ? field[0] : x) / scale}px`, top: `${box.top + y / scale}px`,
    width: `${Math.max(1, (field ? field[2] : width) / scale)}px`, height: `${Math.max(1, height / scale)}px`, pointerEvents: field ? 'auto' : 'none',
    zIndex: field ? '1' : '-1' });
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

function listenText(textarea, input) {
  const { batch, add, state } = input;
  const commit = (event, text) => {
    const kept = text.slice(0, longestText);
    if (kept) add(() => committed(batch, microseconds(event), kept));
  };
  document.addEventListener('selectionchange', () => {
    const { selectionStart, selectionEnd, selectionDirection } = textarea;
    if (document.activeElement !== textarea || state.composing || (selectionStart === state.start && selectionEnd === state.end)) return;
    [state.start, state.end] = [selectionStart, selectionEnd];
    const [anchor, caret] = [selectionStart, selectionEnd].map((units) => bytesBefore(state.mirror, units));
    add(() => batch.text(now(), textPhase.selection, ...(selectionDirection === 'backward' ? [caret, anchor] : [anchor, caret]), ''));
  });
  const restore = () => {
    textarea.value = state.mirror;
    textarea.setSelectionRange(state.start, state.end);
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
    restore();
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
    restore();
  });
}

function listenClipboard(target, input) {
  const { batch, add, state } = input;
  const answer = (event) => {
    event.clipboardData.setData('text/plain', state.selection);
    event.preventDefault();
  };
  target.addEventListener('copy', answer);
  target.addEventListener('cut', (event) => {
    answer(event);
    if (target === input.textarea) [keyPhase.down, keyPhase.up].forEach((phase) => add(() => batch.key(microseconds(event), phase, keyCode('Delete'), 0, 0)));
  });
  target.addEventListener('paste', (event) => {
    event.preventDefault();
    const text = event.clipboardData.getData('text/plain').slice(0, longestText);
    if (text) add(() => committed(batch, microseconds(event), text));
  });
}

const flagNames = ['disabled', 'checked', 'mixed', 'expanded', 'hasExpanded', 'selected', 'hasSelected', 'focused', 'focusable', 'readOnly', 'required',
  'invalid', 'busy', 'hidden', 'removed', 'hasChecked', 'livePolite', 'liveAssertive', 'current', 'multiline'];
export const flag = Object.fromEntries(flagNames.map((name, index) => [name, 1 << index]));
const action = { focus: 1, activate: 2, longPress: 9 };
const textboxRole = 6;
const sliderRole = 23;
const stepKeys = { ArrowUp: 4, ArrowRight: 4, ArrowDown: 5, ArrowLeft: 5 };
const keyActions = { Escape: 6, PageDown: 7, PageUp: 8 };

export const actionForKey = (role, key) => (role === sliderRole && stepKeys[key]) || keyActions[key] || 0;

const nodeWords = 12;
const roles = [0, 0, 'button', 'group', 'img', 'checkbox', 'textbox', 'list', 'listitem', 'separator', 'status', 'alert', 'dialog', 'tablist', 'tab',
  'tabpanel', 'menu', 'menuitem', 'navigation', 'heading', 'link', 'radio', 'switch', 'slider', 'progressbar', 'tooltip', 'textbox'];
const nameFromContent = new Set([1, 2, 10, 11, 14, 17, 19, 20]);
const boxStyle = { position: 'absolute', margin: '0', padding: '0', border: '0', overflow: 'hidden', color: 'transparent', pointerEvents: 'none', whiteSpace: 'pre' };
const attributes = ['disabled', 'readOnly', 'required', 'invalid', 'busy', 'hidden', 'current', 'multiline'].map((name) => [`aria-${name.toLowerCase()}`, flag[name]]);
const tristate = [['aria-checked', flag.checked, flag.hasChecked], ['aria-expanded', flag.expanded, flag.hasExpanded], ['aria-selected', flag.selected, flag.hasSelected]];

export function decodeUpdate(bytes) {
  const words = new Int32Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + (bytes.length & ~3)));
  const nodes = [];
  let at = 1;
  for (let index = 0; index < words[0] && at + nodeWords <= words.length; index++) {
    const [id, parent, order, role, flags, ...rect] = words.subarray(at, at + 9);
    const text = (at + nodeWords) * 4;
    const [nameLength, valueLength, describedLength] = words.subarray(at + 9, at + nodeWords);
    const valueEnd = text + nameLength + valueLength;
    nodes.push({ id, parent, order, role, flags, rect, name: decoder.decode(bytes.subarray(text, text + nameLength)),
      value: decoder.decode(bytes.subarray(text + nameLength, valueEnd)), description: decoder.decode(bytes.subarray(valueEnd, valueEnd + describedLength)) });
    at += nodeWords + Math.ceil((nameLength + valueLength + describedLength) / 4);
  }
  return nodes;
}

function toggle(element, name, value) {
  if (value === null) element.removeAttribute(name); else element.setAttribute(name, value);
}

function applyState(element, { flags, name, value, role, description }) {
  toggle(element, 'aria-description', description || null);
  attributes.forEach(([attribute, bit]) => toggle(element, attribute, flags & bit ? 'true' : null));
  tristate.forEach(([attribute, on, has]) => toggle(element, attribute, flags & has || (attribute === 'aria-checked' && flags & flag.mixed) ? String(!!(flags & on)) : null));
  if (flags & flag.mixed) element.setAttribute('aria-checked', 'mixed');
  toggle(element, 'aria-live', flags & (flag.livePolite | flag.liveAssertive) ? (flags & flag.liveAssertive ? 'assertive' : 'polite') : null);
  toggle(element, 'tabindex', flags & flag.focusable ? '-1' : null);
  const labelled = !nameFromContent.has(role);
  const shown = role === textboxRole ? value : labelled ? '' : name;
  if (element.textContent !== shown && document.activeElement !== element) element.textContent = shown;
  toggle(element, 'aria-label', labelled && name ? name : null);
  toggle(element, 'aria-valuetext', value && role !== 6 ? value : null);
}

function place(element, [x, y, width, height], scale) {
  Object.assign(element.style, { left: `${x / scale}px`, top: `${y / scale}px`, width: `${Math.max(1, width / scale)}px`, height: `${Math.max(1, height / scale)}px` });
}

function createElement(role) {
  const element = document.createElement(role === 1 ? 'span' : 'div');
  if (roles[role]) element.setAttribute('role', roles[role]);
  if (role === textboxRole) element.setAttribute('contenteditable', 'plaintext-only');
  Object.assign(element.style, boxStyle);
  return element;
}

export function createA11y(canvas, send, textarea, setValue) {
  const host = document.createElement('div');
  host.setAttribute('data-jui-a11y', '');
  Object.assign(host.style, { position: 'fixed', margin: '0', padding: '0', border: '0', overflow: 'hidden', pointerEvents: 'none' });
  canvas.after(host);
  const entries = new Map();
  const state = { scale: 1 };
  const alignHost = () => {
    const box = canvas.getBoundingClientRect();
    Object.assign(host.style, { left: `${box.left}px`, top: `${box.top}px`, width: `${box.width}px`, height: `${box.height}px` });
  };
  const connect = (element, id) => {
    element.id = `jui-node-${id}`;
    element.addEventListener('click', (event) => { event.preventDefault(); send(id, action.activate, 0); });
    element.addEventListener('focus', () => send(id, action.focus, 0));
    element.addEventListener('contextmenu', (event) => { event.preventDefault(); send(id, action.longPress, 0); });
    element.addEventListener('keydown', (event) => {
      const kindOfAction = actionForKey(entries.get(id)?.node.role, event.key);
      if (kindOfAction) { event.preventDefault(); send(id, kindOfAction, 0); }
    });
    element.addEventListener('input', () => setValue?.(id, element.textContent));
  };
  const parentElement = (node) => (node.parent && entries.has(node.parent) ? entries.get(node.parent).element : host);
  const reorder = (parent) => {
    const children = [...parent.children].sort((first, second) => entries.get(Number(first.dataset.id)).node.order - entries.get(Number(second.dataset.id)).node.order);
    children.forEach((child, index) => { if (parent.children[index] !== child) parent.insertBefore(child, parent.children[index] || null); });
  };
  const remove = (id) => {
    const entry = entries.get(id);
    if (!entry) return;
    entry.element.querySelectorAll('[data-id]').forEach((child) => entries.delete(Number(child.dataset.id)));
    entry.element.remove();
    entries.delete(id);
  };
  const upsert = (node) => {
    let entry = entries.get(node.id);
    if (!entry) {
      entry = { element: createElement(node.role), node };
      entry.element.dataset.id = String(node.id);
      connect(entry.element, node.id);
      entries.set(node.id, entry);
    }
    entry.node = node;
    const parent = parentElement(node);
    if (entry.element.parentElement !== parent) parent.append(entry.element);
    applyState(entry.element, node);
    place(entry.element, node.rect, state.scale);
    return parent;
  };
  canvas.addEventListener('mousedown', ({ offsetX, offsetY }) => {
    const [column, row] = [offsetX * state.scale, offsetY * state.scale];
    for (const { node: { role, flags, rect: [x, y, width, height] } } of entries.values()) {
      if (roles[role] === 'textbox' && !(flags & (flag.disabled | flag.readOnly)) && column - x < width && row - y < height && column >= x && row >= y) {
        textarea.readOnly = false;
        textarea.focus();
      }
    }
  });
  return {
    scale: (value) => { state.scale = value; alignHost(); entries.forEach(({ element, node }) => place(element, node.rect, value)); },
    apply: (bytes) => {
      alignHost();
      const nodes = decodeUpdate(bytes);
      const touched = new Set();
      nodes.forEach((node) => { if (node.flags & flag.removed) remove(node.id); else touched.add(upsert(node)); });
      touched.forEach(reorder);
      const focused = nodes.find((node) => node.flags & flag.focused);
      if (focused) [textarea, canvas].forEach((element) => element.setAttribute('aria-label', focused.name));
      if (focused) textarea.field = roles[focused.role] === 'textbox' && focused.rect;
    },
    destroy: () => host.remove(),
  };
}
