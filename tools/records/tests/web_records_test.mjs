import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import * as layout from '../../../platform/web/js/records_layout.js';
import { RecordBatch, wholePrefix } from '../../../platform/web/js/records.js';

const table = readFileSync(new URL('../../../records/records.tsv', import.meta.url), 'utf8').split('\n').map((line) => line.split('\t'));
const names = (kind) => table.filter((cells) => cells[0] === 'field' && cells[1] === kind).map((cells) => cells[3]);
const getters = { u32: 'getUint32', i32: 'getInt32', u64: 'getBigUint64' };
const batch = new RecordBatch(4096);
const written = [
  ['hello', () => batch.hello(3), { layout_hash: layout.layoutHash, version: layout.layoutVersion, role: 3 }],
  ['pointer', () => batch.pointer(5, 1, 2, -3, 4, -5, 6, 7, 8),
    { time: 5n, phase: 1, pointer: 2, pos_x: -3, pos_y: 4, delta_x: -5, delta_y: 6, buttons: 7, modifiers: 8 }],
  ['key', () => batch.key(9, 2, 0x110003, 1, 4), { time: 9n, phase: 2, code: 0x110003, modifiers: 1, flags: 4 }],
  ['text', () => batch.text(10, 1, 2, 3, 'héllo'), { time: 10n, phase: 1, cursor_start: 2, cursor_end: 3 }],
  ['viewport', () => batch.viewport(11, 640, 480, 1024), { time: 11n, width: 640, height: 480, scale: 1024 }],
  ['preferences', () => batch.preferences(12, 1, 1, 1, 150), { time: 12n, scheme: 1, contrast: 1, motion: 1, text_scale: 150 }],
  ['a11y_action', () => batch.a11yAction(13, 42, 2, 0), { time: 13n, node: 42, action: 2, argument: 0 }],
  ['frame', () => batch.frame(14, 1700000000000, 15), { time: 14n, wall: 1700000000000n, frame: 15 }],
];
for (const [, write] of written) assert.ok(write());
const bytes = batch.take();
const view = new DataView(bytes.buffer);
assert.equal(wholePrefix(bytes, bytes.length), bytes.length);
let offset = 0;
for (const [name, , values] of written) {
  const length = view.getUint32(offset, true);
  assert.equal(view.getUint32(offset + 4, true), layout.kind[name], name);
  assert.equal(length % layout.alignment, 0, name);
  assert.ok(length >= layout.sizes[name], name);
  for (const [field, value] of Object.entries(values)) {
    const [at, type] = layout.fields[name][names(name).indexOf(field)];
    assert.equal(view[getters[type]](offset + at, true), value, `${name}.${field}`);
  }
  offset += length;
}
const [span] = layout.fields.text[names('text').indexOf('text')];
const textStart = layout.sizes.hello + layout.sizes.pointer + layout.sizes.key;
const textLength = view.getUint32(textStart + span + 4, true);
const textOffset = view.getUint32(textStart + span, true);
assert.equal(new TextDecoder().decode(bytes.subarray(textStart + textOffset, textStart + textOffset + textLength)), 'héllo');
console.log(`web_records_test: ${written.length} input kinds written through the generated layout`);
