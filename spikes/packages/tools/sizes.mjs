import { readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join, basename } from 'node:path';
import { brotliCompressSync, constants, gzipSync } from 'node:zlib';

const [webDirectory, scriptDirectory, minifiedDirectory, nativeDirectory, androidDirectory, output] = process.argv.slice(2);
const sectionNames = ['custom', 'type', 'import', 'function', 'table', 'memory', 'global', 'export', 'start', 'element', 'code',
  'data', 'datacount'];

function compressed(bytes) {
  return { raw: bytes.length, gzip: gzipSync(bytes, { level: 9 }).length,
    brotli: brotliCompressSync(bytes, { params: { [constants.BROTLI_PARAM_QUALITY]: 11 } }).length };
}

function reader(bytes, offset) {
  const state = { offset };
  state.leb = () => {
    let value = 0;
    for (let shift = 0; ; shift += 7) {
      const byte = bytes[state.offset++];
      value += (byte & 127) * 2 ** shift;
      if (byte < 128) return value;
    }
  };
  state.name = () => {
    const length = state.leb();
    const text = Buffer.from(bytes.subarray(state.offset, state.offset + length)).toString();
    state.offset += length;
    return text;
  };
  return state;
}

function limits(state) {
  const flags = state.leb();
  const minimum = state.leb();
  return { minimum, maximum: flags & 1 ? state.leb() : null };
}

function memoryOf(bytes, sections) {
  const memory = sections.find((section) => section.name === 'memory');
  if (memory) {
    const state = reader(bytes, memory.offset);
    state.leb();
    return { own: true, ...limits(state) };
  }
  const imports = sections.find((section) => section.name === 'import');
  if (!imports) return null;
  const state = reader(bytes, imports.offset);
  for (let count = state.leb(); count > 0; count--) {
    state.name(); state.name();
    const kind = bytes[state.offset++];
    if (kind === 2) return { own: false, ...limits(state) };
    if (kind === 0) state.leb();
    else if (kind === 1) { state.offset++; limits(state); }
    else if (kind === 3) state.offset += 2;
  }
  return null;
}

function firstGlobal(bytes, sections) {
  const globals = sections.find((section) => section.name === 'global');
  if (!globals) return null;
  const state = reader(bytes, globals.offset);
  if (state.leb() === 0) return null;
  state.offset += 2;
  if (bytes[state.offset++] !== 0x41) return null;
  let value = 0;
  for (let shift = 0; ; shift += 7) {
    const byte = bytes[state.offset++];
    value += (byte & 127) * 2 ** shift;
    if (byte < 128) return value;
  }
}

function dylink(bytes, sections) {
  const custom = sections.find((section) => section.custom === 'dylink.0');
  if (!custom) return null;
  const state = reader(bytes, custom.offset);
  while (state.offset < custom.end) {
    const kind = bytes[state.offset++];
    const end = state.leb() + state.offset;
    if (kind === 1) return { memorySize: state.leb(), memoryAlign: state.leb(), tableSize: state.leb() };
    state.offset = end;
  }
  return null;
}

function wasmInfo(path) {
  const bytes = readFileSync(path);
  const sections = [];
  const state = reader(bytes, 8);
  while (state.offset < bytes.length) {
    const id = bytes[state.offset++];
    const size = state.leb();
    const start = state.offset;
    const section = { name: sectionNames[id], size, offset: start, end: start + size };
    if (id === 0) { section.custom = state.name(); section.offset = state.offset; }
    sections.push(section);
    state.offset = start + size;
  }
  const module = new WebAssembly.Module(bytes);
  const bySection = {};
  for (const section of sections) {
    const key = section.custom ? `custom:${section.custom}` : section.name;
    bySection[key] = (bySection[key] || 0) + section.size;
  }
  return { file: basename(path), ...compressed(bytes), sections: bySection,
    imports: WebAssembly.Module.imports(module).length, exports: WebAssembly.Module.exports(module).length,
    memory: memoryOf(bytes, sections), stackTop: firstGlobal(bytes, sections), dylink: dylink(bytes, sections) };
}

function elfInfo(path) {
  const bytes = readFileSync(path);
  const offset = Number(bytes.readBigUInt64LE(0x28));
  const entrySize = bytes.readUInt16LE(0x3a);
  const count = bytes.readUInt16LE(0x3c);
  const names = bytes.readUInt16LE(0x3e);
  const header = (index) => offset + index * entrySize;
  const nameTable = Number(bytes.readBigUInt64LE(header(names) + 0x18));
  const sections = {};
  let loaded = 0;
  for (let index = 0; index < count; index++) {
    const at = header(index);
    const flags = Number(bytes.readBigUInt64LE(at + 0x08));
    const size = Number(bytes.readBigUInt64LE(at + 0x20));
    const nameStart = nameTable + bytes.readUInt32LE(at);
    const name = bytes.subarray(nameStart, bytes.indexOf(0, nameStart)).toString();
    if (flags & 2 && bytes.readUInt32LE(at + 4) !== 8) loaded += size;
    if (['.text', '.rodata', '.data', '.data.rel.ro', '.bss', '.dynsym', '.dynstr'].includes(name)) sections[name] = size;
  }
  return { file: basename(path), ...compressed(bytes), loaded, sections };
}

function files(directory, pattern) {
  if (!directory) return [];
  try {
    return readdirSync(directory).filter((name) => pattern.test(name)).sort().map((name) => join(directory, name));
  } catch {
    return [];
  }
}

const result = {
  wasm: files(webDirectory, /\.wasm$/).map(wasmInfo),
  scripts: files(scriptDirectory, /^(loader_.*|scenario|bench)\.js$/).map((path) => ({ file: basename(path), ...compressed(readFileSync(path)) })),
  minified: files(minifiedDirectory, /\.js$/).map((path) => ({ file: basename(path), ...compressed(readFileSync(path)) })),
  native: files(nativeDirectory, /\.so$/).map(elfInfo),
  android: files(androidDirectory, /\.so$/).map(elfInfo),
};
writeFileSync(output, JSON.stringify(result, null, 1));
