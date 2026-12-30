import { readFileSync } from 'node:fs';

const sizes = { u32: 4, i32: 4, u64: 8, i64: 8, f64: 8, span: 8, index: 4, option: 4 };
const aligns = { u32: 4, i32: 4, u64: 8, i64: 8, f64: 8, span: 4, index: 4, option: 4 };

export const NONE = 0xffffffff;
export const NO_CATALOG = 0xffff;
const programHeader = 4;
const opBytes = 8;
const noCatalog = 0xff;
export const headerBytes = 16;
const alignUp = (value, align) => Math.ceil(value / align) * align;

export function loadTable(path) {
  const table = { caps: {}, enums: {}, ops: {}, kinds: {}, kindNames: {} };
  for (const line of readFileSync(path, 'utf8').split('\n')) {
    if (line === '' || line.startsWith('#')) continue;
    const cells = line.split('\t');
    if (cells[0] === 'cap') table.caps[cells[1]] = Number(cells[2]);
    if (cells[0] === 'enum') table.enums[`${cells[1]}_${cells[2]}`] = Number(cells[3]);
    if (cells[0] === 'op') table.ops[cells[1]] = Number(cells[2]);
    if (cells[0] === 'kind') {
      table.kinds[cells[1]] = { value: Number(cells[2]), fields: [], size: headerBytes };
      table.kindNames[Number(cells[2])] = cells[1];
    }
    if (cells[0] === 'field') addField(table.kinds[cells[1]], cells[2].split(':')[0], cells[3]);
  }
  for (const kind of Object.values(table.kinds)) kind.size = alignUp(kind.size, 8);
  return table;
}

function addField(kind, type, name) {
  const offset = alignUp(kind.size, aligns[type]);
  kind.fields.push({ type, name, offset });
  kind.size = offset + sizes[type];
}

export function encodeRecord(table, kindName, values, sequence, cause = 0) {
  const kind = table.kinds[kindName];
  const tails = [];
  let used = kind.size;
  for (const field of kind.fields) {
    if (field.type !== 'span' || values[field.name] === undefined) continue;
    const bytes = toBytes(values[field.name]);
    tails.push({ field, bytes, offset: bytes.length ? used : 0 });
    used = alignUp(used + bytes.length, 8);
  }
  const buffer = new Uint8Array(used);
  const view = new DataView(buffer.buffer);
  view.setUint32(0, used, true);
  view.setUint32(4, kind.value, true);
  view.setUint32(8, sequence, true);
  view.setUint32(12, cause, true);
  for (const field of kind.fields) writeField(view, field, values[field.name]);
  for (const tail of tails) {
    view.setUint32(tail.field.offset, tail.offset, true);
    view.setUint32(tail.field.offset + 4, tail.bytes.length, true);
    buffer.set(tail.bytes, tail.offset);
  }
  return buffer;
}

function toBytes(value) {
  if (typeof value === 'string') return new TextEncoder().encode(value);
  return value instanceof Uint8Array ? value : new Uint8Array(value);
}

function writeField(view, field, value) {
  if (value === undefined || field.type === 'span') return;
  const at = field.offset;
  if (field.type === 'f64') view.setFloat64(at, value, true);
  else if (field.type === 'u64') view.setBigUint64(at, BigInt(value), true);
  else if (field.type === 'i64') view.setBigInt64(at, BigInt(value), true);
  else if (field.type === 'i32') view.setInt32(at, value, true);
  else view.setUint32(at, value >>> 0, true);
}

export function decodeRecord(table, bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const kindName = table.kindNames[view.getUint32(4, true)];
  const record = { kind: kindName, sequence: view.getUint32(8, true), cause: view.getUint32(12, true) };
  for (const field of table.kinds[kindName]?.fields ?? []) record[field.name] = readField(view, field, bytes);
  return record;
}

function readField(view, field, bytes) {
  const at = field.offset;
  if (field.type === 'span') {
    const offset = view.getUint32(at, true);
    return bytes.subarray(offset, offset + view.getUint32(at + 4, true));
  }
  if (field.type === 'f64') return view.getFloat64(at, true);
  if (field.type === 'u64') return Number(view.getBigUint64(at, true));
  if (field.type === 'i64') return Number(view.getBigInt64(at, true));
  if (field.type === 'i32') return view.getInt32(at, true);
  return view.getUint32(at, true);
}

export class ProgramWriter {
  constructor(table) {
    this.table = table;
    this.ops = [];
    this.pool = [];
    this.poolBytes = 0;
  }

  emit(name, count = 0, index = 0, operand = null) {
    let offset = 0;
    let length = 0;
    if (operand !== null) {
      offset = this.poolBytes;
      length = operand.length;
      this.pool.push(operand);
      this.poolBytes += operand.length;
    }
    this.ops.push({ code: this.table.ops[name], count, index, offset, length });
  }

  text(name, text, count = 0, index = 0) {
    this.emit(name, count, index, new TextEncoder().encode(text));
  }

  number(value) {
    const bytes = new Uint8Array(8);
    new DataView(bytes.buffer).setFloat64(0, value, true);
    this.emit('number', 0, 0, bytes);
  }

  finish() {
    const start = programHeader + this.ops.length * opBytes;
    const blob = new Uint8Array(start + this.poolBytes);
    const view = new DataView(blob.buffer);
    view.setUint16(0, this.ops.length, true);
    view.setUint16(2, this.poolBytes, true);
    this.ops.forEach((op, position) => {
      const at = programHeader + position * opBytes;
      const call = op.code === this.table.ops.call;
      const named = call || op.code === this.table.ops.component;
      view.setUint8(at, op.code);
      view.setUint8(at + 1, call ? Math.min(op.count, noCatalog) : 0);
      [named ? op.index : op.count, op.length ? op.offset + start : 0, op.length].forEach((word, slot) => view.setUint16(at + 2 + slot * 2, word, true));
    });
    let at = start;
    for (const piece of this.pool) {
      blob.set(piece, at);
      at += piece.length;
    }
    return blob;
  }
}

export function evaluateConstant(table, blob) {
  const view = new DataView(blob.buffer, blob.byteOffset, blob.byteLength);
  const names = Object.fromEntries(Object.entries(table.ops).map(([name, code]) => [code, name]));
  const stack = [];
  const count = view.getUint16(0, true);
  for (let position = 0; position < count; position++) {
    const at = programHeader + position * opBytes;
    const code = view.getUint8(at);
    const [size, offset, length] = [1, 2, 3].map((slot) => view.getUint16(at + slot * 2, true));
    const operand = blob.subarray(offset, offset + length);
    stack.push(constantOp(names[code], size, operand, stack));
  }
  return stack.pop();
}

function constantOp(name, size, operand, stack) {
  if (name === 'null') return null;
  if (name === 'true' || name === 'false') return name === 'true';
  if (name === 'number') return new DataView(operand.buffer, operand.byteOffset, 8).getFloat64(0, true);
  if (name === 'string') return new TextDecoder().decode(operand);
  if (name === 'list') return stack.splice(stack.length - size, size);
  if (name === 'object') {
    const pairs = stack.splice(stack.length - size * 2, size * 2);
    const object = {};
    for (let index = 0; index < pairs.length; index += 2) object[pairs[index]] = pairs[index + 1];
    return object;
  }
  throw new Error(`op ${name} in a constant program`);
}
