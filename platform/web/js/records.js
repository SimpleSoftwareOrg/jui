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

  spanned(name, values, string) {
    const body = encoder.encode(string);
    const start = this.record(name, values, body.length);
    if (start < 0) return false;
    const [offset] = fields[name].at(-1);
    this.view.setUint32(start + offset, body.length ? sizes[name] : 0, true);
    this.view.setUint32(start + offset + 4, body.length, true);
    this.bytes.set(body, start + sizes[name]);
    return true;
  }

  text(time, phase, cursorStart, cursorEnd, string) {
    return this.spanned('text', [time, phase, cursorStart, cursorEnd], string);
  }

  route(time, string) {
    return this.spanned('route', [time], string);
  }

  setValue(time, node, value) {
    const length = encoder.encode(value).length;
    return this.a11yAction(time, node, layout.enum_a11y.set_value, length) && this.text(time, textPhase.commit, length, length, value);
  }
}

// Plain records take their fields in layout order (records_layout.js); a field left out is zero: pointer(time, phase, id, x, y, deltaX,
// deltaY, buttons, modifiers), key(time, phase, code, modifiers, flags), viewport(time, width, height, scale, device),
// preferences(time, scheme, contrast, motion, textScale, scroll), a11yAction(time, node, action, argument), frame(time, wall, frame).
for (const [method, name = method] of [['pointer'], ['key'], ['viewport'], ['preferences'], ['frame'], ['a11yAction', 'a11y_action']]) {
  RecordBatch.prototype[method] = function (...values) { return this.record(name, values) >= 0; };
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

// Channels (docs/web-driver.md): a SharedArrayBuffer ring when the page is cross-origin isolated, else a transfer port; same interface.
const headSlot = 0;
const tailSlot = 16;
const controlBytes = 256;
const smallestTransfer = 4096;

export function now() {
  return performance.timeOrigin + performance.now();
}

export function canShare() {
  return typeof SharedArrayBuffer === 'function' && self.crossOriginIsolated === true;
}

export function isRing(end) {
  return typeof SharedArrayBuffer === 'function' && end instanceof SharedArrayBuffer;
}

export function link(shared, capacity = 65536) {
  if (shared) {
    const ring = new SharedArrayBuffer(controlBytes + capacity);
    return [ring, ring];
  }
  const channel = new MessageChannel();
  return [channel.port1, channel.port2];
}

export function transferables(...ends) {
  return ends.filter((end) => !isRing(end));
}

class Ring {
  constructor(buffer) {
    this.control = new Int32Array(buffer, 0, controlBytes / 4);
    this.data = new Uint8Array(buffer, controlBytes);
    this.mask = this.data.length - 1;
  }
}

class RingWriter extends Ring {
  send(bytes) {
    const head = Atomics.load(this.control, headSlot);
    const used = (head - Atomics.load(this.control, tailSlot)) >>> 0;
    if (bytes.length > this.data.length - used) return false;
    const start = head & this.mask;
    const first = Math.min(bytes.length, this.data.length - start);
    this.data.set(bytes.subarray(0, first), start);
    this.data.set(bytes.subarray(first), 0);
    Atomics.store(this.control, headSlot, (head + bytes.length) | 0);
    Atomics.notify(this.control, headSlot);
    return true;
  }
}

class RingReader extends Ring {
  drain(target) {
    const head = Atomics.load(this.control, headSlot);
    const tail = Atomics.load(this.control, tailSlot);
    const length = Math.min((head - tail) >>> 0, target.length);
    const start = tail & this.mask;
    const first = Math.min(length, this.data.length - start);
    target.set(this.data.subarray(start, start + first), 0);
    target.set(this.data.subarray(0, length - first), first);
    Atomics.store(this.control, tailSlot, (tail + length) | 0);
    return length;
  }

  arm(callback) {
    if (this.armed) return;
    this.armed = true;
    const wait = Atomics.waitAsync(this.control, headSlot, Atomics.load(this.control, tailSlot));
    Promise.resolve(wait.async ? wait.value : null).then(() => { this.armed = false; callback(); });
  }
}

class PortWriter {
  constructor(port) {
    this.port = port;
    this.pool = [];
    port.onmessage = ({ data }) => this.pool.push(data.buffer);
  }

  send(bytes) {
    const index = this.pool.findIndex((buffer) => buffer.byteLength >= bytes.length);
    const buffer = index < 0 ? new ArrayBuffer(Math.max(smallestTransfer, bytes.length)) : this.pool.splice(index, 1)[0];
    new Uint8Array(buffer).set(bytes);
    this.port.postMessage({ buffer, length: bytes.length }, [buffer]);
    return true;
  }
}

class PortReader {
  constructor(port) {
    this.port = port;
    this.queue = [];
    port.onmessage = ({ data }) => { this.queue.push(data); this.wake(); };
  }

  drain(target) {
    let length = 0;
    while (this.queue.length && length + this.queue[0].length <= target.length) {
      const message = this.queue.shift();
      target.set(new Uint8Array(message.buffer, 0, message.length), length);
      length += message.length;
      this.port.postMessage({ buffer: message.buffer }, [message.buffer]);
    }
    return length;
  }

  arm(callback) {
    this.callback = callback;
    if (this.queue.length) this.wake();
  }

  wake() {
    const callback = this.callback;
    this.callback = null;
    if (callback) queueMicrotask(callback);
  }
}

export const openWriter = (end) => (isRing(end) ? new RingWriter(end) : new PortWriter(end));
export const openReader = (end) => (isRing(end) ? new RingReader(end) : new PortReader(end));
