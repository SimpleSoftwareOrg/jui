import { a11yCovered, a11yParent, actionForKey, decodeUpdate, flag, roles } from './main.js';

const action = { focusAction: 1, activateAction: 2, longPress: 9 };
const textboxRole = 6;
const groupRole = 3;
const itemRole = 8;
const dialogRole = 12;
const menuRole = 16;
const menuItemRole = 17;
const rowRole = 28;
const chunkMs = 2;
const stillMs = 100;
const answerMs = 5000;
const still = { preventScroll: true };
const sameRect = (a, b) => !a || !b ? !a && !b : a.every((value, index) => value === b[index]);

const nameFromContent = new Set([1, 2, 8, 10, 11, 14, 17, 19, 20]);
const liveText = new Set([1, 10, 11]);
const valueIsText = new Set([6, 26, 31]);
const toldApart = new Set([6, 23, 24, 26, 31]);
const boxStyle = 'position:absolute;margin:0;padding:0;border:0;overflow:clip;color:transparent;pointer-events:none;white-space:pre';
const attributes = 'disabled readOnly required invalid busy hidden current multiline'.split(' ').map((name) => ['aria-' + name.toLowerCase(), flag[name]]);
const tristate = [['aria-checked', flag.checked, flag.hasChecked], ['aria-expanded', flag.expanded, flag.hasExpanded], ['aria-selected', flag.selected, flag.hasSelected]];

function toggle(element, name, value) {
  if (value) element.setAttribute(name, value); else element.removeAttribute(name);
}

function writeOwnText(element, text) {
  const own = [...element.childNodes].find((child) => child.nodeType === 3);
  if (own) own.data = text; else if (text) element.prepend(text);
}

// The name of a role in nameFromContent is the element's own text. Beside child elements only a text or a live region keeps it there (a
// screen reader announces a changed text, not a changed label); a button's or a link's name becomes its label, so it is not read twice.
// So does the name of a list item that can be pressed: Chrome takes none from the text of a list item. A field's value is its text, and only a
// slider and a progress bar say `aria-valuetext`: the value of any other role goes into its name.
function applyName(element, { name, value, role, flags, description }) {
  const parent = element.children.length;
  const live = liveText.has(role);
  const content = (parent || (role === itemRole && flags & flag.focusable) ? liveText : nameFromContent).has(role);
  const said = toldApart.has(role) || !value ? name : name ? `${name} ${value}` : value;
  const shown = valueIsText.has(role) ? value : content ? said : '';
  if (parent) writeOwnText(element, shown); else if (element.textContent !== shown && document.activeElement !== element) element.textContent = shown;
  // An alert or a status that is a stop of its own (a toast) needs both: the text is what is announced, the label what the stop is called
  const label = (!content || (live && flags & flag.focusable)) && said;
  toggle(element, 'aria-label', label);
  // Chrome leaves the words of a group out of the name of the button around it, so what only holds others together is none
  if (role === groupRole) toggle(element, 'role', (label || description) && 'group');
}

function applyState(element, node) {
  const { flags, value, role, description } = node;
  attributes.forEach(([attribute, bit]) => toggle(element, attribute, flags & bit && 'true'));
  tristate.forEach(([attribute, on, has]) => toggle(element, attribute, flags & has && String(!!(flags & on))));
  [
    ['description', description],
    ['roledescription', flags & flag.protected && 'protected text'],
    ['live', flags & flag.liveAssertive ? 'assertive' : flags & flag.livePolite && 'polite'],
    ['valuetext', role !== textboxRole && value],
  ].forEach(([name, on]) => toggle(element, 'aria-' + name, on));
  if (flags & flag.mixed) toggle(element, 'aria-checked', 'mixed');
  toggle(element, 'tabindex', flags & flag.focusable && '-1');
  toggle(element, 'contenteditable', role === textboxRole && !(flags & flag.shortened) && 'plaintext-only');
  applyName(element, node);
}

