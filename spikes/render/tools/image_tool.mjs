import { readFileSync, writeFileSync } from 'node:fs';
import { deflateSync } from 'node:zlib';

const width = 512;
const height = 320;

function compare(firstPath, secondPath) {
  const first = readFileSync(firstPath);
  const second = readFileSync(secondPath);
  let differing = 0;
  let largest = 0;
  let overOne = 0;
  for (let pixel = 0; pixel < width * height; pixel++) {
    let worst = 0;
    for (let channel = 0; channel < 4; channel++) {
      worst = Math.max(worst, Math.abs(first[pixel * 4 + channel] - second[pixel * 4 + channel]));
    }
    if (worst > 0) differing++;
    if (worst > 1) overOne++;
    largest = Math.max(largest, worst);
  }
  console.log(`${firstPath} vs ${secondPath}: ${differing} of ${width * height} pixels differ, ${overOne} by more than 1, max channel difference ${largest}`);
}

function crc32(bytes) {
  let crc = ~0;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++) crc = (crc >>> 1) ^ (0xedb88320 & -(crc & 1));
  }
  return ~crc >>> 0;
}

function chunk(type, data) {
  const length = Buffer.alloc(4);
  length.writeUInt32BE(data.length);
  const body = Buffer.concat([Buffer.from(type, 'ascii'), data]);
  const crc = Buffer.alloc(4);
  crc.writeUInt32BE(crc32(body));
  return Buffer.concat([length, body, crc]);
}

function png(inputPath, outputPath) {
  const rgba = readFileSync(inputPath);
  const header = Buffer.alloc(13);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  header[8] = 8;
  header[9] = 6;
  const rows = [];
  for (let row = 0; row < height; row++) rows.push(Buffer.from([0]), rgba.subarray(row * width * 4, (row + 1) * width * 4));
  const signature = Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]);
  writeFileSync(outputPath, Buffer.concat([signature, chunk('IHDR', header), chunk('IDAT', deflateSync(Buffer.concat(rows), { level: 9 })), chunk('IEND', Buffer.alloc(0))]));
}

const [command, ...rest] = process.argv.slice(2);
if (command === 'compare') compare(rest[0], rest[1]);
else if (command === 'png') png(rest[0], rest[1]);
else throw new Error('usage: image_tool.mjs compare a.rgba b.rgba | png in.rgba out.png');
