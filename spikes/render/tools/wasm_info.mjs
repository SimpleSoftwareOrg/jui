import { readFileSync } from 'node:fs';

function leb(bytes, state) {
  let result = 0;
  let shift = 0;
  for (;;) {
    const byte = bytes[state.offset++];
    result += (byte & 0x7f) * 2 ** shift;
    shift += 7;
    if ((byte & 0x80) === 0) return result;
  }
}

function name(bytes, state) {
  const length = leb(bytes, state);
  const text = new TextDecoder().decode(bytes.subarray(state.offset, state.offset + length));
  state.offset += length;
  return text;
}

function limits(bytes, state) {
  const flags = bytes[state.offset++];
  const minimum = leb(bytes, state);
  const maximum = flags & 1 ? leb(bytes, state) : null;
  return { minimum, maximum };
}

function memoryPages(bytes) {
  const state = { offset: 8 };
  while (state.offset < bytes.length) {
    const id = bytes[state.offset++];
    const size = leb(bytes, state);
    const end = state.offset + size;
    if (id === 5) { leb(bytes, state); return limits(bytes, state); }
    if (id === 2) {
      const count = leb(bytes, state);
      for (let index = 0; index < count; index++) {
        name(bytes, state); name(bytes, state);
        const kind = bytes[state.offset++];
        if (kind === 2) return limits(bytes, state);
        if (kind === 0) leb(bytes, state);
        else if (kind === 1) { state.offset++; limits(bytes, state); }
        else if (kind === 3) state.offset += 2;
        else if (kind === 4) { state.offset++; leb(bytes, state); }
      }
    }
    state.offset = end;
  }
  return null;
}

for (const path of process.argv.slice(2)) {
  const bytes = readFileSync(path);
  const module = new WebAssembly.Module(bytes);
  const imports = WebAssembly.Module.imports(module);
  const memory = memoryPages(bytes);
  const pages = memory ? `${memory.minimum} pages (${memory.minimum * 64} KiB) initial, max ${memory.maximum ?? 'none'}` : 'none';
  console.log(`${path}: ${imports.length} imports, ${WebAssembly.Module.exports(module).length} exports, memory ${pages}`);
}
