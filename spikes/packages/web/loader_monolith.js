export async function instantiateCore(module) {
  const { exports } = await WebAssembly.instantiate(module, {});
  return { exports };
}

export async function instantiatePackage(core, module, slot) {
  return core.exports.core_load_static(slot);
}
