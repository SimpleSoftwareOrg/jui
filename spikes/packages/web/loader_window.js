export async function instantiateCore(module, layout) {
  const memory = new WebAssembly.Memory({ initial: layout.memoryPages, maximum: layout.memoryPages });
  const table = new WebAssembly.Table({ initial: layout.tableSlots, maximum: layout.tableSlots, element: 'anyfunc' });
  const env = { memory, __indirect_function_table: table };
  const { exports } = await WebAssembly.instantiate(module, { env });
  return { exports, env: { ...exports, ...env } };
}

export async function instantiatePackage(core, module, slot, name) {
  const { exports } = await WebAssembly.instantiate(module, { env: core.env });
  return core.exports.core_register(slot, exports[`${name}_package`]());
}
