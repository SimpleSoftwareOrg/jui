import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { loadBasic } from './basic.mjs';

const childReference = /\/(Child|ChildList)$/;

const locationDepth = 8;

function referenceKind(schema) {
  const match = childReference.exec(schema.$ref ?? '');
  if (match) return match[1] === 'ChildList' ? 'child_list' : 'component_id';
  return /\/ComponentId$/.test(schema.$ref ?? '') ? 'component_id' : null;
}

function resolved(schema, document) {
  let node = schema;
  for (let seen = 0; node?.$ref?.startsWith('#/') && seen < locationDepth; seen += 1) {
    node = node.$ref.slice(2).split('/').reduce((at, part) => at?.[part], document);
  }
  return node ?? {};
}

function locationsOf(schema, pointer, document, depth, out) {
  const kind = referenceKind(schema);
  if (kind) {
    out.push({ pattern: pointer, kind });
    return out;
  }
  const node = resolved(schema, document);
  if (depth >= locationDepth || node === schema && node.$ref) return out;
  if (node.items) locationsOf(node.items, `${pointer}/*`, document, depth + 1, out);
  for (const [key, value] of Object.entries(node.properties ?? {})) locationsOf(value, `${pointer}/${key}`, document, depth + 1, out);
  return out;
}

function locations(definition, document) {
  const properties = Object.entries(definition.properties ?? {});
  const named = properties.filter(([key]) => key === 'child' || key === 'children');
  const found = named.map(([key]) => ({ pattern: key, kind: key === 'child' ? 'component_id' : 'child_list' }));
  for (const [key, value] of properties.filter(([name]) => name !== 'child' && name !== 'children')) locationsOf(value, key, document, 0, found);
  return found;
}

function hintsOf(components) {
  if (!components.some((component) => component.sizeHint)) return new Uint8Array(0);
  const bytes = new Uint8Array(components.length * 4);
  const view = new DataView(bytes.buffer);
  for (const component of components.filter((each) => each.sizeHint)) {
    view.setUint16(component.kind * 4, component.sizeHint.width ?? 0, true);
    view.setUint16(component.kind * 4 + 2, component.sizeHint.height ?? 0, true);
  }
  return bytes;
}

function modelOf(root, path) {
  const result = spawnSync('bash', [join(root, 'tools/packages/catalog.sh'), 'json', path], { encoding: 'utf8' });
  if (result.status !== 0) throw new Error(`catalog.sh json ${path}: ${result.stderr}`);
  const model = JSON.parse(result.stdout);
  const document = JSON.parse(readFileSync(path, 'utf8'));
  const types = new Map(model.components.map((component) => [component.name, {
    kind: component.kind,
    slots: new Map(component.properties.map((property) => [property.name, property])),
    locations: locations(document.components[component.name] ?? {}, document),
  }]));
  return { hash: BigInt(model.hash), types, hints: hintsOf(model.components) };
}

// The settings a catalog lets be bound to the data: component name to property names.
export function bindableSettings(root) {
  const found = new Map();
  for (const [name, type] of loadBasic(root).types) {
    found.set(name, new Set(type.schema.filter((property) => property.kind.startsWith('dynamic_')).map((property) => property.name)));
  }
  for (const pack of readdirSync(join(root, 'catalogs'))) {
    const path = join(root, 'catalogs', pack, 'catalog.json');
    if (!existsSync(path)) continue;
    for (const [name, schema] of Object.entries(JSON.parse(readFileSync(path, 'utf8')).components)) {
      const bound = Object.entries(schema.properties ?? {}).filter(([, value]) => /\/(Dynamic[A-Za-z]*|NumberList)"/.test(JSON.stringify(value.$ref ?? '')));
      found.set(name, new Set(bound.map(([key]) => key)));
    }
  }
  return found;
}

export function loadCatalogs(root) {
  const catalogs = new Map();
  const directory = join(root, 'catalogs');
  const basic = loadBasic(root);
  catalogs.set(basic.id, basic);
  if (!existsSync(directory)) return catalogs;
  for (const name of readdirSync(directory)) {
    const path = join(directory, name, 'catalog.json');
    if (!existsSync(path)) continue;
    const document = JSON.parse(readFileSync(path, 'utf8'));
    catalogs.set(document.catalogId, modelOf(root, path));
  }
  return catalogs;
}
