import { readFileSync } from 'node:fs';
import { join } from 'node:path';

const componentId = 'component_id';

function arrayBody(source, name) {
  const start = source.indexOf(`${name}[] = {`);
  if (start < 0) throw new Error(`basic.c: no ${name}`);
  const open = source.indexOf('{', start);
  let depth = 0;
  for (let at = open; at < source.length; at += 1) {
    if (source[at] === '{') depth += 1;
    if (source[at] === '}') depth -= 1;
    if (depth === 0) return source.slice(open + 1, at);
  }
  throw new Error(`basic.c: ${name} is not closed`);
}

function rows(body) {
  return [...body.matchAll(/\{([^{}]*)\}/g)].map((match) => match[1].split(',').map((field) => field.trim()));
}

function strings(source) {
  const start = source.indexOf('_strings[] =');
  const end = source.indexOf(';', start);
  const pieces = [...source.slice(start, end).matchAll(/"((?:[^"\\]|\\.)*)"/g)].map((match) => match[1]);
  const text = pieces.join('').replace(/\\000/g, '\0').replace(/\\(["\\])/g, '$1');
  return Buffer.from(text, 'latin1');
}

function textAt(blob, offset) {
  const end = blob.indexOf(0, offset);
  return blob.subarray(offset, end < 0 ? blob.length : end).toString('utf8');
}

function kindOf(identifier) {
  return identifier.replace(/^catalog_kind_/, '');
}

const requiredFlag = 1;
const listedKinds = new Set(['enum', 'dynamic_enum']);

function numbers(body) {
  return body.split(',').map((field) => field.trim()).filter((field) => field !== '').map(Number);
}

function propertyOf(row, blob, names) {
  const [name, kind, flags, first, count] = row;
  const values = listedKinds.has(kindOf(kind)) ? names.slice(Number(first), Number(first) + Number(count)).map((at) => textAt(blob, at)) : [];
  return { name: textAt(blob, Number(name)), kind: kindOf(kind), required: (Number(flags) & requiredFlag) !== 0, values };
}

export function loadBasic(root) {
  const source = readFileSync(join(root, 'protocol/catalogs/basic.c'), 'utf8');
  const blob = strings(source);
  const names = numbers(arrayBody(source, 'protocol_catalog_basic_names'));
  const schema = rows(arrayBody(source, 'protocol_catalog_basic_properties')).map((row) => propertyOf(row, blob, names));
  const properties = schema.map((property) => property.name);
  const locations = rows(arrayBody(source, 'protocol_catalog_basic_locations'))
    .map((row) => ({ pattern: textAt(blob, Number(row[0])), kind: kindOf(row[1]), key: Number(row[2]) }));
  const tail = source.slice(source.indexOf('const ProtocolCatalog protocol_catalog_basic ='));
  const id = /\{"([^"]+)"/.exec(tail)[1];
  const hash = BigInt(/(0x[0-9a-f]+)u[,}]/.exec(tail)[1]);
  const types = new Map(rows(arrayBody(source, 'protocol_catalog_basic_types')).map((row, kind) => {
    const [name, , first, count, , , , , place, many] = row.map(Number);
    const members = properties.slice(first, first + count);
    return [textAt(blob, name), { kind, members, schema: schema.slice(first, first + count), locations: locations.slice(place, place + many) }];
  }));
  return { id, hash, typeCount: types.size, types };
}

function matches(pattern, pointer) {
  const wanted = pattern.split('/');
  const found = pointer.split('/');
  return wanted.length === found.length && wanted.every((part, i) => (part === '*' ? /^[0-9]+$/.test(found[i]) : part === found[i]));
}

export function locationKind(type, pointer) {
  return type.locations.find((location) => matches(location.pattern, pointer))?.kind ?? 'any';
}

export function nestedUnder(type, key) {
  return type.locations.some((location) => location.pattern.includes('/') && location.pattern.split('/')[0] === key);
}

function escape(key) {
  return key.replace(/~/g, '~0').replace(/\//g, '~1');
}

export function nestedReferences(type, key, value) {
  const found = [];
  const walk = (node, pointer) => {
    if (Array.isArray(node)) node.forEach((item, i) => visit(item, `${pointer}/${i}`));
    else if (node !== null && typeof node === 'object') Object.entries(node).forEach(([name, item]) => visit(item, `${pointer}/${escape(name)}`));
  };
  const visit = (node, pointer) => {
    if (typeof node === 'string') {
      if (locationKind(type, pointer) === componentId) found.push({ pointer, id: node });
      return;
    }
    walk(node, pointer);
  };
  walk(value, escape(key));
  return found;
}
