// One page per component for settings.mjs: a use of it in which its settings have something to act on. `x` is the component judged, `also`
// its children and neighbours, `data` the data model; `under` names a parent the component needs (with x as its child or one of its children).
const text = (id, value) => ({ id, component: 'Text', text: value });
const words = [text('c', 'Alpha'), text('d', 'Beta')];
const act = { event: { name: 'go' } };
const series = { id: 's', component: 'Series', values: [1, 5, 3], label: 'Sold', x: [1, 2, 3] };
const options = [{ label: 'One', value: 'one' }, { label: 'Two', value: 'two' }, { label: 'Three', value: 'three' }];
const panels = [{ value: 'one', title: 'One' }, { value: 'two', title: 'Two' }];
const bound = (path) => ({ '@path': path });
const item = { id: 'n', component: 'NavItem', label: 'Home', icon: 'home', route: '/home' };
const rows = [{ name: 'Bread', price: 2, id: 'a' }, { name: 'Apples', price: 5, id: 'b' }, { name: 'Cheese', price: 3, id: 'c' }];
const columns = [{ id: 'c', component: 'DataColumn', field: 'name', title: 'Name' }, { id: 'd', component: 'DataColumn', field: 'price', title: 'Price', type: 'number' }];
const grid = { component: 'DataGrid', rows: bound('/rows'), rowKey: 'id', children: ['c', 'd'] };

