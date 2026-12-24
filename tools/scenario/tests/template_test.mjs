// The runner's compiler (js/a2ui.mjs) stands in for the protocol, so both have to make the same program of every bound or computed property of
// every scenario, formatString's above all. What the protocol writes comes from `runner records`.
// Usage: node template_test.mjs RUNNER
import { spawnSync } from 'node:child_process';
import { readdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { createAgent } from '../../../demo/agent/agent.mjs';
import { Compiler, Interner } from '../js/a2ui.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { compileScenario, readScenario } from '../js/compile.mjs';
import { decodeRecord, loadTable } from '../js/records.mjs';

const root = join(fileURLToPath(import.meta.url), '../../../..');
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const names = Object.fromEntries(Object.entries(table.ops).map(([name, code]) => [code, name]));
const text = (bytes) => new TextDecoder().decode(bytes);

// A program as one line of its ops; a call's catalog and function numbers are the protocol's own.
function program(blob) {
  const view = new DataView(blob.buffer, blob.byteOffset, blob.byteLength);
  return Array.from({ length: view.getUint32(0, true) }, (_, position) => {
    const at = 8 + position * 20;
    const [code, count, , offset, length] = [0, 1, 2, 3, 4].map((slot) => view.getUint32(at + slot * 4, true));
    const name = names[code];
    const operand = blob.subarray(offset, offset + length);
    if (name === 'number') return `number ${new DataView(operand.buffer, operand.byteOffset, 8).getFloat64(0, true)}`;
    return `${name}${['list', 'object', 'concat'].includes(name) ? ` ${count}` : ''}${length ? ` ${JSON.stringify(text(operand))}` : ''}`;
  }).join(', ');
}

// The last program of each COMPONENT PROPERTY, from records with their names.
function programs(records) {
  const components = new Map();
  const found = new Map();
  for (const record of records) {
    const at = `${record.surface} ${record.component}`;
    if (record.kind === 'component') components.set(at, text(record.component_id));
    if (record.kind !== 'property') continue;
    const name = `${components.get(at)} ${text(record.key_name)}`;
    if (record.value === table.enums.value_program) found.set(name, program(record.text));
    else found.delete(name);
  }
  return found;
}

function protocolRecords(messages) {
  const run = spawnSync(process.argv[2], ['records'], { input: messages.map((message) => `${JSON.stringify(message)}\n`).join(''), maxBuffer: 1 << 28 });
  if (run.status !== 0) throw new Error(`the runner ended with ${run.status}: ${text(run.stderr)}`);
  const records = [];
  for (let at = 0; at < run.stdout.length;) {
    const length = run.stdout.readUInt32LE(at);
    records.push(decodeRecord(table, new Uint8Array(run.stdout.subarray(at, at + length))));
    at += length;
  }
  return records;
}

function compilerRecords(messages) {
  const records = [];
  const bytes = (value) => (typeof value === 'string' ? new TextEncoder().encode(value) : value);
  const compiler = new Compiler(table, new Interner(table), (kind, values) => records.push({ kind, ...values,
    ...(kind === 'component' ? { component_id: bytes(values.component_id) } : {}), ...(kind === 'property' ? { key_name: bytes(values.key_name) } : {}) }));
  for (const message of messages) compiler.message(message);
  return records;
}

// Each way formatString's text can be written, whether or not a scenario writes it.
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const written = ['plain', '${/a}', 'a ${ /a } b', '\\${/a} stays', 'a \\${x} ${/b}', '${}', '${${/a}}', "${'it\\'s'}", '${"q\\n"}', '${-1.5e+2}', '${.5}',
  '${true} ${false} ${null}', '${trueish}', "${formatDate(value:${/now}, format:'d MMM')}", '${formatCurrency(value: ${/sum}, currency: "EUR")} due',
  "${pluralize(value: ${/n}, one: 'one', other: '${/n} items')}", '${and(values: ${/a})}', '${upper(value: formatNumber(value: 2))}',
  '${@index()}', '${@index(offset: 1)}. ${name}', '$ {not} $x { } }'];
const own = { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic, components: [
  { id: 'root', component: 'Column', children: written.map((_, index) => `t${index}`) },
  ...written.map((value, index) => ({ id: `t${index}`, component: 'Text', text: { '@call': 'formatString', args: { value } } }))] } };

let scenarios = 0;
let compared = 0;
let failures = 0;
let skipped = 0;
const started = Date.now();
const files = readdirSync(join(root, 'scenarios'), { recursive: true }).filter((name) => name.endsWith('.jsonl')).sort();
const played = files.map((file) => [file, compileScenario(table, readScenario(join(root, 'scenarios', file)), createAgent).messages.map((each) => each.message)]);
for (const [file, messages] of [['its own texts', [own]], ...played]) {
  const protocol = programs(protocolRecords(messages));
  const compiler = programs(compilerRecords(messages));
  scenarios += file.endsWith('.jsonl') ? 1 : 0;
  if (!file.endsWith('.jsonl') && protocol.size !== written.length) {
    failures += 1;
    console.log(`FAIL ${file}: the protocol made ${protocol.size} programs of ${written.length} texts`);
  }
  // what the protocol refuses or holds back it has no program for; those are other rules' business
  for (const [name, ops] of compiler) {
    if (!protocol.has(name)) {
      skipped += 1;
      continue;
    }
    compared += 1;
    if (protocol.get(name) === ops) continue;
    failures += 1;
    if (failures <= 20) console.log(`FAIL ${file}: ${name}\n  protocol: ${protocol.get(name)}\n  compiler: ${ops}`);
  }
}
console.log(`template_test: ${scenarios} scenarios, ${compared} programs, ${failures} differ, ${skipped} that the protocol has no program for, ${((Date.now() - started) / 1000).toFixed(1)} s`);
process.exit(failures > 0 || compared === 0 ? 1 : 0);
