import { createPackageLoader, createWindows } from '../js/render_host.js';

const swap = (manifest, name, replacement) => {
  manifest.packages[name] = manifest.packages[replacement] || replacement;
  manifest.sha256[name] = manifest.sha256[replacement] || '0'.repeat(64);
};

const variants = {
  good: () => {},
  badAbi: (manifest) => swap(manifest, 'chart', 'chart_bad_abi'),
  badCatalog: (manifest) => swap(manifest, 'chart', 'chart_bad_catalog'),
  outsideWindow: (manifest) => swap(manifest, 'chart', 'chart_outside'),
  missing: (manifest) => { manifest.packages.chart = 'missing.wasm'; delete manifest.sha256.chart; },
  notWasm: (manifest) => { manifest.packages.chart = 'manifest.json'; delete manifest.sha256.chart; },
  tampered: (manifest) => { manifest.sha256.chart = '0'.repeat(64); },
  missingExport: () => {},
};

async function trial(variant, extra) {
  const manifest = await (await fetch('manifest.json', { cache: 'no-store' })).json();
  variants[variant](manifest);
  const windows = createWindows(manifest.layout);
  const started = performance.now();
  const module = await WebAssembly.compileStreaming(fetch(new URL(manifest.packages.core, location.href)));
  const { exports } = await WebAssembly.instantiate(module, windows.imports);
  exports.core_scene(48, 4, 24);
  exports.core_frame();
  const before = { placeholders: exports.core_placeholders(), quads: exports.core_quad_count() };
  const coreExports = { ...exports };
  if (variant === 'missingExport') delete coreExports.sdk_data_value;
  const loader = createPackageLoader({ manifest, base: location.href, windows, core: { exports: coreExports }, register: exports.core_register });
  loader.prefetch(manifest.surface.catalogs);
  const results = await loader.loadAll([...manifest.surface.catalogs, ...extra]);
  exports.core_frame();
  const after = { placeholders: exports.core_placeholders(), quads: exports.core_quad_count(), digest: exports.core_digest() >>> 0 };
  const again = await loader.load(manifest.surface.catalogs[0]);
  return { variant, results, before, after, readyMs: performance.now() - started, memoised: again === results[0] };
}

self.onmessage = async ({ data }) => {
  try {
    self.postMessage(await trial(data.variant, data.extra || []));
  } catch (error) {
    self.postMessage({ error: String(error && error.stack || error) });
  }
};
