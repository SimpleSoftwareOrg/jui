import { execFileSync } from 'node:child_process';
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { brotliCompressSync, constants, gzipSync } from 'node:zlib';

const [web, terser] = process.argv.slice(2);
const plumbing = ['main.js', 'channel.js', 'protocol_worker.js', 'render_worker.js'];
const driver = ['gpu_driver.js'];
const binaries = ['render.wasm', 'protocol.wasm', 'records.wasm'];

function measure(bytes) {
  return { raw: bytes.length, gzip: gzipSync(bytes, { level: 9 }).length,
    brotli: brotliCompressSync(bytes, { params: { [constants.BROTLI_PARAM_QUALITY]: 11 } }).length };
}

function minified(name) {
  if (!terser) return null;
  const output = join(web, name.replace(/\.js$/, '.min.js'));
  execFileSync(terser, ['--module', '--compress', '--mangle', '-o', output, join(web, name)]);
  return readFileSync(output);
}

function row(name, size, small) {
  const tail = small ? ` | ${small.raw} | ${small.gzip} | ${small.brotli}` : ' | – | – | –';
  return `| ${name} | ${size.raw} | ${size.gzip} | ${size.brotli}${tail} |`;
}

function add(total, size) {
  for (const key of ['raw', 'gzip', 'brotli']) total[key] += size[key];
}

function group(label, names) {
  const total = { raw: 0, gzip: 0, brotli: 0 };
  const small = { raw: 0, gzip: 0, brotli: 0 };
  const lines = [];
  for (const name of names) {
    const bytes = readFileSync(join(web, name));
    const size = measure(bytes);
    const compact = name.endsWith('.js') ? minified(name) : null;
    const compactSize = compact ? measure(compact) : size;
    add(total, size);
    add(small, compactSize);
    lines.push(row(`\`${name}\``, size, compact ? compactSize : null));
  }
  lines.push(row(`**${label}**`, total, terser || names.every((name) => name.endsWith('.wasm')) ? small : null));
  return lines;
}

console.log('| file | raw | gzip -9 | brotli 11 | minified raw | minified gzip -9 | minified brotli 11 |');
console.log('|---|---|---|---|---|---|---|');
for (const line of [...group('worker plumbing JS', plumbing), ...group('WebGPU driver JS (from the render spike)', driver),
  ...group('wasm', binaries)]) console.log(line);
writeFileSync(join(web, 'sizes.json'), JSON.stringify({ terser: Boolean(terser) }));
