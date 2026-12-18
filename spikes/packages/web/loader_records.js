export async function instantiateCore(module) {
  const core = { packages: [], exchanges: 0, bytes: 0 };
  const exchange = (slot, length) => {
    const target = core.packages[slot];
    if (!target || length > target.inboxBytes) return 0;
    target.heap.set(core.heap.subarray(core.request, core.request + length), target.inbox);
    const bytes = Math.min(target.run(length) >>> 0, core.answerBytes);
    core.heap.set(target.heap.subarray(target.outbox, target.outbox + bytes), core.answer);
    core.exchanges++;
    core.bytes += length + bytes;
    return bytes;
  };
  const { exports } = await WebAssembly.instantiate(module, { host: { exchange } });
  return Object.assign(core, { exports, heap: new Uint8Array(exports.memory.buffer), request: exports.core_request(),
    answer: exports.core_answer(), answerBytes: exports.core_answer_bytes() });
}

export async function instantiatePackage(core, module, slot) {
  const { exports } = await WebAssembly.instantiate(module, {});
  core.packages[slot] = { heap: new Uint8Array(exports.memory.buffer), run: exports.pkg_run, inbox: exports.pkg_inbox(),
    outbox: exports.pkg_outbox(), inboxBytes: exports.pkg_inbox_bytes() };
  return core.exports.core_connect(slot);
}
