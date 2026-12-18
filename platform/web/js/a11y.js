export const flag = {
  disabled: 1, checked: 2, mixed: 4, expanded: 8, hasExpanded: 16, selected: 32, hasSelected: 64, focused: 128, focusable: 256,
  readOnly: 512, required: 1024, invalid: 2048, busy: 4096, hidden: 8192, removed: 16384, hasChecked: 32768, livePolite: 65536, liveAssertive: 131072,
};
export const action = { focus: 1, activate: 2, setValue: 3 };

const nodeWords = 11;
const wordBytes = 4;
const decoder = new TextDecoder();
const roles = [
  { tag: 'div' }, { tag: 'span' }, { tag: 'button' }, { tag: 'div', role: 'group' }, { tag: 'div', role: 'img' }, { tag: 'div', role: 'checkbox' },
  { tag: 'div', role: 'textbox' }, { tag: 'div', role: 'list' }, { tag: 'div', role: 'listitem' }, { tag: 'div', role: 'separator' },
  { tag: 'div', role: 'status' }, { tag: 'div', role: 'alert' }, { tag: 'div', role: 'dialog' }, { tag: 'div', role: 'tablist' }, { tag: 'div', role: 'tab' },
  { tag: 'div', role: 'tabpanel' }, { tag: 'div', role: 'menu' }, { tag: 'div', role: 'menuitem' }, { tag: 'nav' }, { tag: 'div', role: 'heading' },
  { tag: 'div', role: 'link' }, { tag: 'div', role: 'radio' }, { tag: 'div', role: 'switch' }, { tag: 'div', role: 'slider' }, { tag: 'div', role: 'progressbar' },
  { tag: 'div', role: 'tooltip' },
];
const textRoles = new Set([1, 2, 10, 11, 14, 17, 19, 20]);
const valueRoles = new Set([6]);
const hostStyle = { position: 'fixed', margin: '0', padding: '0', border: '0', overflow: 'hidden', pointerEvents: 'none' };
const nodeStyle = { position: 'absolute', margin: '0', padding: '0', border: '0', overflow: 'hidden', color: 'transparent', background: 'transparent',
  font: '12px sans-serif', pointerEvents: 'none', whiteSpace: 'pre', outline: 'none' };

export function decodeUpdate(bytes) {
  const words = new Int32Array(bytes.buffer.slice(bytes.byteOffset, bytes.byteOffset + (bytes.length & ~3)));
  const unsigned = new Uint32Array(words.buffer);
  const nodes = [];
  let at = 1;
  for (let index = 0; index < unsigned[0] && at + nodeWords <= words.length; index++) {
    const nameLength = unsigned[at + 9];
    const valueLength = unsigned[at + 10];
    const text = at * wordBytes + nodeWords * wordBytes;
    nodes.push({ id: unsigned[at], parent: unsigned[at + 1], order: unsigned[at + 2], role: unsigned[at + 3], flags: unsigned[at + 4],
      rect: [words[at + 5], words[at + 6], words[at + 7], words[at + 8]],
      name: decoder.decode(bytes.subarray(text, text + nameLength)), value: decoder.decode(bytes.subarray(text + nameLength, text + nameLength + valueLength)) });
    at += nodeWords + Math.ceil((nameLength + valueLength) / wordBytes);
  }
  return nodes;
}

function describe(role) {
  return roles[role] || roles[0];
}

function createElement(node) {
  const { tag, role } = describe(node.role);
  const element = document.createElement(tag);
  if (role) element.setAttribute('role', role);
  Object.assign(element.style, nodeStyle);
  return element;
}

function setBoolean(element, name, on, when = true) {
  if (when) element.setAttribute(name, on ? 'true' : 'false'); else element.removeAttribute(name);
}

