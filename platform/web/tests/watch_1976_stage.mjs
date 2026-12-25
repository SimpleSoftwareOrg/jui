import { readFile, writeFile, copyFile, readdir } from 'node:fs/promises';
// Puts the driver's own files, with a count of the frames asked for and given, into the stage (#1976): for a look on a runner, never to be merged.
const [from, to] = process.argv.slice(2);
for (const name of await readdir(from)) if (name.endsWith('.js')) await copyFile(`${from}/${name}`, `${to}/${name}`);
async function change(file, pairs) {
  let text = await readFile(file, 'utf8');
  for (const [old, now] of pairs) {
    if (text.split(old).length !== 2) throw new Error(`${file}: ${old}`);
    text = text.replace(old, () => now);
  }
  await writeFile(file, text);
}
await change(`${to}/main.js`, [["requestAnimationFrame(() => render.postMessage(data))",
  "(window.__raf ??= { asked: 0, fired: 0 }, window.__raf.asked++, window.__raf.last = performance.now(), requestAnimationFrame(() => { window.__raf.fired++; window.__raf.at = performance.now(); render.postMessage(data); }))"],
  ["render.onmessage = ({ data }) => (data.type === 'canvas'", "render.onmessage = ({ data }) => (data.type === 'call' ? ((window.__calls ??= []).push(data.name), window.__calls.length > 400 && window.__calls.splice(0, 200)) : data.type === 'canvas'"]]);
await change(`${to}/render_host.js`, [
  ["  state.raf(() => frame(state));", "  self.T ??= { wakes: 0, frames: 0, ends: 0 }; self.T.wakes++; self.S = state;\n  state.raf(() => { self.T.frames++; try { frame(state); self.T.ends++; } catch (error) { postMessage({ type: 'threw', error: String(error.stack) }); throw error; } });"],
  ["if (data.type === 'loaded') postMessage(data);", "if (data.type === 'loaded') postMessage(data);\n  if (data.type === 'ask') postMessage({ type: 'told', ...self.T, scheduled: self.S.scheduled, waits: self.S.waits, slot: !!asked.raf, coming: self.S.coming, queue: self.S.input.queue?.length, callback: !!self.S.input.callback });"],
]);

const calls = `
// Says each call into the graphics before it is made and after it: what is said last is where the thread stands.
if (!self.document) {
  const say = (name) => postMessage({ type: 'call', name });
  for (const [type, names] of Object.entries({ GPUDevice: 'createBuffer createTexture createBindGroup createRenderPipeline createShaderModule createCommandEncoder destroy', GPUQueue: 'submit writeBuffer writeTexture copyExternalImageToTexture onSubmittedWorkDone', GPUCanvasContext: 'configure getCurrentTexture unconfigure', GPUTexture: 'createView destroy', GPUBuffer: 'destroy', GPUCommandEncoder: 'finish beginRenderPass', GPUAdapter: 'requestDevice', OffscreenCanvas: 'getContext' })) {
    for (const name of names.split(' ')) {
      const own = self[type]?.prototype[name];
      if (own) self[type].prototype[name] = function (...all) { say('> ' + name); try { return own.apply(this, all); } finally { say('< ' + name); } };
    }
  }
  self.say = say;
}
`;
await writeFile(`${to}/render_host.js`, `${await readFile(`${to}/render_host.js`, 'utf8')}\n${calls}`);
await change(`${to}/render_host.js`, [["try { frame(state); self.T.ends++; }", "try { self.say?.('frame'); frame(state); self.T.ends++; self.say?.('frame ended'); }"]]);
