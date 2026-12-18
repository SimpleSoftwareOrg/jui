export const layoutVersion = 0;
export const layoutHash = 0n;

export const kind = { hello: 1, action: 11, pointer: 13, key: 14, text: 15, viewport: 16, frame: 17, preferences: 18, a11yAction: 19 };
export const role = { protocol: 1, render: 2, platform: 3, server: 4 };
export const pointerPhase = { down: 1, up: 2, move: 3, cancel: 4, scroll: 5 };
export const keyPhase = { down: 1, up: 2 };
export const textPhase = { commit: 1, preedit: 2 };
export const scheme = { light: 0, dark: 1 };
export const contrast = { normal: 0, high: 1 };
export const motion = { full: 0, reduced: 1 };
export const modifier = { shift: 1, control: 2, alt: 4, meta: 8 };

const headerBytes = 16;
const alignment = 8;
const sizes = { hello: 32, pointer: 56, key: 40, text: 48, viewport: 40, frame: 40, preferences: 40, a11yAction: 40 };
const encoder = new TextEncoder();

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
    this.view.setUint16(start + 4, recordKind, true);
    this.view.setUint32(start + 8, ++this.sequence, true);
    this.length += size;
    return start;
  }

  take() {
    const batch = this.bytes.slice(0, this.length);
    this.length = 0;
    return batch;
  }

  hello(selfRole) {
    const start = this.begin(kind.hello, sizes.hello);
    this.view.setBigUint64(start + 16, layoutHash, true);
    this.view.setUint32(start + 24, layoutVersion, true);
    this.view.setUint32(start + 28, selfRole, true);
    return start >= 0;
  }

  pointer(time, phase, id, x, y, deltaX, deltaY, buttons, modifiers) {
    const start = this.begin(kind.pointer, sizes.pointer);
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    const words = [phase, id, x, y, deltaX, deltaY, buttons, modifiers];
    words.forEach((word, index) => this.view.setInt32(start + 24 + index * 4, word, true));
    return true;
  }

  key(time, phase, code, modifiers, flags) {
    const start = this.begin(kind.key, sizes.key);
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    [phase, code, modifiers, flags].forEach((word, index) => this.view.setUint32(start + 24 + index * 4, word, true));
    return true;
  }

  text(time, phase, cursorStart, cursorEnd, string) {
    const body = encoder.encode(string);
    const start = this.begin(kind.text, alignedUp(sizes.text + body.length));
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    [phase, cursorStart, cursorEnd, 0].forEach((word, index) => this.view.setUint32(start + 24 + index * 4, word, true));
    this.view.setUint32(start + 40, body.length ? sizes.text : 0, true);
    this.view.setUint32(start + 44, body.length, true);
    this.bytes.set(body, start + sizes.text);
    return true;
  }

  viewport(time, width, height, scale) {
    const start = this.begin(kind.viewport, sizes.viewport);
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    [width, height, scale].forEach((word, index) => this.view.setUint32(start + 24 + index * 4, word, true));
    return true;
  }

  preferences(time, colourScheme, contrastLevel, motionLevel, textScalePercent) {
    const start = this.begin(kind.preferences, sizes.preferences);
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    [colourScheme, contrastLevel, motionLevel, textScalePercent].forEach((word, index) => this.view.setUint32(start + 24 + index * 4, word, true));
    return true;
  }

  a11yAction(time, node, kindOfAction, argument) {
    const start = this.begin(kind.a11yAction, sizes.a11yAction);
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    [node, kindOfAction, argument].forEach((word, index) => this.view.setUint32(start + 24 + index * 4, word, true));
    return true;
  }

  frame(time, wall, frame) {
    const start = this.begin(kind.frame, sizes.frame);
    if (start < 0) return false;
    this.view.setBigUint64(start + 16, BigInt(time), true);
    this.view.setBigUint64(start + 24, BigInt(wall), true);
    this.view.setUint32(start + 32, frame, true);
    return true;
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