function applyPosition(element, { flags, role, position: [row, rows, column, columns, level] }) {
  const set = (target, values) => Object.entries(values).forEach(([name, word]) => toggle(target, 'aria-' + name, word));
  const parent = element.parentElement;
  const owner = parent.closest('[tabindex]');
  const grid = role > 27 && role < 31 && parent.closest('[role=grid]');
  set(element, grid ? { rowindex: row, colindex: column, level } : { posinset: row, setsize: rows, level });
  // A cell knows its column only: the rows are counted by the entry of a row.
  if (grid) set(grid, { ...(role === rowRole && { rowcount: rows }), colcount: columns });
  if (owner && (flags & flag.active || owner.getAttribute('aria-activedescendant') === element.id)) toggle(owner, 'aria-activedescendant', flags & flag.active && element.id);
}

function place(element, [x, y, width, height], scale, [left, top] = [0, 0]) {
  Object.assign(element.style, { left: `${(x - left) / scale}px`, top: `${(y - top) / scale}px`, width: `${Math.max(1, width / scale)}px`, height: `${Math.max(1, height / scale)}px` });
}

function createElement(role) {
  const element = document.createElement(role === 1 ? 'span' : 'div');
  if (roles[role]) element.setAttribute('role', roles[role]);
  element.style.cssText = boxStyle;
  return element;
}

