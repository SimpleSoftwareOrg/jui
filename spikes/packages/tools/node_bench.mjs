import { spawnSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { performance } from 'node:perf_hooks';
import { pathToFileURL } from 'node:url';

const [site, mode, argument] = process.argv.slice(2);
const manifest = JSON.parse(readFileSync(join(site, 'manifest.json'), 'utf8'));
const now = () => performance.now();
const compile = (url) => WebAssembly.compile(readFileSync(join(site, url)));
const loaderOf = (linkage) => import(pathToFileURL(join(site, `loader_${linkage}.js`)));
const { runScenario } = await import(pathToFileURL(join(site, 'scenario.js')));

async function one(linkage) {
  const { result } = await runScenario({ manifest, linkage, compile, loader: await loaderOf(linkage), now });
  console.log(JSON.stringify({ runtime: `node ${process.version}`, ...result }));
}

async function instantiateWith(linkage, url, slot, name) {
  const loader = await loaderOf(linkage);
  const core = await loader.instantiateCore(await compile(manifest.linkages[linkage].core), manifest.layout);
  return loader.instantiatePackage(core, await compile(url), slot, name);
}

async function crossings() {
  const loader = await loaderOf('window');
  const core = await loader.instantiateCore(await compile(manifest.linkages.window.core), manifest.layout);
  let calls = 0;
  for (const name of Object.keys(core.env).filter((key) => key.startsWith('sdk_'))) {
    const target = core.env[name];
    core.env[name] = (...values) => { calls++; return target(...values); };
  }
  for (const entry of Object.values(manifest.catalogs)) {
    await loader.instantiatePackage(core, await compile(manifest.linkages.window.packages[entry.package]), entry.slot, entry.package);
  }
  core.exports.core_scene(48, 4, 24);
  core.exports.core_frame();
  return { sdkCallsPerFrame: calls, componentCallsPerFrame: core.exports.core_package_calls(), digest: core.exports.core_digest() >>> 0 };
}

function residency() {
  const resident = () => process.memoryUsage().rss;
  const before = resident();
  const memory = new WebAssembly.Memory({ initial: 256, maximum: 256 });
  const reserved = resident();
  new Uint8Array(memory.buffer).fill(1, 0, 1 << 20);
  return { reserve16MiBResidentKiB: Math.round((reserved - before) / 1024), touch1MiBResidentKiB: Math.round((resident() - reserved) / 1024) };
}

async function checks() {
  const window = manifest.linkages.window.packages;
  const records = manifest.linkages.records.packages;
  const side = manifest.linkages.side.packages;
  const result = {
    windowBadAbi: await instantiateWith('window', manifest.tests.windowBadAbi, 1, 'chart'),
    windowWrongSlot: await instantiateWith('window', window.basic, 1, 'basic'),
    recordsWrongSlot: await instantiateWith('records', records.basic, 1, 'basic'),
    sideWrongCatalog: await instantiateWith('side', side.basic, 1, 'basic'),
    windowGood: await instantiateWith('window', window.chart, 1, 'chart'),
    ...(await crossings()),
    ...residency(),
  };
  console.log(JSON.stringify({ checks: result }));
}

function parent(runs) {
  for (let run = 0; run < runs; run++) {
    for (const linkage of Object.keys(manifest.linkages)) {
      const child = spawnSync(process.execPath, [process.argv[1], site, 'one', linkage], { encoding: 'utf8' });
      if (child.status !== 0) throw new Error(child.stderr);
      process.stdout.write(child.stdout);
    }
  }
}

if (mode === 'one') await one(argument);
else if (mode === 'checks') await checks();
else parent(Number(argument || 5));
