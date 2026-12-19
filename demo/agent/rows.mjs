import { catalogId } from './till.mjs';

export const rowCount = 100000;
const overscan = 2;

const row = (index) => ({ name: `Row ${index + 1}`, amount: (index * 37) % 1000 });

export function windowMessage(surfaceId, first, count) {
  const span = Math.max(count, 1) * (1 + 2 * overscan);
  const offset = Math.max(0, Math.min(first - count * overscan, rowCount - span));
  const items = Array.from({ length: Math.min(span, rowCount - offset) }, (_, index) => row(offset + index));
  return { version: '1.0', updateDataModel: { surfaceId, path: '/rows', value: items, juiWindow: { offset, length: rowCount } } };
}

export function createRows(surfaceId = 'rows') {
  const components = [
    { id: 'root', component: 'Column', children: ['title', 'list'] },
    { id: 'title', component: 'Text', text: `${rowCount.toLocaleString('en')} rows, sent a window at a time` },
    { id: 'list', component: 'List', weight: 1, children: { path: '/rows', componentId: 'row' } },
    { id: 'row', component: 'Row', justify: 'spaceBetween', children: ['row_name', 'row_amount'] },
    { id: 'row_name', component: 'Text', text: { '@path': 'name' } },
    { id: 'row_amount', component: 'Text', text: { '@path': 'amount' }, variant: 'caption' },
  ];
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId } },
        { version: '1.0', updateComponents: { surfaceId, components } },
        windowMessage(surfaceId, 0, 10),
      ];
    },
    act(action) {
      if (action.name !== 'jui.visibleRange') return [];
      return [windowMessage(surfaceId, action.context.first, action.context.count)];
    },
  };
}
