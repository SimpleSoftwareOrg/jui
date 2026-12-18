import { readFileSync, existsSync } from 'node:fs';
import { join } from 'node:path';

const [results, layoutPath] = process.argv.slice(2);
const read = (name) => (existsSync(join(results, name)) ? readFileSync(join(results, name), 'utf8') : '');
const lines = (name) => read(name).split('\n').filter(Boolean).map((line) => JSON.parse(line));
const sizes = JSON.parse(read('sizes.json'));
const checks = JSON.parse(read('checks.json')).checks;
const layout = JSON.parse(readFileSync(layoutPath, 'utf8'));
const nodeRuns = lines('node.jsonl');
const chromeRuns = lines('chrome.jsonl').filter((run) => !run.error);
const nativeRuns = lines('native.jsonl');
const linkages = ['monolith', 'window', 'records', 'side'];
const files = { monolith: ['monolith'], window: ['core_window', 'basic_window', 'chart_window'],
  records: ['core_records', 'basic_records', 'chart_records'], side: ['core_side', 'basic_side', 'chart_side'] };
const loaderScripts = { monolith: 'loader_monolith.js', window: 'loader_window.js', records: 'loader_records.js', side: 'loader_side.js' };

const median = (values) => {
  const sorted = values.filter((value) => Number.isFinite(value)).sort((left, right) => left - right);
  if (!sorted.length) return NaN;
  const middle = sorted.length >> 1;
  return sorted.length % 2 ? sorted[middle] : (sorted[middle - 1] + sorted[middle]) / 2;
};
const fixed = (value, digits = 2) => (Number.isFinite(value) ? value.toFixed(digits) : 'n/a');
const thousands = (value) => (Number.isFinite(value) ? Math.round(value).toLocaleString('en-US') : 'n/a');
const wasm = (name) => sizes.wasm.find((entry) => entry.file === `${name}.wasm`);
const script = (list, name) => list.find((entry) => entry.file === name);
const table = (head, rows) => [`| ${head.join(' | ')} |`, `|${head.map(() => '---').join('|')}|`,
  ...rows.map((row) => `| ${row.join(' | ')} |`)].join('\n');

function sizeSection() {
  const rows = [];
  for (const linkage of linkages) {
    for (const name of files[linkage]) {
      const entry = wasm(name);
      rows.push([linkage, `\`${name}.wasm\``, thousands(entry.raw), thousands(entry.gzip), thousands(entry.brotli),
        entry.imports, entry.exports]);
    }
    const total = (key) => files[linkage].reduce((sum, name) => sum + wasm(name)[key], 0);
    rows.push([`**${linkage} total**`, `${files[linkage].length} file(s), each compressed alone`, `**${thousands(total('raw'))}**`,
      `**${thousands(total('gzip'))}**`, `**${thousands(total('brotli'))}**`, '', '']);
  }
  for (const name of ['core_only', 'sdk_only', 'basic_selfcontained']) {
    const entry = wasm(name);
    rows.push(['reference', `\`${name}.wasm\``, thousands(entry.raw), thousands(entry.gzip), thousands(entry.brotli), entry.imports, entry.exports]);
  }
  return table(['linkage', 'file', 'raw', 'gzip -9', 'brotli 11', 'imports', 'exports'], rows);
}

function loaderSection() {
  return table(['loader', 'raw', 'gzip -9', 'brotli 11', 'minified raw', 'minified gzip -9', 'minified brotli 11'],
    linkages.map((linkage) => {
      const plain = script(sizes.scripts, loaderScripts[linkage]);
      const small = script(sizes.minified, loaderScripts[linkage]) || {};
      return [`\`${loaderScripts[linkage]}\``, thousands(plain.raw), thousands(plain.gzip), thousands(plain.brotli),
        thousands(small.raw), thousands(small.gzip), thousands(small.brotli)];
    }));
}

function sectionSection() {
  const keys = ['import', 'export', 'element', 'code', 'data', 'custom:dylink.0', 'type', 'global', 'start', 'function'];
  const names = ['monolith', 'core_only', 'core_window', 'basic_window', 'chart_window', 'core_records', 'basic_records', 'chart_records',
    'core_side', 'basic_side', 'chart_side', 'sdk_only', 'basic_selfcontained'];
  return table(['module', ...keys, 'raw'], names.map((name) => {
    const entry = wasm(name);
    return [`\`${name}\``, ...keys.map((key) => entry.sections[key] ?? 0), entry.raw];
  }));
}

function memorySection() {
  const pageKiB = 64;
  return table(['module', 'memory', 'pages (KiB)', 'top of stack or window use', 'dylink memory'], sizes.wasm
    .filter((entry) => !/^(sdk_only|basic_selfcontained)|bad_abi/.test(entry.file))
    .map((entry) => [`\`${entry.file}\``, entry.memory ? (entry.memory.own ? 'own' : 'imported') : 'imported (PIC)',
      entry.memory ? `${entry.memory.minimum} (${entry.memory.minimum * pageKiB})` : '-',
      entry.stackTop ?? '-', entry.dylink ? `${entry.dylink.memorySize} B, table ${entry.dylink.tableSize}` : '-']));
}

