import { writeFileSync } from 'node:fs';
import { join } from 'node:path';

const [outputDirectory] = process.argv.slice(2);
const surfaceId = 'workers';
const rowCount = 15;
const leavesPerRow = 14;
const leafTypes = ['Text', 'Button', 'CheckBox', 'TextField', 'Icon', 'Image', 'Divider', 'Card'];
const clickIndex = 37;

function leaf(row, column) {
  const id = `item_${row}_${column}`;
  const type = leafTypes[(row + column) % leafTypes.length];
  const properties = { Text: { text: `Item ${row}.${column}` }, Button: { child: `${id}_label`, action: { event: { name: 'press' } } },
    CheckBox: { label: `Check ${column}`, value: { path: `/checks/${row}/${column}` } },
    TextField: { label: `Field ${column}`, value: { path: `/fields/${row}/${column}` } }, Icon: { name: 'star' },
    Image: { url: 'https://example.invalid/a.png' }, Divider: {}, Card: { child: `${id}_label` } }[type];
  return { id, component: type, ...properties };
}

function line(kind, body) {
  return JSON.stringify({ version: '1.0', [kind]: body }) + '\n';
}

const rows = [];
const leaves = [];
for (let row = 0; row < rowCount; row++) {
  const children = [];
  for (let column = 0; column < leavesPerRow; column++) {
    const component = leaf(row, column);
    children.push(component.id);
    leaves.push(component);
  }
  rows.push({ id: `row_${row}`, component: 'Row', children });
}
const root = { id: 'root', component: 'Column', children: rows.map((row) => row.id) };
const components = [root, ...rows, ...leaves];
const update = Array.from({ length: 16 }, (_, index) => ({ id: `late_${index}`, component: 'Card', child: `late_${index}_label` }));
const stream = line('createSurface', { surfaceId, catalogId: 'https://a2ui.org/specification/v1_0/basic_catalog.json' }) +
  line('updateComponents', { surfaceId, components });
writeFileSync(join(outputDirectory, 'stream.jsonl'), stream);
writeFileSync(join(outputDirectory, 'update.jsonl'), line('updateComponents', { surfaceId, components: update }));
writeFileSync(join(outputDirectory, 'expect.json'), JSON.stringify({ components: components.length, afterUpdate: components.length + update.length,
  clickComponent: clickIndex, clickId: components[clickIndex].id, surfaceId, streamBytes: Buffer.byteLength(stream) }));
