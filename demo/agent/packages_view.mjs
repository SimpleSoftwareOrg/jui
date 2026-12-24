import { event, section, text } from './gallery.mjs';
import { bound, kit, screen, toggle } from './packages.mjs';

const chart = kit('chart');
const display = kit('display');
const nav = kit('nav');
const overlay = kit('overlay');
const days = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun'];
const button = (id, label, action, variant) => [
  { id, component: 'Button', child: `${id}_label`, action, ...(variant ? { variant } : {}) },
  text(`${id}_label`, label),
];

function chartSections() {
  const series = (id, values, label, extra = {}) => chart(id, 'Series', { values: bound(values), label, ...extra });
  return [
    () => section('kpis', 'Kpi', ['kpi_row', 'kpi_refresh'], [
      { id: 'kpi_row', component: 'Row', children: ['kpi_revenue', 'kpi_share', 'kpi_guests'] },
      chart('kpi_revenue', 'Kpi', { label: 'Revenue', value: bound('/kpi/revenue'), decimals: 2, delta: 125, trend: bound('/trend'), weight: 1 }),
      chart('kpi_share', 'Kpi', { label: 'Bar share', value: 4210, decimals: 2, format: 'percent', delta: -30, weight: 1 }),
      chart('kpi_guests', 'Kpi', { label: 'Guests', value: 128400, format: 'compact', trend: [8, 9, 7, 12, 15, 14], weight: 1 }),
      ...button('kpi_refresh', 'Next week', event('refresh')),
    ]),
    () => section('lines', 'LineChart and Series', ['line'], [
      chart('line', 'LineChart', { labels: bound('/days'), area: true, decimals: 2, height: 200, children: ['line_revenue', 'line_costs'] }),
      series('line_revenue', '/revenue', 'Revenue'), series('line_costs', '/costs', 'Costs'),
    ]),
    () => section('bars', 'BarChart', ['bars_stacked'], [
      chart('bars_stacked', 'BarChart', { labels: bound('/days'), stacked: true, decimals: 2, height: 200, children: ['bar_revenue', 'bar_costs'] }),
      series('bar_revenue', '/revenue', 'Revenue'), series('bar_costs', '/costs', 'Costs'),
    ]),
    () => section('pies', 'PieChart: takings by area (EUR)', ['pie_row'], [
      { id: 'pie_row', component: 'Row', children: ['pie', 'donut'] },
      chart('pie', 'PieChart', { '@accessibility': { label: 'Takings by area' }, values: bound('/shares'), labels: bound('/names'), decimals: 2, height: 160, weight: 1 }),
      chart('donut', 'PieChart', { '@accessibility': { label: 'Takings by area, with the total' }, values: bound('/shares'), labels: bound('/names'), donut: true, decimals: 2, height: 160, weight: 1 }),
    ]),
    () => section('scatters', 'ScatterChart: spend (EUR) against minutes stayed', ['scatter'], [
      chart('scatter', 'ScatterChart', { height: 200, children: ['scatter_guests'] }),
      chart('scatter_guests', 'Series', { values: bound('/stay'), x: bound('/spend'), label: 'Guests' }),
    ]),
    () => section('heats', 'HeatMap', ['heat'], [
      chart('heat', 'HeatMap', { '@accessibility': { label: 'Busy hours by day' }, values: bound('/cells'), columns: 24, rowLabels: bound('/days'), columnLabels: bound('/hours'), height: 200 }),
    ]),
  ];
}

function chartPage() {
  const revenue = [120000, 132000, 101000, 134000, 290000, 330000, 210000];
  let week = 0;
  return {
    sections: chartSections(),
    model: {
      days, revenue, costs: [80000, 82000, 79000, 90000, 150000, 160000, 98000],
      kpi: { revenue: 1234567 }, trend: [310, 290, 350, 420, 380, 460, 510, 480, 560, 610],
      shares: [4200, 2600, 1800, 900, 500], names: ['Bar', 'Kitchen', 'Tickets', 'Cloakroom', 'Other'],
      spend: [12, 25, 31, 44, 52, 61, 70, 18, 39, 88], stay: [40, 55, 62, 80, 95, 101, 130, 45, 70, 150],
      cells: Array.from({ length: 7 * 24 }, (unused, index) => Math.round((((index % 24) * 4 + Math.floor(index / 24) * 9) * 119) / 146)),
      hours: Array.from({ length: 24 }, (unused, hour) => String(hour)),
    },
    answer(action, { update }) {
      if (action.name !== 'refresh') return [];
      week += 1;
      const shifted = revenue.map((value, index) => revenue[(index + week) % revenue.length] + week * 5000);
      return [update('/revenue', shifted), update('/kpi/revenue', 1234567 + week * 81000)];
    },
  };
}

