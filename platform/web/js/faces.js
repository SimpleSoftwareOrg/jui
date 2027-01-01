// The fonts of the hidden textarea (docs/web-driver.md, Touch): loaded by the renderer when a finger edits a field for the first time. The chunks
// that the core draws with lack three tables that it does not read and a browser asks for (OS/2, name, post): here they say a weight and a width, a
// name of one letter, and that no glyph has a name. The tables of a font stand in the order of their tags, each from a multiple of four.
const shorts = (...list) => Uint8Array.from(list.flatMap((short) => [short >> 8, short]));
const none = (count) => Array(count).fill(0);
const missing = [[0x4f532f32, shorts(0, 0, 400, 5, ...none(35))], [0x6e616d65, shorts(0, 4, 54, ...[1, 2, 4, 6].flatMap((id) => [3, 1, 1033, id, 2, 0]), 74)],
  [0x706f7374, shorts(3, ...none(15))]];

function whole(font) {
  const old = new DataView(font.buffer, font.byteOffset);
  const tables = Array.from({ length: old.getUint16(4) }, (_, index) => 12 + index * 16)
    .map((at) => [old.getUint32(at), font.subarray(old.getUint32(at + 8), old.getUint32(at + 8) + old.getUint32(at + 12))])
    .concat(missing).sort(([one], [other]) => one - other);
  const count = tables.length;
  const power = 16 << 31 - Math.clz32(count);
  const roomOf = (table) => table.length + 3 & ~3;
  let at = 12 + count * 16;
  const bytes = new Uint8Array(tables.reduce((sum, [, table]) => sum + roomOf(table), at));
  const view = new DataView(bytes.buffer);
  bytes.set(shorts(1, 0, count, power, 27 - Math.clz32(power), count * 16 - power));
  tables.forEach(([tag, table], index) => {
    [tag, 0, at, table.length].forEach((each, place) => view.setUint32(12 + index * 16 + place * 4, each));
    bytes.set(table, at);
    at += roomOf(table);
  });
  return bytes.buffer;
}

// The chunks stand in the core's memory, where `state.faces` says. The page gets each buffer itself, not a copy.
export function send(state) {
  const faces = state.faces.splice(0).map(([address, length]) => whole(new Uint8Array(state.memory.buffer, address, length)));
  if (faces.length) state.post({ type: 'faces', faces }, faces);
}
