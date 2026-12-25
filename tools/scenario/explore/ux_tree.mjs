// The semantics tree of one check (#280), as ux.mjs prints it: every a11y node with its role, accessible name, value, flags, a stable
// handle (the component id, `[item]` for a template instance, `~2` for a second node of one instance, `@index` for a node without a
// component) and its rect on screen in CSS px. The runner's check dump gives the facts: `a11y` lines (slot, item, role, flags), `node`
// lines (a11y index, parent a11y index, rect, hidden, name, value, description), `owners` (the a11y node that owns each draw), `place`
// lines (hit areas) and `a11y_row` lines (rows and cells of a table). Unnamed groups are folded into their children, and the text
// children of a node named by its content into that node, so the tree stays short.
import { NONE } from '../js/records.mjs';
import { flagNames, roles } from '../js/invariants.mjs';

const contentRoles = new Set(['button', 'tab', 'menuitem', 'link']);
const foldRoles = new Set(['none', 'group']);
const shownFlags = ['disabled', 'checked', 'mixed', 'selected', 'readOnly', 'required', 'invalid', 'busy', 'current', 'multiline', 'active'];
const variantNames = ['hover', 'pressed', 'focused', 'disabled', 'error'];
const drawKinds = ['', 'rect', 'text', 'icon', 'stroke', 'fill', 'area', 'arc', 'image', 'scrim', 'way'];
const boxNames = ['surface', 'card', 'divider', 'button', 'button_primary', 'button_borderless', 'field', 'check_off', 'check_on', 'focus_ring',
  'caret', 'selection', 'placeholder', 'check_mark', 'check_mixed'];
const textNames = ['body', 'caption', 'strong', 'inverse', 'placeholder', 'link', 'error', 'borderless', 'code'];
const variantShift = 8;

function flagSet(flags) {
  const set = new Set();
  flagNames.forEach((name, bit) => {
    if (flags & (2 ** bit)) set.add(name);
  });
  return set;
}

function handleOf(componentId, item, index) {
  if (componentId === null) return `@${index}`;
  return item === NONE ? componentId : `${componentId}[${item}]`;
}

function contentName(node) {
  const words = [];
  const stack = [...node.children].reverse();
  while (stack.length) {
    const child = stack.pop();
    if (child.hidden) continue;
    if (child.own) words.push(child.own);
    else stack.push(...[...child.children].reverse());
  }
  return words.join(' ');
}

function absorbedBy(nodes, node) {
  let parent = nodes[node.parent];
  for (let depth = 0; parent && depth < nodes.length; depth += 1) {
    if (parent.fromContent) return true;
    if (!foldRoles.has(parent.role) || parent.name || parent.value) return false;
    parent = nodes[parent.parent];
  }
  return false;
}

export function treeOf(result, names, types) {
  const counts = new Map();
  const nodes = (result?.nodes ?? []).map((entry, index) => {
    const [slot, item, role, flags] = result.a11y[index];
    const [, parent, left, top, width, height, hidden] = entry.numbers;
    const [own, value, description] = entry.texts;
    const componentId = names.components[slot]?.componentId ?? null;
    const base = handleOf(componentId, item, index);
    const seen = (counts.get(base) ?? 0) + 1;
    counts.set(base, seen);
    const set = flagSet(flags);
    return {
      index, slot, item, parent, role: roles[role] ?? `role${role}`, flags: set, rect: [left, top, width, height], own, value, description,
      handle: seen === 1 ? base : `${base}~${seen}`, componentId, type: types.get(componentId) ?? null, children: [],
      hidden: hidden === 1 || set.has('hidden') || set.has('removed'),
    };
  });
  const roots = [];
  for (const node of nodes) (nodes[node.parent] && node.parent !== node.index ? nodes[node.parent].children : roots).push(node);
  for (const node of nodes) {
    const content = !node.own && contentRoles.has(node.role) ? contentName(node) : '';
    node.fromContent = Boolean(content);
    node.name = node.own || content || node.description;
  }
  for (const node of nodes) node.absorbed = node.role === 'text' && node.children.length === 0 && absorbedBy(nodes, node);
  const [focusSlot, focusItem] = result?.focus ?? [NONE, NONE];
  const focused = nodes.find((node) => node.slot === focusSlot && node.item === focusItem) ?? null;
  const focusHandle = focusSlot === NONE ? null : focused?.handle ?? handleOf(names.components[focusSlot]?.componentId ?? null, focusItem, '?');
  const rows = (result?.a11yRows ?? []).map(({ numbers, name }) => ({ slot: numbers[0], row: numbers[1], column: numbers[2], role: roles[numbers[3]] ?? numbers[3], flags: flagSet(numbers[4]), name, componentId: names.components[numbers[0]]?.componentId ?? null }));
  return { nodes, roots, focused, focusHandle, rows, byHandle: new Map(nodes.map((node) => [node.handle, node])), result };
}

