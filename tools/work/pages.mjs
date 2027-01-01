// The pages of the check `work` and what is done on them, in lines of a scenario (docs/scenarios.md). A page opens with the messages of a
// scenario (`open`: its agent and messages up to the first input or check) or with its own (`messages`), and is as wide and high as a phone.
//   stream   one message of the agent: a piece of an answer, a changed cart, a new price
//   scroll   one turn of the wheel
//   across   one turn of the wheel to the side, over a table that is wider than the page (#1470)
//   up       one turn of the wheel back up from the end of a list, over items nobody has seen yet (#1257)
//   end      the End key in a grid that holds 48 of 100,000 rows; `arrives` the rows it asked for; `leaves` the first rows again (#1317)
//   move     the mouse goes on to the next control
//   open     the messages that open the page, with the letters of its first picture
//   turn     a phone is turned, over a page scrolled to its middle; an edge of a window that is dragged costs this in every frame (#1616)
//   letters  a text of 50 letters that nobody has drawn yet arrives
//   type     one letter; `before` puts the caret into the field and is not counted
// `opening` counts the opening of the page, `first` also the first step of an action.
// `expect` is what the page must hold at its end.
// A pair that makes no sense is left out: nothing scrolls on the till, and three pages have no field to type in.
const catalog = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const words = ('the order for the table of twelve is ready and the guests wait for their bill we can add a bottle of water or open the evening list '
  + 'when the band starts at eight').split(' ');
const products = ['Beer', 'Кафе', 'Water', 'Сок от ябълка', 'Lemonade', 'Чай', 'Tonic'];
const letters = 8000;
const piece = 30;
const pieces = 5;
const turnsUp = 10;
const newLetters = 'ABCDEFGHJKLMNPQRSTUVWXYZ?!%&БГДЖЗИЙЛПУФЦЧШЩЪЬЮЯбгд';

const message = (kind, value) => ({ version: '1.0', [kind]: { surfaceId: 'main', ...value } });
const wheel = (by, turns = pieces) => Array.from({ length: turns }, () => ({ scroll: [195, 400, by] }));
const hovers = (...places) => places.map((hover) => ({ hover }));

// Words in an order that repeats late and has no chance in it: the same text on every machine.
function answer(length) {
  let text = words[0];
  for (let index = 1; text.length < length; index++) text += ` ${words[(index * index + 7 * index) % 101 % words.length]}`;
  return text;
}

const chat = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { value: { message: '' } }),
  message('updateComponents', { components: [
    { id: 'root', component: 'Column', children: ['talk', 'message'] },
    { id: 'talk', component: 'List', weight: 1, children: ['question', 'answer'] },
    { id: 'question', component: 'Card', child: 'question_text' },
    { id: 'question_text', component: 'Text', text: 'Is the table for twelve ready?' },
    { id: 'answer', component: 'Text', text: answer(letters - pieces * piece) },
    { id: 'message', component: 'TextField', label: 'Message', value: { '@path': '/message' } },
  ] }),
];

const fresh = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { value: { word: 'on' } }),
  message('updateComponents', { components: [{ id: 'root', component: 'Text', text: { '@path': '/word' } }] }),
];

const talk = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { path: '/talk', value: Array.from({ length: 60 }, (_, index) => ({ id: `t${index}`, text: answer(20 + (index * 311) % 731) })) }),
  message('updateComponents', { components: [
    { id: 'root', component: 'List', children: { path: '/talk', componentId: 'said' } },
    { id: 'said', component: 'Text', text: { '@path': 'text' } },
  ] }),
];

const inTables = (id, component, values) => ({ id, component, '@catalogId': 'io.github.simplesoftwareorg.jui.table.v1', ...values });

const noteLetters = 4080;
const note = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { value: { note: '' } }),
  message('updateComponents', { components: [
    { id: 'root', component: 'Column', children: ['note'] },
    { id: 'note', component: 'TextField', label: 'Note', variant: 'longText', value: { '@path': '/note' } },
  ] }),
];

const rowsInAll = 100000;
const rowsHeld = 48;
const rowsOf = (first) => message('updateDataModel', {
  path: '/rows',
  value: Array.from({ length: rowsHeld }, (_, index) => ({ id: `r${first + index}`, name: `Row ${first + index}`, price: index })),
  juiWindow: { offset: first, length: rowsInAll },
});
const asks = (first, count) => ({ actions: [{ name: 'jui.visibleRange', context: { path: '/rows', first, count, length: rowsInAll } }] });
const windowed = [
  message('createSurface', { catalogId: catalog }),
  rowsOf(0),
  message('updateComponents', { components: [
    inTables('root', 'DataGrid', { rows: { '@path': '/rows' }, children: ['name', 'price'], '@accessibility': { label: 'Orders' } }),
    inTables('name', 'DataColumn', { field: 'name', title: 'Product' }),
    inTables('price', 'DataColumn', { field: 'price', title: 'Price' }),
  ] }),
];