export const bases = {
  // juiVerbatim shows only where the text would be a heading.
  Text: { x: { text: bound('/words') }, data: { words: 'A line of words long enough to wrap on a narrow phone screen, and then some more of them' }, judgedWith: { juiVerbatim: { words: '# Words' } } },
  Image: { x: { url: 'pattern:200x400:a', description: 'Poster' } },
  Icon: { x: { name: 'home' } },
  Video: { x: { url: 'https://example.org/v.mp4', posterUrl: 'pattern:200x400:p' } },
  AudioPlayer: { x: { url: 'https://example.org/a.mp3', description: 'Song' } },
  Row: { x: { children: ['c', 'e'] }, also: [words[0], { id: 'e', component: 'Column', children: ['d', 'f'] }, words[1], text('f', 'Gamma')] },
  Column: { x: { children: ['c', 'd'], weight: 1 }, also: words },
  List: { x: { children: { path: '/rows', componentId: 'c' }, juiSelection: bound('/chosen'), juiSelectionMode: 'single' }, also: [text('c', { '@path': 'name' })], data: { rows, chosen: [] } },
  Card: { x: { child: 'c' }, also: words.slice(0, 1) },
  Tabs: { x: { tabs: [{ title: 'First', child: 'c' }, { title: 'Second', child: 'd' }] }, also: words },
  Modal: { x: { trigger: 'c', content: 'd' }, also: words },
  Divider: { x: {} },
  Button: { x: { child: 'c', action: act }, also: words.slice(0, 1) },
  TextField: { x: { label: 'Name', value: bound('/text') }, data: { text: '' } },
  CheckBox: { x: { label: 'Agree', value: bound('/flag') }, data: { flag: false } },
  ChoicePicker: { x: { label: 'Pick', options, value: bound('/picked') }, data: { picked: ['one'] } },
  Slider: { x: { label: 'Level', max: 100, value: bound('/number') }, data: { number: 40 } },
  DateTimeInput: { x: { label: 'When', enableDate: true, value: bound('/date') }, data: { date: '2026-12-15' }, values: { min: ['2027-06-01', '2026-01-05', 2, 1], max: ['2026-01-05', '2027-06-01', 2, 1] } },
  Series: { x: series, under: { component: 'ScatterChart', children: ['x'] } },
  LineChart: { x: { children: ['s'], labels: ['a', 'b', 'c'] }, also: [series] },
  BarChart: { x: { children: ['s', 't'], labels: ['a', 'b', 'c'] }, also: [series, { ...series, id: 't', label: 'Left' }] },
  PieChart: { x: { values: [1, 5, 3], labels: ['a', 'b', 'c'] } },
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
  Calendar: { x: { value: bound('/date'), mode: 'range' }, data: { date: '2026-12-15' }, values: { marked: [['2026-12-20', '2026-12-21']], rangeEnd: ['2026-12-18'] } },
  // The hands type 7777: a minimum above it, so that what they leave in the field is too little (an empty field says nothing at the opening, #1559).
  MoneyInput: { x: { label: 'Price', value: bound('/nothing'), currency: 'EUR' }, values: { min: [1000000] } },
  // The label stands beside its field only where it takes at most a quarter of the form (#1367): 60 px does on a phone, the default 120 does not.
  Form: { x: { children: ['f'], labelWidth: 60 }, also: [{ id: 'f', component: 'FormItem', label: 'Name', child: 'c', error: 'Required' }, ...words.slice(0, 1)] },
  FormItem: { x: { label: 'Name', child: 'c' }, also: words.slice(0, 1), under: { component: 'Form', children: ['x'] } },
  LogView: { x: { label: 'Log' } },
  Dock: { x: { layout: bound('/layout'), tabs: panels, children: ['k', 'c', 'd'] }, also: [{ id: 'k', component: 'DockMark' }, ...words], data: { layout: 'tabs(one,two*)' }, values: { layout: ['tabs(two)'], tabs: [panels.slice(1)] } },
  DockMark: { x: {}, also: words, under: { component: 'Dock', layout: 'tabs(one,two)', tabs: panels, children: ['x', 'c', 'd'] } },
  NavHost: { x: { route: bound('/route'), routes: ['/home', '/more'], children: ['c', 'd'] }, also: words, data: { route: '/more' }, values: { stack: [bound('/stack')], route: ['/more'] } },
  NavItem: { x: { label: 'Home', icon: 'home', route: '/home' }, under: { component: 'NavBar', route: bound('/nav/route'), children: ['x'] }, data: { nav: { route: '/other' } } },
  NavBar: { x: { children: ['n'], route: '/other' }, also: [item] },
  NavigationRail: { x: { children: ['n'], route: '/other' }, also: [item] },
  Drawer: { x: { children: ['n'], route: '/other', variant: 'modal', open: true }, also: [item] },
  Breadcrumb: { x: { children: ['n', 'm'] }, also: [item, { id: 'm', component: 'NavItem', label: 'More', route: '/more' }] },
  Steps: { x: { current: 1, children: ['n', 'm', 'o'] }, also: [item, { id: 'm', component: 'NavItem', label: 'Pay', route: '/pay' }, { id: 'o', component: 'NavItem', label: 'Done', route: '/done' }] },
  Dialog: { x: { open: bound('/open'), title: 'Sure?', children: ['c'] }, also: words.slice(0, 1), data: { open: true } },
  Sheet: { x: { open: bound('/open'), title: 'More', children: ['c'] }, also: words.slice(0, 1), data: { open: true } },
  Popover: { x: { open: true, children: ['c', 'd'] }, also: words },
  Tooltip: { x: { text: 'Help', child: 'b' }, also: [...words.slice(0, 1), { id: 'b', component: 'Button', child: 'c', action: act }] },
  Toast: { x: { open: true, message: 'Saved', actionLabel: 'Undo' } },
  Menu: { x: { open: true, children: ['t', 'm'] }, also: [text('t', 'Actions'), { id: 'm', component: 'MenuItem', label: 'Delete', action: act }] },
  MenuItem: { x: { label: 'Delete', action: act }, also: words.slice(0, 1), under: { component: 'Menu', open: true, children: ['c', 'x'] } },
  ContextMenu: { x: { children: ['c', 'm'] }, also: [text('c', 'Hold me'), { id: 'm', component: 'MenuItem', label: 'Delete', action: act }] },
  Keypad: { x: { value: bound('/number'), keys: ['1', '2', '3', 'C'], currency: 'EUR' }, data: { number: 4 }, values: { locale: ['en-GB'] } },
  ProductGrid: { x: { children: ['p', 'q'] }, also: [{ id: 'p', component: 'ProductTile', label: 'Cola', price: '2.00', action: act }, { id: 'q', component: 'ProductTile', label: 'Water', price: '1.00', action: act }] },
  ProductTile: { x: { label: 'Cola', price: '2.00', action: act } },
  CartLine: { x: { label: 'Cola', quantity: bound('/number'), price: '2.00', action: act }, data: { number: 2 } },
  DataGrid: { x: { ...grid, selectionMode: 'multiple', selection: bound('/chosen') }, also: columns, data: { rows, chosen: ['Bread'] }, values: { filter: ['price:ge:3'], selection: [['a']], rowKey: ['name'], selectAllLabel: ['Every row'] }, judgedWith: { emptyText: { rows: [] } } },
  DataColumn: { x: { field: 'price', title: 'Price', type: 'number' }, under: { ...grid, children: ['c', 'x'] }, also: columns.slice(0, 1), data: { rows }, figures: (value) => ({ rows: [{ name: 'Bread', price: value }] }) },
  DataPager: { x: { page: bound('/number'), total: 95 }, data: { number: 2 } },
  Descriptions: { x: { children: ['e', 'f'] }, also: [{ id: 'e', component: 'DescriptionItem', label: 'Name', child: 'c' }, { id: 'f', component: 'DescriptionItem', label: 'City', child: 'd' }, ...words] },
  DescriptionItem: { x: { label: 'Name', child: 'c' }, also: words, under: { component: 'Descriptions', columns: 2, children: ['x', 'f'] } },
  Statistic: { x: { title: 'Sales', value: 1234.5 } },
};
