import assert from 'node:assert/strict';
import { keyCode, keyName } from '../js/keys.js';
import { kind, RecordBatch, recordLength, textPhase, wholePrefix } from '../js/records.js';

const batch = new RecordBatch(1024);
batch.pointer(5, 1, 2, -3, 4, 0, 0, 1, 8);
batch.key(6, 1, 97, 2, 0);
batch.text(7, textPhase.commit, 1, 1, 'hé');
batch.viewport(8, 640, 400, 200);
batch.frame(9, 10, 11);
batch.hello(3);
const bytes = batch.take();
const view = new DataView(bytes.buffer);

assert.equal(bytes.length, 56 + 40 + 56 + 40 + 40 + 32);
assert.equal(view.getUint16(4, true), kind.pointer);
assert.equal(view.getBigUint64(16, true), 5n);
assert.equal(view.getInt32(32, true), -3);
assert.equal(view.getUint32(56 + 28, true), 97);
const text = 96;
assert.equal(recordLength(bytes, text), 56);
assert.equal(view.getUint32(text + 40, true), 48);
assert.equal(view.getUint32(text + 44, true), 3);
assert.equal(new TextDecoder().decode(bytes.subarray(text + 48, text + 51)), 'hé');
assert.equal(view.getUint32(152 + 24, true), 640);

assert.equal(wholePrefix(bytes, bytes.length), bytes.length);
assert.equal(wholePrefix(bytes, bytes.length - 1), bytes.length - 32);
assert.equal(wholePrefix(bytes, 15), 0);
assert.equal(wholePrefix(bytes, 56), 56);
assert.equal(wholePrefix(bytes, 55), 0);

assert.equal(keyCode('a'), 97);
assert.equal(keyCode('é'), 233);
assert.equal(keyCode('Enter'), 0x110000);
assert.equal(keyCode('Dead'), 0);
assert.equal(keyName(keyCode('ArrowLeft')), 'ArrowLeft');

const small = new RecordBatch(60);
assert.equal(small.pointer(0, 1, 0, 0, 0, 0, 0, 0, 0), true);
assert.equal(small.pointer(0, 1, 0, 0, 0, 0, 0, 0, 0), false);
assert.equal(small.length, 56);
console.log('ok   records, keys and whole-record prefix');

const preferences = new RecordBatch(64);
assert.equal(preferences.preferences(12, 1, 1, 1, 200), true);
const prefBytes = preferences.take();
const prefView = new DataView(prefBytes.buffer);
assert.equal(prefBytes.length, 40);
assert.equal(prefView.getUint16(4, true), kind.preferences);
assert.deepEqual([24, 28, 32, 36].map((at) => prefView.getUint32(at, true)), [1, 1, 1, 200]);
