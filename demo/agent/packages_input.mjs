import { event, section, text } from './gallery.mjs';
import { bound, kit, screen } from './packages.mjs';

const edit = kit('edit');
const form = kit('form');
const pos = kit('pos');
const table = kit('table');
const guests = ['Anna Petrova', 'Boris Ivanov', 'Bella Stone', 'Chris Novak', 'Dana Lee', 'Daniel Moore'];
const guestField = (children) => form('guest', 'AutoComplete', {
  label: 'Guest (type a letter)', placeholder: 'Name', value: bound('/guest'), action: event('suggest', { text: bound('/guest') }), children,
});

function editPage() {
  const history = (id, direction, label) => [edit(id, 'HistoryButton', { direction, child: `${id}_label` }), text(`${id}_label`, label)];
  return {
    sections: [() => section('history', 'HistoryButton', ['history_name', 'history_tools'], [
      { id: 'history_name', component: 'TextField', label: 'Type, then undo and redo', value: bound('/name') },
      { id: 'history_tools', component: 'Row', children: ['history_undo', 'history_redo', 'history_save'] },
      ...history('history_undo', 'undo', 'Undo'), ...history('history_redo', 'redo', 'Redo'),
      { id: 'history_save', component: 'Button', variant: 'primary', child: 'history_save_label', action: event('save', { name: bound('/name') }) },
      text('history_save_label', 'Save'),
    ])],
    model: { name: 'Table 7' },
  };
}

const noteFits = { condition: { '@call': 'length', args: { value: bound('/note'), max: 40 } }, message: 'Too long' };

function formSections() {
  const option = (id, label) => form(id, 'SelectOption', { label, value: id.replace(/^\w+?_/, '') });
  const item = (id, label, child, extra = {}) => form(id, 'FormItem', { label, child, ...extra });
  return [
    () => section('selects', 'Select and SelectOption', ['select_one', 'select_many', 'select_search'], [
      form('select_one', 'Select', { label: 'Drink', placeholder: 'Choose a drink', value: bound('/drink'), children: ['one_tea', 'one_coffee', 'one_water'] }),
      option('one_tea', 'Tea'), option('one_coffee', 'Flat white'), option('one_water', 'Water'),
      form('select_many', 'Select', { label: 'Extras', mode: 'multiple', value: bound('/extras'), children: ['many_oat', 'many_shot', 'many_ice'] }),
      option('many_oat', 'Oat milk'), option('many_shot', 'Extra shot'), option('many_ice', 'Ice'),
      form('select_search', 'Select', { label: 'Country, searchable', searchable: true, value: bound('/country'), children: ['in_bg', 'in_de', 'in_gr', 'in_ro'] }),
      option('in_bg', 'Bulgaria'), option('in_de', 'Germany'), option('in_gr', 'Greece'), option('in_ro', 'Romania'),
    ]),
    () => section('completes', 'AutoComplete', ['guest'], [
      guestField([]),
    ]),
    () => section('calendars', 'DateRangePicker and Calendar', ['stay', 'day', 'week'], [
      form('stay', 'DateRangePicker', { label: 'Stay', start: bound('/stay/start'), end: bound('/stay/end'), min: '2026-12-01', max: '2027-03-31' }),
      form('day', 'Calendar', { value: bound('/day'), marked: bound('/marked'), action: event('day', { day: bound('/day') }) }),
      form('week', 'Calendar', { view: 'week', mode: 'range', value: bound('/week/start'), rangeEnd: bound('/week/end'), marked: bound('/marked') }),
    ]),
    () => section('forms', 'Form, FormItem and MoneyInput', ['booking', 'booking_status', 'booking_inline'], [
      form('booking', 'Form', { summary: true, labelWidth: 120, children: ['deposit_item', 'note_item', 'booking_item'] }),
      item('deposit_item', 'Deposit', 'deposit', { required: true, help: 'In euro, up to 1 000,00 €', error: bound('/errors/deposit') }),
      form('deposit', 'MoneyInput', { value: bound('/deposit'), currency: 'EUR', locale: 'bg-BG', max: 100000 }),
      item('note_item', 'Note', 'note', { help: 'Up to 40 characters' }),
      { id: 'note', component: 'TextField', label: '', value: bound('/note'), '@checks': [noteFits] },
      { id: 'booking_send', component: 'Button', variant: 'primary', child: 'booking_send_label', action: event('book', { deposit: bound('/deposit') }), '@checks': [noteFits] },
      text('booking_send_label', 'Book'),
      item('booking_item', '', 'booking_send'),
      { ...text('booking_status', bound('/bookingStatus'), 'caption'), '@accessibility': { live: 'polite' } },
      form('booking_inline', 'Form', { layout: 'inline', children: ['tip_item'] }),
      item('tip_item', 'Tip', 'tip'),
      form('tip', 'MoneyInput', { value: bound('/tip'), currency: 'EUR', placeholder: '0,00' }),
    ]),
  ];
}

