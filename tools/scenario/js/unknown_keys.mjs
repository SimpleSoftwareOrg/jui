// node tools/scenario/js/unknown_keys.mjs PATH...: every key of a component that its catalog does not have, with the nearest known name.
// A core drops such a key without a word, so a page with a misspelt one only looks wrong. PATH is a file of A2UI messages (JSON, or one
// JSON value per line, so a scenario too) or a folder of them; a host runs it over its own pages. Exit 1 when a key is found.
// A component that no catalog has is named too. A scenario that sends either on purpose says so in its header:
// {"scenario": {"unknownKeys": ["TextField.nonsense", "NoSuchComponent"]}}.
import { readFileSync, readdirSync, statSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from './catalogs.mjs';

// What every component may say; the bare names are the older spellings the protocol takes (protocol/src/legacy.c).
const common = ['id', 'component', 'weight', '@catalogId', '@accessibility', '@metadata', '@checks', 'catalogId', 'accessibility',
  'metadata', 'checks'];

function knownKeys(type) {
  const own = type.members ?? [...type.slots.keys()];
  return [...new Set([...own, ...type.locations.map((location) => location.pattern.split('/')[0])])];
}

function distance(from, to) {
  let row = Array.from({ length: to.length + 1 }, (_, i) => i);
  for (let i = 1; i <= from.length; i += 1) {
    const next = [i];
    for (let j = 1; j <= to.length; j += 1) {
      next[j] = Math.min(row[j] + 1, next[j - 1] + 1, row[j - 1] + (from[i - 1] === to[j - 1] ? 0 : 1));
    }
    row = next;
  }
  return row[to.length];
}

export function nearest(key, names) {
  const ranked = names.map((name) => ({ name, far: distance(key.toLowerCase(), name.toLowerCase()) })).sort((a, b) => a.far - b.far);
  return ranked.length && ranked[0].far <= Math.max(2, Math.floor(key.length / 3)) ? ranked[0].name : null;
}

// The values of a file: the whole of it as one JSON value, or one per line; an empty line or one that starts with // is skipped, as in compile.mjs.
function values(path) {
  const text = readFileSync(path, 'utf8');
  try {
    return [{ line: 1, value: JSON.parse(text) }];
  } catch {
    return text.split('\n').flatMap((each, i) => (each.trim() && !each.trimStart().startsWith('//') ? [{ line: i + 1, value: JSON.parse(each) }] : []));
  }
}

// Calls `found(name, body)` for every createSurface and updateComponents anywhere inside `value`.
function messages(value, found) {
  if (value === null || typeof value !== 'object') return;
  for (const [name, body] of Object.entries(value)) {
    if ((name === 'createSurface' || name === 'updateComponents') && body !== null && typeof body === 'object') found(name, body);
    else messages(body, found);
  }
}

export function unknownKeys(catalogs, path) {
  const surfaces = new Map();
  const allowed = new Set();
  const out = [];
  for (const { line, value } of values(path)) {
    for (const key of value?.scenario?.unknownKeys ?? []) allowed.add(key);
    messages(value, (name, body) => {
      if (name === 'createSurface') surfaces.set(body.surfaceId, body.catalogId);
      for (const component of body.components ?? []) {
        const catalog = catalogs.get(component['@catalogId'] ?? component.catalogId ?? surfaces.get(body.surfaceId));
        const type = catalog?.types.get(component.component);
        if (!type) {
          if (!allowed.has(component.component)) out.push({ line, component: component.component, id: component.id });
          continue;
        }
        const known = knownKeys(type);
        for (const key of Object.keys(component)) {
          if (known.includes(key) || common.includes(key) || allowed.has(`${component.component}.${key}`)) continue;
          out.push({ line, component: component.component, id: component.id, key, nearest: nearest(key, [...known, ...common]) });
        }
      }
    });
  }
  return out;
}

function files(path) {
  if (!statSync(path).isDirectory()) return [path];
  return readdirSync(path).sort().flatMap((name) => {
    const inside = join(path, name);
    if (statSync(inside).isDirectory()) return files(inside);
    return /\.jsonl?$/.test(name) ? [inside] : [];
  });
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const paths = process.argv.slice(2);
  if (!paths.length) {
    console.error('usage: node tools/scenario/js/unknown_keys.mjs PATH...');
    process.exit(2);
  }
  const catalogs = loadCatalogs(resolve(dirname(fileURLToPath(import.meta.url)), '../../..'));
  let count = 0;
  const all = paths.flatMap(files);
  for (const path of all) {
    for (const found of unknownKeys(catalogs, path)) {
      count += 1;
      const hint = found.nearest ? `, nearest: "${found.nearest}"` : '';
      const what = found.key === undefined ? 'unknown component' : `unknown key "${found.key}"${hint}`;
      console.log(`${path}:${found.line}: ${found.component} ${found.id}: ${what}`);
    }
  }
  console.log(`unknown_keys: ${count} in ${all.length} files`);
  process.exit(count ? 1 : 0);
}
