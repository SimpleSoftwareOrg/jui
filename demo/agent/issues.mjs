import { catalogId } from './till.mjs';

const formId = 'io.github.simplesoftwareorg.jui.form.v1';
const tableId = 'io.github.simplesoftwareorg.jui.table.v1';
export const issueCount = 500;
const firstNumber = 101;
const overscan = 2;
const startCount = 10;
const verbs = ['Fix', 'Add', 'Speed up', 'Document', 'Test', 'Remove'];
const nouns = ['grid', 'pager', 'filter', 'log view', 'button', 'theme', 'font', 'scroll', 'focus ring', 'snapshot'];
const labels = ['core', 'catalog', 'factory', 'perf'];

export function issue(index) {
  const number = firstNumber + index;
  const title = `${verbs[index % verbs.length]} the ${nouns[index % nouns.length]}`;
  return { id: String(number), number, title, labels: labels[index % labels.length] };
}

const everyIssue = Array.from({ length: issueCount }, (_, index) => issue(index));

export function filterIssues(query) {
  const wanted = (query ?? '').toLowerCase();
  return wanted === '' ? everyIssue : everyIssue.filter((item) => item.title.toLowerCase().includes(wanted));
}

function windowMessage(surfaceId, list, first, count) {
  const span = Math.max(count, 1) * (1 + 2 * overscan);
  const offset = Math.max(0, Math.min(first - count * overscan, list.length - span));
  const items = list.slice(offset, offset + span);
  return { version: '1.0', updateDataModel: { surfaceId, path: '/issues', value: items, juiWindow: { offset, length: list.length } } };
}

function components() {
  const column = (id, field, title, extra = {}) => ({ id, '@catalogId': tableId, component: 'DataColumn', field, title, ...extra });
  return [
    { id: 'root', component: 'Column', children: ['filter', 'grid', 'status'] },
    { id: 'filter', '@catalogId': formId, component: 'AutoComplete', label: 'Filter', placeholder: 'Type to filter', value: { '@path': '/query' },
      action: { event: { name: 'issues.filter', context: { query: { '@path': '/query' } } } } },
    { id: 'grid', '@catalogId': tableId, component: 'DataGrid', rows: { '@path': '/issues' }, rowKey: 'id', selection: { '@path': '/picked' },
      selectionMode: 'single', action: { event: { name: 'issues.pick', context: { picked: { '@path': '/picked' } } } }, weight: 1,
      children: ['number', 'title', 'labels'], '@accessibility': { label: 'Issues' } },
    column('number', 'number', '#', { type: 'number', width: 72 }),
    column('title', 'title', 'Title'),
    column('labels', 'labels', 'Labels', { width: 120 }),
    { id: 'status', component: 'Text', text: { '@path': '/status' } },
  ];
}

export function createIssues(surfaceId = 'issues') {
  let list = everyIssue;
  const model = (path, value) => ({ version: '1.0', updateDataModel: { surfaceId, path, value } });
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId } },
        model('/query', ''),
        model('/picked', []),
        model('/status', 'Pick an issue'),
        windowMessage(surfaceId, list, 0, startCount),
        { version: '1.0', updateComponents: { surfaceId, components: components() } },
      ];
    },
    act(action) {
      if (action.name === 'jui.visibleRange') return [windowMessage(surfaceId, list, action.context.first, action.context.count)];
      if (action.name === 'issues.filter') {
        list = filterIssues(action.context?.query);
        return [windowMessage(surfaceId, list, 0, startCount)];
      }
      const picked = action.name === 'issues.pick' ? action.context?.picked?.[0] : undefined;
      return picked === undefined ? [] : [model('/status', `Picked #${picked}`)];
    },
  };
}
