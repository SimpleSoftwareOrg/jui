// The pages of limits.mjs: each grows with one number, `size`, and carries a mark in every text ("m017"), so that a missing one has a name.
// build(size) returns the agent's messages, `texts` (what a user must be able to read somewhere on the page) and, for a page that is
// pressed first, `press` (the control) and `first` (the text that must then stand above all others). `spoken`: every text must also be
// read out. `cells`: what stands between the mark and the column in a table's cell; every row must show as many cells as the fullest.
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const table = 'io.github.simplesoftwareorg.jui.table.v1';
const surfaceId = 'main';
const words = {
  latin: 'the table by the window is free from nine and the kitchen closes at eleven so please order in time',
  cyrillic: 'масата до прозореца е свободна от девет а кухнята затваря в единадесет затова поръчайте навреме',
};
const markDigits = 4;
const messageLetters = 300;
const shortLetters = 20;
const gridColumns = 5;
const gridRows = 40;
const columnWidth = 240;

const range = (count) => Array.from({ length: count }, (unused, index) => index);
const markOf = (letter, index) => `${letter}${String(index).padStart(markDigits, '0')}`;
const message = (body) => ({ version: '1.0', ...body });
const surface = message({ createSurface: { surfaceId, catalogId: basic } });
const components = (list) => message({ updateComponents: { surfaceId, components: list } });
const data = (path, value) => message({ updateDataModel: { surfaceId, path, value } });

function textOf(mark, letters, script) {
  const phrase = `${words[script]} `;
  return `${mark} ${phrase.repeat(Math.ceil(letters / phrase.length))}`.slice(0, letters).trimEnd();
}

function chatTexts(size, script, lettersOf = () => messageLetters) {
  return range(size).map((index) => ({ mark: markOf('m', index), text: textOf(markOf('m', index), lettersOf(index), script) }));
}

function chat(size, script) {
  const texts = chatTexts(size, script);
  const ids = texts.map(({ mark }) => mark);
  return { messages: [surface, components([...texts.map(({ mark, text }) => ({ id: mark, component: 'Text', text })), { id: 'root', component: 'List', children: ids }])], texts, spoken: true };
}

function boundChat(size, script, lettersOf) {
  const texts = chatTexts(size, script, lettersOf);
  const list = [{ id: 'root', component: 'List', children: { path: '/chat', componentId: 'message' } }, { id: 'message', component: 'Text', text: { '@path': 'text' } }];
  return { messages: [surface, components(list), data('/chat', texts.map(({ text }) => ({ text })))], texts, spoken: true };
}

function answers(count, size, script) {
  const texts = range(count).map((index) => ({ mark: markOf('a', index), text: textOf(markOf('a', index), size, script) }));
  return { messages: [surface, components([...texts.map(({ mark, text }) => ({ id: mark, component: 'Text', text })), { id: 'root', component: 'List', children: texts.map(({ mark }) => mark) }])], texts };
}

function grid(rows, columns, { script = 'latin', word = ' window', sort = false } = {}) {
  const cell = (row, column) => `${markOf('r', row)}${script === 'latin' ? 'c' : 'к'}${column}${word}`;
  const values = range(rows).map((row) => Object.fromEntries(range(columns).map((column) => [`c${column}`, cell(row, column)])));
  const head = range(columns).map((column) => ({ id: `head${column}`, '@catalogId': table, component: 'DataColumn', field: `c${column}`, title: `C${column}`, width: columnWidth }));
  const list = [{ id: 'root', component: 'Column', children: ['grid'] }, ...head,
    { id: 'grid', '@catalogId': table, component: 'DataGrid', weight: 1, rows: { '@path': '/rows' }, sort: { '@path': '/sort' }, children: head.map(({ id }) => id) }];
  const texts = range(rows).map((row) => ({ mark: markOf('r', row), text: cell(row, 0) }));
  const page = { messages: [surface, components(list), data('/rows', values)], texts, cells: script === 'latin' ? 'c' : 'к', spoken: true };
  return sort ? { ...page, press: 'head0', presses: 2, first: cell(rows - 1, 0) } : page;
}

