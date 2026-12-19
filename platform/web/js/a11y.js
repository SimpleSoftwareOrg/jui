import { editable } from './input.js';

const flagNames = ['disabled', 'checked', 'mixed', 'expanded', 'hasExpanded', 'selected', 'hasSelected', 'focused', 'focusable', 'readOnly', 'required',
  'invalid', 'busy', 'hidden', 'removed', 'hasChecked', 'livePolite', 'liveAssertive', 'current'];
export const flag = Object.fromEntries(flagNames.map((name, index) => [name, 1 << index]));
const action = { focus: 1, activate: 2, longPress: 9 };
const textboxRole = 6;
const sliderRole = 23;
const stepKeys = { ArrowUp: 4, ArrowRight: 4, ArrowDown: 5, ArrowLeft: 5 };
const keyActions = { Escape: 6, PageDown: 7, PageUp: 8 };

export const actionForKey = (role, key) => (role === sliderRole && stepKeys[key]) || keyActions[key] || 0;

const nodeWords = 11;
const decoder = new TextDecoder();
const roles = [0, 0, 'button', 'group', 'img', 'checkbox', 'textbox', 'list', 'listitem', 'separator', 'status', 'alert', 'dialog', 'tablist', 'tab',
  'tabpanel', 'menu', 'menuitem', 'navigation', 'heading', 'link', 'radio', 'switch', 'slider', 'progressbar', 'tooltip', 'textbox'];
const nameFromContent = new Set([1, 2, 10, 11, 14, 17, 19, 20]);
const boxStyle = { position: 'absolute', margin: '0', padding: '0', border: '0', overflow: 'hidden', color: 'transparent', pointerEvents: 'none', whiteSpace: 'pre' };
const attributes = [['aria-disabled', flag.disabled], ['aria-readonly', flag.readOnly], ['aria-required', flag.required], ['aria-invalid', flag.invalid],
  ['aria-busy', flag.busy], ['aria-hidden', flag.hidden], ['aria-current', flag.current]];
const tristate = [['aria-checked', flag.checked, flag.hasChecked], ['aria-expanded', flag.expanded, flag.hasExpanded], ['aria-selected', flag.selected, flag.hasSelected]];

export function decodeUpdate(bytes) {
  const words = new Int32Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + (bytes.length & ~3)));
  const nodes = [];
  let at = 1;
  for (let index = 0; index < words[0] && at + nodeWords <= words.length; index++) {
    const [id, parent, order, role, flags, ...rect] = words.subarray(at, at + 9);
    const text = (at + nodeWords) * 4;
    const [nameLength, valueLength] = words.subarray(at + 9, at + nodeWords);
    nodes.push({ id, parent, order, role, flags, rect, name: decoder.decode(bytes.subarray(text, text + nameLength)),
      value: decoder.decode(bytes.subarray(text + nameLength, text + nameLength + valueLength)) });
    at += nodeWords + Math.ceil((nameLength + valueLength) / 4);
  }
  return nodes;
}

function toggle(element, name, value) {
  if (value === null) element.removeAttribute(name); else element.setAttribute(name, value);
}

function applyState(element, { flags, name, value, role }) {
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
  canvas.setAttribute('aria-hidden', 'true');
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
      if (roles[role] === 'textbox' && !(flags & (flag.disabled | flag.readOnly)) && column - x < width && row - y < height && column >= x && row >= y) editable(textarea, true);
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
      if (focused) textarea.setAttribute('aria-label', focused.name);
    },
    destroy: () => { host.remove(); canvas.removeAttribute('aria-hidden'); },
  };
}