function applyState(element, node) {
  const { flags } = node;
  setBoolean(element, 'aria-disabled', flags & flag.disabled, flags & flag.disabled);
  setBoolean(element, 'aria-checked', flags & flag.checked, flags & (flag.hasChecked | flag.mixed));
  if (flags & flag.mixed) element.setAttribute('aria-checked', 'mixed');
  setBoolean(element, 'aria-expanded', flags & flag.expanded, flags & flag.hasExpanded);
  setBoolean(element, 'aria-selected', flags & flag.selected, flags & flag.hasSelected);
  setBoolean(element, 'aria-readonly', flags & flag.readOnly, flags & flag.readOnly);
  setBoolean(element, 'aria-required', flags & flag.required, flags & flag.required);
  setBoolean(element, 'aria-invalid', flags & flag.invalid, flags & flag.invalid);
  setBoolean(element, 'aria-busy', flags & flag.busy, flags & flag.busy);
  setBoolean(element, 'aria-hidden', flags & flag.hidden, flags & flag.hidden);
  if (flags & (flag.livePolite | flag.liveAssertive)) element.setAttribute('aria-live', flags & flag.liveAssertive ? 'assertive' : 'polite');
  else element.removeAttribute('aria-live');
  if (flags & flag.focusable) element.tabIndex = -1; else element.removeAttribute('tabindex');
}

function applyText(element, node) {
  const kind = node.role;
  const named = textRoles.has(kind);
  if (valueRoles.has(kind)) {
    element.textContent = node.value;
    if (node.name) element.setAttribute('aria-label', node.name); else element.removeAttribute('aria-label');
  } else if (named) {
    element.textContent = node.name;
    element.removeAttribute('aria-label');
  } else if (node.name) element.setAttribute('aria-label', node.name); else element.removeAttribute('aria-label');
  if (node.value && !valueRoles.has(kind)) element.setAttribute('aria-valuetext', node.value); else element.removeAttribute('aria-valuetext');
}

function place(element, rect, scale) {
  const [x, y, width, height] = rect;
  Object.assign(element.style, { left: `${x / scale}px`, top: `${y / scale}px`, width: `${Math.max(1, width / scale)}px`, height: `${Math.max(1, height / scale)}px` });
}

export function createA11y(canvas, send, textarea) {
  const host = document.createElement('div');
  host.setAttribute('data-jui-a11y', '');
  Object.assign(host.style, hostStyle);
  canvas.after(host);
  canvas.setAttribute('aria-hidden', 'true');
  const entries = new Map();
  const state = { scale: 1, focused: 0 };
  const alignHost = () => {
    const box = canvas.getBoundingClientRect();
    Object.assign(host.style, { left: `${box.left}px`, top: `${box.top}px`, width: `${box.width}px`, height: `${box.height}px` });
  };
  const emit = (id, kindOfAction, argument = 0) => send(id, kindOfAction, argument);
  const connect = (element, id) => {
    element.id = `jui-node-${id}`;
    element.addEventListener('click', (event) => { event.preventDefault(); emit(id, action.activate); });
    element.addEventListener('focus', () => emit(id, action.focus));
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
      entry = { element: createElement(node), node };
      entry.element.dataset.id = String(node.id);
      connect(entry.element, node.id);
      entries.set(node.id, entry);
    }
    entry.node = node;
    const parent = parentElement(node);
    if (entry.element.parentElement !== parent) parent.append(entry.element);
    applyState(entry.element, node);
    applyText(entry.element, node);
    place(entry.element, node.rect, state.scale);
    return parent;
  };
  const follow = (nodes) => {
    const focused = nodes.find((node) => node.flags & flag.focused);
    if (!focused) return;
    state.focused = focused.id;
    textarea.setAttribute('aria-label', focused.name);
  };
  return {
    host,
    scale: (value) => { state.scale = value; alignHost(); entries.forEach(({ element, node }) => place(element, node.rect, value)); },
    apply: (bytes) => {
      alignHost();
      const nodes = decodeUpdate(bytes);
      const touched = new Set();
      nodes.forEach((node) => { if (node.flags & flag.removed) remove(node.id); else touched.add(upsert(node)); });
      touched.forEach(reorder);
      follow(nodes);
    },
    count: () => entries.size,
    destroy: () => { host.remove(); canvas.removeAttribute('aria-hidden'); },
  };
}