function displayPage() {
  const item = (id, label, extra = {}) => display(id, 'TreeItem', { label, key: id, ...extra });
  const step = (id, time, title, variant, child) => display(id, 'TimelineItem', { time, title, ...(variant ? { variant } : {}), ...(child ? { child } : {}) });
  const tree = () => section('trees', 'Tree and TreeItem', ['tree'], [
    display('tree', 'Tree', { selection: bound('/picked'), lines: true, action: event('pick', { key: bound('/picked') }), children: ['drinks', 'food'] }),
    item('drinks', 'Drinks', { icon: 'folder', expanded: bound('/open/drinks'), children: ['cola', 'water', 'spirits'] }),
    item('cola', 'Cola'), item('water', 'Water'),
    item('spirits', 'Spirits', { icon: 'folder', expanded: bound('/open/spirits'), children: ['gin', 'rum'] }),
    item('gin', 'Gin'), item('rum', 'Rum'),
    item('food', 'Food', { icon: 'folder', expanded: bound('/open/food'), children: ['fries'] }), item('fries', 'Fries'),
  ]);
  const timeline = () => section('timelines', 'Timeline and TimelineItem', ['timeline', 'timeline_alternate'], [
    display('timeline', 'Timeline', { pending: true, children: ['t_ordered', 't_cooked', 't_late', 't_failed'] }),
    step('t_ordered', '20:14', 'Ordered', 'success'), step('t_cooked', '20:31', 'Cooked', 'default', 't_cooked_note'),
    text('t_cooked_note', 'Two burgers, no onion', 'caption'),
    step('t_late', '20:52', 'Waiting', 'warning'), step('t_failed', '21:05', 'Card declined', 'error'),
    display('timeline_alternate', 'Timeline', { mode: 'alternate', reverse: true, children: ['a_open', 'a_doors', 'a_close'] }),
    step('a_open', '18:00', 'Bar opens'), step('a_doors', '22:00', 'Doors'), step('a_close', '04:00', 'Closing'),
  ]);
  const code = () => section('codes', 'QRCode', ['qr_row'], [
    { id: 'qr_row', component: 'Row', children: ['qr', 'qr_high'] },
    display('qr', 'QRCode', { value: 'https://example.org/t/7', level: 'M', size: 120, label: 'Pay table 7' }),
    display('qr_high', 'QRCode', { value: bound('/ticket'), level: 'H', size: 160, label: 'Entry ticket' }),
  ]);
  return { sections: [tree, timeline, code], model: { picked: 'cola', open: { drinks: true, spirits: false, food: false }, ticket: 'TICKET-2026-12-19-0042' } };
}

function navPage() {
  const routes = [['home', 'Home', 'home'], ['orders', 'Orders', 'shoppingCart'], ['staff', 'Staff', 'person']];
  const items = (prefix, extra = () => ({})) => routes.map(([route, label, icon]) => nav(`${prefix}_${route}`, 'NavItem', { label, icon, route, ...extra(route) }));
  const ids = (prefix) => routes.map(([route]) => `${prefix}_${route}`);
  const go = (route) => ({ action: event('go', { to: route }) });
  const host = () => section('hosts', 'NavHost and NavBar', ['host', 'bar'], [
    nav('host', 'NavHost', { route: bound('/nav/route'), stack: bound('/nav/stack'), routes: routes.map(([route]) => route), children: ids('page') }),
    ...routes.map(([route, label]) => text(`page_${route}`, `${label} page`)),
    nav('bar', 'NavBar', { route: bound('/nav/route'), children: ids('bar') }),
    ...items('bar', (route) => (route === 'orders' ? { badge: '3' } : {})),
  ]);
  const side = () => section('sides', 'NavigationRail and Drawer', ['side_row', 'drawer_open', 'drawer'], [
    { id: 'side_row', component: 'Row', children: ['rail', 'side'] },
    nav('rail', 'NavigationRail', { route: bound('/nav/route'), children: ids('rail') }), ...items('rail', go),
    nav('side', 'Drawer', { variant: 'permanent', route: bound('/nav/route'), weight: 1, children: ['side_title', ...ids('side')] }),
    text('side_title', 'Lantern'), ...items('side', go),
    ...button('drawer_open', 'Open the modal drawer', event('open', { open: '/nav/drawer' })),
    nav('drawer', 'Drawer', { variant: 'modal', open: bound('/nav/drawer'), route: bound('/nav/route'), children: ids('drawer') }), ...items('drawer'),
  ]);
  const crumb = (id, label, to) => [{ id, component: 'Button', variant: 'borderless', child: `${id}_t`, action: event('crumb', { to }) }, text(`${id}_t`, label)];
  const trail = () => section('trails', 'Breadcrumb and Steps', ['crumbs', 'crumbs_chevron', 'steps', 'steps_vertical'], [
    nav('crumbs', 'Breadcrumb', { children: ['crumb_home', 'crumb_menu', 'crumb_drinks'] }),
    ...crumb('crumb_home', 'Home', 'home'), ...crumb('crumb_menu', 'Menu', 'menu'), text('crumb_drinks', 'Drinks'),
    nav('crumbs_chevron', 'Breadcrumb', { separator: 'chevron', children: ['chevron_home', 'chevron_menu'] }),
    ...crumb('chevron_home', 'Home', 'home'), text('chevron_menu', 'Menu'),
    nav('steps', 'Steps', { current: 1, children: ['step_cart', 'step_pay', 'step_done'] }),
    text('step_cart', 'Cart'), text('step_pay', 'Pay'), text('step_done', 'Done'),
    nav('steps_vertical', 'Steps', { current: 1, direction: 'vertical', status: 'error', children: ['vstep_order', 'vstep_kitchen', 'vstep_served'] }),
    text('vstep_order', 'Order'), text('vstep_kitchen', 'Kitchen'), text('vstep_served', 'Served'),
  ]);
  const answer = (action, replies) => [...toggle(action, replies), ...(action.name === 'go' ? [replies.update('/nav/route', action.context.to)] : [])];
  return { sections: [host, side, trail], model: { nav: { route: 'home', stack: [], drawer: false } }, answer };
}

