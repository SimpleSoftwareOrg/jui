import { createHash } from 'node:crypto';
import { copyFileSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const [built, layoutPath, webSource, site] = process.argv.slice(2);
mkdirSync(site, { recursive: true });
const layout = JSON.parse(readFileSync(layoutPath, 'utf8'));

function publish(name) {
  if (!name) return null;
  const bytes = readFileSync(join(built, `${name}.wasm`));
  const url = `${name}.${createHash('sha256').update(bytes).digest('hex').slice(0, 12)}.wasm`;
  writeFileSync(join(site, url), bytes);
  return url;
}

const linkage = (core, basic, chart) => ({ core: publish(core), packages: { basic: publish(basic), chart: publish(chart) } });
const manifest = {
  abiHash: layout.abiHash,
  layout: { memoryPages: layout.memoryPages, tableSlots: layout.tableSlots },
  catalogs: Object.fromEntries(layout.catalogs.map((row) => [row.catalog, { package: row.package, slot: row.slot, hash: row.hash }])),
  surface: { catalogs: layout.catalogs.map((row) => row.catalog) },
  linkages: {
    monolith: linkage('monolith', null, null),
    window: linkage('core_window', 'basic_window', 'chart_window'),
    records: linkage('core_records', 'basic_records', 'chart_records'),
    side: linkage('core_side', 'basic_side', 'chart_side'),
  },
  tests: { windowBadAbi: publish('chart_window_bad_abi') },
};
writeFileSync(join(site, 'manifest.json'), JSON.stringify(manifest, null, 1));
for (const file of ['index.html', 'bench.js', 'scenario.js', 'loader_monolith.js', 'loader_window.js', 'loader_records.js', 'loader_side.js']) {
  copyFileSync(join(webSource, file), join(site, file));
}
