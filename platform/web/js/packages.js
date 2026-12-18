export const registerStatus = ['ok', 'slot', 'abi', 'catalog', 'bounds', 'shape'];

export function createWindows({ memoryPages, tableSlots }) {
  const memory = new WebAssembly.Memory({ initial: memoryPages, maximum: memoryPages });
  const table = new WebAssembly.Table({ initial: tableSlots, maximum: tableSlots, element: 'anyfunc' });
  return { memory, table, imports: { env: { memory, __indirect_function_table: table } } };
}

export const capabilitiesParameter = 'a2uiRendererCapabilities';

export async function readManifest(url) {
  const response = await fetch(url).catch(() => null);
  return response && response.ok ? response.json().catch(() => null) : null;
}

export function capabilitiesOf(manifest) {
  const ids = manifest && Array.isArray(manifest.supportedCatalogIds) ? manifest.supportedCatalogIds : null;
  return ids ? JSON.stringify({ '1.0': { supportedCatalogIds: ids } }) : null;
}

export function withCapabilities(url, capabilities) {
  if (!capabilities) return url;
  const target = new URL(url, globalThis.location ? globalThis.location.href : undefined);
  target.searchParams.set(capabilitiesParameter, capabilities);
  return target.href;
}

const fail = (reason, error) => Object.assign(error instanceof Error ? error : new Error(String(error)), { reason });

async function download(url, expected) {
  const response = await fetch(url, { cache: 'force-cache' }).catch((error) => { throw fail('fetch', error); });
  if (!response.ok) throw fail('fetch', response.status);
  try {
    if (!expected) return await WebAssembly.compileStreaming(response);
    const bytes = await response.arrayBuffer();
    const hash = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
    if (!hash.reduce((text, byte) => text + byte.toString(16).padStart(2, '0'), '').startsWith(expected)) throw fail('integrity', 'digest');
    return await WebAssembly.compile(bytes);
  } catch (error) {
    throw error.reason ? error : fail('compile', error);
  }
}

export function createPackageLoader({ manifest, base, windows, core, register, report = () => {} }) {
  const compiled = new Map();
  const loaded = new Map();
  const prefetch = (catalog) => {
    const entry = manifest.catalogs[catalog];
    if (!entry || !manifest.packages[entry.package] || compiled.has(catalog)) return;
    const module = download(new URL(manifest.packages[entry.package], base), manifest.sha256 && manifest.sha256[entry.package]);
    module.catch(() => {});
    compiled.set(catalog, module);
  };
  const run = async (catalog) => {
    const startedAt = performance.now();
    const entry = manifest.catalogs[catalog];
    let reason = entry ? 'no-package' : 'unknown-catalog';
    prefetch(catalog);
    try {
      if (compiled.has(catalog)) {
        const { exports } = await WebAssembly.instantiate(await compiled.get(catalog), { env: { ...core.exports, ...windows.imports.env } });
        const code = register(entry.slot, exports[`${entry.package}_package`]());
        reason = code === 0 ? 'ok' : registerStatus[code] || 'register';
      }
    } catch (error) {
      reason = error.reason || 'instantiate';
    }
    const result = { catalog, loaded: reason === 'ok', reason, milliseconds: performance.now() - startedAt };
    report(result);
    return result;
  };
  const load = (catalog) => loaded.get(catalog) || loaded.set(catalog, run(catalog)).get(catalog);
  return { prefetch: (catalogs) => catalogs.forEach(prefetch), load, loadAll: (catalogs) => Promise.all(catalogs.map(load)) };
}
