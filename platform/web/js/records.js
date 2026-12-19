import * as layout from './records_layout.js';

export const { layoutVersion, layoutHash, kind } = layout;
export const role = layout.enum_role;
export const pointerPhase = layout.enum_pointer;
export const keyPhase = layout.enum_key;
export const textPhase = layout.enum_text;
export const scheme = layout.enum_scheme;
export const contrast = layout.enum_contrast;
export const motion = layout.enum_motion;
export const scroll = layout.enum_scroll;
export const device = layout.enum_device;
export const modifier = layout.enum_modifier;
export const a11yKind = layout.enum_a11y;

const { headerBytes, alignment, sizes, fields } = layout;
const encoder = new TextEncoder();
const setters = { u32: 'setUint32', i32: 'setInt32', u64: 'setBigUint64' };

const alignedUp = (length) => Math.ceil(length / alignment) * alignment;

export class RecordBatch {
  constructor(capacity) {
    this.bytes = new Uint8Array(capacity);
    this.view = new DataView(this.bytes.buffer);
    this.length = 0;
    this.sequence = 0;
  }

  begin(recordKind, size) {
    if (this.length + size > this.bytes.length) return -1;
    const start = this.length;
    this.bytes.fill(0, start, start + size);
    this.view.setUint32(start, size, true);
    this.view.setUint32(start + 4, recordKind, true);
    this.view.setUint32(start + 8, ++this.sequence, true);
    this.length += size;
    return start;
  }

  record(name, values, tail = 0) {
    const start = this.begin(kind[name], alignedUp(sizes[name] + tail));
    if (start < 0) return -1;
    values.forEach((value, index) => {
      const [offset, type] = fields[name][index];
      this.view[setters[type]](start + offset, type === 'u64' ? BigInt(value) : value, true);
    });
    return start;
  }

  take() {
    const batch = this.bytes.slice(0, this.length);
    this.length = 0;
    return batch;
  }

  hello(selfRole) {
    return this.record('hello', [layoutHash, layoutVersion, selfRole]) >= 0;
  }

  pointer(time, phase, id, x, y, deltaX, deltaY, buttons, modifiers) {
    return this.record('pointer', [time, phase, id, x, y, deltaX, deltaY, buttons, modifiers]) >= 0;
  }

  key(time, phase, code, modifiers, flags) {
    return this.record('key', [time, phase, code, modifiers, flags]) >= 0;
  }

  text(time, phase, cursorStart, cursorEnd, string) {
    const body = encoder.encode(string);
    const start = this.record('text', [time, phase, cursorStart, cursorEnd], body.length);
    if (start < 0) return false;
    const [offset] = fields.text.at(-1);
    this.view.setUint32(start + offset, body.length ? sizes.text : 0, true);
    this.view.setUint32(start + offset + 4, body.length, true);
    this.bytes.set(body, start + sizes.text);
    return true;
  }

  viewport(time, width, height, scale, deviceClass = 0) {
    return this.record('viewport', [time, width, height, scale, deviceClass]) >= 0;
  }

  preferences(time, colourScheme, contrastLevel, motionLevel, textScalePercent, scrollProfile = 0) {
    return this.record('preferences', [time, colourScheme, contrastLevel, motionLevel, textScalePercent, scrollProfile]) >= 0;
  }

  a11yAction(time, node, action, argument) {
    return this.record('a11y_action', [time, node, action, argument]) >= 0;
  }

  setValue(time, node, value) {
    const length = encoder.encode(value).length;
    return this.a11yAction(time, node, layout.enum_a11y.set_value, length) && this.text(time, textPhase.commit, length, length, value);
  }

  frame(time, wall, frame) {
    return this.record('frame', [time, wall, frame]) >= 0;
  }
}

export function recordLength(bytes, offset) {
  return new DataView(bytes.buffer, bytes.byteOffset + offset, 4).getUint32(0, true);
}

export function wholePrefix(bytes, length) {
  let end = 0;
  const view = new DataView(bytes.buffer, bytes.byteOffset, length);
  while (end + headerBytes <= length) {
    const size = view.getUint32(end, true);
    if (size < headerBytes || size % alignment !== 0) return length;
    if (end + size > length) break;
    end += size;
  }
  return end;
}
