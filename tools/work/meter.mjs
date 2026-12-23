// metered(BYTES): a copy of a WebAssembly module that counts its own work. It exports the running count as the global `work_done` (32 bits,
// it wraps), and otherwise does what the module does. Every straight run of instructions adds its number to the count before it runs:
//   - one for each instruction that computes, reads, writes, jumps or calls, and one for each call of a function of the module;
//   - nothing for what a compiler turns into no code of its own: constants, reading and writing locals, block, loop, else, end, drop, nop;
//   - memory.copy and memory.fill: 17, and one more for every 16 bytes (`bulkFixed`, `bulkShift`; docs/limits.md says why).
// No clock and no processor takes part, so the same module with the same input gives the same count on every machine.
// The reader knows the instructions of our builds (clang, wasm32, no SIMD, no threads) and refuses any other.

const magicBytes = 8;
const bulkFixed = 16;
const bulkShift = 4;
const section = { custom: 0, import: 2, global: 6, export: 7, code: 10 };
const external = { function: 0, table: 1, memory: 2, global: 3 };
const code = {
  unreachable: 0x00, nop: 0x01, block: 0x02, loop: 0x03, if: 0x04, else: 0x05, end: 0x0b, br: 0x0c, brIf: 0x0d, brTable: 0x0e, return: 0x0f,
  call: 0x10, callIndirect: 0x11, drop: 0x1a, select: 0x1b, localGet: 0x20, localSet: 0x21, localTee: 0x22, globalGet: 0x23, globalSet: 0x24,
  tableGet: 0x25, tableSet: 0x26, firstLoad: 0x28, lastStore: 0x3e, memorySize: 0x3f, memoryGrow: 0x40, i32Const: 0x41, i64Const: 0x42,
  f32Const: 0x43, f64Const: 0x44, firstNumeric: 0x45, i32Add: 0x6a, i32ShiftRight: 0x76, lastNumeric: 0xc4, prefixed: 0xfc,
};
const prefixed = { lastTruncate: 7, memoryCopy: 10, memoryFill: 11 };
const i32 = 0x7f;
const mutable = 1;
const free = new Set([code.nop, code.block, code.loop, code.else, code.end, code.drop, code.localGet, code.localSet, code.localTee,
  code.i32Const, code.i64Const, code.f32Const, code.f64Const]);
const endsRun = new Set([code.unreachable, code.block, code.loop, code.if, code.else, code.end, code.br, code.brIf, code.brTable, code.return,
  code.call, code.callIndirect]);
const oneNumber = new Set([code.block, code.loop, code.if, code.br, code.brIf, code.call, code.localGet, code.localSet, code.localTee,
  code.globalGet, code.globalSet, code.tableGet, code.tableSet, code.memorySize, code.memoryGrow, code.i32Const, code.i64Const]);
const alone = new Set([code.unreachable, code.nop, code.else, code.end, code.return, code.drop, code.select]);

function unsigned(value) {
  const out = [];
  for (let rest = value; ; rest >>>= 7) {
    if (rest < 0x80) return [...out, rest];
    out.push((rest & 0x7f) | 0x80);
  }
}

function signed(value) {
  const out = [];
  for (let rest = value; ; rest >>= 7) {
    if (rest >= -0x40 && rest < 0x40) return [...out, rest & 0x7f];
    out.push((rest & 0x7f) | 0x80);
  }
}

class Reader {
  constructor(bytes, at) {
    this.bytes = bytes;
    this.at = at;
  }

  number() {
    let value = 0;
    for (let scale = 1; ; scale *= 0x80) {
      const byte = this.bytes[this.at++];
      value += (byte & 0x7f) * scale;
      if (byte < 0x80) return value;
    }
  }

  skipNumbers(count) {
    for (let left = count; left > 0; left--) while (this.bytes[this.at++] >= 0x80);
  }

  skipName() {
    const length = this.number();
    this.at += length;
  }
}

// Reads the rest of the instruction OPCODE. Answers true for memory.copy and memory.fill, whose length lies on top of the stack.
function skipRest(opcode, reader) {
  if (oneNumber.has(opcode)) reader.skipNumbers(1);
  else if (opcode === code.callIndirect || (opcode >= code.firstLoad && opcode <= code.lastStore)) reader.skipNumbers(2);
  else if (opcode === code.brTable) reader.skipNumbers(reader.number() + 1);
  else if (opcode === code.f32Const) reader.at += 4;
  else if (opcode === code.f64Const) reader.at += 8;
  else if (opcode === code.prefixed) {
    const kind = reader.number();
    if (kind > prefixed.lastTruncate && kind !== prefixed.memoryCopy && kind !== prefixed.memoryFill) throw new Error(`meter: instruction 0xfc ${kind} is not known`);
    if (kind === prefixed.memoryCopy) reader.skipNumbers(2);
    if (kind === prefixed.memoryFill) reader.skipNumbers(1);
    return kind > prefixed.lastTruncate;
  } else if (!alone.has(opcode) && !(opcode >= code.firstNumeric && opcode <= code.lastNumeric)) {
    throw new Error(`meter: instruction 0x${opcode.toString(16)} is not known`);
  }
  return false;
}

