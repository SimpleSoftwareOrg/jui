import { readFileSync } from 'node:fs';
import { brotliCompressSync, constants, gzipSync } from 'node:zlib';

function measure(path) {
  const bytes = readFileSync(path);
  return {
    raw: bytes.length,
    gzip: gzipSync(bytes, { level: 9 }).length,
    brotli: brotliCompressSync(bytes, { params: { [constants.BROTLI_PARAM_QUALITY]: 11 } }).length,
  };
}

console.log('| build | wasm raw | wasm gzip -9 | wasm brotli | JS raw | JS gzip -9 | JS brotli | total gzip -9 | total brotli |');
console.log('|---|---|---|---|---|---|---|---|---|');
for (const argument of process.argv.slice(2)) {
  const separator = argument.indexOf('=');
  const [wasmPath, scriptPath] = argument.slice(separator + 1).split(',');
  const wasm = measure(wasmPath);
  const script = measure(scriptPath);
  console.log(`| ${argument.slice(0, separator)} | ${wasm.raw} | ${wasm.gzip} | ${wasm.brotli} | ${script.raw} | ${script.gzip} | ${script.brotli} | ${wasm.gzip + script.gzip} | ${wasm.brotli + script.brotli} |`);
}
