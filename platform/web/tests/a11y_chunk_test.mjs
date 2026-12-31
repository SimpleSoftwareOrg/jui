import assert from 'node:assert/strict';

globalThis.self = { document: {} };
const { flag, roles } = await import('../js/main.js');
const { createA11y } = await import('../js/a11y.js');
const { runCommands } = await import('../js/render_host.js');

function encodeNodes(nodes) {
  const encoder = new TextEncoder();
  const parts = nodes.map((node) => {
    const name = encoder.encode(node.name || '');
    const value = encoder.encode(node.value || '');
    const description = encoder.encode(node.description || '');
    const position = node.position || [];
    const start = (12 + position.length) * 4;
    const bytes = new Uint8Array(start + Math.ceil((name.length + value.length + description.length) / 4) * 4);
    const view = new DataView(bytes.buffer);
    [node.id, node.parent, node.order, node.role, node.flags, ...node.rect, name.length, value.length, description.length, ...position]
      .forEach((word, index) => view.setInt32(index * 4, word, true));
    bytes.set(name, start);
    bytes.set(value, start + name.length);
    bytes.set(description, start + name.length + value.length);
    return bytes;
  });
  const out = new Uint8Array(4 + parts.reduce((sum, part) => sum + part.length, 0));
  new DataView(out.buffer).setUint32(0, nodes.length, true);
  parts.reduce((at, part) => { out.set(part, at); return at + part.length; }, 4);
  return out;
}

{
  const memory = new WebAssembly.Memory({ initial: 1 });
  const posted = [];
  const commands = [];
  const state = {
    memory,
    post: (message) => posted.push(message),
    exports: {
      jui_web_commands: () => 4096,
      jui_web_commands_take: () => commands.splice(0).length,
    },
  };
  const sendUpdate = (nodes) => {
    const bytes = encodeNodes(nodes);
    new Uint8Array(memory.buffer, 0, bytes.length).set(bytes);
    new Uint32Array(memory.buffer, 4096, 5).set([9, 0, bytes.length, 0, 0]);
    commands.push(1);
    posted.length = 0;
    runCommands(state);
    return posted.slice();
  };

  const buttonRole = roles.indexOf('button');
  const textboxRole = roles.indexOf('textbox');
  const dialogRole = roles.indexOf('dialog');
  const base = [
    { id: 1, parent: 0, order: 0, role: textboxRole, flags: flag.focused | flag.focusable, rect: [0, 0, 100, 30], name: 'Name' },
    { id: 2, parent: 0, order: 1, role: buttonRole, flags: flag.focusable, rect: [0, 40, 100, 30], name: 'Go' },
    { id: 3, parent: 2, order: 0, role: 1, flags: 0, rect: [0, 40, 50, 20], name: 'Child' },
  ];
  const first = sendUpdate(base);
  assert.equal(first.length, 1);
  assert.ok(Array.isArray(first[0].nodes), 'worker posts decoded nodes instead of raw bytes');
  assert.equal(first[0].nodes.length, 3);
  assert.equal(first[0].covered, false);

  assert.equal(sendUpdate(base).length, 0, 'worker skips unchanged a11y update');

  const moved = sendUpdate([{ ...base[1], rect: [0, 45, 100, 30] }]);
  assert.equal(moved.length, 1);
  assert.deepEqual(moved[0].nodes.map(({ id }) => id), [2], 'worker sends only the node that changed');

  const covered = sendUpdate([{ id: 4, parent: 0, order: 2, role: dialogRole, flags: 0, rect: [10, 10, 40, 40], name: 'Pop' }]);
  assert.equal(covered[0].covered, true, 'worker computes field covered state');

  const uncovered = sendUpdate([{ id: 4, parent: 0, order: 2, role: dialogRole, flags: flag.removed, rect: [0, 0, 0, 0], name: '' }]);
  assert.equal(uncovered[0].covered, false, 'worker clears covered state when overlay is removed');

  sendUpdate([{ id: 5, parent: 2, order: 0, role: dialogRole, flags: 0, rect: [0, 0, 10, 10], name: 'Modal' }]);
  sendUpdate([{ id: 2, parent: 0, order: 1, role: buttonRole, flags: flag.removed, rect: [0, 0, 0, 0], name: '' }]);
  assert.equal(sendUpdate([{ id: 5, parent: 2, order: 0, role: dialogRole, flags: 0, rect: [0, 0, 10, 10], name: 'Modal' }]).length, 0,
    'dialog reparented out of button stays tracked after button removal');
  console.log('ok   worker decodes, diffs and computes covered state for a11y updates');
}

