// One page per component for settings.mjs: a use of it in which its settings have something to act on. `x` is the component judged, `also`
// its children and neighbours, `data` the data model; `under` names a parent the component needs (with x as its child or one of its children).
// `values` are the values tried for a setting instead of those of its kind (settings_values.mjs), `judgedWith` the data and `judgedBeside` the
// other settings that let one setting act, `judgedUnder` the parent in which it acts when that is another one, `clock` the wall clock of its frames, `room` a place
// it does not need (as `under` it does) that leaves room around it.
const text = (id, value) => ({ id, component: 'Text', text: value });
const words = [text('c', 'Alpha'), text('d', 'Beta')];
const act = { event: { name: 'go' } };
const series = { id: 's', component: 'Series', values: [1, 5, 3], label: 'Sold', x: [1, 2, 3] };
// The place of a value that is not known is kept beside values without `x`, not among scattered points.
const week = { component: 'BarChart', children: ['x'], labels: ['a', 'b', 'c'] };
const options = [{ label: 'One', value: 'one' }, { label: 'Two', value: 'two' }, { label: 'Three', value: 'three' }];
const panels = [{ value: 'one', title: 'One' }, { value: 'two', title: 'Two' }];
const bound = (path) => ({ '@path': path });
const longWord = 'A'.repeat(200);
const item = { id: 'n', component: 'NavItem', label: 'Home', icon: 'home', route: '/home' };
const rows = [{ name: 'Bread', price: 2, id: 'a' }, { name: 'Apples', price: 5, id: 'b' }, { name: 'Cheese', price: 3, id: 'c' }];
const columns = [{ id: 'c', component: 'DataColumn', field: 'name', title: 'Name' }, { id: 'd', component: 'DataColumn', field: 'price', title: 'Price', type: 'number' }];
// A place with room on every side, for what opens beside its anchor.
const middle = { component: 'Column', weight: 1, justify: 'center', align: 'center', children: ['x'] };
const card = { id: 'k', component: 'Card', child: 'c' };
const grid = { component: 'DataGrid', rows: bound('/rows'), rowKey: 'id', children: ['c', 'd'] };

