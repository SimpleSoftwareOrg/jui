const headSlot = 0;
const tailSlot = 16;
const ackSlot = 32;
const stampSlot = 24;
const controlBytes = 256;
const smallestTransfer = 4096;

export function now() {
  return performance.timeOrigin + performance.now();
}

export function createRing(capacity) {
  return new SharedArrayBuffer(controlBytes + capacity);
}

class Ring {
  constructor(buffer) {
    this.control = new Int32Array(buffer, 0, controlBytes / 4);
    this.stamps = new Float64Array(buffer, 0, controlBytes / 8);
    this.data = new Uint8Array(buffer, controlBytes);
    this.mask = this.data.length - 1;
  }

  used() {
    return (Atomics.load(this.control, headSlot) - Atomics.load(this.control, tailSlot)) >>> 0;
  }
}

export class RingWriter extends Ring {
  send(bytes, stamp = now()) {
    if (bytes.length > this.data.length - this.used()) return false;
    const head = Atomics.load(this.control, headSlot);
    const start = head & this.mask;
    const first = Math.min(bytes.length, this.data.length - start);
    this.data.set(bytes.subarray(0, first), start);
    this.data.set(bytes.subarray(first), 0);
    this.stamps[stampSlot] = stamp;
    Atomics.store(this.control, headSlot, (head + bytes.length) | 0);
    Atomics.notify(this.control, headSlot);
    return true;
  }

  waitForRoom(milliseconds) {
    Atomics.wait(this.control, tailSlot, Atomics.load(this.control, tailSlot), milliseconds);
  }

  acknowledged() {
    return Atomics.load(this.control, ackSlot);
  }

  waitForAck(seen) {
    while (Atomics.load(this.control, ackSlot) === seen) Atomics.wait(this.control, ackSlot, seen);
  }
}

export class RingReader extends Ring {
  drain(target) {
    const head = Atomics.load(this.control, headSlot);
    const tail = Atomics.load(this.control, tailSlot);
    const length = Math.min((head - tail) >>> 0, target.length);
    const start = tail & this.mask;
    const first = Math.min(length, this.data.length - start);
    target.set(this.data.subarray(start, start + first), 0);
    target.set(this.data.subarray(0, length - first), first);
    this.stamp = this.stamps[stampSlot];
    Atomics.store(this.control, tailSlot, (tail + length) | 0);
    Atomics.notify(this.control, tailSlot);
    return length;
  }

  waitSync(milliseconds) {
    const tail = Atomics.load(this.control, tailSlot);
    if (Atomics.load(this.control, headSlot) === tail) Atomics.wait(this.control, headSlot, tail, milliseconds);
  }

  waitAsync() {
    const tail = Atomics.load(this.control, tailSlot);
    const result = Atomics.waitAsync(this.control, headSlot, tail);
    return result.async ? result.value : Promise.resolve(result.value);
  }

  acknowledge() {
    Atomics.add(this.control, ackSlot, 1);
    Atomics.notify(this.control, ackSlot);
  }

  arm(callback) {
    if (this.armed) return;
    this.armed = true;
    this.waitAsync().then(() => { this.armed = false; callback(); });
  }
}

export class PortWriter {
  constructor(port) {
    this.port = port;
    this.pool = [];
    this.returned = 0;
    port.onmessage = ({ data }) => { this.pool.push(data.buffer); this.returned++; if (this.onReturn) this.onReturn(); };
  }

  send(bytes, stamp = now()) {
    const index = this.pool.findIndex((buffer) => buffer.byteLength >= bytes.length);
    const buffer = index < 0 ? new ArrayBuffer(Math.max(smallestTransfer, bytes.length)) : this.pool.splice(index, 1)[0];
    new Uint8Array(buffer).set(bytes);
    this.port.postMessage({ buffer, length: bytes.length, stamp }, [buffer]);
    return true;
  }
}

export class PortReader {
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
      this.stamp = message.stamp;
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

export function isRing(end) {
  return typeof SharedArrayBuffer === 'function' && end instanceof SharedArrayBuffer;
}

export function openWriter(end) {
  return isRing(end) ? new RingWriter(end) : new PortWriter(end);
}

export function openReader(end) {
  return isRing(end) ? new RingReader(end) : new PortReader(end);
}
