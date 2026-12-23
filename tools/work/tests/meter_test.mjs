// node tools/work/tests/meter_test.mjs: the meter (tools/work/meter.mjs) on small modules written by hand, whose work can be counted by eye.
import assert from 'node:assert/strict';
import { metered } from '../meter.mjs';

const i32 = 0x7f;
const none = 0x40;
const magic = [0, 0x61, 0x73, 0x6d, 1, 0, 0, 0];
const part = (id, content) => [id, content.length, ...content];
const name = (text) => [text.length, ...Buffer.from(text)];

// A module with one page of memory and one exported function `run` of one i32 that answers an i32; LOCALS more i32 locals.
function moduleOf(body, { locals = 0, globals = [] } = {}) {
  const func = [...(locals > 0 ? [1, locals, i32] : [0]), ...body, 0x0b];
  return new Uint8Array([...magic, ...part(1, [1, 0x60, 1, i32, 1, i32]), ...part(3, [1, 0]), ...part(5, [1, 0, 1]), ...globals,
    ...part(7, [2, ...name('run'), 0, 0, ...name('memory'), 2, 0]), ...part(10, [1, func.length, ...func])]);
}

function run(bytes, argument) {
  const copy = metered(bytes);
  assert.ok(WebAssembly.validate(copy), 'the metered module is valid');
  const plain = new WebAssembly.Instance(new WebAssembly.Module(bytes)).exports;
  const counted = new WebAssembly.Instance(new WebAssembly.Module(copy)).exports;
  assert.equal(counted.run(argument), plain.run(argument), 'it answers what the module answers');
  assert.deepEqual(Buffer.from(counted.memory.buffer), Buffer.from(plain.memory.buffer), 'it writes what the module writes');
  return counted.work_done.value;
}

// local.get 0, local.get 0, i32.add: the add and the call
assert.equal(run(moduleOf([0x20, 0, 0x20, 0, 0x6a]), 4), 2);
console.log('ok   a sum is one instruction and the call one');

// do { sum += n } while (--n); answer sum: per turn add, sub, br_if
const loop = [0x03, none, 0x20, 1, 0x20, 0, 0x6a, 0x21, 1, 0x20, 0, 0x41, 1, 0x6b, 0x22, 0, 0x0d, 0, 0x0b, 0x20, 1];
for (const turns of [1, 10, 1000]) assert.equal(run(moduleOf(loop, { locals: 1 }), turns), 1 + 3 * turns);
console.log('ok   a loop counts every turn');

// if (n) answer n + n else answer 7: the branch that is not taken costs nothing
const branch = [0x20, 0, 0x04, i32, 0x20, 0, 0x20, 0, 0x6a, 0x05, 0x41, 7, 0x0b];
assert.equal(run(moduleOf(branch), 0), 2);
assert.equal(run(moduleOf(branch), 3), 3);
console.log('ok   only the branch that runs is counted');

// memory.fill(8, 1, n); memory.copy(4096, 8, n); answer n
const bulk = [0x41, 8, 0x41, 1, 0x20, 0, 0xfc, 11, 0, 0x41, 0x80, 0x20, 0x41, 8, 0x20, 0, 0xfc, 10, 0, 0, 0x20, 0];
assert.equal(run(moduleOf(bulk), 0), 3 + 16 + 16);
assert.equal(run(moduleOf(bulk), 1600), 3 + 16 + 16 + 100 + 100);
console.log('ok   copying and filling count by their length');

// a global of its own before the counter: i32 5, mutable; global.get 0
assert.equal(run(moduleOf([0x23, 0], { globals: part(6, [1, i32, 1, 0x41, 5, 0x0b]) }), 0), 2);
console.log('ok   the globals of the module keep their numbers');

// i32.const 0, v128.load would be 0xfd: refused, not miscounted
assert.throws(() => metered(moduleOf([0xfd, 0])), /0xfd is not known/);
console.log('ok   an instruction the meter does not know is refused');