function formPage() {
  return {
    sections: formSections(),
    model: {
      drink: ['coffee'], extras: ['oat', 'ice'], country: [], guest: '',
      stay: { start: '2026-12-24', end: '2026-12-27' }, day: '2026-12-19', week: { start: '2026-12-21', end: '2026-12-23' },
      errors: { deposit: '' }, bookingStatus: '', marked: ['2026-12-24', '2026-12-31'], deposit: 5000, note: 'Window table, please, near the stage if possible', tip: 0,
    },
    answer(action, { update, replace }) {
      if (action.name === 'book') {
        const deposit = Number(action.context?.deposit ?? 0);
        if (deposit <= 0) return [update('/errors/deposit', 'Enter a deposit'), update('/bookingStatus', 'Not booked: enter a deposit')];
        return [update('/errors/deposit', ''), update('/bookingStatus', `Booked with a deposit of ${(deposit / 100).toFixed(2)} EUR`)];
      }
      if (action.name !== 'suggest') return [];
      const typed = String(action.context?.text ?? '').toLowerCase();
      const found = typed ? guests.filter((name) => name.toLowerCase().split(' ').some((word) => word.startsWith(typed))) : [];
      const ids = found.map((name, index) => `guest_${index}`);
      const options = found.map((name, index) => form(ids[index], 'SelectOption', { label: name, value: name }));
      return [replace([guestField(ids), ...options])];
    },
  };
}

function posPage() {
  const products = [
    ['beer', 'Beer', '4,50'], ['cola', 'Cola', '3,00'], ['fries', 'Fries', '5,00'],
    ['burger', 'Burger', '12,00'], ['water', 'Water', '2,00'], ['coffee', 'Coffee', '2,50'],
  ];
  const cart = { beer: 2, fries: 1 };
  const tile = ([key, label, price]) => pos(`tile_${key}`, 'ProductTile', {
    label, price, icon: 'add', ...(key in cart ? { badge: { '@call': 'formatString', args: { value: `\${/cart/${key}}` } } } : {}),
    ...(key === 'burger' ? { disabled: true } : {}), action: event('add', { item: key }),
  });
  const line = (key, label, price, note) => pos(`line_${key}`, 'CartLine', {
    label, quantity: bound(`/cart/${key}`), price, ...(note ? { note } : {}), min: 0, action: event('quantity', { item: key, quantity: bound(`/cart/${key}`) }),
  });
  return {
    sections: [
      () => section('grids', 'ProductGrid and ProductTile', ['grid'], [
        pos('grid', 'ProductGrid', { columns: 3, children: products.map(([key]) => `tile_${key}`) }), ...products.map(tile),
      ]),
      () => section('lines', 'CartLine', ['line_beer', 'line_fries'], [line('beer', 'Beer', '9,00', 'Draft, 0.5 l'), line('fries', 'Fries', '5,00')]),
      () => section('pads', 'Keypad', ['pad'], [
        pos('pad', 'Keypad', {
          value: bound('/tendered'), keys: ['7', '8', '9', '4', '5', '6', '1', '2', '3', '00', '0', ''], max: 99999,
          label: 'Amount tendered', action: event('tender', { amount: bound('/tendered') }),
        }),
      ]),
    ],
    model: { cart: { ...cart }, tendered: 2000 },
    answer(action, { update }) {
      const key = action.context?.item;
      if (action.name !== 'add' || !(key in cart)) return [];
      cart[key] += 1;
      return [update(`/cart/${key}`, cart[key])];
    },
  };
}

