import { readFileSync, writeFileSync } from "node:fs";
import { performance } from "node:perf_hooks";

const [modulePath, fontPath, glyphPath, mode, target] = process.argv.slice(2);
const { instance } = await WebAssembly.instantiate(readFileSync(modulePath), {});
const api = instance.exports;
const font = readFileSync(fontPath);
new Uint8Array(api.memory.buffer, api.jui_font_buffer(), font.length).set(font);
if (api.jui_font_open() !== 0) throw new Error("font open failed");
const glyphs = readFileSync(glyphPath, "utf8").trim().split(/\s+/).map(Number);
const repeatCount = 7;

function dump() {
  const chunks = [];
  let failures = 0;
  for (const glyph of glyphs) {
    const result = api.jui_glyph_render(glyph);
    if (result < 0) failures += 1;
    const memory = api.memory.buffer;
    const box = api.jui_glyph_box();
    const planes = new Float64Array(memory, box, 4);
    const sizes = new Int32Array(memory, box + 32, 3);
    const width = result > 0 ? sizes[0] : 0;
    const height = result > 0 ? sizes[1] : 0;
    const header = new Int32Array([glyph, width, height, sizes[2], result]);
    chunks.push(Buffer.from(header.buffer), Buffer.from(new Float64Array(planes).buffer));
    chunks.push(Buffer.from(new Uint8Array(memory, api.jui_tile_pixels(), width * height * 3)));
  }
  writeFileSync(target, Buffer.concat(chunks));
  console.log(JSON.stringify({
    kind: "dump", glyphs: glyphs.length, failures, scratch_bytes: api.jui_scratch_bytes(),
    module_bytes: readFileSync(modulePath).length,
  }));
}

function time() {
  const best = glyphs.map(() => Infinity);
  let firstPass = 0;
  let bestPass = Infinity;
  for (let repeat = 0; repeat < repeatCount; repeat += 1) {
    let pass = 0;
    glyphs.forEach((glyph, index) => {
      const start = performance.now();
      api.jui_glyph_render(glyph);
      const elapsed = performance.now() - start;
      pass += elapsed;
      best[index] = Math.min(best[index], elapsed);
    });
    if (repeat === 0) firstPass = pass;
    bestPass = Math.min(bestPass, pass);
  }
  const sorted = [...best].sort((left, right) => left - right);
  const total = best.reduce((sum, value) => sum + value, 0);
  console.log(JSON.stringify({
    kind: "time", set: target, glyphs: glyphs.length, first_pass_ms: firstPass, best_pass_ms: bestPass,
    mean_us: (total / glyphs.length) * 1e3, median_us: sorted[sorted.length >> 1] * 1e3,
    max_us: sorted[sorted.length - 1] * 1e3,
  }));
}

if (mode === "dump") dump(); else time();
