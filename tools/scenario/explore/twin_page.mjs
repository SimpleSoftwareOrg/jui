// The pages of twins.mjs: a scenario's opening twice on one page. Two Lists of one item each show the old root as their template. On the
// shared page both name the same component; on the other each names its own copy of the whole tree. The data model is one for all copies.
import { createAgent } from '../../../demo/agent/agent.mjs';
import { takesChildren } from '../js/a2ui.mjs';
import { nestedReferences, nestedUnder } from '../js/basic.mjs';

const copyMark = '--copy';
const page = 'twin-page';
export const lists = ['twin-first', 'twin-second'];
export const pageHeight = 4000;
const defaultWidth = 1000;
const pathCap = 300;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';

export const plainId = (id) => (id?.endsWith(copyMark) ? id.slice(0, -copyMark.length) : id ?? null);
export const isCopy = (id) => id?.endsWith(copyMark) ?? false;

const kept = (id) => (id === 'root' ? page : id);
const copied = (id) => `${kept(id)}${copyMark}`;

function renamedEdge(value, rename) {
  if (typeof value === 'string') return rename(value);
  return Array.isArray(value) ? value.map(rename) : { ...value, componentId: rename(value.componentId) };
}

function setAt(value, pointer, id) {
  const parts = pointer.split('/').slice(1).map((part) => part.replace(/~1/g, '/').replace(/~0/g, '~'));
  const last = parts.pop();
  parts.reduce((at, part) => at[part], value)[last] = id;
}

function renamed(type, definition, rename) {
  const result = structuredClone(definition);
  result.id = rename(definition.id);
  for (const [key, value] of Object.entries(definition)) {
    if (key === 'id' || key === 'component' || key === '@catalogId') continue;
    if (takesChildren(type, key, value)) result[key] = renamedEdge(value, rename);
    else if (type?.locations && nestedUnder(type, key)) for (const { pointer, id } of nestedReferences(type, key, value)) setAt(result[key], pointer, rename(id));
  }
  return result;
}

function pageComponents(shared) {
  const listOf = (id, index) => ({ id, component: 'List', '@catalogId': basic, weight: 1, children: { path: `/${id}`, componentId: shared || index === 0 ? page : copied('root') } });
  return [{ id: 'root', component: 'Column', '@catalogId': basic, children: lists }, ...lists.map(listOf)];
}

class Pages {
  constructor(table, shared) {
    Object.assign(this, { table, shared, catalogs: new Map() });
  }

  data(message, surfaceId) {
    return lists.map((id) => ({ version: message.version, updateDataModel: { surfaceId, path: `/${id}`, value: [{}] } }));
  }

  typeOf(surfaceId, definition) {
    return this.table.catalogs.get(definition['@catalogId'] ?? this.catalogs.get(surfaceId))?.types.get(definition.component);
  }

  components(message) {
    const { surfaceId, components } = message.updateComponents;
    const all = (rename) => components.map((each) => renamed(this.typeOf(surfaceId, each), each, rename));
    const list = [...all(kept), ...(this.shared ? [] : all(copied)), ...(components.some(({ id }) => id === 'root') ? pageComponents(this.shared) : [])];
    return [{ ...message, updateComponents: { ...message.updateComponents, components: list } }];
  }

  message(message) {
    if (message.createSurface) {
      this.catalogs.set(message.createSurface.surfaceId, message.createSurface.catalogId);
      return [message, ...this.data(message, message.createSurface.surfaceId)];
    }
    if (message.updateComponents) return this.components(message);
    const body = message.updateDataModel;
    if (body) return ['', '/', undefined].includes(body.path) ? [message, ...this.data(message, body.surfaceId)] : [message];
    const named = Object.entries(message).find(([, value]) => typeof value?.componentId === 'string');
    if (!named) return [message];
    const [word, value] = named;
    return [kept, ...(this.shared ? [] : [copied])].map((rename) => ({ ...message, [word]: { ...value, componentId: rename(value.componentId) } }));
  }
}

export function twinPage(table, opening, shared) {
  const pages = new Pages(table, shared);
  const width = opening.lines.findLast((line) => line.viewport)?.viewport[0] ?? defaultWidth;
  const lines = opening.lines.filter((line) => !line.viewport).flatMap((line) => {
    if (line.agent === 'start') return createAgent(opening.header.agent).start().flatMap((message) => pages.message(message));
    return line.version === undefined ? [line] : pages.message(line);
  });
  const { agent, ...header } = opening.header;
  return [{ scenario: header }, { viewport: [width, pageHeight] }, ...lines];
}

function leavesOf(value, pointer, found) {
  if (value !== null && typeof value === 'object') for (const [key, each] of Object.entries(value)) leavesOf(each, `${pointer}/${key.replace(/~/g, '~0').replace(/\//g, '~1')}`, found);
  else found.add(pointer);
}

function boundIn(value, found) {
  if (value === null || typeof value !== 'object') return;
  for (const [key, each] of Object.entries(value)) {
    if ((key === '@path' || key === 'path') && typeof each === 'string' && each.startsWith('/')) found.add(each);
    boundIn(each, found);
  }
}

// Every place of the data model that the page fills or binds: a check asks for them all, so that a value written elsewhere shows.
// A page with more than pathCap of them has the rest in `cut`.
export function dataOf(lines) {
  const found = new Set();
  for (const { updateDataModel, updateComponents } of lines) {
    if (updateDataModel) leavesOf(updateDataModel.value, (updateDataModel.path ?? '').replace(/\/$/, ''), found);
    if (updateComponents) boundIn(updateComponents.components, found);
  }
  const paths = [...found].filter((path) => path !== '' && !lists.some((id) => path.startsWith(`/${id}`)));
  return { data: Object.fromEntries(paths.slice(0, pathCap).map((path) => [path, null])), cut: Math.max(0, paths.length - pathCap) };
}
