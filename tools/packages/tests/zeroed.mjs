// The .bss of a window module is zero after every instantiation, whatever its memory held, and nothing outside the module's window is
// written (tools/packages/link.sh). Usage: node zeroed.mjs ZEROED.wasm FIRST END PAGES SLOTS, the module of fixtures/zeroed.c, its
// window's bytes and the layout's pages and table slots. Exit 0: it holds.
import { readFileSync } from 'node:fs';

const [path, ...numbers] = process.argv.slice(2);
const [first, end, pages, slots] = numbers.map(Number);
const poolWords = 512;
const dirt = 0xa5;
const module = new WebAssembly.Module(readFileSync(path));
const memory = new WebAssembly.Memory({ initial: pages, maximum: pages });
const table = new WebAssembly.Table({ initial: slots, maximum: slots, element: 'anyfunc' });
const bytes = new Uint8Array(memory.buffer);
const used = () => new WebAssembly.Instance(module, { env: { memory, __indirect_function_table: table } }).exports.zeroed_package;

function expect(name, actual, expected) {
  if (actual === expected) return;
  console.error(`zeroed: ${name}: ${actual}, not ${expected}`);
  process.exitCode = 1;
}

bytes.fill(dirt);
const one = used();
expect('words set in .bss after the first instantiation, in a used memory', one(), 0);
expect('words set in .bss after a call', one(), poolWords);
expect('words set in .bss after a second instantiation in the same memory', used()(), 0);
expect('bytes written outside the window', bytes.filter((byte, at) => (at < first || at >= end) && byte !== dirt).length, 0);