function shownFlagsOf(node) {
  const list = shownFlags.filter((name) => node.flags.has(name));
  if (node.flags.has('hasExpanded')) list.push(node.flags.has('expanded') ? 'expanded' : 'collapsed');
  if (node.flags.has('hasChecked') && !node.flags.has('checked') && !node.flags.has('mixed')) list.push('unchecked');
  if (node.flags.has('hasSelected') && !node.flags.has('selected')) list.push('unselected');
  return list;
}

function offscreen(rect, viewport) {
  const [left, top, width, height] = rect;
  return left + width <= 0 || top + height <= 0 || left >= viewport[0] || top >= viewport[1];
}

export function nodeLine(node, tree, viewport) {
  const parts = [node.role];
  if (node.name) parts.push(JSON.stringify(node.name));
  if (node.value) parts.push(`=${JSON.stringify(node.value)}`);
  parts.push(`#${node.handle}${node.type ? `:${node.type}` : ''}`);
  parts.push(`${node.rect[0]},${node.rect[1]} ${node.rect[2]}x${node.rect[3]}`);
  parts.push(...shownFlagsOf(node));
  if (node.hidden) parts.push('hidden');
  else if (viewport && offscreen(node.rect, viewport)) parts.push('offscreen');
  if (tree.focused === node) parts.push('*focus*');
  return parts.join(' ');
}

function folded(node, tree) {
  return foldRoles.has(node.role) && !node.name && !node.value && tree.focused !== node;
}

function visibleChildren(node, options, tree) {
  const list = node.children.filter((child) => options.all || !child.hidden);
  if (!node.fromContent || options.all) return list;
  const kept = [];
  const stack = [...list].reverse();
  while (stack.length) {
    const child = stack.pop();
    if (folded(child, tree)) stack.push(...child.children.filter((each) => !each.hidden).reverse());
    else if (!(child.role === 'text' && child.children.length === 0)) kept.push(child);
  }
  return kept;
}

function rowLines(tree, node, pad, options) {
  if (node.item !== NONE || tree.byHandle.get(node.componentId) !== node) return [];
  const rows = new Map();
  for (const entry of tree.rows.filter((each) => each.slot === node.slot)) rows.set(entry.row, [...(rows.get(entry.row) ?? []), entry]);
  const lines = [...rows.entries()].slice(0, options.width).map(([row, cells]) => {
    const head = cells.find((cell) => cell.column === 0) ?? { role: 'row', flags: new Set(), name: '' };
    const flags = [...head.flags].filter((name) => shownFlags.includes(name)).join(' ');
    const texts = cells.filter((cell) => cell.column !== 0).map((cell) => `${cell.name || '""'}${cell.flags.has('active') ? ' (active)' : ''}`);
    return `${pad}${head.role} #${node.componentId}@${row}${head.name ? ` ${JSON.stringify(head.name)}` : ''}${flags ? ` ${flags}` : ''}: ${texts.join(' | ')}`;
  });
  if (rows.size > options.width) lines.push(`${pad}… ${rows.size - options.width} more rows`);
  return lines;
}

function collapseOffscreen(list, viewport) {
  const out = [];
  for (const node of list) {
    const away = viewport && offscreen(node.rect, viewport);
    const last = out.at(-1);
    if (away && last?.offscreen) last.offscreen.push(node);
    else out.push(away ? { offscreen: [node] } : node);
  }
  return out.map((entry) => (entry.offscreen && entry.offscreen.length < 3 ? entry.offscreen : [entry])).flat();
}

export function renderTree(tree, viewport, options = {}) {
  const settings = { depth: 12, width: 30, all: false, ...options };
  const lines = [];
  const walk = (list, depth) => {
    const kept = list.filter((node) => settings.all || !node.hidden);
    const shown = settings.all ? kept.slice(0, settings.width) : collapseOffscreen(kept.slice(0, settings.width), viewport);
    const extra = kept.length - Math.min(kept.length, settings.width);
    return { shown, extra, depth };
  };
  const emit = (node, depth) => {
    const pad = '  '.repeat(depth);
    if (folded(node, tree) && !settings.all) return { children: visibleChildren(node, settings, tree), depth };
    lines.push(`${pad}${nodeLine(node, tree, viewport)}`);
    lines.push(...rowLines(tree, node, `${pad}  `, settings));
    return { children: visibleChildren(node, settings, tree), depth: depth + 1 };
  };
  const pending = [walk(tree.roots, 0)];
  while (pending.length) {
    const frame = pending.at(-1);
    if (!frame.shown.length) {
      pending.pop();
      if (frame.extra > 0) lines.push(`${'  '.repeat(frame.depth)}… ${frame.extra} more`);
      continue;
    }
    const node = frame.shown.shift();
    if (node.offscreen) {
      lines.push(`${'  '.repeat(frame.depth)}… ${node.offscreen.length} offscreen: #${node.offscreen[0].handle} … #${node.offscreen.at(-1).handle} (--all lists them)`);
      continue;
    }
    const next = emit(node, frame.depth);
    if (next.children.length && next.depth < settings.depth) pending.push(walk(next.children, next.depth));
    else if (next.children.length) lines.push(`${'  '.repeat(next.depth)}… ${next.children.length} deeper (--depth)`);
  }
  return lines;
}

