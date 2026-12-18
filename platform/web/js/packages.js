export const registerStatus = ['ok', 'slot', 'abi', 'catalog', 'bounds', 'shape'];

export function createWindows(layout) {
  const memory = new WebAssembly.Memory({ initial: layout.memoryPages, maximum: layout.memoryPages });
  const table = new WebAssembly.Table({ initial: layout.tableSlots, maximum: layout.tableSlots, element: 'anyfunc' });
  return { memory, table, imports: { env: { memory, __indirect_function_table: table } } };
}

export function coreEnvironment(windows, exports) {
  return { ...exports, ...windows.imports.env };
}

async function digest(bytes) {
  const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  return [...hash].map((byte) => byte.toString(16).padStart(2, '0')).join('');
}

const tagged = (reason, error) => Object.assign(error instanceof Error ? error : new Error(String(error)), { reason });

async function download(url) {
  try {
    const response = await fetch(url, { cache: 'force-cache' });
    if (!response.ok) throw new Error(`${response.status}`);
    return response;
  } catch (error) {
    throw tagged('fetch', error);
  }
}

async function compile(response, expected) {
  try {
    if (!expected) return await WebAssembly.compileStreaming(response);
    const bytes = await response.arrayBuffer();
    if ((await digest(bytes)).slice(0, expected.length) !== expected) throw tagged('integrity', new Error('digest'));
    return await WebAssembly.compile(bytes);
  } catch (error) {
    throw error.reason ? error : tagged('compile', error);
  }
}

export function createPackageLoader({ manifest, base, windows, core, register, report = () => {} }) {
  const compiled = new Map();
  const loaded = new Map();
  const finish = (catalog, reason, startedAt) => {
    const result = { catalog, loaded: reason === 'ok', reason, milliseconds: performance.now() - startedAt };
    report(result);
    return result;
  };
  const entryOf = (catalog) => {
    const entry = manifest.catalogs[catalog];
    const url = entry && manifest.packages[entry.package];
    return url ? { entry, url } : null;
  };
  const prefetch = (catalog) => {
    const found = entryOf(catalog);
    if (!found || compiled.has(catalog)) return;
    const expected = manifest.sha256 && manifest.sha256[found.entry.package];
    const module = download(new URL(found.url, base)).then((response) => compile(response, expected));
    module.catch(() => {});
    compiled.set(catalog, module);
  };
  const instantiate = async (catalog, found) => {
    const module = await compiled.get(catalog);
    const { exports } = await WebAssembly.instantiate(module, { env: coreEnvironment(windows, core.exports) });
    return register(found.entry.slot, exports[`${found.entry.package}_package`]());
  };
  const run = async (catalog) => {
    const startedAt = performance.now();
    const found = entryOf(catalog);
    if (!found) return finish(catalog, manifest.catalogs[catalog] ? 'no-package' : 'unknown-catalog', startedAt);
    prefetch(catalog);
    try {
      const code = await instantiate(catalog, found);
      return finish(catalog, code === 0 ? 'ok' : registerStatus[code] || 'register', startedAt);
    } catch (error) {
      return finish(catalog, error.reason || 'instantiate', startedAt);
    }
  };
  const load = (catalog) => {
    if (!loaded.has(catalog)) loaded.set(catalog, run(catalog));
    return loaded.get(catalog);
  };
  return { prefetch: (catalogs) => catalogs.forEach(prefetch), load, loadAll: (catalogs) => Promise.all(catalogs.map(load)), loaded: () => [...loaded.keys()] };
}