{
  let fakeNow = 0;
  let tickCost = 0;
  let timers = [];
  let created = 0;
  let watchers = 0;
  const realNow = performance.now.bind(performance);
  const realSetTimeout = globalThis.setTimeout;
  const realClearTimeout = globalThis.clearTimeout;
  const realDocument = globalThis.document;
  const realCloseWatcher = globalThis.CloseWatcher;
  const realGetSelection = globalThis.getSelection;
  const realSelf = globalThis.self;
  const realMatchMedia = globalThis.matchMedia;

  function makeNode(tag) {
    const attrs = new Map();
    const listeners = new Map();
    const node = {
      tagName: tag.toUpperCase(),
      nodeType: 1,
      style: {},
      dataset: {},
      children: [],
      childNodes: [],
      parentElement: null,
      id: '',
      textContent: '',
      isContentEditable: false,
      addEventListener(type, fn, capture) {
        const list = listeners.get(type) || [];
        list.push({ fn, capture: !!capture });
        listeners.set(type, list);
      },
      dispatch(type, event = {}) {
        for (const { fn } of [...(listeners.get(type) || [])]) fn({ target: node, preventDefault() {}, stopPropagation() {}, ...event });
      },
      setAttribute(name, value) { fakeNow += tickCost; attrs.set(name, String(value)); },
      getAttribute(name) { return attrs.has(name) ? attrs.get(name) : null; },
      hasAttribute(name) { return attrs.has(name); },
      removeAttribute(name) { attrs.delete(name); },
      getBoundingClientRect: () => ({ x: 0, y: 0, left: 0, top: 0, width: 390, height: 844 }),
      append(...items) {
        for (const item of items) {
          if (typeof item === 'string') {
            node.childNodes.push({ nodeType: 3, data: item });
            continue;
          }
          if (item.parentElement) item.parentElement.removeChild(item);
          item.parentElement = node;
          node.children.push(item);
          node.childNodes.push(item);
        }
      },
      prepend(item) { node.childNodes.unshift(typeof item === 'string' ? { nodeType: 3, data: item } : item); },
      insertBefore(item, ref) {
        if (item.parentElement) item.parentElement.removeChild(item);
        item.parentElement = node;
        const idx = ref ? node.children.indexOf(ref) : node.children.length;
        node.children.splice(idx < 0 ? node.children.length : idx, 0, item);
        node.childNodes = node.children.slice();
      },
      removeChild(item) {
        const idx = node.children.indexOf(item);
        if (idx >= 0) node.children.splice(idx, 1);
        const cidx = node.childNodes.indexOf(item);
        if (cidx >= 0) node.childNodes.splice(cidx, 1);
        item.parentElement = null;
      },
      remove() { node.parentElement?.removeChild(node); },
      after() {},
      replaceWith(next) {
        const parent = node.parentElement;
        if (!parent) return;
        const idx = parent.children.indexOf(node);
        if (idx >= 0) parent.children[idx] = next;
        const cidx = parent.childNodes.indexOf(node);
        if (cidx >= 0) parent.childNodes[cidx] = next;
        next.parentElement = parent;
        node.parentElement = null;
      },
      contains(other) {
        for (let cur = other; cur; cur = cur.parentElement) if (cur === node) return true;
        return false;
      },
      closest(selector) {
        for (let cur = node; cur; cur = cur.parentElement) {
          if (selector === '[tabindex]' && cur.hasAttribute('tabindex')) return cur;
          if (selector === '[role=grid]' && cur.getAttribute('role') === 'grid') return cur;
          if (selector === '[role=button]' && cur.getAttribute('role') === 'button') return cur;
        }
        return null;
      },
      querySelectorAll(selector) {
        const out = [];
        const walk = (el, deep) => {
          for (const child of el.children) {
            if (selector === '[tabindex]' && child.hasAttribute('tabindex')) out.push(child);
            if (selector === '[data-id]' && child.dataset.id !== undefined) out.push(child);
            if (selector === ':scope>[data-id]' && child.dataset.id !== undefined) out.push(child);
            if (deep) walk(child, true);
          }
        };
        walk(node, selector !== ':scope>[data-id]');
        return out;
      },
      focus() {},
    };
    return node;
  }

  let nextTimerId = 1;
  performance.now = () => fakeNow;
  globalThis.setTimeout = (fn, wait) => {
    const id = nextTimerId++;
    timers.push({ id, fn, wait });
    return id;
  };
  globalThis.clearTimeout = (id) => { timers = timers.filter((entry) => entry.id !== id); };
  globalThis.CloseWatcher = class FakeWatcher {
    constructor() { watchers++; }
    destroy() { watchers--; }
  };
  globalThis.getSelection = () => ({ selectAllChildren() {} });
  globalThis.matchMedia = () => ({ matches: false });
  globalThis.document = {
    activeElement: null,
    createElement(tag) { created++; return makeNode(tag); },
  };
  globalThis.self = { CloseWatcher: globalThis.CloseWatcher };

  try {
    const sent = [];
    const values = [];
    let hostRef;
    const canvas = makeNode('canvas');
    canvas.after = (el) => { hostRef = el; };
    const editor = { element: makeNode('textarea'), word: 0, takeInput(masked) { editor.masked = masked; } };
    const a11y2 = createA11y(canvas, (...args) => sent.push(args), editor, (...args) => values.push(args));
    const buttonRole = roles.indexOf('button');
    const groupRole = roles.indexOf('group');
    const dialogRole = roles.indexOf('dialog');
    const menuItemRole = roles.indexOf('menuitem');
    const textboxRole = roles.indexOf('textbox');
    const comboboxRole = roles.indexOf('combobox');
    const makeRow = (id, order = id, name = `Row ${id}`, y = id * 20, flags = flag.focusable) => ({
      id, parent: 0, order, role: buttonRole, flags, rect: [0, y, 200, 20], position: [], name, value: '', description: '',
    });

    const initial = [makeRow(1), makeRow(2)];
    a11y2.apply({ nodes: initial, focused: 0, covered: false });
    const findNode = (id) => {
      const find = (el) => {
        if (el.id === `jui-node-${id}`) return el;
        for (const child of el.children) { const hit = find(child); if (hit) return hit; }
        return null;
      };
      return find(hostRef);
    };

    const gone = findNode(1);
    assert.ok(gone);
    a11y2.apply({ nodes: [{ ...makeRow(1), flags: flag.removed }], focused: 0, covered: false });
    assert.equal(findNode(1), null, 'removed node leaves the DOM immediately');
    sent.length = 0;
    values.length = 0;
    gone.dispatch('click');
    gone.dispatch('focus');
    gone.dispatch('contextmenu');
    gone.dispatch('keydown', { key: 'Enter' });
    gone.dispatch('input');
    assert.deepEqual([sent.length, values.length], [0, 0], 'events on a removed node never reach the core');

    tickCost = 0.8;
    fakeNow = 0;
    const bulk = Array.from({ length: 20 }, (_, index) => makeRow(100 + index));
    a11y2.apply({ nodes: bulk, focused: 0, covered: false });
    const firstChunkCount = hostRef.children.filter((el) => Number(el.dataset.id) >= 100).length;
    assert.ok(firstChunkCount > 0 && firstChunkCount < 20, `expected chunked apply, got ${firstChunkCount} of 20`);
    let maxChunkMs = 0;
    for (let guard = 0; guard < 100 && timers.length; guard++) {
      const due = timers.splice(0);
      const start = fakeNow;
      due.forEach(({ fn }) => fn());
      maxChunkMs = Math.max(maxChunkMs, fakeNow - start);
    }
    assert.ok(maxChunkMs <= 4, `expected each chunk <= 4 ms, saw ${maxChunkMs.toFixed(2)} ms`);
    assert.equal(timers.length, 0, 'no timer left once chunked updates drain');
    assert.equal(hostRef.children.filter((el) => Number(el.dataset.id) >= 100).length, 20);

    tickCost = 0;
    a11y2.setMoving(true);
    const createdBefore = created;
    const node2El = findNode(2);
    assert.ok(node2El);
    a11y2.apply({ nodes: [
      makeRow(201, 201, 'Deferred', 10),
      { ...makeRow(2), flags: flag.removed },
      makeRow(202, 202, 'Focused', 30, flag.focused | flag.focusable),
      { id: 203, parent: 0, order: 203, role: dialogRole, flags: 0, rect: [0, 0, 100, 100], position: [], name: 'Ask', value: '', description: '' },
      { id: 204, parent: 0, order: 204, role: menuItemRole, flags: 0, rect: [0, 0, 100, 40], position: [], name: 'Move', value: '', description: '' },
    ], focused: 202, covered: false });
    sent.length = 0;
    values.length = 0;
    node2El.dispatch('click');
    node2El.dispatch('focus');
    node2El.dispatch('contextmenu');
    node2El.dispatch('keydown', { key: 'Enter' });
    node2El.dispatch('input');
    assert.deepEqual([sent.length, values.length], [0, 0], 'logically removed node ignores events while moving');
    assert.ok(findNode(2), 'non-urgent removed row defers DOM removal while moving');
    assert.ok(findNode(202), 'focused node is applied immediately while moving');
    assert.equal(editor.element.getAttribute('aria-label'), 'Focused');
    assert.ok(findNode(203), 'dialog is applied immediately while moving');
    assert.ok(watchers > 0, 'CloseWatcher is armed immediately for dialog while moving');
    assert.ok(findNode(204), 'menuitem is applied immediately while moving');
    assert.equal(findNode(201), null, 'non-urgent row is deferred while moving');
    assert.deepEqual(timers.map(({ wait }) => wait), [100], 'while moving the rest waits until nothing has moved for 100 ms');

    for (let step = 1; step <= 10; step++) {
      a11y2.apply({ nodes: [makeRow(201, 201, 'Deferred', 10 + step)], focused: 202, covered: false });
    }
    const createdWhileMoving = created;
    assert.deepEqual(timers.map(({ wait }) => wait), [100], 'each move puts the rest off anew, with one timer');
    // The finger rests on the page: the mirror catches up without its being lifted, and the next move holds it again.
    timers.splice(0).forEach(({ fn }) => fn());
    assert.equal(findNode(201)?.style.top, '20px', 'under a finger that rests the row lands at its place');
    a11y2.apply({ nodes: [makeRow(201, 201, 'Deferred', 25)], focused: 202, covered: false });
    assert.equal(findNode(201)?.style.top, '20px', 'the finger moves on: the row waits again');
    a11y2.apply({ nodes: [makeRow(201, 201, 'Deferred', 20)], focused: 202, covered: false });
    a11y2.setMoving(false);
    while (timers.length) timers.splice(0).forEach(({ fn }) => fn());
    assert.equal(findNode(2), null, 'deferred removed row leaves the DOM after moving ends');
    assert.equal(findNode(201)?.style.top, '20px', 'coalesced deferred row lands at final rect');
    assert.equal(createdWhileMoving, createdBefore + 3, 'non-urgent deferred rows are not built while moving');

    a11y2.setMoving(true);
    a11y2.apply({ nodes: [
      makeRow(299, 202.5, 'Between', 20),
      { id: 300, parent: 0, order: 300, role: textboxRole, flags: flag.focusable | flag.protected, rect: [0, 0, 100, 30], position: [], name: 'Pass', value: '', description: '' },
    ], focused: 202, covered: false });
    assert.ok(findNode(300), 'protected textbox applies immediately while moving (#1916)');
    assert.equal(findNode(299), null, 'non-urgent button stays deferred while moving');
    editor.masked = 0;
    editor.ahead(1);
    assert.ok(findNode(299), 'Tab ahead flushes pending nodes before choosing next stop');
    assert.equal(editor.masked, 0, 'Tab ahead sees flushed plain button before protected field');

    a11y2.setMoving(true);
    a11y2.apply({ nodes: [
      makeRow(400, 400, 'Parent', 10),
      { id: 401, parent: 400, order: 0, role: buttonRole, flags: flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'Child', value: '', description: '' },
    ], focused: 202, covered: false });
    a11y2.apply({ nodes: [{ ...makeRow(400), flags: flag.removed }], focused: 202, covered: false });
    a11y2.setMoving(false);
    while (timers.length) timers.splice(0).forEach(({ fn }) => fn());
    assert.equal(findNode(400), null, 'removed deferred parent stays gone');
    assert.equal(findNode(401), null, 'child of removed deferred parent is dropped from pending');

    // Fault 2: removing a mounted parent drops pending descendants, chains, DOM-subtree descendants, and same-batch children.
    const flushTimers = () => { while (timers.length) timers.splice(0).forEach(({ fn }) => fn()); };
    a11y2.apply({ nodes: [
      makeRow(500, 500, 'MountedP', 10),
      { id: 505, parent: 500, order: 0, role: buttonRole, flags: flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'MountedG', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.ok(findNode(500) && findNode(505));
    a11y2.setMoving(true);
    a11y2.apply({ nodes: [
      { id: 501, parent: 500, order: 1, role: buttonRole, flags: flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'PendingChild', value: '', description: '' },
      { id: 502, parent: 501, order: 0, role: buttonRole, flags: flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'PendingGrandchild', value: '', description: '' },
      { id: 506, parent: 505, order: 0, role: buttonRole, flags: flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'UnderMountedG', value: '', description: '' },
      { id: 507, parent: 500, order: 2, role: dialogRole, flags: 0, rect: [0, 0, 50, 50], position: [], name: 'KeepDialog', value: '', description: '' },
    ], focused: 202, covered: false });
    a11y2.apply({ nodes: [
      { id: 503, parent: 500, order: 3, role: buttonRole, flags: flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'SameBatchChild', value: '', description: '' },
      { id: 504, parent: 503, order: 0, role: dialogRole, flags: 0, rect: [0, 0, 40, 40], position: [], name: 'UrgentUnderSameBatch', value: '', description: '' },
      { ...makeRow(500), flags: flag.removed },
    ], focused: 202, covered: false });
    a11y2.setMoving(false);
    flushTimers();
    for (const goneId of [500, 501, 502, 503, 505, 506]) {
      assert.equal(findNode(goneId), null, `pending/mounted descendant ${goneId} of removed mounted parent stays gone`);
    }
    assert.ok(findNode(507), 'dialog reparented out of removed mounted button stays alive');

    // Fault 3: reparenting without changing rect still places the element relative to its new parent.
    a11y2.apply({ nodes: [
      { id: 600, parent: 0, order: 600, role: buttonRole, flags: flag.focusable, rect: [0, 0, 200, 200], position: [], name: 'A', value: '', description: '' },
      { id: 601, parent: 0, order: 601, role: buttonRole, flags: flag.focusable, rect: [40, 60, 200, 200], position: [], name: 'B', value: '', description: '' },
      { id: 602, parent: 600, order: 0, role: buttonRole, flags: flag.focusable, rect: [100, 100, 50, 20], position: [], name: 'N', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.equal(findNode(602)?.style.left, '100px');
    assert.equal(findNode(602)?.style.top, '100px');
    a11y2.apply({ nodes: [
      { id: 602, parent: 601, order: 0, role: buttonRole, flags: flag.focusable, rect: [100, 100, 50, 20], position: [], name: 'N', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.equal(findNode(602)?.style.left, '60px', 'reparented node with unchanged rect re-places left relative to new parent');
    assert.equal(findNode(602)?.style.top, '40px', 'reparented node with unchanged rect re-places top relative to new parent');

    // Fault 4: keydown or click on host without a subsequent focus event must not disable deferral or chunking.
    for (const type of ['keydown', 'click']) {
      hostRef.dispatch(type, { key: 'Enter' });
      a11y2.setMoving(true);
      a11y2.apply({ nodes: [makeRow(type === 'keydown' ? 700 : 750, 700, 'AfterHostEvent', 10)], focused: 202, covered: false });
      assert.equal(findNode(type === 'keydown' ? 700 : 750), null, `${type} without focus keeps drag/glide deferral active`);
      a11y2.setMoving(false);
      flushTimers();
      tickCost = 0.8;
      fakeNow = 0;
      const base = type === 'keydown' ? 800 : 850;
      a11y2.apply({ nodes: Array.from({ length: 20 }, (_, index) => makeRow(base + index)), focused: 202, covered: false });
      const mountedNow = hostRef.children.filter((el) => { const num = Number(el.dataset.id); return num >= base && num < base + 20; }).length;
      assert.ok(mountedNow > 0 && mountedNow < 20, `${type} without focus keeps chunking active, got ${mountedNow} of 20`);
      flushTimers();
      tickCost = 0;
    }

    // Rebuilding on a role change with the same rect must keep position and size styles.
    a11y2.apply({ nodes: [
      { id: 911, parent: 0, order: 911, role: groupRole, flags: flag.focusable, rect: [10, 20, 100, 40], position: [], name: 'Box', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    const beforeRebuild = findNode(911);
    assert.deepEqual([beforeRebuild?.style.left, beforeRebuild?.style.top, beforeRebuild?.style.width, beforeRebuild?.style.height], ['10px', '20px', '100px', '40px']);
    a11y2.apply({ nodes: [
      { id: 911, parent: 0, order: 911, role: comboboxRole, flags: flag.focusable, rect: [10, 20, 100, 40], position: [], name: 'Box', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    const afterRebuild = findNode(911);
    assert.notEqual(afterRebuild, beforeRebuild, 'role change replaces element');
    assert.equal(afterRebuild?.getAttribute('role'), 'combobox');
    assert.deepEqual([afterRebuild?.style.left, afterRebuild?.style.top, afterRebuild?.style.width, afterRebuild?.style.height], ['10px', '20px', '100px', '40px'],
      'rebuilt element keeps position and size when rect is unchanged');

    // Urgent children queued before their removed parent in one batch are dropped, matching the worker.
    a11y2.apply({ nodes: [makeRow(920, 920, 'MenuOwner', 10)], focused: 202, covered: false });
    flushTimers();
    assert.ok(findNode(920));
    a11y2.apply({ nodes: [
      { id: 921, parent: 920, order: 0, role: menuItemRole, flags: flag.focused | flag.focusable, rect: [0, 10, 100, 20], position: [], name: 'Orphan', value: '', description: '' },
      { id: 922, parent: 921, order: 0, role: menuItemRole, flags: 0, rect: [0, 10, 100, 20], position: [], name: 'OrphanKid', value: '', description: '' },
      { id: 923, parent: 920, order: 1, role: dialogRole, flags: 0, rect: [0, 0, 50, 50], position: [], name: 'KeepDialog2', value: '', description: '' },
      { ...makeRow(920), flags: flag.removed },
    ], focused: 921, covered: false });
    flushTimers();
    assert.equal(findNode(920), null, 'removed parent is gone');
    assert.equal(findNode(921), null, 'urgent child before removed parent is dropped');
    assert.equal(findNode(922), null, 'urgent grandchild before removed parent is dropped');
    assert.notEqual(editor.element.getAttribute('aria-label'), 'Orphan', 'dropped urgent focused child does not steal focus label');
    assert.ok(findNode(923), 'dialog reparented out of removed button stays alive');

    a11y2.apply({ nodes: [makeRow(924, 924, 'RemovedFirst', 10)], focused: 202, covered: false });
    flushTimers();
    a11y2.apply({ nodes: [
      { ...makeRow(924), flags: flag.removed },
      { id: 925, parent: 924, order: 0, role: menuItemRole, flags: 0, rect: [0, 10, 100, 20], position: [], name: 'AfterRemove', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.equal(findNode(924), null);
    assert.ok(findNode(925), 'urgent child after removed parent stays mounted, matching worker');

    a11y2.apply({ nodes: [
      makeRow(926, 926, 'DropTarget', 10),
      { id: 927, parent: 0, order: 927, role: menuItemRole, flags: 0, rect: [0, 20, 80, 20], position: [], name: 'MovedIn', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.ok(findNode(926) && findNode(927));
    a11y2.apply({ nodes: [
      { id: 927, parent: 926, order: 0, role: menuItemRole, flags: 0, rect: [0, 20, 80, 20], position: [], name: 'MovedIn', value: '', description: '' },
      { ...makeRow(926), flags: flag.removed },
    ], focused: 202, covered: false });
    flushTimers();
    assert.equal(findNode(927), null, 'previously-mounted urgent child reparented into removed parent is removed');

    a11y2.apply({ nodes: [makeRow(929, 929, 'DropChain', 10)], focused: 202, covered: false });
    flushTimers();
    a11y2.apply({ nodes: [
      { id: 928, parent: 929, order: 0, role: buttonRole, flags: flag.focusable, rect: [0, 10, 80, 20], position: [], name: 'Mid', value: '', description: '' },
      { ...makeRow(929), flags: flag.removed },
      { id: 930, parent: 928, order: 0, role: menuItemRole, flags: 0, rect: [0, 10, 80, 20], position: [], name: 'LateUrgent', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.ok(findNode(928) === null, 'dropped non-urgent parent is not resurrected from batch by later urgent node');

    // Review fault 1: mounted child reparented out of a removed parent survives (same batch, deferred while moving, with own child, via removed mid-parent, and into another mounted parent).
    a11y2.apply({ nodes: [
      { id: 940, parent: 0, order: 940, role: groupRole, flags: 0, rect: [0, 0, 200, 100], position: [], name: 'OldP', value: '', description: '' },
      { id: 941, parent: 940, order: 0, role: buttonRole, flags: flag.focusable, rect: [10, 10, 80, 20], position: [], name: 'Reparented', value: '', description: '' },
      { id: 942, parent: 941, order: 0, role: 1, flags: 0, rect: [10, 10, 40, 20], position: [], name: 'GrandKid', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.ok(findNode(940) && findNode(941) && findNode(942));
    a11y2.apply({ nodes: [
      { id: 941, parent: 0, order: 941, role: buttonRole, flags: flag.focusable, rect: [10, 10, 80, 20], position: [], name: 'Reparented', value: '', description: '' },
      { id: 940, parent: 0, order: 940, role: groupRole, flags: flag.removed, rect: [0, 0, 0, 0], position: [], name: '', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    assert.equal(findNode(940), null, 'removed old parent leaves DOM');
    assert.ok(findNode(941), 'same-batch reparented mounted child survives parent removal');
    assert.ok(findNode(942), 'mounted child of reparented node survives parent removal');
    assert.equal(findNode(941).parentElement, hostRef, 'reparented child moves to host');
    sent.length = 0;
    findNode(941).dispatch('click');
    assert.equal(sent.length, 1, 'surviving reparented child still dispatches actions');

    a11y2.apply({ nodes: [
      { id: 943, parent: 0, order: 943, role: groupRole, flags: 0, rect: [0, 0, 200, 100], position: [], name: 'OldP2', value: '', description: '' },
      { id: 944, parent: 943, order: 0, role: groupRole, flags: 0, rect: [0, 0, 150, 80], position: [], name: 'MidRemoved', value: '', description: '' },
      { id: 945, parent: 944, order: 0, role: buttonRole, flags: flag.focusable, rect: [20, 30, 80, 20], position: [], name: 'Saved', value: '', description: '' },
      { id: 946, parent: 0, order: 946, role: groupRole, flags: 0, rect: [10, 20, 200, 100], position: [], name: 'NewP', value: '', description: '' },
      { id: 947, parent: 943, order: 1, role: buttonRole, flags: flag.focusable, rect: [30, 50, 60, 20], position: [], name: 'ToNewP', value: '', description: '' },
    ], focused: 202, covered: false });
    flushTimers();
    a11y2.setMoving(true);
    a11y2.apply({ nodes: [
      { id: 945, parent: 0, order: 945, role: buttonRole, flags: flag.focusable, rect: [20, 30, 80, 20], position: [], name: 'Saved', value: '', description: '' },
      { id: 947, parent: 946, order: 0, role: buttonRole, flags: flag.focusable, rect: [30, 50, 60, 20], position: [], name: 'ToNewP', value: '', description: '' },
    ], focused: 202, covered: false });
    a11y2.apply({ nodes: [
      { id: 943, parent: 0, order: 943, role: groupRole, flags: flag.removed, rect: [0, 0, 0, 0], position: [], name: '', value: '', description: '' },
    ], focused: 202, covered: false });
    a11y2.setMoving(false);
    flushTimers();
    assert.equal(findNode(943), null, 'deferred removed root parent leaves DOM');
    assert.equal(findNode(944), null, 'non-reparented mid parent leaves DOM');
    assert.ok(findNode(945), 'deferred reparented grandchild survives removal of ancestor chain');
    assert.equal(findNode(945).parentElement, hostRef, 'reparented grandchild is hoisted to host');
    assert.equal(findNode(945).style.left, '20px', 'reparented grandchild is placed relative to host');
    assert.ok(findNode(947), 'deferred child reparented to another mounted parent survives');
    assert.equal(findNode(947).parentElement, findNode(946), 'child reparented to another parent lands inside new parent');
    assert.equal(findNode(947).style.left, '20px', 'child reparented to another parent is placed relative to new parent');

    // Review fault 2: setMoving(true) cancels an already-scheduled chunkTimer; also release grace wait cancels when glide starts.
    tickCost = 0.8;
    fakeNow = 0;
    const cancelBatch = Array.from({ length: 15 }, (_, index) => makeRow(1100 + index));
    a11y2.apply({ nodes: cancelBatch, focused: 202, covered: false });
    assert.ok(timers.length > 0, 'chunkTimer is scheduled after partial drain');
    a11y2.setMoving(true);
    assert.deepEqual(timers.map(({ wait }) => wait), [100], 'setMoving(true) puts the pending chunk off');
    a11y2.setMoving(false, 64);
    assert.equal(timers.length, 1, 'setMoving(false, 64) schedules delayed drain');
    a11y2.setMoving(true);
    assert.deepEqual(timers.map(({ wait }) => wait), [100], 'a glide that starts within the grace time puts the drain off');
    tickCost = 0;
    a11y2.setMoving(false);
    flushTimers();
    assert.equal(hostRef.children.filter((el) => Number(el.dataset.id) >= 1100).length, 15, 'all pending rows mount after moving ends');

    // Review fault 3: removing 400 rows in one batch while 400 updates are pending completes in linear work (no quadratic scan).
    const realValues = Map.prototype.values;
    let pendingScans = 0;
    const trackedPending = Array.from({ length: 400 }, (_, index) => makeRow(2000 + index));
    a11y2.apply({ nodes: trackedPending, focused: 202, covered: false });
    flushTimers();
    a11y2.setMoving(true);
    a11y2.apply({ nodes: Array.from({ length: 400 }, (_, index) => makeRow(3000 + index)), focused: 202, covered: false });
    Map.prototype.values = function countedValues() {
      if (this.size >= 300) pendingScans++;
      return realValues.call(this);
    };
    try {
      a11y2.apply({ nodes: Array.from({ length: 400 }, (_, index) => ({ ...makeRow(2000 + index), flags: flag.removed })), focused: 202, covered: false });
    } finally {
      Map.prototype.values = realValues;
    }
    assert.ok(pendingScans <= 10, `expected linear removal scan (<= 10 Map.values passes), saw ${pendingScans}`);
    a11y2.setMoving(false);
    flushTimers();
    assert.equal(findNode(2000), null, 'bulk removed row leaves DOM');
    assert.ok(findNode(3000), 'unrelated pending row survives bulk removal');

    // Removing the focused node while moving removes it from the DOM immediately.
    a11y2.setMoving(true);
    a11y2.apply({ nodes: [{ ...makeRow(202), flags: flag.removed }], focused: 0, covered: false });
    assert.equal(findNode(202), null, 'focused node leaves DOM immediately when removed while moving');
    a11y2.setMoving(false);
    flushTimers();

    assert.match(hostRef.style.cssText, /contain:strict/, 'a11y host enables contain:strict');

    a11y2.destroy();
    assert.equal(timers.length, 0, 'destroy clears pending chunk timer');

    // Review fault 2 (round 4): resetBox() invalidates cached box without setting hostDirty; alignHost must still follow scroll/resize.
    let boxY = 200;
    let cachedBox = null;
    let boxReads = 0;
    const resetBox = () => { cachedBox = null; };
    const getBox = () => (cachedBox ??= (boxReads++, { x: 0, y: boxY, width: 390, height: 844 }));
    const a11y3 = createA11y(canvas, (...args) => sent.push(args), editor, (...args) => values.push(args), undefined, [getBox, resetBox]);
    a11y3.apply({ nodes: [makeRow(1, 1, 'Start', 10, flag.focusable | flag.focused)], focused: 1, covered: false });
    flushTimers();
    assert.equal(hostRef.style.top, '200px', 'host starts at initial canvas y');
    boxReads = 0;
    a11y3.apply({ nodes: [makeRow(2, 2, 'Cached', 30)], focused: 1, covered: false });
    flushTimers();
    assert.equal(boxReads, 0, 'cached box avoids extra getBoundingClientRect when not invalidated');

    boxY = 50;
    resetBox();
    a11y3.apply({ nodes: [makeRow(3, 3, 'AfterScroll', 50)], focused: 1, covered: false });
    flushTimers();
    assert.equal(boxReads, 1, 'non-urgent drain re-reads box once after resetBox');
    assert.equal(hostRef.style.top, '50px', 'host aligns after resetBox on non-urgent drain');

    boxY = 120;
    resetBox();
    boxReads = 0;
    a11y3.setMoving(true);
    a11y3.apply({ nodes: [makeRow(4, 4, 'DeferredMove', 70)], focused: 1, covered: false });
    assert.equal(boxReads, 0, 'non-urgent update while moving does not read invalidated box');
    assert.equal(hostRef.style.top, '50px', 'non-urgent update while moving leaves host untouched');
    a11y3.apply({ nodes: [{ id: 5, parent: 0, order: 5, role: dialogRole, flags: 0, rect: [0, 0, 100, 100], position: [], name: 'UrgentPop', value: '', description: '' }], focused: 1, covered: false });
    assert.equal(hostRef.style.top, '120px', 'urgent dialog aligns host after resetBox even while moving');

    boxY = 80;
    resetBox();
    a11y3.apply({ nodes: [], focused: 1, covered: true });
    assert.equal(hostRef.style.top, '80px', 'focus covered update aligns host after resetBox');

    boxY = 30;
    resetBox();
    a11y3.apply({ nodes: [makeRow(6, 6, 'AfterGlide', 90)], focused: 1, covered: true });
    a11y3.setMoving(false);
    flushTimers();
    assert.equal(hostRef.style.top, '30px', 'drain after moving ends aligns host after resetBox');
    a11y3.destroy();

    let placed = 0;
    const editor4 = { element: makeNode('textarea'), word: 0, takeInput() {}, place() { placed++; } };
    const a11y4 = createA11y(canvas, (...args) => sent.push(args), editor4, (...args) => values.push(args));
    a11y4.apply({ nodes: [
      { id: 1, parent: 0, order: 0, role: textboxRole, flags: flag.focused | flag.focusable, rect: [0, 0, 100, 30], position: [], name: 'Name', value: '', description: '' },
    ], focused: 1, covered: false });
    assert.deepEqual(editor4.fieldRect, [0, 0, 100, 30], 'focused textbox sets editor.fieldRect');
    assert.equal(placed, 1, 'focused textbox calls editor.place');
    placed = 0;
    a11y4.apply({ nodes: [
      { id: 1, parent: 0, order: 0, role: textboxRole, flags: flag.focusable, rect: [0, 0, 100, 30], position: [], name: 'Name', value: '', description: '' },
    ], focused: 1, covered: false });
    assert.equal(Boolean(editor4.fieldRect), false, 'clearing flag.focused clears editor.fieldRect');
    assert.equal(placed, 1, 'clearing flag.focused calls editor.place');
    a11y4.destroy();
  } finally {
    performance.now = realNow;
    globalThis.setTimeout = realSetTimeout;
    globalThis.clearTimeout = realClearTimeout;
    globalThis.document = realDocument;
    globalThis.CloseWatcher = realCloseWatcher;
    globalThis.getSelection = realGetSelection;
    globalThis.self = realSelf;
    globalThis.matchMedia = realMatchMedia;
  }
  console.log('ok   a11y updates chunk under 4 ms, defer while moving except focus/dialog/removals, and guard gone nodes');
}
