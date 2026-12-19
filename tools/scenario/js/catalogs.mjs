import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';

const childReference = /\/(Child|ChildList)$/;

function childKeys(definition) {
  const properties = Object.entries(definition.properties ?? {});
  return new Set(properties.filter(([key, value]) => key === 'child' || key === 'children' || childReference.test(value.$ref ?? '')).map(([key]) => key));
}

function modelOf(root, path) {
  const result = spawnSync('bash', [join(root, 'tools/packages/catalog.sh'), 'json', path], { encoding: 'utf8' });
  if (result.status !== 0) throw new Error(`catalog.sh json ${path}: ${result.stderr}`);
  const model = JSON.parse(result.stdout);
  const document = JSON.parse(readFileSync(path, 'utf8'));
  const types = new Map(model.components.map((component) => [component.name, {
    kind: component.kind,
    slots: new Map(component.properties.map((property) => [property.name, property])),
    children: childKeys(document.components[component.name] ?? {}),
  }]));
  return { hash: model.hash, types };
}

export function loadCatalogs(root) {
  const catalogs = new Map();
  const directory = join(root, 'catalogs');
  if (!existsSync(directory)) return catalogs;
  for (const name of readdirSync(directory)) {
    const path = join(directory, name, 'catalog.json');
    if (!existsSync(path)) continue;
    const document = JSON.parse(readFileSync(path, 'utf8'));
    catalogs.set(document.catalogId, modelOf(root, path));
  }
  return catalogs;
}
