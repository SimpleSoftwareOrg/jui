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

class RingWriter {
  constructor(buffer) {
    this.control = new Int32Array(buffer, 0, controlBytes / 4);
    this.data = new Uint8Array(buffer, controlBytes);
    this.mask = this.data.length - 1;
  }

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

class RingReader {
  constructor(buffer) {
    this.control = new Int32Array(buffer, 0, controlBytes / 4);
    this.data = new Uint8Array(buffer, controlBytes);
    this.mask = this.data.length - 1;
  }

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