const cardParts = { k: 'Posting key', w: 'Set by the owner', a: 'Replace', b: 'Remove', c: 'Put back' };
const emptyParts = ['alarm', 'use', 'halt', 'missing', 'ask'];

function cards(size) {
  const texts = range(size).flatMap((index) => Object.entries(cardParts).map(([letter, words]) => ({ mark: markOf(letter, index), text: `${markOf(letter, index)} ${words}` })));
  const cell = (letter) => ({ id: letter, component: 'Text', text: { '@path': letter } });
  const button = (letter) => [{ id: `press_${letter}`, component: 'Button', child: letter, action: { event: { name: 'press', context: {} } } }, cell(letter)];
  const list = [{ id: 'root', component: 'List', children: { path: '/cards', componentId: 'card' } }, { id: 'card', component: 'Card', child: 'body' },
    { id: 'body', component: 'Column', children: ['k', 'w', ...emptyParts, 'have'] }, cell('k'), cell('w'),
    ...emptyParts.map((id) => ({ id, component: 'Column', children: { path: id, componentId: 'line' } })), { id: 'line', component: 'Text', text: { '@path': 'text' } },
    { id: 'have', component: 'Column', children: ['parts'] }, { id: 'parts', component: 'Column', children: ['main', 'backs'] },
    { id: 'main', component: 'Row', children: ['press_a', 'press_b'] }, { id: 'backs', component: 'Row', children: ['press_c'] }, ...['a', 'b', 'c'].flatMap(button)];
  const value = range(size).map((index) => Object.fromEntries(Object.entries(cardParts).map(([letter, words]) => [letter, `${markOf(letter, index)} ${words}`])));
  return { messages: [surface, components(list), data('/cards', value)], texts, spoken: true };
}

const messages = [15, 30, 60, 120, 240, 480];
const letters = [500, 1000, 2000, 4000, 8000, 16000];
const rows = [50, 100, 200, 400, 800, 1600];

export const pages = {
  chat: { of: 'messages of 300 letters', sizes: messages, build: (size) => chat(size, 'latin') },
  chat_cyrillic: { of: 'messages of 300 Cyrillic letters', sizes: messages, build: (size) => chat(size, 'cyrillic') },
  chat_bound: { of: 'messages of 300 Cyrillic letters in the data model', sizes: messages, build: (size) => boundChat(size, 'cyrillic') },
  chat_mixed: { of: 'messages of 300 and of 20 letters by turns in the data model', sizes: messages, build: (size) => boundChat(size, 'latin', (index) => (index % 2 === 0 ? messageLetters : shortLetters)) },
  cards: { of: 'cards of 19 components in the data model (#1202)', sizes: [8, 16, 24, 32, 64], build: cards },
  answer: { of: 'letters in one answer', sizes: letters, build: (size) => answers(1, size, 'latin') },
  answers_cyrillic: { of: 'Cyrillic letters in each of three answers', sizes: letters, build: (size) => answers(3, size, 'cyrillic') },
  table: { of: 'rows of 5 columns', sizes: rows, build: (size) => grid(size, gridColumns) },
  table_numbers: { of: 'rows of 5 short columns', sizes: rows, build: (size) => grid(size, gridColumns, { word: '' }) },
  table_cyrillic: { of: 'rows of 5 columns, Cyrillic', sizes: rows, build: (size) => grid(size, gridColumns, { script: 'cyrillic', word: ' маса' }) },
  table_columns: { of: 'columns of 40 rows', sizes: [5, 10, 20, 40], build: (size) => grid(gridRows, size) },
  table_sorted: { of: 'rows of 2 columns, sorted by two presses', sizes: rows, build: (size) => grid(size, 2, { word: '', sort: true }) },
};