const table = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { path: '/rows', value: Array.from({ length: 60 }, (_, index) => ({ id: `r${index}`, name: `${products[index % products.length]} ${100 + index}`,
    count: (index * 37) % 90, price: 200 + (index * 113) % 900 })) }),
  message('updateComponents', { components: [
    inTables('root', 'DataGrid', { rows: { '@path': '/rows' }, children: ['name', 'count', 'price'], '@accessibility': { label: 'Orders' } }),
    inTables('name', 'DataColumn', { field: 'name', title: 'Product' }),
    inTables('count', 'DataColumn', { field: 'count', title: 'Sold', type: 'number', width: 80 }),
    inTables('price', 'DataColumn', { field: 'price', title: 'Price', type: 'money', width: 96 }),
  ] }),
];

// Six columns of 160 px in a page of 390 px: the table moves sideways, column by column, and has a bar below its rows (#1470).
const wideColumns = ['name', 'count', 'price', 'count2', 'price2', 'name2'];
const wide = [
  ...table.slice(0, 2),
  message('updateComponents', { components: [
    inTables('root', 'DataGrid', { rows: { '@path': '/rows' }, children: wideColumns, '@accessibility': { label: 'Orders' } }),
    ...wideColumns.map((id) => inTables(id, 'DataColumn', { field: id.replace('2', ''), title: `Column ${id}`, width: 160 })),
  ] }),
];

// A Row whose parts all stand on a line of their own: the cost must follow the parts, not the parts times the lines (#1128).
const lineCount = 300;
const lines = [
  message('createSurface', { catalogId: catalog }),
  message('updateComponents', {
    components: [
      { id: 'root', component: 'Column', children: ['row'] },
      { id: 'row', component: 'Row', children: Array.from({ length: lineCount }, () => 'part') },
      { id: 'part', component: 'Text', text: 'The order for the table of twelve is ready at the bar' },
    ],
  }),
];

// 256 boxes that all ease at once when the agent turns them (#1501): a frame of it must cost about what any other frame of the page does.
const boxRows = 16;
const inRow = 16;
const listOf = (count, name) => Array.from({ length: count }, (_, index) => `${name}${index}`);
const boxes = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { value: { on: false } }),
  message('updateComponents', { components: [
    { id: 'root', component: 'Column', children: listOf(boxRows, 'row') },
    ...listOf(boxRows, 'row').map((id) => ({ id, component: 'Row', children: listOf(inRow, `${id}_`) })),
    ...listOf(boxRows, 'row').flatMap((id) => listOf(inRow, `${id}_`)).map((id) => ({ id, component: 'CheckBox', label: '', value: { '@path': '/on' } })),
  ] }),
];

export const viewport = [390, 844];

// 60 texts, long as answers or short as labels, on a page whose width changes: each text gets other lines, and the part in sight stays (#1616).
const said = Array.from({ length: 60 }, (_, index) => `s${index}`);
const texts = (length) => [
  message('createSurface', { catalogId: catalog }),
  message('updateComponents', { components: [{ id: 'root', component: 'Column', children: said },
    ...said.map((id, index) => ({ id, component: 'Text', text: answer(length(index)) }))] }),
];
const turned = { before: [{ scroll: [195, 400, 500] }], first: true, steps: [[844, 390], [390, 844], [844, 390]].map((size) => ({ viewport: size })) };
const picked = ['milk', 'size', 'extras', 'place'];
const pickers = [
  message('createSurface', { catalogId: catalog }),
  message('updateDataModel', { value: Object.fromEntries(picked.map((id) => [id, [`${id}1`]])) }),
  message('updateComponents', { components: [{ id: 'root', component: 'Column', children: picked }, ...picked.map((id) => ({
    id, component: 'ChoicePicker', label: id, variant: 'multipleSelection', displayStyle: 'chips', value: { '@path': `/${id}` },
    options: Array.from({ length: 6 }, (_, index) => ({ label: `${id} ${index}`, value: `${id}${index}` })),
  }))] }),
];

