import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const [built, layoutPath, site] = process.argv.slice(2);
mkdirSync(site, { recursive: true });
const layout = JSON.parse(readFileSync(layoutPath, 'utf8'));
const packages = {};
const sha256 = {};

function publish(name) {
  const bytes = readFileSync(join(built, `${name}.wasm`));
  const digest = createHash('sha256').update(bytes).digest('hex');
  const url = `${name}.${digest.slice(0, 12)}.wasm`;
  writeFileSync(join(site, url), bytes);
  return { url, digest };
}

for (const name of ['core', 'basic', 'chart', 'chart_bad_abi', 'chart_bad_catalog', 'chart_outside']) {
  const { url, digest } = publish(name);
  packages[name] = url;
  sha256[name] = digest;
}
const catalogs = Object.fromEntries(layout.catalogs.map((row) => [row.catalog, { package: row.package, slot: row.slot, hash: row.hash }]));
const manifest = { abiHash: layout.abiHash, layout: { memoryPages: layout.memoryPages, tableSlots: layout.tableSlots }, catalogs,
  surface: { catalogs: layout.catalogs.map((row) => row.catalog) }, core: packages.core, packages, sha256 };
writeFileSync(join(site, 'manifest.json'), JSON.stringify(manifest, null, 1));
