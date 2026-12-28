// The pages motion.mjs plays (#1501): each component alone in a small window, its state bound to the data, so that a row of
// catalogs/motion.tsv can change exactly one thing. `data` is the model as the page opens.
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const surfaceId = 'main';
const small = [420, 360];
const bound = (path) => ({ '@path': path });
const from = (catalog) => (id, component, props = {}) => ({ id, '@catalogId': `io.github.simplesoftwareorg.jui.${catalog}.v1`, component, ...props });
const [chart, code, display, dock, edit, form, log, mark, nav, overlay, pos, table, track, work] = ['chart', 'code', 'display', 'dock', 'edit', 'form', 'log', 'mark', 'nav', 'overlay', 'pos', 'table', 'track', 'work'].map(from);
const own = (id, component, props = {}) => ({ id, component, ...props });
const text = (id, words) => own(id, 'Text', { text: words });
const event = (name) => ({ event: { name } });
const button = (id, props = {}) => [own(id, 'Button', { child: `${id}_label`, action: event(id), ...props }), text(`${id}_label`, 'Pay now')];
const rows = (count) => Array.from({ length: count }, (none, index) => ({ id: `${index}`, name: `Row ${index}`, price: 100 - index }));
const icon = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAI0lEQVR42mPQWHBJY8GlZxU2zypskNkMOCUwhSBs3BJ0sAMADSBmgcTarnMAAAAASUVORK5CYII=';

// top: the ids that stand on the page, one under the other; everything else hangs below them.
const page = (top, components, data = {}, viewport = small) => ({ top, components: components.flat(), data, viewport });
const options = [['Small', 'small'], ['Medium', 'medium'], ['Large', 'large']].map(([label, value]) => ({ label, value }));
const choice = (display_) => page(['size'], [own('size', 'ChoicePicker', { label: 'Size', variant: 'mutuallyExclusive', displayStyle: display_, value: bound('/size'), options })], { size: ['small'] });
const drinks = ['Tea', 'Coffee', 'Water'].map((label) => form(label.toLowerCase(), 'SelectOption', { label, value: label.toLowerCase() }));
const names = drinks.map(({ id }) => id);
const items = [overlay('edit', 'MenuItem', { label: 'Edit', action: event('edit') }), overlay('split', 'MenuItem', { label: 'Split', action: event('split') })];
const routes = ['home', 'orders', 'staff'];
const places = routes.map((route) => nav(route, 'NavItem', { label: route, icon: 'home', route }));
const columns = [table('name', 'DataColumn', { field: 'name', title: 'Name' }), table('price', 'DataColumn', { field: 'price', title: 'Price', type: 'number' })];