function meteredBody(bytes, from, to, globals) {
  const reader = new Reader(bytes, from);
  for (let groups = reader.number(); groups > 0; groups--) reader.skipNumbers(2);
  const out = [...bytes.subarray(from, reader.at)];
  const get = (index) => [code.globalGet, ...unsigned(index)];
  const set = (index) => [code.globalSet, ...unsigned(index)];
  let start = reader.at;
  let work = 1;
  const flush = (end) => {
    if (work > 0) out.push(...get(globals.work), code.i32Const, ...signed(work), code.i32Add, ...set(globals.work));
    for (let at = start; at < end; at++) out.push(bytes[at]);
    start = end;
    work = 0;
  };
  while (reader.at < to) {
    const before = reader.at;
    const opcode = bytes[reader.at++];
    if (skipRest(opcode, reader)) {
      flush(before);
      out.push(...set(globals.length), ...get(globals.work), ...get(globals.length), code.i32Const, bulkShift, code.i32ShiftRight, code.i32Add,
        ...set(globals.work), ...get(globals.length));
      work += bulkFixed;
    }
    if (!free.has(opcode)) work += 1;
    if (endsRun.has(opcode)) flush(reader.at);
  }
  flush(to);
  return out;
}

function importedGlobals(bytes, part) {
  if (!part) return 0;
  const reader = new Reader(bytes, part.from);
  let globals = 0;
  for (let left = reader.number(); left > 0; left--) {
    reader.skipName();
    reader.skipName();
    const kind = bytes[reader.at++];
    if (kind === external.function) reader.skipNumbers(1);
    else if (kind === external.global) {
      reader.at += 2;
      globals += 1;
    } else {
      if (kind === external.table) reader.at += 1;
      reader.skipNumbers(1 + (reader.number() & 1));
    }
  }
  return globals;
}

function sectionsOf(bytes) {
  const reader = new Reader(bytes, magicBytes);
  const parts = [];
  while (reader.at < bytes.length) {
    const id = bytes[reader.at++];
    const size = reader.number();
    parts.push({ id, from: reader.at, to: reader.at + size });
    reader.at += size;
  }
  return parts;
}

// The content of a section that is a list, with ADDED entries, the bytes MORE, at its end.
function longer(bytes, part, added, more) {
  if (!part) return [...unsigned(added), ...more];
  const reader = new Reader(bytes, part.from);
  const count = reader.number();
  return [...unsigned(count + added), ...bytes.subarray(reader.at, part.to), ...more];
}

function meteredCode(bytes, part, globals) {
  const reader = new Reader(bytes, part.from);
  const count = reader.number();
  const pieces = [unsigned(count)];
  for (let left = count; left > 0; left--) {
    const size = reader.number();
    const body = meteredBody(bytes, reader.at, reader.at + size, globals);
    pieces.push(unsigned(body.length), body);
    reader.at += size;
  }
  return pieces.flat();
}

export function metered(bytes) {
  const parts = sectionsOf(bytes).filter((part) => part.id !== section.custom);
  const find = (id) => parts.find((part) => part.id === id);
  const own = find(section.global);
  const first = importedGlobals(bytes, find(section.import)) + (own ? new Reader(bytes, own.from).number() : 0);
  const globals = { work: first, length: first + 1 };
  const zero = [i32, mutable, code.i32Const, 0, code.end];
  const name = [...new TextEncoder().encode('work_done')];
  const contents = new Map(parts.map((part) => [part.id, bytes.subarray(part.from, part.to)]));
  contents.set(section.global, longer(bytes, own, 2, [...zero, ...zero]));
  contents.set(section.export, longer(bytes, find(section.export), 1, [...unsigned(name.length), ...name, external.global, ...unsigned(globals.work)]));
  if (find(section.code)) contents.set(section.code, meteredCode(bytes, find(section.code), globals));
  // sections stand in the order of their numbers, but for the count of data segments (12), which stands before the code
  const place = (id) => (id === 12 ? section.code - 0.5 : id);
  const out = [Buffer.from(bytes.subarray(0, magicBytes))];
  for (const [id, content] of [...contents].sort(([one], [other]) => place(one) - place(other))) {
    out.push(Buffer.from([id, ...unsigned(content.length)]), Buffer.from(content));
  }
  return new Uint8Array(Buffer.concat(out));
}