function tablePage() {
  const names = ['Espresso', 'Americano', 'Cortado', 'Latte', 'Mocha', 'Flat white', 'Tea', 'Lemonade', 'Cola', 'Water'];
  const rows = names.map((name, index) => ({
    id: `r${index}`, name, price: 250 + index * 30, sold: `2026-12-${String(10 + index).padStart(2, '0')}`,
    count: 40 - index * 3, hot: index < 6, kind: index < 6 ? 'coffee' : 'cold',
  }));
  const column = (id, field, title, extra = {}) => table(id, 'DataColumn', { field, title, ...extra });
  const entry = (id, label, child, extra = {}) => table(id, 'DescriptionItem', { label, child, ...extra });
  return {
    sections: [
      () => section('grids', 'DataGrid and DataColumn', ['grid'], [
        table('grid', 'DataGrid', {
          rows: bound('/rows'), sort: bound('/grid/sort'), selection: bound('/grid/selection'), selectionMode: 'multiple', selectAllLabel: 'Select all rows',
          children: ['col_name', 'col_price', 'col_sold', 'col_count', 'col_hot', 'col_kind'], '@accessibility': { label: 'Products' },
        }),
        column('col_name', 'name', 'Product', { pinned: 'start' }), column('col_price', 'price', 'Price', { type: 'money', width: 96, editable: true }),
        column('col_sold', 'sold', 'Sold', { type: 'date', width: 120 }), column('col_count', 'count', 'Count', { type: 'number' }),
        column('col_hot', 'hot', 'Hot', { type: 'boolean' }), column('col_kind', 'kind', 'Kind', { type: 'enum' }),
      ]),
      () => section('pagers', 'DataPager', ['pager'], [
        table('pager', 'DataPager', { page: bound('/pager/page'), pageSize: bound('/pager/size'), total: 60, action: event('page', { page: bound('/pager/page') }) }),
      ]),
      () => section('details', 'Descriptions, DescriptionItem and Statistic', ['order', 'stats'], [
        table('order', 'Descriptions', { title: 'Order 1042', bordered: true, columns: 2, children: ['who', 'when', 'total', 'note'] }),
        entry('who', 'Guest', 'who_value'), text('who_value', 'Table 7'),
        entry('when', 'Opened', 'when_value'), text('when_value', '21:40'),
        entry('total', 'Total', 'total_value'), table('total_value', 'Statistic', { value: 123456, precision: 2, prefix: 'EUR ', trend: 'up' }),
        entry('note', 'Note', 'note_value', { span: 2 }), text('note_value', 'No onions'),
        { id: 'stats', component: 'Row', children: ['stat_guests', 'stat_return'] },
        table('stat_guests', 'Statistic', { title: 'Guests', value: 312, trend: 'up', weight: 1 }),
        table('stat_return', 'Statistic', { title: 'Returns', value: 125, precision: 1, suffix: '%', trend: 'down', weight: 1 }),
      ]),
    ],
    model: { rows, grid: { sort: '', selection: ['r1'] }, pager: { page: 1, size: 25 } },
  };
}

export const inputScreens = {
  ...screen('edit', editPage), ...screen('form', formPage), ...screen('pos', posPage), ...screen('table', tablePage),
};
