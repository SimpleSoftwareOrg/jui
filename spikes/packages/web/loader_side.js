function memoryInfo(module) {
  const bytes = new Uint8Array(WebAssembly.Module.customSections(module, 'dylink.0')[0]);
  let offset = 0;
  const leb = () => {
    let value = 0;
    for (let shift = 0; ; shift += 7) {
      const byte = bytes[offset++];
      value |= (byte & 127) << shift;
      if (byte < 128) return value >>> 0;
    }
  };
  while (offset < bytes.length) {
    const kind = bytes[offset++];
    const end = leb() + offset;
    if (kind === 1) return { memorySize: leb(), memoryAlign: leb(), tableSize: leb() };
    offset = end;
  }
  throw new Error('dylink.0 without memory info');
}

export async function instantiateCore(module) {
  const { exports } = await WebAssembly.instantiate(module, {});
  return { exports, env: { ...exports } };
}

export async function instantiatePackage(core, module, slot, name) {
  const info = memoryInfo(module);
  const base = core.exports.core_side_base(slot);
  if (info.memorySize > core.exports.core_side_bytes() || base % 2 ** info.memoryAlign) return 4;
  if (WebAssembly.Module.imports(module).some((entry) => entry.module !== 'env')) return 5;
  const global = (value) => new WebAssembly.Global({ value: 'i32' }, value);
  const tableBase = core.env.__indirect_function_table.grow(info.tableSize);
  const env = { ...core.env, __memory_base: global(base), __table_base: global(tableBase) };
  const { exports } = await WebAssembly.instantiate(module, { env });
  exports.__wasm_apply_data_relocs?.();
  exports.__wasm_call_ctors?.();
  return core.exports.core_register(slot, exports[`${name}_package`]());
}
