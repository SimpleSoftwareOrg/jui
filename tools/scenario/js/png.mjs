import { deflateSync, inflateSync } from 'node:zlib';

const signature = Uint8Array.from([137, 80, 78, 71, 13, 10, 26, 10]);
const crcTable = Array.from({ length: 256 }, (unused, index) => {
  let value = index;
  for (let bit = 0; bit < 8; bit++) value = value & 1 ? 0xedb88320 ^ (value >>> 1) : value >>> 1;
  return value >>> 0;
});

function crc32(bytes) {
  let value = 0xffffffff;
  for (const byte of bytes) value = crcTable[(value ^ byte) & 0xff] ^ (value >>> 8);
  return (value ^ 0xffffffff) >>> 0;
}

function chunk(type, data) {
  const out = Buffer.alloc(12 + data.length);
  out.writeUInt32BE(data.length, 0);
  out.write(type, 4, 'latin1');
  Buffer.from(data).copy(out, 8);
  out.writeUInt32BE(crc32(out.subarray(4, 8 + data.length)), 8 + data.length);
  return out;
}

export function readPpm(bytes) {
  const text = bytes.subarray(0, 32).toString('latin1');
  const match = /^P6\s+(\d+)\s+(\d+)\s+255\s/.exec(text);
  if (!match) throw new Error('not a P6 image');
  return { width: Number(match[1]), height: Number(match[2]), rgb: bytes.subarray(match[0].length) };
}

export function encodePng({ width, height, rgb }) {
  const head = Buffer.alloc(13);
  head.writeUInt32BE(width, 0);
  head.writeUInt32BE(height, 4);
  head.set([8, 2, 0, 0, 0], 8);
  const rows = Buffer.alloc((width * 3 + 1) * height);
  for (let row = 0; row < height; row++) rgb.copy(rows, row * (width * 3 + 1) + 1, row * width * 3, (row + 1) * width * 3);
  return Buffer.concat([signature, chunk('IHDR', head), chunk('IDAT', deflateSync(rows, { level: 9 })), chunk('IEND', Buffer.alloc(0))]);
}

export function decodePng(bytes) {
  let at = 8;
  let width = 0;
  let height = 0;
  const data = [];
  while (at < bytes.length) {
    const length = bytes.readUInt32BE(at);
    const type = bytes.toString('latin1', at + 4, at + 8);
    const body = bytes.subarray(at + 8, at + 8 + length);
    if (type === 'IHDR') [width, height] = [body.readUInt32BE(0), body.readUInt32BE(4)];
    if (type === 'IDAT') data.push(body);
    at += 12 + length;
  }
  const rows = inflateSync(Buffer.concat(data));
  const rgb = Buffer.alloc(width * height * 3);
  for (let row = 0; row < height; row++) {
    if (rows[row * (width * 3 + 1)] !== 0) throw new Error('only filter 0 is read');
    rows.copy(rgb, row * width * 3, row * (width * 3 + 1) + 1, (row + 1) * (width * 3 + 1));
  }
  return { width, height, rgb };
}

export function diffImage(expected, actual) {
  const width = Math.max(expected.width, actual.width);
  const height = Math.max(expected.height, actual.height);
  const rgb = Buffer.alloc(width * height * 3);
  let differing = 0;
  let largest = 0;
  for (let row = 0; row < height; row++) {
    for (let column = 0; column < width; column++) {
      const left = pixel(expected, column, row);
      const right = pixel(actual, column, row);
      const delta = Math.max(...left.map((value, channel) => Math.abs(value - right[channel])));
      largest = Math.max(largest, delta);
      differing += delta > 0 ? 1 : 0;
      const at = (row * width + column) * 3;
      rgb.set(delta > 0 ? [255, 0, 0] : right.map((value) => 128 + (value >> 2)), at);
    }
  }
  return { image: { width, height, rgb }, differing, largest };
}

function pixel(image, column, row) {
  if (column >= image.width || row >= image.height) return [0, 0, 0];
  const at = (row * image.width + column) * 3;
  return [image.rgb[at], image.rgb[at + 1], image.rgb[at + 2]];
}
