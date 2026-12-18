import { readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { join } from 'node:path';

const [spike, out, abiSalt = ''] = process.argv.slice(2);
mkdirSync(out, { recursive: true });

function fnv(text) {
  let hash = 2166136261;
  for (const byte of Buffer.from(text)) hash = Math.imul(hash ^ byte, 16777619) >>> 0;
  return hash;
}

function table(name) {
  const [head, ...rows] = readFileSync(join(spike, name), 'utf8').trim().split('\n').map((line) => line.split('\t'));
  return rows.map((row) => Object.fromEntries(head.map((key, index) => [key, row[index]])));
}

const hex = (value) => `0x${value.toString(16).padStart(8, '0')}u`;
const abiText = ['sdk/jui_sdk.h', 'records/records.h'].map((path) => readFileSync(join(spike, path), 'utf8')).join('') + abiSalt;
const abiHash = fnv(abiText);
const catalogs = table('catalogs.tsv').map((row) => ({ ...row, slot: Number(row.slot), hash: fnv(`${row.catalog}:${row.components}`) }));

writeFileSync(join(out, 'sdk_abi.h'), [
  '#ifndef JUI_PACKAGES_SDK_ABI_H', '#define JUI_PACKAGES_SDK_ABI_H', '', '#include <stdint.h>', '',
  'enum : uint32_t {', `    sdk_abi_hash = ${hex(abiHash)},`,
  ...catalogs.map((row) => `    catalog_hash_${row.package} = ${hex(row.hash)},`), '};', '', '#endif', ''].join('\n'));

const pageBytes = 65536;
const nullGuard = 1024;
let memoryCursor = nullGuard;
let tableCursor = 1;
const windows = table('windows.tsv').map((row) => {
  const window = { name: row.name, memoryFirst: memoryCursor, memoryEnd: memoryCursor + Number(row.memory_bytes),
    tableFirst: tableCursor, tableEnd: tableCursor + Number(row.table_slots), stackBytes: Number(row.stack_bytes) };
  memoryCursor = window.memoryEnd;
  tableCursor = window.tableEnd;
  return window;
});
const memoryPages = Math.ceil(memoryCursor / pageBytes);
const packages = windows.filter((window) => window.name !== 'core');

writeFileSync(join(out, 'windows.h'), [
  '#ifndef JUI_PACKAGES_WINDOWS_H', '#define JUI_PACKAGES_WINDOWS_H', '', '#include <stdint.h>', '',
  'typedef struct {', '    uint32_t memory_first;', '    uint32_t memory_end;', '    uint32_t table_first;', '    uint32_t table_end;',
  '} PackageWindow;', '',
  `enum {`, `    window_package_count = ${packages.length},`, `    window_memory_pages = ${memoryPages},`,
  `    window_table_slots = ${tableCursor}`, '};', '',
  'static const PackageWindow package_windows[window_package_count] = {',
  ...packages.map((window) => `    {${window.memoryFirst}u, ${window.memoryEnd}u, ${window.tableFirst}u, ${window.tableEnd}u},`),
  '};', '', '#endif', ''].join('\n'));

writeFileSync(join(out, 'windows.env'), [
  ...windows.map((window) => `${window.name}_window_flags="-Wl,--global-base=${window.memoryFirst} -Wl,--table-base=${window.tableFirst} -Wl,-z,stack-size=${window.stackBytes} -Wl,--no-stack-first"`),
  ...windows.map((window) => `${window.name}_window_end=${window.memoryEnd}`),
  `window_memory_pages=${memoryPages}`, `window_table_slots=${tableCursor}`, ''].join('\n'));

writeFileSync(join(out, 'layout.json'), JSON.stringify({ abiHash, memoryPages, tableSlots: tableCursor, windows,
  catalogs: catalogs.map(({ slot, package: name, catalog, hash }) => ({ slot, package: name, catalog, hash })) }, null, 1));