function summary(node) {
  return { role: node.role, name: node.name, value: node.value, flags: shownFlagsOf(node).join(' '), hidden: node.hidden };
}

function rectText(rect) {
  return `${rect[0]},${rect[1]} ${rect[2]}x${rect[3]}`;
}

function changeLine(old, node) {
  const [one, two] = [summary(old), summary(node)];
  const changes = Object.keys(two).filter((key) => one[key] !== two[key]).map((key) => `${key} ${JSON.stringify(one[key])} → ${JSON.stringify(two[key])}`);
  return changes.length ? `~ #${node.handle} ${changes.join(', ')}${rectText(old.rect) === rectText(node.rect) ? '' : `, rect ${rectText(old.rect)} → ${rectText(node.rect)}`}` : null;
}

function rowChanges(before, after) {
  const key = (entry) => `${entry.componentId}@${entry.row}${entry.column === 0 ? '' : `.${entry.column}`}`;
  const old = new Map(before.rows.map((entry) => [key(entry), entry]));
  const lines = [];
  for (const entry of after.rows) {
    const was = old.get(key(entry));
    if (!was) continue;
    const gained = [...entry.flags].filter((name) => shownFlags.includes(name) && !was.flags.has(name)).map((name) => `+${name}`);
    const lost = [...was.flags].filter((name) => shownFlags.includes(name) && !entry.flags.has(name)).map((name) => `-${name}`);
    if (gained.length || lost.length) lines.push(`~ #${key(entry)} ${[...gained, ...lost].join(' ')}`);
  }
  return lines;
}

export function diffTrees(before, after, viewport, limit = 40) {
  const lines = [];
  const moved = [];
  const counts = { added: 0, removed: 0, changed: 0 };
  const quiet = (node, tree) => node.hidden || node.absorbed || folded(node, tree);
  for (const node of after.nodes) {
    const old = before.byHandle.get(node.handle);
    if (quiet(node, after)) continue;
    if (!old || old.hidden) {
      counts.added += 1;
      lines.push(`+ ${nodeLine(node, after, viewport)}`);
      continue;
    }
    const line = changeLine(old, node);
    if (line) {
      counts.changed += 1;
      lines.push(line);
    } else if (rectText(old.rect) !== rectText(node.rect)) moved.push(`#${node.handle}`);
  }
  for (const node of before.nodes) {
    if (quiet(node, before) || (after.byHandle.get(node.handle) && !after.byHandle.get(node.handle).hidden)) continue;
    counts.removed += 1;
    lines.push(`- ${nodeLine(node, before, viewport)}`);
  }
  const changedRows = rowChanges(before, after);
  counts.changed += changedRows.length;
  lines.push(...changedRows);
  const head = `tree: ${counts.added} added, ${counts.removed} removed, ${counts.changed} changed, ${moved.length} moved or resized`;
  const cut = lines.length > limit ? [...lines.slice(0, limit), `… ${lines.length - limit} more (ux tree DIR prints the whole tree)`] : lines;
  if (moved.length) cut.push(`moved: ${moved.slice(0, 12).join(' ')}${moved.length > 12 ? ` … ${moved.length - 12} more` : ''}`);
  return [head, ...cut.map((line) => `  ${line}`)];
}

export function subtreeOf(node) {
  const indices = new Set();
  const stack = [node];
  while (stack.length) {
    const next = stack.pop();
    indices.add(next.index);
    stack.push(...next.children);
  }
  return indices;
}

export function styleText(kind, style) {
  const base = style & ((1 << variantShift) - 1);
  const variants = variantNames.filter((name, bit) => (style >> variantShift) & (1 << bit));
  const names = kind === 2 ? textNames : boxNames;
  const named = kind === 2 || kind === 1 ? names[base] ?? `style${base}` : `style${base}`;
  return [named, ...variants].join('+');
}

export function drawLine(draw, shift = [0, 0]) {
  const parts = draw.split(' ');
  const [kind, rawLeft, rawTop, width, height, style, clip] = parts.slice(0, 7).map(Number);
  const [left, top] = [rawLeft - shift[0], rawTop - shift[1]];
  const hex = parts[7];
  const text = hex && hex !== '-' ? Buffer.from(hex, 'hex').toString('utf8') : '';
  return { kind, rect: [left, top, width, height], style, clip, text, line: `${drawKinds[kind] ?? kind} ${left},${top} ${width}x${height} ${styleText(kind, style)}${clip ? ` clip ${clip}` : ''}${text ? ` ${JSON.stringify(text)}` : ''}` };
}
