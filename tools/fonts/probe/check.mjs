// Runs the wasm build of tools/fonts/probe and compares every digest with the pinned one: the tiles of every glyph of every
// chunk and the rendered text samples must be byte-identical to the native build. Usage: node check.mjs PROBE.wasm
import { readFileSync } from "node:fs";

const { instance } = await WebAssembly.instantiate(readFileSync(process.argv[2]), {});
const probe = instance.exports;
let failures = 0;
for (let index = 0; index < probe.probe_count(); index++) {
  const started = performance.now();
  const digest = BigInt.asUintN(64, probe.probe_digest(index));
  const expected = BigInt.asUintN(64, probe.probe_expected(index));
  const same = digest === expected;
  failures += same ? 0 : 1;
  const took = (performance.now() - started).toFixed(0);
  console.log(`probe ${index}: ${digest.toString(16).padStart(16, "0")} ${same ? "same" : `differs from ${expected.toString(16)}`} (${took} ms)`);
}
console.log(failures === 0 ? "probe: wasm matches native" : `probe: ${failures} digests differ`);
process.exit(failures === 0 ? 0 : 1);