function overlayPage() {
  const item = (id, label, icon, extra = {}) => overlay(id, 'MenuItem', { label, icon, action: event(id), ...extra });
  const anchored = () => section('anchored', 'Tooltip, Popover and Menu', ['tip', 'pop', 'menu'], [
    overlay('tip', 'Tooltip', { text: 'Prints the kitchen ticket', placement: 'end', child: 'tip_anchor' }),
    ...button('tip_anchor', 'Print (hover or long press for the tooltip)', event('print')),
    overlay('pop', 'Popover', { open: bound('/overlay/pop'), children: ['pop_anchor', 'pop_card'] }),
    ...button('pop_anchor', 'Details', event('pop_anchor')),
    { id: 'pop_card', component: 'Card', child: 'pop_body' }, text('pop_body', 'Table 7, two guests, since 21:40'),
    overlay('menu', 'Menu', { open: bound('/overlay/menu'), children: ['menu_anchor', 'menu_edit', 'menu_split', 'menu_divider', 'menu_void'] }),
    ...button('menu_anchor', 'More actions', event('menu_anchor')),
    item('menu_edit', 'Edit order', 'edit', { shortcut: 'E' }), item('menu_split', 'Split bill', 'payment'),
    { id: 'menu_divider', component: 'Divider' }, item('menu_void', 'Void', 'delete', { destructive: true }),
  ]);
  const context = () => section('contexts', 'ContextMenu', ['context'], [
    overlay('context', 'ContextMenu', { children: ['context_target', 'context_move', 'context_print', 'context_close'] }),
    ...button('context_target', 'Table 7 (long press or right click)', event('table')),
    item('context_move', 'Move table', 'arrowForward'), item('context_print', 'Print bill', 'print'),
    item('context_close', 'Close table', 'close', { destructive: true }),
  ]);
  const modal = () => section('modal_layer', 'Dialog, Sheet and Toast', ['overlay_buttons', 'dialog', 'sheet', 'toast'], [
    { id: 'overlay_buttons', component: 'Row', children: ['dialog_open', 'sheet_open', 'toast_open'] },
    ...button('dialog_open', 'Dialog', event('open', { open: '/overlay/dialog' })),
    ...button('sheet_open', 'Sheet', event('open', { open: '/overlay/sheet' })),
    ...button('toast_open', 'Toast', event('open', { open: '/overlay/toast' })),
    overlay('dialog', 'Dialog', { title: 'Close the tab?', open: bound('/overlay/dialog'), children: ['dialog_text', 'dialog_keep', 'dialog_close'] }),
    text('dialog_text', 'Table 7 still owes 12,40 and the kitchen has two open tickets.'),
    ...button('dialog_keep', 'Keep open', event('dialog', { close: '/overlay/dialog' }), 'primary'),
    ...button('dialog_close', 'Close anyway', event('dialog', { close: '/overlay/dialog', closed: true })),
    overlay('sheet', 'Sheet', { title: 'Split the bill', open: bound('/overlay/sheet'), children: ['sheet_text', 'sheet_go'] }),
    text('sheet_text', 'Pick the items for the second bill.'),
    ...button('sheet_go', 'Split', event('split', { close: '/overlay/sheet' }), 'primary'),
    overlay('toast', 'Toast', {
      message: 'Card declined', variant: 'error', open: bound('/overlay/toast'), duration: 0, actionLabel: 'Retry',
      action: event('retry', { close: '/overlay/toast' }),
    }),
  ]);
  return {
    sections: [anchored, context, modal],
    model: { overlay: { pop: false, menu: false, dialog: false, sheet: false, toast: true } },
    answer: toggle,
  };
}

export const viewScreens = {
  ...screen('chart', chartPage), ...screen('display', displayPage), ...screen('nav', navPage), ...screen('overlay', overlayPage),
};