export const pages = {
  text: page(['words'], [text('words', bound('/words'))], { words: 'Table 7' }),
  boxes: page(['row', 'line', 'card'], [own('row', 'Row', { children: ['sign', 'one'] }), own('sign', 'Icon', { name: bound('/sign') }), text('one', 'One'), own('line', 'Divider'), own('card', 'Card', { child: 'in_card' }), text('in_card', bound('/words'))], { sign: 'home', words: 'Inside' }),
  column: page(['all'], [own('all', 'Column', { children: { componentId: 'entry', path: '/entries' } }), text('entry', bound('name'))], { entries: rows(3) }),
  list: page(['all'], [own('all', 'List', { children: { componentId: 'entry', path: '/entries' }, weight: 1 }), own('entry', 'Card', { child: 'entry_name' }), text('entry_name', bound('name'))], { entries: rows(40) }),
  ticks: page(['all'], [own('all', 'List', { children: { componentId: 'entry', path: '/entries' }, weight: 1 }), own('entry', 'CheckBox', { label: 'Paid', value: bound('on') })],
    { entries: [{ id: 'a', on: true }, { id: 'b', on: false }, { id: 'c', on: true }] }),
  // a List whose rows can be chosen, more than one at a time
  picking: page(['all'], [own('all', 'List', { children: { componentId: 'one', path: '/entries' }, juiSelection: bound('/picked'), juiSelectionMode: 'multiple' }), text('one', bound('name'))], { entries: rows(3), picked: [] }),
  button: page(['pay', 'other'], [button('pay'), button('other')], {}),
  primary: page(['pay', 'other'], [button('pay', { variant: 'primary' }), button('other')], {}),
  borderless: page(['pay', 'other'], [button('pay', { variant: 'borderless' }), button('other')], {}),
  busy: page(['pay', 'other'], [button('pay', { juiBusy: bound('/busy') }), button('other')], { busy: false }),
  field: page(['guest', 'other'], [own('guest', 'TextField', { label: 'Guest', value: bound('/guest'), checks: [{ condition: bound('/good'), message: 'Fill it in' }] }), button('other')], { guest: 'Ann', good: true }),
  check: page(['on', 'other'], [own('on', 'CheckBox', { label: 'Terrace', value: bound('/on') }), button('other')], { on: false }),
  choice: choice('checkbox'),
  chips: choice('chips'),
  slider: page(['volume', 'other'], [own('volume', 'Slider', { label: 'Volume', min: 0, max: 100, value: bound('/volume') }), button('other')], { volume: 20 }),
  date: page(['day', 'other'], [own('day', 'DateTimeInput', { label: 'Day', enableDate: true, value: bound('/day') }), button('other')], { day: '2026-12-24' }),
  tabs: page(['bar'], [own('bar', 'Tabs', { tabs: ['Menu', 'Orders', 'Staff'].map((title, index) => ({ title, child: `panel_${index}` })) }), ...[0, 1, 2].map((index) => text(`panel_${index}`, `Panel ${index}`))]),
  modal: page(['box'], [own('box', 'Modal', { trigger: 'open', content: 'inside' }), button('open'), text('inside', 'Close the tab?')]),
  media: page(['picture', 'video', 'sound'], [own('picture', 'Image', { url: icon, description: 'Logo', variant: 'icon' }), own('video', 'Video', { url: 'https://example.com/a.mp4' }), own('sound', 'AudioPlayer', { url: 'https://example.com/a.ogg', description: 'Jingle' })]),
  line: page(['line'], [chart('line', 'LineChart', { labels: ['Mo', 'Tu', 'We'], height: 200, children: ['takings'] }), chart('takings', 'Series', { label: 'Takings', values: bound('/takings') })], { takings: [10, 30, 20] }),
  bars: page(['bars'], [chart('bars', 'BarChart', { labels: ['Mo', 'Tu', 'We'], height: 200, children: ['takings'] }), chart('takings', 'Series', { label: 'Takings', values: bound('/takings') })], { takings: [10, 30, 20] }),
  pie: page(['pie'], [chart('pie', 'PieChart', { labels: ['Bar', 'Hall'], values: bound('/shares'), height: 200 })], { shares: [30, 70] }),
  scatter: page(['dots'], [chart('dots', 'ScatterChart', { height: 200, children: ['guests'] }), chart('guests', 'Series', { label: 'Guests', x: [1, 2, 3], values: bound('/guests') })], { guests: [10, 30, 20] }),
  heat: page(['heat'], [chart('heat', 'HeatMap', { columns: 2, rowLabels: ['Mo', 'Tu'], columnLabels: ['a', 'b'], values: bound('/cells'), height: 200 })], { cells: [1, 2, 3, 4] }),
  kpi: page(['kpi'], [chart('kpi', 'Kpi', { label: 'Revenue', value: bound('/revenue') })], { revenue: 1200 }),
  tree: page(['tree'], [display('tree', 'Tree', { selection: bound('/picked'), children: ['drinks', 'food'] }), display('drinks', 'TreeItem', { label: 'Drinks', key: 'drinks', expanded: bound('/open'), children: ['cola'] }), display('cola', 'TreeItem', { label: 'Cola', key: 'cola' }), display('food', 'TreeItem', { label: 'Food', key: 'food' })], { picked: '', open: false }),
  shown: page(['timeline', 'code', 'photo'], [display('timeline', 'Timeline', { children: ['ordered'] }), display('ordered', 'TimelineItem', { title: bound('/title'), time: '20:14' }), display('code', 'QRCode', { value: bound('/code'), size: 80, label: 'Pay' }), display('photo', 'Picture', { url: icon, description: 'Logo' })], { title: 'Ordered', code: 'https://example.org/7' }, [420, 700]),
  history: page(['note', 'undo'], [own('note', 'TextField', { label: 'Note', value: bound('/note') }), edit('undo', 'HistoryButton', { direction: 'undo', child: 'undo_label' }), text('undo_label', 'Undo')], { note: '' }),
  select: page(['drink', 'other'], [form('drink', 'Select', { label: 'Drink', open: bound('/open'), value: bound('/drink'), placeholder: 'Choose', children: names }), drinks, button('other')], { drink: ['tea'], open: false }),
  suggest: page(['guest', 'other'], [form('guest', 'AutoComplete', { label: 'Guest', value: bound('/guest'), children: names }), drinks, button('other')], { guest: '' }),
  range: page(['stay', 'other'], [form('stay', 'DateRangePicker', { label: 'Stay', open: bound('/open'), start: bound('/start'), end: bound('/end') }), button('other')], { start: '2026-12-24', end: '2026-12-26', open: false }, [420, 640]),
  when: page(['when', 'other'], [form('when', 'WhenInput', { label: 'Publish', value: bound('/when'), open: bound('/open'), today: '2027-01-08' }), button('other')], { when: '2027-01-09T20:00', open: false }, [520, 480]),
  calendar: page(['day'], [form('day', 'Calendar', { value: bound('/day'), month: bound('/month') })], { day: '2026-12-24', month: '2026-12' }, [420, 480]),
  calendar_entries: page(['day'], [form('day', 'Calendar', { value: '2026-12-24', children: ['doors'] }), form('doors', 'CalendarEntry', { day: '2026-12-24', text: 'Doors', time: '20:00', action: event('doors') })], {}, [420, 760]),
  form: page(['booking', 'other'], [form('booking', 'Form', { children: ['deposit_item'] }), form('deposit_item', 'FormItem', { label: 'Deposit', child: 'deposit', error: bound('/error') }), form('deposit', 'MoneyInput', { value: bound('/deposit'), currency: 'EUR' }), button('other')], { deposit: 100, error: '' }),
  // two one-line fields and the main button of a Form, and a field for a long text
  enter: page(['order', 'notes'], [form('order', 'Form', { layout: 'vertical', children: ['guest', 'table', 'send'] }), own('guest', 'TextField', { label: 'Guest', value: bound('/guest') }), own('table', 'TextField', { label: 'Table', value: bound('/table') }),
    button('send', { variant: 'primary' }), own('notes', 'TextField', { label: 'Notes', variant: 'longText', value: bound('/notes') })], { guest: 'Ann', table: '7', notes: '' }, [420, 560]),
  dock: page(['screen'], [dock('screen', 'Dock', { layout: bound('/layout'), weight: 1, tabs: [{ value: 'one', title: 'One' }, { value: 'two', title: 'Two' }], children: ['mark', 'one', 'two'] }), dock('mark', 'DockMark'), own('one', 'List', { children: ['one_text'] }), text('one_text', 'First'), own('two', 'List', { children: ['two_text'] }), text('two_text', 'Second')], { layout: 'row(500:tabs(one),500:tabs(two))' }),
  // the same with what a drag writes and sends (#1391, #1392), wide enough for a bar
  docking: page(['screen'], [dock('screen', 'Dock', { layout: bound('/layout'), change: bound('/change'), action: event('arrange'), weight: 1, tabs: [{ value: 'one', title: 'One' }, { value: 'two', title: 'Two' }], children: ['mark', 'one', 'two'] }), dock('mark', 'DockMark'), own('one', 'List', { children: ['one_text'] }), text('one_text', 'First'), own('two', 'List', { children: ['two_text'] }), text('two_text', 'Second')], { change: '', layout: 'row(500:tabs(one),500:tabs(two))' }, [700, 360]),
  nav_host: page(['host'], [nav('host', 'NavHost', { route: bound('/route'), routes: ['home', 'orders'], children: ['page_home', 'page_orders'] }), text('page_home', 'Home'), text('page_orders', 'Orders')], { route: 'home' }),
  nav_panes: page(['panes'], [nav('panes', 'ListDetail', { chosen: bound('/picked'), children: ['words', 'one', 'none'] }), text('words', 'Parcels'), text('one', 'Parcel 2'), text('none', 'Nothing open')], { picked: '' }),
  nav_bar: page(['bar'], [nav('bar', 'NavBar', { route: bound('/route'), children: routes }), places], { route: 'home' }),
  nav_rail: page(['rail'], [nav('rail', 'NavigationRail', { route: bound('/route'), children: routes }), places], { route: 'home' }),
  nav_drawer: page(['under', 'side'], [button('under'), nav('side', 'Drawer', { variant: 'modal', open: bound('/open'), route: bound('/route'), children: routes }), places], { route: 'home', open: false }),
  trail: page(['trail', 'steps'], [nav('trail', 'Breadcrumb', { children: ['first', 'second'] }), text('first', 'Home'), text('second', bound('/title')), nav('steps', 'Steps', { current: bound('/current'), children: ['cart', 'pay'] }), text('cart', 'Cart'), text('pay', 'Pay')], { title: 'Menu', current: 0 }),
  dialog: page(['under', 'ask'], [button('under'), overlay('ask', 'Dialog', { title: 'Close the tab?', open: bound('/open'), children: ['ask_text', 'ok'] }), text('ask_text', 'Two tickets are open.'), button('ok')], { open: false }),
  sheet: page(['under', 'split'], [button('under'), overlay('split', 'Sheet', { title: 'Split the bill', open: bound('/open'), children: ['split_text', 'go'] }), text('split_text', 'Pick the items.'), button('go')], { open: false }),
  popover: page(['pop'], [overlay('pop', 'Popover', { open: bound('/open'), children: ['anchor', 'told'] }), button('anchor'), text('told', 'Paid by card')], { open: false }),
  tooltip: page(['tip', 'other'], [overlay('tip', 'Tooltip', { text: 'Prints the ticket', placement: 'below', child: 'anchor' }), button('anchor'), button('other')]),
  toast: page(['under', 'said'], [button('under'), overlay('said', 'Toast', { message: 'Card declined', open: bound('/open'), duration: 0 })], { open: false }),
  menu: page(['menu'], [overlay('menu', 'Menu', { open: bound('/open'), children: ['anchor', 'edit', 'split'] }), button('anchor'), items], { open: false }),
  menu_open: page(['menu'], [overlay('menu', 'Menu', { open: bound('/open'), children: ['anchor', 'edit', 'split'] }), button('anchor'), items], { open: true }),
  context: page(['area'], [overlay('area', 'ContextMenu', { children: ['target', 'edit', 'split'] }), button('target'), items]),
  keypad: page(['pad'], [pos('pad', 'Keypad', { label: 'Amount', value: bound('/sum'), max: 99999 })], { sum: 0 }, [420, 480]),
  tiles: page(['grid'], [pos('grid', 'ProductGrid', { columns: 2, children: ['beer', 'cola'] }), pos('beer', 'ProductTile', { label: 'Beer', price: '4,50', badge: bound('/count'), action: event('beer') }), pos('cola', 'ProductTile', { label: 'Cola', price: '3,00', action: event('cola') })], { count: '' }),
  cart: page(['beer'], [pos('beer', 'CartLine', { label: 'Beer', quantity: bound('/count'), price: '9,00', action: event('count') })], { count: 2 }),
  grid: page(['grid'], [table('grid', 'DataGrid', { rows: bound('/rows'), rowKey: 'id', sort: bound('/sort'), selection: bound('/picked'), selectionMode: 'multiple', children: ['name', 'price'] }), columns], { rows: rows(4), picked: [], sort: '' }),
  grid_empty: page(['grid'], [table('grid', 'DataGrid', { rows: bound('/rows'), rowKey: 'id', children: ['name', 'price'] }), columns]),
  grid_narrow: page(['grid'], [table('grid', 'DataGrid', { rows: bound('/rows'), rowKey: 'id', children: ['name', 'price'] }), columns[0], { ...columns[1], width: 60 }], { rows: [{ id: '1', name: 'Tea', price: 4000000000 }] }),
  pager: page(['pager'], [table('pager', 'DataPager', { page: bound('/page'), pageSize: bound('/size'), total: 60 })], { page: 1, size: 10 }),
  facts: page(['order', 'guests'], [table('order', 'Descriptions', { title: 'Order 7', children: ['who'] }), table('who', 'DescriptionItem', { label: 'Guest', child: 'who_name' }), text('who_name', bound('/who')), table('guests', 'Statistic', { title: 'Guests', value: bound('/guests') })], { who: 'Ann', guests: 12 }),
  log: page(['out'], [log('out', 'LogView', { label: 'Output', weight: 1 })]),

  // The parts of work, code, track and mark: a blank line between two of them stays, so that two branches that fill two parts merge (#1700).
  state_row: page(['part'], [work('part', 'StateRow', { sign: 'question', tone: 'warning', title: 'Which export format?', note: 'Factory, spec', label: 'Needs you', time: '12 min', count: 3, action: event('open') })], {}),

  badge: page(['part'], [work('part', 'Badge', { text: 'Needs you', tone: bound('/tone') })], { tone: 'warning' }),

  pace_bar: page(['part'], [work('part', 'PaceBar', { label: 'Tokens this week', value: bound('/used'), due: 680, text: '71 %, should be 68' })], { used: 710 }),

  sparkline: page(['part'], [work('part', 'Sparkline', { label: 'Tokens in 7 days', values: bound('/values') })], { values: [3, 5, 4, 8, 7, 9, 12] }),

  tree_list: page(['part'], [work('part', 'TreeList', { label: 'Projects', rows: bound('/rows'), selection: bound('/chosen') })], { rows: [{ key: 'jui', label: 'JUI', level: 0, open: 2, sign: 'folder' }, { key: 'r1', label: 'Release 1', level: 1, open: 0, tone: 'accent', count: 3 }], chosen: 'r1' }),

  palette: page(['under', 'part'], [button('under'), work('part', 'Palette', { label: 'Find anything', open: bound('/open'), query: bound('/query'), rows: bound('/rows'), placeholder: 'Search pages', emptyText: 'Nothing matches', action: event('take'), queryAction: event('search'), chosen: bound('/chosen') })], { open: false, query: '', chosen: '', rows: [{ key: 'costs', label: 'Costs', note: 'Monthly spend', group: 'Pages', keys: 'Ctrl+K', sign: 'item' }, { key: 'alerts', label: 'Alerts', note: 'Open items', group: 'Actions', keys: 'Ctrl+A', sign: 'info' }] }, [800, 600]),

  move_list: page(['part'], [work('part', 'MoveList', { label: 'Order of the work', lists: [{ value: 'now', title: 'Now' }, { value: 'next', title: 'Next' }], rows: bound('/rows'), change: bound('/change'), action: event('moved') })], { rows: [{ key: '1700', list: 'now', label: 'Four packages' }, { key: '1712', list: 'next', label: 'Rows and badges' }], change: '' }),

  split_bar: page(['part'], [work('part', 'SplitBar', { label: 'Venue', children: ['one', 'two', 'three'] }), work('one', 'SplitPart', { text: 'Venue', length: bound('/one') }), work('two', 'SplitPart', { text: 'Food', length: bound('/two') }), work('three', 'SplitPart', { text: 'Left', length: bound('/three') })], { one: 500, two: 300, three: 200 }),

  split_part: page(['part'], [work('part', 'SplitBar', { label: 'Venue', children: ['piece'] }), work('piece', 'SplitPart', { text: 'Food', length: bound('/length') })], { length: 500 }),

  diff_view: page(['part'], [code('part', 'DiffView', { label: 'Changes of 1700', rows: bound('/rows'), selection: bound('/line') })], { line: 1, rows: [{ k: 3, t: 'packages/work/work.h' }, { k: 2, a: 7, t: 'int old;' }, { k: 1, b: 7, t: 'int new;' }] }),

  spans: page(['part'], [track('part', 'Spans', { label: 'Run 41', rows: bound('/rows'), bars: bound('/bars'), from: 0, to: 900, selection: bound('/bar') })], { rows: [{ label: 'Build' }, { label: 'Test', level: 1 }], bars: [{ row: 0, start: 0, length: 600, key: 'build', tone: 'accent' }, { row: 1, start: 600, length: 300, key: 'test', tone: 'error' }], bar: '' }),

  step_map: page(['part'], [track('part', 'StepMap', { label: 'Requests by step', steps: [{ title: 'Spec', count: 1 }, { title: 'Build', count: 2, wait: '20 min' }], rows: bound('/rows'), marks: bound('/marks'), selection: bound('/row') })], { rows: [{ key: 'a', title: 'Export', tone: 'accent' }, { key: 'c', title: 'Costs' }], marks: [{ row: 0, step: 1, sign: 'machine' }, { row: 1, step: 0, sign: 'question', tone: 'warning' }], row: '' }),

  mark_layer: page(['part'], [mark('part', 'MarkLayer', { label: 'The costs page', child: 'inside', on: bound('/on'), marks: bound('/marks'), place: bound('/place'), action: event('mark') }), text('inside', 'Costs')], { on: true, marks: [{ x: 200, y: 500, number: 1, tone: 'error' }], place: '' }),

  compare: page(['part'], [mark('part', 'Compare', { label: 'The costs page before and now', children: ['old', 'new'], labels: ['Before', 'Now'], shown: bound('/shown') }), text('old', 'Before'), text('new', 'Now')], { shown: 1 }),
};

export function linesOf(name) {
  const found = pages[name];
  if (!found) throw new Error(`motion_pages.mjs has no page ${name}`);
  const root = own('root', 'Column', { children: found.top });
  return [{ viewport: found.viewport }, { version: '1.0', createSurface: { surfaceId, catalogId: basic } },
    { version: '1.0', updateDataModel: { surfaceId, value: found.data } }, { version: '1.0', updateComponents: { surfaceId, components: [root, ...found.components] } }];
}

export const dataLine = (path, value) => ({ version: '1.0', updateDataModel: { surfaceId, path, value } });
