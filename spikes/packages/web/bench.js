import { runScenario } from './scenario.js';

const params = new URLSearchParams(location.search);
const linkage = params.get('linkage');
const mode = params.get('mode');
const cacheName = 'jui-packages';
const sources = {};
const now = () => performance.now();
const scriptAt = now();

function transferOf(url) {
  const entry = performance.getEntriesByName(new URL(url, location.href).href).at(-1);
  return entry ? { transferSize: entry.transferSize, encodedBodySize: entry.encodedBodySize } : null;
}

async function responseFor(url) {
  if (mode === 'cache') {
    const hit = await (await caches.open(cacheName)).match(url);
    if (hit) {
      sources[url] = 'cache-storage';
      return hit;
    }
  }
  sources[url] = 'fetch';
  return fetch(url);
}

async function compile(url) {
  return WebAssembly.compileStreaming(await responseFor(url));
}

async function remember(urls) {
  const cache = await caches.open(cacheName);
  for (const url of urls) await cache.put(url, await fetch(url));
}

async function run() {
  const manifest = await (await fetch('manifest.json', { cache: 'no-store' })).json();
  const loader = await import(`./loader_${linkage}.js`);
  const { result } = await runScenario({ manifest, linkage, compile, loader, now });
  for (const url of Object.keys(sources)) {
    if (sources[url] === 'fetch') sources[url] = transferOf(url);
  }
  if (mode === 'cold') await remember(Object.keys(sources));
  return { runtime: navigator.userAgent.match(/Chrome\/[\d.]+/)?.[0], mode, scriptAt, sources, ...result };
}

window.juiResult = mode === 'warmup' ? Promise.resolve({ warmup: true }) : run();
