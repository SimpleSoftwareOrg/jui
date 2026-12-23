// A List (or any container) over data keeps the focus, a held press and typed letters with an item only if the item has a field `id`
// (#1177), and a DataGrid keeps a choice with its row only with `rowKey`. Judged on the messages alone, after each of them.
import { invariantDetail } from './invariants.mjs';

const controls = ['Button', 'CheckBox', 'TextField', 'ChoicePicker', 'Slider', 'DateTimeInput', 'Select', 'AutoComplete', 'DateRangePicker', 'MoneyInput',
  'Calendar', 'ContextMenu', 'ProductTile', 'CartLine'];

const keysOf = (pointer) => pointer.split('/').slice(1).map((key) => key.replaceAll('~1', '/').replaceAll('~0', '~'));

function written(model, keys, value) {
  if (!keys.length) return value;
  const [key, ...rest] = keys;
  const next = model !== null && typeof model === 'object' ? (Array.isArray(model) ? [...model] : { ...model }) : {};
  if (!rest.length && value === null) delete next[key];
  else next[key] = written(next[key], rest, value);
  return next;
}

function read(surface, scope, path) {
  const keys = path.startsWith('/') ? keysOf(path) : [...scope, ...path.split('/').filter(Boolean)];
  return { keys, value: keys.reduce((value, key) => value?.[key], surface.data) };
}

function apply(surfaces, message) {
  const body = message.createSurface ?? message.updateComponents ?? message.updateDataModel ?? message.deleteSurface;
  if (!body) return;
  if (message.deleteSurface) return void surfaces.delete(body.surfaceId);
  const surface = surfaces.get(body.surfaceId) ?? { components: new Map(), data: {} };
  surfaces.set(body.surfaceId, surface);
  for (const component of body.components ?? []) surface.components.set(component.id, component);
  if (body.dataModel !== undefined) surface.data = body.dataModel;
  if (!message.updateDataModel) return;
  const path = body.path === undefined || body.path === '/' ? '' : body.path;
  const value = body.value ?? null;
  if (body.juiWindow) {
    const rows = [...(read(surface, [], path || '/').value ?? [])];
    rows.length = body.juiWindow.length;
    (body.value ?? []).forEach((row, at) => (rows[(body.juiWindow.offset ?? 0) + at] = row));
    surface.data = written(surface.data, keysOf(path), rows);
  } else surface.data = written(surface.data, keysOf(path), value) ?? {};
}

const childrenOf = (component) => [component.child, component.trigger, component.content, ...(Array.isArray(component.children) ? component.children : [component.children])]
  .filter(Boolean);

function holdsControl(surface, id, seen = new Set()) {
  const component = surface.components.get(id);
  if (!component || seen.has(id)) return false;
  seen.add(id);
  if (controls.includes(component.component) || component.action) return true;
  return childrenOf(component).some((child) => holdsControl(surface, typeof child === 'string' ? child : child.componentId, seen));
}

// An item of only {} is a switch that shows a part or not: it has no neighbour.
const without = (items, field = 'id') => {
  if (!Array.isArray(items) || items.every((item) => item && typeof item === 'object' && !Object.keys(item).length)) return false;
  const ids = items.map((item) => item?.[field]).filter((id) => id !== undefined);
  return items.some((item) => item !== undefined && !(typeof item?.[field] === 'number' || (typeof item?.[field] === 'string' && item[field]))) || new Set(ids).size < ids.length;
};

function walk(surface, id, scope, found, depth = 0) {
  const component = surface.components.get(id);
  if (!component || depth > 32) return;
  // a DataGrid keys its rows by the field `rowKey` names, or else by `id`
  if (component.component === 'DataGrid' && (component.selection !== undefined || component.action)) {
    const rows = component.rows?.['@path'] === undefined ? component.rows : read(surface, scope, component.rows['@path']).value;
    if (without(rows, typeof component.rowKey === 'string' ? component.rowKey : 'id')) found.add(id);
  }
  for (const child of childrenOf(component)) {
    if (typeof child === 'string') walk(surface, child, scope, found, depth + 1);
    else {
      const { keys, value } = read(surface, scope, child.path);
      if (without(value) && holdsControl(surface, child.componentId)) found.add(id);
      Object.keys(value ?? {}).forEach((key) => walk(surface, child.componentId, [...keys, key], found, depth + 1));
    }
  }
}

export function itemIdentity(messages) {
  const surfaces = new Map();
  const found = new Map();
  for (const { line, message } of messages) {
    apply(surfaces, message);
    for (const surface of surfaces.values()) {
      const here = new Set();
      walk(surface, 'root', [], here);
      for (const id of here) if (!found.has(id)) found.set(id, line);
    }
  }
  return found;
}

// A host's pages are its own messages and are not edited here: the host adds the ids.
const factory = 'the factory records its pages again from its own main, with ids (#1324)';
const club = 'the messages as the club screens send them today, without ids (#1324)';
export const recordedWithout = { 'hosts/factory_full_log': factory, 'hosts/factory_overview': factory, 'hosts/factory_start_form': factory,
  'hosts/club/channels': club, 'hosts/club/today': club, 'hosts/club/today_wide': club };

export function itemFailures(path, messages, known) {
  const found = [...itemIdentity(messages)];
  if (path in recordedWithout) return found.length ? [] : [`${path}: fixed: remove it from recordedWithout in tools/scenario/js/item_identity.mjs`];
  const detail = invariantDetail({ rule: 'item_identity' });
  return found.filter(([id]) => !known.excuse({ rule: 'item_identity' }, id))
    .map(([id, line]) => `${path} (after line ${line}): item_identity: ${id}: ${detail}`);
}