export const bases = {
  // juiVerbatim shows only where the text would be a heading.
  Text: { x: { text: bound('/words') }, data: { words: 'A line of words long enough to wrap on a narrow phone screen, and then some more of them' }, judgedWith: { juiVerbatim: { words: '# Words' }, juiSize: { words: '1,234 €' } } },
  Image: { x: { url: 'pattern:200x400:a', description: 'Poster' } },
  Icon: { x: { name: 'home' } },
  Video: { x: { url: 'https://example.org/v.mp4', posterUrl: 'pattern:200x400:p' } },
  AudioPlayer: { x: { url: 'https://example.org/a.mp3', description: 'Song' } },
  Row: { x: { children: ['k', 'e'] }, also: [card, words[0], { id: 'e', component: 'Column', children: ['d', 'f', 'g', 'h'] }, words[1], text('f', 'Gamma'), text('g', 'Delta'), text('h', 'Epsilon')] },
  Column: { x: { children: ['k', 'd'], weight: 1 }, also: [card, ...words], judgedBeside: { juiRowLines: { juiRows: true } } },
  List: { x: { children: { path: '/rows', componentId: 'c' }, juiSelection: bound('/chosen'), juiSelectionMode: 'single' }, also: [text('c', { '@path': 'name' })], data: { rows, chosen: [] }, judgedBeside: { juiRowLines: { juiRows: true } } },
  Card: { x: { child: 'c' }, also: words.slice(0, 1) },
  Tabs: { x: { tabs: [{ title: 'First', child: 'c' }, { title: 'Second', child: 'd' }] }, also: words },
  Modal: { x: { trigger: 'c', content: 'd' }, also: words },
  Divider: { x: {} },
  Button: { x: { child: 'c', action: act }, also: words.slice(0, 1), values: { juiShortcut: ['ArrowRight', 'F2'] } },
  TextField: { x: { label: 'Name', value: bound('/text') }, data: { text: '' } },
  CheckBox: { x: { label: 'Agree', value: bound('/flag') }, data: { flag: false } },
  ChoicePicker: { x: { label: 'Pick', options, value: bound('/picked') }, data: { picked: ['one'] } },
  Slider: { x: { label: 'Level', max: 100, value: bound('/number') }, data: { number: 40 } },
  DateTimeInput: { x: { label: 'When', enableDate: true, value: bound('/date') }, data: { date: '2026-12-15' }, values: { min: ['2027-06-01', '2026-01-05', 2, 1], max: ['2026-01-05', '2027-06-01', 2, 1] } },
  Series: { x: series, also: [series], under: { component: 'ScatterChart', children: ['s', 'x'] }, judgedBeside: { unknown: { x: [] }, unknownLabel: { x: [], unknown: [0, 1, 0] } }, judgedUnder: { unknown: week, unknownLabel: week } },
  LineChart: { x: { children: ['s'], labels: ['a', 'b', 'c'] }, also: [series] },
  BarChart: { x: { children: ['s', 't'], labels: ['a', 'b', 'c'] }, also: [series, { ...series, id: 't', label: 'Left' }] },
  PieChart: { x: { values: [1, 5, 3], labels: ['a', 'b', 'c'] }, judgedBeside: { unknownLabel: { unknown: [0, 1, 0] } } },
  ScatterChart: { x: { children: ['s'] }, also: [series] },
  HeatMap: { x: { values: [1, 5, 3, 2, 8, 4], columns: 3, rowLabels: ['r', 's'], columnLabels: ['a', 'b', 'c'] } },
  Kpi: { x: { value: 1234.5, label: 'Sales', delta: 4.2, trend: [1, 3, 2, 5] } },
  Tree: { x: { children: ['n'] }, also: [{ id: 'n', component: 'TreeItem', label: 'Root', key: 'root', expanded: true, children: ['m'] }, { id: 'm', component: 'TreeItem', label: 'Leaf', key: 'leaf' }] },
  TreeItem: { x: { label: 'Root', key: 'root', children: ['m'] }, also: [{ id: 'm', component: 'TreeItem', label: 'Leaf', key: 'leaf' }], under: { component: 'Tree', children: ['x'], selection: bound('/chosen') }, data: { chosen: '' } },
  Timeline: { x: { children: ['t', 'u'] }, also: [{ id: 't', component: 'TimelineItem', title: 'Ordered', time: '10:00' }, { id: 'u', component: 'TimelineItem', title: 'Sent', time: '11:00' }] },
  TimelineItem: { x: { title: 'Ordered' }, also: words.slice(0, 1), under: { component: 'Timeline', children: ['x'] } },
  Picture: { x: { url: 'pattern:200x400:a', description: 'Poster' }, values: { ratio: [2, 0.5] } },
  QRCode: { x: { value: 'https://example.org' } },
  HistoryButton: { x: { direction: 'undo', child: 'c' }, also: [words[0], { id: 'field', component: 'TextField', label: 'Name', value: bound('/text') }], data: { text: '' }, beside: ['field'] },
  Select: { x: { label: 'Pick', value: bound('/picked'), children: ['o', 'p'], open: true }, also: [{ id: 'o', component: 'SelectOption', label: 'One', value: 'one' }, { id: 'p', component: 'SelectOption', label: 'Two', value: 'two' }], data: { picked: [] } },
  SelectOption: { x: { label: 'One', value: 'one' }, under: { component: 'Select', value: ['two'], open: true, children: ['x'] } },
  AutoComplete: { x: { label: 'City', value: bound('/text'), children: ['o'] }, also: [{ id: 'o', component: 'SelectOption', label: 'Sofia', value: 'sofia' }], data: { text: '' } },
  DateRangePicker: { x: { label: 'Stay', start: bound('/from'), end: bound('/to'), open: true }, data: { from: '2026-12-10', to: '2026-12-15' } },
  WhenInput: { x: { label: 'Publish', value: bound('/date'), open: true, action: act }, data: { date: '2027-01-09T20:00' }, values: { step: [5, 10, 15, 30, 60], min: ['2027-01-09T18:00', '2027-01-05'], max: ['2027-01-09T22:00', '2027-01-20'], today: ['2027-01-08', '2027-01-12'], placeholder: ['Choose slot', 'Pick day'] }, judgedWith: { placeholder: { date: '' } }, judgedBeside: { placeholder: { open: false } } },
  Calendar: { x: { value: bound('/date'), mode: 'range' }, data: { date: '2026-12-15' }, also: [{ id: 'e', component: 'CalendarEntry', day: '2026-12-16', text: 'Doors' }], values: { marked: [['2026-12-20', '2026-12-21']], rangeEnd: ['2026-12-18'], children: [['e'], []] }, judgedBeside: { today: { mode: 'single' }, emptyText: { mode: 'single', children: ['e'] }, children: { mode: 'single' }, days: { mode: 'single', children: ['e'] } } },
  CalendarEntry: { x: { day: '2026-12-15', text: 'Doors', time: '20:00', state: 'Planned', action: act }, under: { component: 'Calendar', value: '2026-12-15', children: ['x'] }, values: { day: ['2026-12-16', '2026-12-17'], juiTone: ['warning', 'error', bound('/nothing')], icon: ['warning', 'check'] } },
  // The hands type 7777: a minimum above it, so that what they leave in the field is too little (an empty field says nothing at the opening, #1559).
  MoneyInput: { x: { label: 'Price', value: bound('/nothing'), currency: 'EUR' }, values: { min: [1000000, 2000000], locale: ['en-GB', 'de-DE'] } },
  // The label stands beside its field only where it takes at most a quarter of the form (#1367): 60 px does on a phone, the default 120 does not.
  Form: { x: { children: ['f', 'g'], labelWidth: 60 }, also: [{ id: 'f', component: 'FormItem', label: 'Name', child: 'c', error: 'Required' }, { id: 'g', component: 'FormItem', label: 'City', child: 'd' }, ...words] },
  FormItem: { x: { label: 'Name', child: 'c' }, also: words.slice(0, 1), under: { component: 'Form', children: ['x'] } },
  LogView: { x: { label: 'Log' } },
  // Two groups and wide enough for both: the bar between them writes the revision.
  Dock: { viewport: [700, 844], x: { layout: bound('/layout'), change: bound('/text'), tabs: [...panels, { value: 'three', title: 'Three' }], children: ['k', 'c', 'd', 'e'] }, also: [{ id: 'k', component: 'DockMark' }, ...words, text('e', 'Gamma')], data: { layout: 'row(500:tabs(one,two),500:tabs(three))' }, values: { layout: ['tabs(two)'], tabs: [panels.slice(1)] } },
  DockMark: { x: {}, also: words, under: { component: 'Dock', layout: 'tabs(one,two)', tabs: panels, children: ['x', 'c', 'd'] } },
  NavHost: { x: { route: bound('/route'), routes: ['/home', '/more'], children: ['c', 'd'] }, also: words, data: { route: '/more' }, values: { stack: [['/home'], ['/home', '/more'], bound('/stack')], route: ['/home', '/more'] } },
  NavItem: { x: { label: 'Home', icon: 'home', route: '/home' }, under: { component: 'NavBar', route: bound('/nav/route'), children: ['x'] }, data: { nav: { route: '/other' } } },
  NavBar: { x: { children: ['n'], route: '/other' }, also: [item] },
  NavigationRail: { x: { children: ['n'], route: '/other' }, also: [item] },
  Drawer: { x: { children: ['n'], route: '/other', variant: 'modal', open: true }, also: [item] },
  ListDetail: { viewport: [1100, 844], x: { children: ['c', 'd'], chosen: 'one', weight: 1 }, also: words, values: { chosen: ['', 'one'], listWidth: [300, 500] } },
  Breadcrumb: { x: { children: ['n', 'm'] }, also: [item, { id: 'm', component: 'NavItem', label: 'More', route: '/more' }] },
  Steps: { x: { current: 1, children: ['n', 'm', 'o'] }, also: [item, { id: 'm', component: 'NavItem', label: 'Pay', route: '/pay' }, { id: 'o', component: 'NavItem', label: 'Done', route: '/done' }] },
  Dialog: { x: { open: bound('/open'), title: 'Sure?', children: ['c'] }, also: words.slice(0, 1), data: { open: true } },
  Sheet: { x: { open: bound('/open'), title: 'More', children: ['c'] }, also: words.slice(0, 1), data: { open: true } },
  Popover: { x: { open: true, children: ['c', 'd'] }, also: words, room: middle },
  Tooltip: { x: { text: 'Help', child: 'b' }, also: [...words.slice(0, 1), { id: 'b', component: 'Button', child: 'c', action: act }], room: middle },
  Toast: { x: { open: true, message: 'Saved', actionLabel: 'Undo' } },
  Menu: { x: { open: true, children: ['t', 'm'] }, also: [text('t', 'Actions'), { id: 'm', component: 'MenuItem', label: 'Delete', action: act }], room: middle },
  MenuItem: { x: { label: 'Delete', action: act }, also: words.slice(0, 1), under: { component: 'Menu', open: true, children: ['c', 'x'] } },
  ContextMenu: { x: { children: ['c', 'm'] }, also: [text('c', 'Hold me'), { id: 'm', component: 'MenuItem', label: 'Delete', action: act }] },
  Keypad: { x: { value: bound('/number'), keys: ['1', '2', '3', 'C'], currency: 'EUR' }, data: { number: 4 }, values: { locale: ['en-GB'] } },
  ProductGrid: { x: { children: ['p', 'q'] }, also: [{ id: 'p', component: 'ProductTile', label: 'Cola', price: '2.00', action: act }, { id: 'q', component: 'ProductTile', label: 'Water', price: '1.00', action: act }] },
  ProductTile: { x: { label: 'Cola', price: '2.00', action: act } },
  CartLine: { x: { label: 'Cola', quantity: bound('/number'), price: '2.00', action: act }, data: { number: 2 } },
  DataGrid: { x: { ...grid, selectionMode: 'multiple', selection: bound('/chosen') }, also: columns, data: { rows, chosen: ['Bread'] }, values: { filter: ['price:ge:3'], selection: [['a']], rowKey: ['name'], selectAllLabel: ['Every row'] }, judgedWith: { emptyText: { rows: [] } } },
  DataColumn: { x: { field: 'price', title: 'Price', type: 'money', currency: 'JPY' }, under: { ...grid, children: ['c', 'x', 'd'] }, also: [columns[0], { ...columns[1], width: 100, priority: 2 }], data: { rows }, values: { line2: ['name', 'id'] }, judgedBeside: { type: { currency: 'EUR' }, line2: { type: 'text' }, priority: { width: 300 } }, figures: (value) => ({ rows: [{ name: 'Bread', price: value }] }) },
  DataPager: { x: { page: bound('/number'), total: 95 }, data: { number: 2 } },
  Descriptions: { x: { children: ['e', 'f'] }, also: [{ id: 'e', component: 'DescriptionItem', label: 'Name', child: 'c' }, { id: 'f', component: 'DescriptionItem', label: 'City', child: 'd' }, ...words] },
  DescriptionItem: { x: { label: 'Name', child: 'c' }, also: words, under: { component: 'Descriptions', columns: 2, children: ['x', 'f'] } },
  Statistic: { clock: 1766000000000, x: { title: 'Sales', value: 1234.5 }, values: { since: [1765999000000, 1765990000000] } },

  // The parts of work, code, track and mark: a blank line between two of them stays, so that two branches that fill two parts merge (#1700).
  StateRow: { x: { sign: 'question', tone: 'warning', title: 'Which export format?', note: 'Factory, spec', label: 'Needs you', time: '12 min', count: 3, action: act }, values: { tone: ['accent', 'error', bound('/nothing')], sign: ['done', 'question'] } },

  Badge: { x: { text: 'Needs you', tone: bound('/tone') }, data: { tone: 'warning' }, values: { tone: ['accent', 'error', bound('/nothing')] } },

  PaceBar: { x: { label: 'Tokens this week', value: bound('/used'), due: 680, text: '71 %, should be 68' }, data: { used: 710 }, values: { tone: ['accent', 'error', bound('/nothing')] } },

  Sparkline: { x: { label: 'Tokens in 7 days', values: bound('/values') }, data: { values: [3, 5, 4, 8, 7, 9, 12] }, values: { tone: ['accent', 'error', bound('/nothing')] } },

  TreeList: { x: { label: 'Projects', rows: bound('/rows'), selection: bound('/chosen') }, data: { rows: [{ key: 'jui', label: 'JUI', level: 0, open: 2, sign: 'folder' }, { key: 'r1', label: 'Release 1', level: 1, open: 0, tone: 'accent', count: 3 }], chosen: 'r1' } },

  Palette: { viewport: [800, 600], x: { label: 'Find anything', open: bound('/open'), query: bound('/query'), rows: bound('/rows'), placeholder: 'Search pages', emptyText: 'Nothing matches', action: act, queryAction: act, chosen: bound('/chosen') }, data: { open: true, query: '', chosen: '', rows: [{ key: 'costs', label: 'Costs', note: 'Monthly totals', group: 'Pages', keys: 'Ctrl+K', sign: 'item' }] }, judgedWith: { placeholder: { query: '', rows: [] }, emptyText: { query: 'zz', rows: [] } }, judgedBeside: { action: { open: true }, chosen: { open: true }, rows: { open: true } } },

  MoveList: { x: { label: 'Order of the work', lists: [{ value: 'now', title: 'Now' }, { value: 'next', title: 'Next' }], rows: bound('/rows'), change: bound('/change'), action: act }, data: { rows: [{ key: '1700', list: 'now', label: 'Four packages' }, { key: '1712', list: 'next', label: 'Rows and badges' }], change: '' } },

  SplitBar: { x: { label: 'Venue', children: ['p1', 'p2', 'p3'] }, also: [{ id: 'p1', component: 'SplitPart', text: 'Venue', length: bound('/venue') }, { id: 'p2', component: 'SplitPart', text: 'Food', length: bound('/food') }, { id: 'p3', component: 'SplitPart', text: 'Left', length: bound('/left') }, { id: 'p4', component: 'SplitPart', text: 'Venue', length: 125, tone: 'quiet' }, { id: 'p5', component: 'SplitPart', text: 'Food', length: 125, tone: 'accent' }, { id: 'p6', component: 'SplitPart', text: 'Left', length: 125, tone: 'success' }, { id: 'p7', component: 'SplitPart', text: 'Venue', length: 125, tone: 'warning' }, { id: 'p8', component: 'SplitPart', text: 'Food', length: 125, tone: 'error' }, { id: 'p9', component: 'SplitPart', text: 'Left', length: 125 }, { id: 'row_part', component: 'SplitPart', text: bound('text'), length: bound('length') }], data: { venue: 500, food: 300, left: 200, rows: [{ length: 400, text: 'Venue' }, { length: 350, text: 'Food' }, { length: 250, text: 'Left' }], none: [] }, values: { label: [longWord, ''], children: [[], ['p1'], ['p1', 'p2', 'p3', 'p4', 'p5', 'p6', 'p7', 'p8', 'p9'], { path: '/rows', componentId: 'row_part' }, { path: '/none', componentId: 'row_part' }] } },

  SplitPart: { x: { text: 'Food', length: bound('/length'), start: bound('/start'), tone: bound('/tone'), framed: bound('/framed') }, under: { component: 'SplitBar', label: 'Venue', children: ['x'] }, data: { length: 500, start: 0, tone: 'warning', framed: true }, values: { length: [0, 1, 500, 1000, 1001, bound('/nothing')], start: [0, 600, bound('/nothing')], tone: ['quiet', 'accent', 'success', 'warning', 'error', bound('/tone'), bound('/nothing')], framed: [true, false, bound('/framed')], text: [longWord, ''] } },

  DiffView: { x: { label: 'Changes of 1700', rows: bound('/rows'), selection: bound('/line') }, data: { line: 1, rows: [{ k: 3, t: 'packages/work/work.h' }, { k: 2, a: 7, t: 'int old;' }, { k: 1, b: 7, t: 'int new;' }] } },

  Spans: { x: { label: 'Run 41', rows: bound('/rows'), bars: bound('/bars'), from: 0, to: 900, selection: bound('/bar') }, data: { rows: [{ label: 'Build' }, { label: 'Test', level: 1 }], bars: [{ row: 0, start: 0, length: 600, key: 'build', tone: 'accent' }, { row: 1, start: 600, length: 300, key: 'test', tone: 'error' }], bar: '' } },

  StepMap: { x: { label: 'Requests by step', steps: [{ title: 'Spec', count: 1 }, { title: 'Build', count: 2, wait: '20 min' }], rows: bound('/rows'), marks: bound('/marks'), selection: bound('/row') }, data: { rows: [{ key: 'a', title: 'Export', tone: 'accent' }, { key: 'c', title: 'Costs' }], marks: [{ row: 0, step: 1, sign: 'machine' }, { row: 1, step: 0, sign: 'question', tone: 'warning' }], row: '' } },

  MarkLayer: { x: { label: 'The costs page', child: 'c', on: bound('/on'), marks: bound('/marks'), place: bound('/place'), action: act }, also: words.slice(0, 1), data: { on: true, marks: [{ x: 200, y: 500, number: 1, tone: 'error' }], place: '' } },

  Compare: { x: { label: 'The costs page before and now', children: ['c', 'd'], labels: ['Before', 'Now'], shown: bound('/shown') }, also: words, data: { shown: 1 } },
};
