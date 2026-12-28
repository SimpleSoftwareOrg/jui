import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';

const [llvmRoot, work] = process.argv.slice(2);
const llvm = join(llvmRoot, 'bin');
const root = resolve(dirname(fileURLToPath(import.meta.url)), '../../..');

globalThis.self ??= globalThis;
globalThis.document ??= {};
globalThis.performance ??= { now: () => Date.now() };
const { createPackageLoader, createWindows } = await import(pathToFileURL(join(root, 'platform/web/js/render_host.js')).href);

const windowsTable = join(work, 'mismatch_windows.tsv');
writeFileSync(windowsTable, 'name\tmemory_bytes\ttable_slots\tstack_bytes\ncore\t61440\t8\t1024\npkg\t4096\t4\t1024\n');

const coreOld = `
#include <stdint.h>
uint32_t sdk_token(uint32_t token) { return token + 1; }
static uint32_t called;
uint32_t core_register(uint32_t slot, uint32_t abi) {
  (void)slot;
  if (abi != 100u) return 2u;
  called = 1u;
  return 0u;
}
uint32_t core_frame(void) { return 1u + called; }
`;

const coreNew = `
#include <stdint.h>
uint32_t sdk_token(uint32_t token) __asm__("aa");
uint32_t sdk_token(uint32_t token) { return token + 1; }
static uint32_t called;
uint32_t core_register(uint32_t slot, uint32_t abi) {
  (void)slot;
  if (abi != 200u) return 2u;
  called = 1u;
  return 0u;
}
uint32_t core_frame(void) { return 1u + called; }
`;

const pkgSource = (isNew, abi) => `
#include <stdint.h>
${isNew ? 'uint32_t sdk_token(uint32_t token) __asm__("aa");' : 'uint32_t sdk_token(uint32_t token);'}
static uint32_t value;
uint32_t pkg_package(void) {
  value = sdk_token(41u);
  return ${abi}u;
}
`;

function compile(name, source, role, exports) {
  const src = join(work, `${name}.c`);
  const obj = join(work, `${name}.o`);
  const wasm = join(work, `${name}.wasm`);
  writeFileSync(src, source);
  execFileSync(join(llvm, 'clang-19'), ['--target=wasm32', '-std=c17', '-O2', '-ffreestanding', '-nostdlib', '-c', src, '-o', obj]);
  const flags = execFileSync('bash', [join(root, 'tools/packages/windows.sh'), 'flags', windowsTable, role], { encoding: 'utf8' }).trim().split(/\s+/);
  const args = ['-flavor', 'wasm', '--no-entry', ...flags, ...(role === 'core' ? [] : ['--allow-undefined']),
    ...exports.map((sym) => `--export=${sym}`), '-o', wasm, obj];
  execFileSync(join(llvm, 'lld'), args);
  return readFileSync(wasm);
}

const bytes = {
  coreOld: compile('core_old', coreOld, 'core', ['sdk_token', 'core_register', 'core_frame']),
  coreNew: compile('core_new', coreNew, 'core', ['aa', 'core_register', 'core_frame']),
  pkgOld: compile('pkg_old', pkgSource(false, 100), 'pkg', ['pkg_package']),
  pkgNew: compile('pkg_new', pkgSource(true, 200), 'pkg', ['pkg_package']),
  pkgSwappedAbi: compile('pkg_swapped', pkgSource(true, 201), 'pkg', ['pkg_package']),
};

const warnings = [];
console.warn = (...args) => warnings.push(args.join(' '));

async function runCase(label, coreBytes, pkgBytes) {
  const windows = createWindows({ memoryPages: 2, tableSlots: 13 });
  const core = (await WebAssembly.instantiate(coreBytes, windows.imports)).instance;
  const manifest = { catalogs: { 'jui/pkg/v1': { package: 'pkg', slot: 0 } }, packages: { pkg: 'pkg.wasm' } };
  const origFetch = globalThis.fetch;
  globalThis.fetch = async () => ({ ok: true, status: 200, clone: () => ({ body: { pipeTo: async () => {} } }), arrayBuffer: async () => pkgBytes });
  try {
    const loader = createPackageLoader({
      manifest,
      base: 'http://example.invalid/',
      windows,
      core: { exports: core.exports },
      register: core.exports.core_register,
    });
    const result = await loader.load('jui/pkg/v1');
    const frame = core.exports.core_frame();
    return { label, result, frame };
  } finally {
    globalThis.fetch = origFetch;
  }
}

const fail = (msg) => { console.error(`FAIL ${msg}`); process.exit(1); };

const oldOnNew = await runCase('old-pkg-new-core', bytes.coreNew, bytes.pkgOld);
if (oldOnNew.result.loaded || oldOnNew.result.reason !== 'instantiate' || !/sdk_token/.test(oldOnNew.result.message || '') || oldOnNew.frame !== 1) {
  fail(`old package on new core: ${JSON.stringify(oldOnNew)}`);
}

const newOnOld = await runCase('new-pkg-old-core', bytes.coreOld, bytes.pkgNew);
if (newOnOld.result.loaded || newOnOld.result.reason !== 'instantiate' || !/\baa\b/.test(newOnOld.result.message || '') || newOnOld.frame !== 1) {
  fail(`new package on old core: ${JSON.stringify(newOnOld)}`);
}

const swapped = await runCase('swapped-short-abi', bytes.coreNew, bytes.pkgSwappedAbi);
if (swapped.result.loaded || swapped.result.reason !== 'abi' || swapped.frame !== 1) {
  fail(`swapped short name ABI: ${JSON.stringify(swapped)}`);
}

const matched = await runCase('new-pkg-new-core', bytes.coreNew, bytes.pkgNew);
if (!matched.result.loaded || matched.result.reason !== 'ok' || matched.frame !== 2) {
  fail(`matching new package on new core: ${JSON.stringify(matched)}`);
}

console.log('ok   mismatch: old/new, new/old, swapped-abi refused with rest of page drawn, matching loads');