function timeRow(runs, linkage, pick) {
  return median(runs.filter((run) => run.linkage === linkage).map(pick));
}

function loadSection(runs, modes) {
  const rows = [];
  for (const mode of modes) {
    for (const linkage of linkages) {
      const subset = runs.filter((run) => (run.mode || 'cold') === mode && run.linkage === linkage);
      if (!subset.length) continue;
      const pick = (selector) => fixed(median(subset.map(selector)), 2);
      rows.push([mode, linkage, pick((run) => run.coreCompileMs), pick((run) => run.coreInstantiateMs),
        pick((run) => run.packages.basic.compileMs), pick((run) => run.packages.basic.instantiateMs),
        pick((run) => run.packages.chart.compileMs), pick((run) => run.packages.chart.instantiateMs),
        pick((run) => run.packages.chart.readyMs), subset.length]);
    }
  }
  return table(['source', 'linkage', 'core compile ms', 'core instantiate ms', 'basic compile ms', 'basic instantiate ms',
    'chart compile ms', 'chart instantiate ms', 'createSurface → both packages registered ms', 'runs'], rows);
}

function frameSection() {
  const crossings = checks.sdkCallsPerFrame + checks.componentCallsPerFrame;
  const rows = [];
  for (const [label, runs] of [['node', nodeRuns], ['Chrome', chromeRuns]]) {
    const base = timeRow(runs, 'monolith', (run) => run.frameUs);
    for (const linkage of linkages) {
      const frame = timeRow(runs, linkage, (run) => run.frameUs);
      const extra = (frame - base) * 1000;
      const subset = runs.filter((run) => run.linkage === linkage);
      const exchanges = subset[0]?.exchangesPerFrame;
      rows.push([label, linkage, fixed(frame), fixed(extra / 1000), fixed(extra / checks.componentCallsPerFrame, 1),
        fixed(extra / crossings, 2), exchanges ? `${exchanges} exchanges, ${thousands(subset[0].bytesPerFrame)} B copied` : '-',
        subset.length]);
    }
  }
  return table(['runtime', 'linkage', 'µs per frame', 'extra µs vs monolith', 'extra ns per component call',
    'extra ns per boundary crossing', 'records traffic per frame', 'runs'], rows);
}

function nativeSection() {
  const rows = [];
  for (const variant of ['static', 'dlopen']) {
    const subset = nativeRuns.filter((run) => run.variant === variant);
    rows.push([variant, fixed(median(subset.map((run) => run.frame_ns)) / 1000), fixed(median(subset.map((run) => run.load_ns)) / 1000, 1),
      thousands(median(subset.map((run) => run.loader_heap_bytes))), subset[0]?.digest ?? 'n/a', subset.length]);
  }
  return table(['x86-64 Linux', 'µs per frame', 'load both packages µs', 'heap bytes the loader allocated', 'digest', 'runs'], rows);
}

function nativeSizeSection() {
  const rows = [];
  for (const [label, list] of [['x86-64', sizes.native], ['arm64 Android', sizes.android]]) {
    for (const entry of list.filter((item) => item.file.endsWith('.so'))) {
      rows.push([label, `\`${entry.file}\``, thousands(entry.raw), thousands(entry.gzip), thousands(entry.loaded),
        thousands(entry.sections['.text'] ?? 0), thousands((entry.sections['.dynsym'] ?? 0) + (entry.sections['.dynstr'] ?? 0)),
        thousands(entry.sections['.bss'] ?? 0)]);
    }
  }
  return table(['target', 'file (stripped)', 'file bytes', 'gzip -9', 'loaded sections', '.text', '.dynsym + .dynstr', '.bss'], rows);
}

const digests = new Set([...nodeRuns, ...chromeRuns].map((run) => run.endFrame.digest).concat(nativeRuns.map((run) => run.digest)));
console.log(`## Sizes (bytes)\n\n${sizeSection()}\n`);
console.log(`## Loaders (bytes)\n\n${loaderSection()}\n`);
console.log(`## Sections (bytes)\n\n${sectionSection()}\n`);
console.log(`## Memory\n\nwindow table: ${layout.memoryPages} pages, ${layout.tableSlots} table slots\n\n${memorySection()}\n`);
console.log(`## Load (node, fresh process per run)\n\n${loadSection(nodeRuns, ['cold'])}\n`);
console.log(`## Load (Chrome)\n\n${loadSection(chromeRuns, ['cold', 'http', 'cache'])}\n`);
console.log(`## Frame cost\n\n${checks.componentCallsPerFrame} component calls and ${checks.sdkCallsPerFrame} SDK calls per frame\n\n${frameSection()}\n`);
console.log(`## Native\n\n${nativeSection()}\n\n${nativeSizeSection()}\n`);
console.log(`## Checks\n\n\`${JSON.stringify(checks)}\`\n\ndistinct end-of-frame digests over every run: ${[...digests].join(', ')}`);
