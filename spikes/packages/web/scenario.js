const scene = { rows: 48, charts: 4, bars: 24 };

function frameState(exports) {
  return { quads: exports.core_quad_count(), placeholders: exports.core_placeholders(), calls: exports.core_package_calls(),
    digest: exports.core_digest() >>> 0 };
}

function timeFrames(exports, now, warm, timed) {
  exports.core_frames(warm);
  const start = now();
  exports.core_frames(timed);
  return (now() - start) * 1000 / timed;
}

function prefetch(manifest, linkage, compile, now) {
  return manifest.surface.catalogs.map((catalog) => {
    const entry = manifest.catalogs[catalog];
    const url = manifest.linkages[linkage].packages[entry.package];
    const start = now();
    const compiled = url ? compile(url) : Promise.resolve(null);
    return { entry, compiled: compiled.then((module) => ({ module, compileMs: now() - start })) };
  });
}

async function loadPending(pending, loader, core, now, created) {
  const packages = {};
  for (const { entry, compiled } of pending) {
    const { module, compileMs } = await compiled;
    const start = now();
    const status = await loader.instantiatePackage(core, module, entry.slot, entry.package);
    packages[entry.package] = { compileMs, instantiateMs: now() - start, status, readyMs: now() - created };
  }
  return packages;
}

export async function runScenario({ manifest, linkage, compile, loader, now, warm = 3000, timed = 3000 }) {
  const start = now();
  const coreModule = await compile(manifest.linkages[linkage].core);
  const compiled = now();
  const core = await loader.instantiateCore(coreModule, manifest.layout);
  const result = { linkage, coreCompileMs: compiled - start, coreInstantiateMs: now() - compiled };
  const exports = core.exports;
  exports.core_scene(scene.rows, scene.charts, scene.bars);
  result.placeholderFrameUs = timeFrames(exports, now, 200, 1000);
  const created = now();
  exports.core_scene(scene.rows, scene.charts, scene.bars);
  const pending = prefetch(manifest, linkage, compile, now);
  exports.core_frame();
  result.placeholderFrame = { ...frameState(exports), atMs: now() - created };
  result.packages = await loadPending(pending, loader, core, now, created);
  exports.core_frame();
  result.loadedFrame = { ...frameState(exports), atMs: now() - created };
  const before = { exchanges: core.exchanges || 0, bytes: core.bytes || 0 };
  result.frameUs = timeFrames(exports, now, warm, timed);
  if (core.exchanges !== undefined) {
    result.exchangesPerFrame = (core.exchanges - before.exchanges) / (warm + timed);
    result.bytesPerFrame = (core.bytes - before.bytes) / (warm + timed);
  }
  result.endFrame = frameState(exports);
  result.totalMs = now() - start;
  return { result, core };
}
