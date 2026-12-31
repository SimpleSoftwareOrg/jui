import assert from 'node:assert/strict';

globalThis.self ??= { document: {} };
const { runCommands } = await import('../js/render_host.js');

const bigMemory = new WebAssembly.Memory({ initial: 4 });
const bytes = new Uint8Array(bigMemory.buffer);
const urlLength = 70000;
const urlPointer = 1024;
bytes.fill(97, urlPointer, urlPointer + urlLength);
const commandPointer = 80000;
const commandWords = new Uint32Array(bigMemory.buffer, commandPointer, 5);
const fitNone = 4;
const boxWidth = 4095;
const placed = (urlLength | (fitNone << 17) | (boxWidth << 20)) >>> 0;
commandWords.set([12, urlPointer, placed, 7, (boxWidth | (boxWidth << 16)) >>> 0]);
let taken = 1;
const seen = { url: null, picture: null };
const [realFetch, realBitmap] = [globalThis.fetch, globalThis.createImageBitmap];
globalThis.fetch = async (url) => { seen.url = url; return new Response(new Uint8Array([1])); };
globalThis.createImageBitmap = async () => ({ width: 100, height: 100, close() {} });
try {
  let finished;
  const done = new Promise((resolve) => { finished = resolve; });
  const state = {
    memory: bigMemory,
    wanted: new Set(),
    gpu: {},
    driver: { writePicture: (gpu, number, picture) => { seen.picture = { number, left: picture.left, top: picture.top, width: picture.width, height: picture.height }; } },
    exports: {
      jui_web_commands: () => commandPointer,
      jui_web_commands_take: () => { const count = taken; taken = 0; return count; },
      jui_web_image_ready: () => finished(),
    },
    raf: () => {},
    post: () => {},
    scheduled: true,
    wakeTimer: 0,
  };
  runCommands(state);
  await done;
  assert.equal(seen.url?.length, urlLength);
  assert.deepEqual(seen.picture, { number: 7, left: 1997, top: 1997, width: boxWidth, height: boxWidth });
} finally {
  globalThis.fetch = realFetch;
  globalThis.createImageBitmap = realBitmap;
}
console.log('ok   render_host decodes a 17-bit picture URL length, 3-bit fit, and 12-bit box width');