export function createA11y(canvas, send, editor, setValue, keys, boxOf = [() => canvas.getBoundingClientRect(), () => {}], told = () => {}) {
  const [getBox, resetBox] = boxOf;
  const listen = (target, type, call, opt) => target.addEventListener(type, call, opt);
  const host = document.createElement('div');
  host.setAttribute('data-jui-a11y', '');
  host.style.cssText = boxStyle + ';position:fixed;contain:strict';
  canvas.after(host);
  keys?.(host);
  for (const type of ['keydown', 'click']) listen(host, type, () => { state.leads = 1; }, true);
  const entries = new Map();
  const entryOf = (element) => entries.get(+element?.dataset.id);
  const pending = new Map();
  const unmount = new Map();
  const queued = () => unmount.size || pending.size;
  const textboxes = new Set();
  const state = { mirrorScale: 1 };
  let watcher;
  let chunkTimer = 0;
  let moving = false;
  let telling = false;
  let lastCovered = false;
  let lastAriaLabel;
  let scaleDirty = false;
  let hostRect;
  const overlayRole = (role) => role === dialogRole || role === menuRole || role === menuItemRole;
  const watchRole = (role) => role === dialogRole || role === menuItemRole;
  const arm = () => {
    watcher = watcher?.destroy();
    entries.forEach(({ a11yNode: { role } }, id) => {
      if (self.CloseWatcher && watchRole(role)) {
        watcher ||= new CloseWatcher();
        watcher.onclose = () => arm(send(id, 6, 0));
      }
    });
  };
  editor.nodeFocused = () => entries.get(state.focusedId)?.a11yNode.flags & flag.focused;
  // Only the core knows where a Tab goes, and it answers a frame later or more. If the next control here is an obscured field, the password input
  // takes the keys at once, or the first letters would go into the textarea (#1916). Older answers do not count any more, and if this one says
  // something else, it puts the element right. Past the last control nothing is next, or the first one where Tab goes round.
  editor.ahead = (tab) => {
    if (queued()) drain(Infinity);
    const stops = [...host.querySelectorAll('[tabindex]')];
    if (tab > 1) stops.reverse();
    state.nextStop = stops[stops.indexOf(editor.waitsUntil ? state.nextStop : editor.nodeFocused() && entries.get(state.focusedId).ownElement) + 1] || stops[editor.tabRound - 1];
    if (state.nextStop?.getAttribute('aria-roledescription')) editor.takeInput(1);
  };
  const away = () => !host.contains(document.activeElement);
  const alignHost = () => {
    const rect = getBox();
    const next = [rect.x, rect.y, rect.width, rect.height];
    if (!sameRect(hostRect, next)) place(host, hostRect = next, 1);
  };
  const answer = (event, id, kindOfAction) => {
    event.preventDefault();
    event.stopPropagation();
    send(id, kindOfAction, 0);
  };
  const connect = (element, id) => {
    element.id = `jui-node-${id}`;
    const live = () => entries.get(id);
    listen(element, 'click', (event) => live() && answer(event, id, action.activateAction));
    listen(element, 'focus', () => {
      const entry = live();
      if (!entry) return;
      if (element.isContentEditable) getSelection().selectAllChildren(element);
      else if (entry.a11yNode.role === textboxRole) canvas.focus(still);
      if (state.leads > 1) return;
      state.leads = 0;
      send(id, action.focusAction, 0);
    });
    listen(element, 'contextmenu', (event) => live() && answer(event, id, action.longPress));
    listen(element, 'keydown', (event) => {
      const node = event.target === element && live()?.a11yNode;
      if (!node) return;
      // A grid that counts its rows and a log read on by the rows they tell (#1677); every other control gets Page Up and Page Down itself.
      const readsOn = roles[node.role] === 'log' || element.hasAttribute('aria-rowcount');
      const kindOfAction = actionForKey(node.role, event.key, readsOn ? 0 : node.flags);
      if (kindOfAction) answer(event, id, kindOfAction);
    });
    listen(element, 'input', (event) => { event.stopPropagation(); if (live()) setValue?.(id, element.textContent); });
  };
  // A dialog stands beside the page: inside the button that opened it, its words would be the button's too.
  const parentElement = ({ parent, role }) => {
    const above = parent && entries.get(parent)?.ownElement;
    return !above || (role === dialogRole && above.closest('[role=button]')) ? host : above;
  };
  const placeEntry = ({ ownElement: element, a11yNode: node }) => place(element, node.rect, state.mirrorScale, entryOf(element.parentElement)?.a11yNode.rect);
  const rankIn = (parent, child) => {
    const node = entryOf(child)?.a11yNode;
    return [parent === host && node && entries.get(node.parent) ? 1 : 0, node?.order ?? 0];
  };
  const compareRank = (first, second) => first[0] - second[0] || first[1] - second[1];
  const placeInParent = (parent, element) => {
    const mine = rankIn(parent, element);
    const prev = element.previousElementSibling;
    const next = element.nextElementSibling;
    if ((!prev || compareRank(rankIn(parent, prev), mine) <= 0) && (!next || compareRank(mine, rankIn(parent, next)) <= 0)) return;
    for (const child of parent.children) {
      if (child !== element && compareRank(mine, rankIn(parent, child)) < 0) return parent.insertBefore(element, child);
    }
    parent.append(element);
  };
  const removeElement = (element) => {
    element.querySelectorAll('[data-id]').forEach((child) => {
      const live = entryOf(child);
      if (live?.ownElement === child && entryOf(child.parentElement)?.ownElement !== child.parentElement) {
        host.append(child);
        placeEntry(live);
      }
    });
    const owner = entryOf(element.parentElement);
    element.remove();
    if (owner) applyName(owner.ownElement, owner.a11yNode);
  };
  const dropSubtree = (rootId, children) => {
    const gone = new Set([rootId]);
    for (const current of gone) {
      for (const childId of children.get(current) || []) {
        const child = pending.get(childId) || entries.get(childId)?.a11yNode;
        if (!gone.has(childId) && child && a11yParent(pending, child, entries) === current) gone.add(childId);
      }
    }
    return gone;
  };
  const build = ({ id, role }) => {
    const element = createElement(role);
    element.dataset.id = id;
    connect(element, id);
    return element;
  };
  const upsert = (node) => {
    let entry = entries.get(node.id);
    const prior = entry?.a11yNode;
    if (!entry) {
      const stale = unmount.get(node.id);
      if (stale) { unmount.delete(node.id); removeElement(stale); }
      entries.set(node.id, entry = { ownElement: build(node), a11yNode: node });
    } else if (prior.role !== node.role) {
      const element = build(node);
      element.append(...entry.ownElement.childNodes);
      entry.ownElement.replaceWith(element);
      entry.ownElement = element;
    }
    entry.a11yNode = node;
    textboxes[node.role === textboxRole ? 'add' : 'delete'](node.id);
    const parent = parentElement(node);
    const reparented = entry.ownElement.parentElement !== parent;
    if (reparented) {
      parent.append(entry.ownElement);
      const owner = entries.get(node.parent);
      if (owner) applyName(owner.ownElement, owner.a11yNode);
    }
    applyState(entry.ownElement, node);
    if ((node.flags | prior?.flags) & (flag.positioned | flag.active)) applyPosition(entry.ownElement, node);
    const moved = !prior || !sameRect(prior.rect, node.rect);
    if (moved || reparented || prior.role !== node.role) placeEntry(entry);
    if (prior && moved) {
      for (const child of entry.ownElement.children) {
        const kid = entryOf(child);
        if (kid) placeEntry(kid);
      }
    }
    if (!prior || reparented || prior.order !== node.order || (parent === host && prior.parent !== node.parent)) placeInParent(parent, entry.ownElement);
  };
  const urgentNode = (node, prior) => !!(
    ((node.flags | prior?.flags) & flag.protected)
    || ((node.flags ^ prior?.flags) & flag.focused)
    || (node.id === state.focusedId && (!prior || node.role === textboxRole || ((node.flags ^ prior.flags) & ~flag.positioned) || ['role', 'parent', 'name', 'value', 'description'].some((key) => node[key] !== prior[key])))
    || overlayRole(node.role) || overlayRole(prior?.role)
    || editor.waitsUntil
  );
  const finishFocus = (focused, covered, held, forcePlace) => {
    if (focused) {
      if (focused.name !== lastAriaLabel) {
        lastAriaLabel = focused.name;
        [editor.element, canvas].forEach((element) => element.setAttribute('aria-label', focused.name));
      }
      state.focusedId = focused.id;
    }
    const field = entries.get(state.focusedId);
    const isCovered = covered ?? (field && a11yCovered(entries, field.a11yNode));
    const nextRect = field?.a11yNode.flags & flag.focused && roles[field.a11yNode.role] === 'textbox' && !isCovered && field.a11yNode.rect;
    const rectChanged = !sameRect(editor.fieldRect, nextRect);
    editor.fieldRect = nextRect;
    if (forcePlace || rectChanged) editor.place?.();
    // After a key or a click on the mirror the browser's focus goes where the core's goes, and to the canvas when its element is gone (#1630).
    // Not after a focus that assistive technology set (0): the core may still answer the one before it.
    if (held && (away() || focused && state.leads)) {
      state.leads = 2;
      field?.ownElement.focus(still);
      if (away()) canvas.focus(still);
      state.leads = 1;
    }
  };
  // While a finger is down or the page glides, what waits is taken up once nothing has moved for `stillMs`: a finger may rest on the page for long.
  const plan = (wait) => {
    clearTimeout(chunkTimer);
    chunkTimer = queued() || telling ? setTimeout(() => drain(chunkMs, true), wait) : 0;
  };
  const drain = (budget = chunkMs, late = false) => {
    chunkTimer = 0;
    alignHost();
    if (scaleDirty) { scaleDirty = false; entries.forEach(placeEntry); }
    const deadline = performance.now() + budget;
    let needArm = false;
    const take = (map, run) => {
      while (map.size && performance.now() < deadline) {
        const [id, value] = map.entries().next().value;
        map.delete(id);
        run(id, value);
      }
    };
    take(unmount, (id, element) => removeElement(element));
    take(pending, (id, node) => {
      if (watchRole(node.role) || watchRole(entries.get(id)?.a11yNode.role)) needArm = true;
      upsert(node);
    });
    if (needArm) arm();
    if (queued()) plan(0);
    else if (late) { telling = false; told(); }
  };
  const applyUrgentParent = (node, batchMap) => {
    const chain = [];
    for (let pid = node.parent; pid && !entries.has(pid);) {
      const pnode = batchMap.get(pid) || pending.get(pid);
      if (!pnode || (pnode.flags & flag.removed)) break;
      chain.push(pnode);
      batchMap.delete(pid);
      pending.delete(pid);
      pid = pnode.parent;
    }
    while (chain.length) upsert(chain.pop());
  };
  listen(canvas, 'mousedown', ({ offsetX, offsetY, timeStamp }) => {
    if (!moving && queued()) drain(Infinity);
    const [column, row] = [offsetX * state.mirrorScale, offsetY * state.mirrorScale];
    for (const id of textboxes) {
      const entry = entries.get(id);
      if (!entry) continue;
      const { flags, rect: [x, y, width, height] } = entry.a11yNode;
      if (!editor.caught && !(flags & (flag.disabled | flag.readOnly)) && column >= x && column < x + width && row >= y && row < y + height
        && !a11yCovered(entries, entry.a11yNode, [column, row, 1, 1])) {
        editor.takeInput(flags & flag.protected);
        editor.element.readOnly = false;
        editor.element.focus(still);
        // A Tab before the core answers counts from the pressed field, and waits for its answer (#1945).
        state.nextStop = entry.ownElement;
        editor.waitsUntil = timeStamp + answerMs;
      }
    }
  });
  return {
    applyScale: (value) => {
      state.mirrorScale = value;
      if (moving) scaleDirty = true;
      else { alignHost(); entries.forEach(placeEntry); }
    },
    setMoving: (next, wait = 0) => {
      const value = !!next;
      if (value === moving) return;
      moving = value;
      plan(moving ? stillMs : wait);
    },
    apply: (input) => {
      const raw = input instanceof Uint8Array;
      if (raw && !input.length) return resetBox(), alignHost(), editor.place?.();
      const nodes = raw ? decodeUpdate(input) : input.nodes;
      const batch = raw ? null : new Map();
      const urgent = [];
      let children, focused, held, needArm = false, needFocus = raw, removedNow = false;
      const addChild = (node) => node.parent && (children.get(node.parent) || children.set(node.parent, []).get(node.parent)).push(node.id);
      const buildChildren = () => {
        children = new Map();
        pending.forEach(addChild);
        entries.forEach((entry, id) => pending.has(id) || addChild(entry.a11yNode));
      };
      for (const node of nodes) {
        if (node.flags & flag.removed) {
          if (!children) buildChildren();
          const gone = dropSubtree(node.id, children);
          let immediate = raw || !moving || !!editor.waitsUntil;
          const detached = [];
          for (const key of gone) {
            pending.delete(key);
            batch?.delete(key);
            textboxes.delete(key);
            const entry = entries.get(key);
            if (!entry) continue;
            if (key === state.focusedId || overlayRole(entry.a11yNode.role) || (entry.a11yNode.flags & flag.protected)) immediate = true;
            if (watchRole(entry.a11yNode.role)) needArm = true;
            entries.delete(key);
            detached.push([key, entry.ownElement]);
          }
          if (immediate && detached.length) {
            held ??= !away();
            removedNow = true;
            for (const [, element] of detached) removeElement(element);
          } else {
            for (const [key, element] of detached) unmount.set(key, element);
          }
          if (state.focusedId && !entries.has(state.focusedId)) { editor.tab = 0; needFocus = true; }
        } else {
          pending.set(node.id, node);
          if (children) addChild(node);
          if (node.flags & flag.focused) focused = node;
          if (raw || urgentNode(node, entries.get(node.id)?.a11yNode)) urgent.push(node);
          else batch.set(node.id, node);
        }
      }
      if (focused && pending.get(focused.id) !== focused) focused = undefined;
      const liveUrgent = urgent.filter((node) => pending.get(node.id) === node);
      needFocus ||= !!focused || (!!state.focusedId && input.covered !== lastCovered);
      if (removedNow || liveUrgent.length || needFocus) {
        held ??= !away();
        alignHost();
        if (scaleDirty && liveUrgent.length) { scaleDirty = false; entries.forEach(placeEntry); }
      }
      for (const node of liveUrgent) {
        pending.delete(node.id);
        batch?.delete(node.id);
        if (batch) applyUrgentParent(node, batch);
        const prior = entries.get(node.id)?.a11yNode;
        if (watchRole(node.role) || watchRole(prior?.role)) needArm = true;
        if ((node.flags & flag.focused) || node.id === state.focusedId) needFocus = true;
        upsert(node);
      }
      if (needArm) arm();
      if (needFocus) {
        lastCovered = !!input.covered;
        finishFocus(focused, input.covered, held, raw);
      }
      if (moving) plan(stillMs);
      else if (queued() && !chunkTimer) drain();
    },
    tell: () => { telling = true; if (!chunkTimer) plan(0); },
    destroy: () => { clearTimeout(chunkTimer); chunkTimer = 0; pending.clear(); unmount.clear(); watcher?.destroy(); host.remove(); },
  };
}