export const pages = {
  chat: {
    messages: chat,
    expect: { data: { '/message': 'today' } },
    actions: {
      stream: { steps: Array.from({ length: pieces }, (_, index) => message('updateComponents', {
        components: [{ id: 'answer', component: 'Text', text: answer(letters - (pieces - 1 - index) * piece) }] })) },
      scroll: { steps: wheel(160) },
      move: { steps: hovers([195, 300], [195, 800], [195, 300], [195, 810]) },
      type: { before: [{ tap: 'message' }], steps: [...'today'].map((type) => ({ type })) },
    },
  },
  talk: {
    messages: talk,
    expect: { data: { '/talk': { $count: 60 } } },
    actions: {
      up: { before: [{ scroll: [195, 400, 60000] }], steps: wheel(-160, turnsUp) },
    },
  },
  form: {
    open: 'scenarios/packages/form_long.jsonl',
    expect: { data: { '/g3': 'Maria' } },
    actions: {
      type: { before: [{ tap: 'f3' }], steps: [...'Maria'].map((type) => ({ type })) },
      scroll: { steps: wheel(160) },
      move: { steps: hovers([195, 150], [195, 260], [195, 370], [195, 480]) },
    },
  },
  note: {
    messages: note,
    expect: { data: { '/note': `${answer(noteLetters)}today` } },
    actions: {
      type: { before: [{ tap: 'note' }, { type: answer(noteLetters) }], steps: [...'today'].map((type) => ({ type })) },
    },
  },
  window: {
    messages: windowed,
    expect: {},
    actions: {
      end: { before: [{ pointer: ['down', 200, 72] }, { pointer: ['up', 200, 72] }], steps: [{ key: 'ArrowDown' }, { key: 'End', then: asks(rowsInAll - 25, 25) }] },
      arrives: { steps: [{ key: 'ArrowUp' }, rowsOf(rowsInAll - rowsHeld)] },
      leaves: { steps: [{ key: 'ArrowUp' }, rowsOf(0)] },
    },
  },
  rows: {
    open: 'scenarios/demo/rows.jsonl',
    expect: { data: { '/rows': { $count: rowsInAll }, '/rows/120/name': 'Row 121' } },
    actions: {
      scroll: { steps: wheel(160, 3) },
      arrives: { steps: [{ scroll: [195, 400, 3000], then: asks(116, 28) }, { agent: 'respond' }] },
    },
  },
  lines: {
    messages: lines,
    expect: {},
    actions: {
      scroll: { steps: wheel(160) },
    },
  },
  till: {
    open: 'scenarios/demo/till.jsonl',
    expect: { data: { '/total': 13.5, '/cart': { $count: 3 } } },
    actions: {
      stream: { steps: ['beer', 'coffee', 'beer', 'water'].map((id) => ({ agent: 'respond', actions: [{ name: 'add', context: { id } }] })) },
      move: { steps: hovers([100, 120], [280, 120], [100, 220], [280, 220]) },
    },
  },
  table: {
    messages: table,
    expect: { data: { '/rows/1/price': 340 } },
    actions: {
      stream: { steps: [310, 320, 330, 340].map((price) => message('updateDataModel', { path: '/rows/1/price', value: price })) },
      scroll: { steps: wheel(160) },
      move: { steps: hovers([195, 150], [195, 200], [195, 250], [195, 300]) },
    },
  },
  wide: {
    messages: wide,
    expect: { data: { '/rows/1/price': 340 } },
    actions: {
      stream: { steps: [310, 320, 330, 340].map((price) => message('updateDataModel', { path: '/rows/1/price', value: price })) },
      across: { steps: [120, 120, 120, -120].map((by) => ({ scroll: [195, 400, 0, by] })) },
      scroll: { steps: wheel(160) },
    },
  },
  club: {
    open: 'scenarios/hosts/posting_keys.jsonl',
    expect: { data: { '/keys': { $count: 32 } } },
    actions: {
      open: { opening: true, steps: [] },
      scroll: { steps: wheel(160) },
      up: { before: [{ scroll: [195, 400, 60000] }], steps: wheel(-160, turnsUp) },
      move: { steps: hovers([100, 300], [100, 400], [100, 500], [100, 600]) },
    },
  },
  ease: {
    motion: 'full',
    messages: boxes,
    expect: { data: { '/on': false } },
    actions: {
      stream: { steps: [true, false, true, false].map((on) => message('updateDataModel', { path: '/on', value: on })) },
      move: { steps: hovers([30, 60], [100, 60], [30, 120], [100, 120]) },
    },
  },
  answers: { messages: texts((index) => 20 + (index * 311) % 731), expect: {}, actions: { turn: turned } },
  labels: { messages: texts(() => 40), expect: {}, actions: { turn: turned } },
  pickers: {
    messages: pickers,
    expect: { data: { '/milk/0': 'milk5' } },
    actions: {
      stream: { steps: Array.from({ length: pieces }, (_, index) => message('updateDataModel', { path: '/milk', value: [`milk${index + 1}`] })) },
      move: { steps: hovers([50, 50], [130, 50], [210, 50], [50, 90], [130, 90]) },
    },
  },
  new: {
    messages: fresh,
    expect: { data: { '/word': newLetters } },
    actions: {
      letters: { first: true, steps: [message('updateDataModel', { path: '/word', value: newLetters })] },
    },
  },
};
