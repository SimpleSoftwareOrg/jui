import { catalogId } from './till.mjs';

export const iconNames = [
  'accountCircle', 'add', 'arrowBack', 'arrowForward', 'attachFile', 'calendarToday', 'call', 'camera', 'check', 'close',
  'delete', 'download', 'edit', 'event', 'error', 'fastForward', 'favorite', 'favoriteOff', 'folder', 'help',
  'home', 'info', 'locationOn', 'lock', 'lockOpen', 'mail', 'menu', 'moreVert', 'moreHoriz', 'notificationsOff',
  'notifications', 'pause', 'payment', 'person', 'phone', 'photo', 'play', 'print', 'refresh', 'rewind',
  'search', 'send', 'settings', 'share', 'shoppingCart', 'skipNext', 'skipPrevious', 'star', 'starHalf', 'starOff',
  'stop', 'upload', 'visibility', 'visibilityOff', 'volumeDown', 'volumeMute', 'volumeOff', 'volumeUp', 'warning',
];

const event = (name, context = {}) => ({ event: { name, context } });
const text = (id, value, variant) => ({ id, component: 'Text', text: value, ...(variant ? { variant } : {}) });

function section(id, title, children, extra) {
  return [
    { id, component: 'Card', child: `${id}_body` },
    { id: `${id}_body`, component: 'Column', children: [`${id}_title`, ...children] },
    text(`${id}_title`, title),
    ...extra,
  ];
}

function textSection() {
  return section('texts', 'Text', ['text_body', 'text_caption', 'text_bound', 'text_format', 'text_number'], [
    text('text_body', 'Body text'),
    text('text_caption', 'Caption text', 'caption'),
    text('text_bound', { '@path': '/venue' }),
    text('text_format', { '@call': 'formatString', args: { value: 'Welcome to ${/venue}' } }),
    text('text_number', { '@call': 'formatNumber', args: { value: { '@path': '/amount' }, decimals: 2, grouping: true } }),
  ]);
}

function buttonSection() {
  const button = (variant) => [
    { id: `button_${variant}`, component: 'Button', variant, child: `button_${variant}_label`, action: event('button', { variant }) },
    text(`button_${variant}_label`, variant[0].toUpperCase() + variant.slice(1)),
  ];
  return section('buttons', 'Button', ['button_row'], [
    { id: 'button_row', component: 'Row', children: ['button_default', 'button_primary', 'button_borderless'] },
    ...button('default'), ...button('primary'), ...button('borderless'),
  ]);
}

function checkSection() {
  return section('checks', 'CheckBox', ['check_off', 'check_on'], [
    { id: 'check_off', component: 'CheckBox', label: 'Off', value: { '@path': '/checks/off' } },
    { id: 'check_on', component: 'CheckBox', label: 'On', value: { '@path': '/checks/on' } },
  ]);
}

function fieldSection() {
  const field = (id, label, variant, extra = {}) => ({ id, component: 'TextField', label, variant, value: { '@path': `/fields/${id}` }, ...extra });
  return section('fields', 'TextField', ['field_empty', 'field_filled', 'field_number', 'field_obscured', 'field_long'], [
    field('field_empty', 'Empty, with a placeholder', 'shortText', { placeholder: 'Type here' }),
    field('field_filled', 'Filled', 'shortText'),
    field('field_number', 'Number', 'number'),
    field('field_obscured', 'Obscured', 'obscured'),
    field('field_long', 'Long text', 'longText'),
  ]);
}

function iconSection() {
  const rows = [];
  const parts = [];
  for (let start = 0; start < iconNames.length; start += 12) {
    const names = iconNames.slice(start, start + 12);
    rows.push(`icon_row_${start}`);
    parts.push({ id: `icon_row_${start}`, component: 'Row', children: names.map((name) => `icon_${name}`) });
    parts.push(...names.map((name) => ({ id: `icon_${name}`, component: 'Icon', name })));
  }
  return section('icons', 'Icon', rows, parts);
}

function layoutSection() {
  const justified = ['start', 'center', 'end', 'spaceBetween', 'spaceAround', 'spaceEvenly'];
  const parts = [];
  for (const justify of justified) {
    parts.push({ id: `row_${justify}`, component: 'Row', justify, children: [`row_${justify}_a`, `row_${justify}_b`] });
    parts.push(text(`row_${justify}_a`, justify), text(`row_${justify}_b`, 'B'));
  }
  parts.push({ id: 'row_weighted', component: 'Row', children: ['weight_one', 'weight_two'] });
  parts.push({ id: 'weight_one', component: 'Button', weight: 1, child: 'weight_one_label', action: event('weight', { weight: 1 }) }, text('weight_one_label', 'weight 1'));
  parts.push({ id: 'weight_two', component: 'Button', weight: 2, child: 'weight_two_label', action: event('weight', { weight: 2 }) }, text('weight_two_label', 'weight 2'));
  parts.push({ id: 'column_center', component: 'Column', align: 'center', children: ['column_center_text'] }, text('column_center_text', 'Column, align center'));
  return section('layouts', 'Row and Column', [...justified.map((justify) => `row_${justify}`), 'row_weighted', 'column_center'], parts);
}

function dividerSection() {
  return section('dividers', 'Divider and Card', ['divider_h', 'divider_row', 'nested'], [
    { id: 'divider_h', component: 'Divider' },
    { id: 'divider_row', component: 'Row', children: ['divider_left', 'divider_v', 'divider_right'] },
    text('divider_left', 'Left'), { id: 'divider_v', component: 'Divider', axis: 'vertical' }, text('divider_right', 'Right'),
    { id: 'nested', component: 'Card', child: 'nested_text' }, text('nested_text', 'A card in a card'),
  ]);
}

function listSection() {
  return section('lists', 'List', ['list_items'], [
    { id: 'list_items', component: 'List', children: { path: '/items', componentId: 'list_item' } },
    { id: 'list_item', component: 'Button', variant: 'borderless', child: 'list_item_label', action: event('item', { name: { '@path': 'name' }, index: { '@call': '@index' } }) },
    text('list_item_label', { '@call': 'formatString', args: { value: '${name}' } }),
  ]);
}

const sections = [textSection, buttonSection, checkSection, fieldSection, iconSection, layoutSection, dividerSection, listSection];

export function createGallery(surfaceId = 'gallery') {
  const update = (path, value) => ({ version: '1.0', updateDataModel: { surfaceId, path, value } });
  const parts = sections.map((build) => build());
  const components = [
    { id: 'root', component: 'List', children: ['last_action', ...parts.map((part) => part[0].id)] },
    text('last_action', { '@call': 'formatString', args: { value: 'Last action: ${/lastAction}' } }, 'caption'),
    ...parts.flat(),
  ];
  const model = {
    venue: 'the Club', amount: 1234.5, lastAction: 'none',
    checks: { off: false, on: true },
    fields: { field_empty: '', field_filled: 'Filled text', field_number: '42', field_obscured: 'secret', field_long: 'A longer text that wraps' },
    items: Array.from({ length: 100 }, (unused, index) => ({ name: `Item ${index + 1}` })),
  };
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId } },
        { version: '1.0', updateDataModel: { surfaceId, value: model } },
        { version: '1.0', updateComponents: { surfaceId, components } },
      ];
    },
    act(action) {
      return [update('/lastAction', `${action.name} ${JSON.stringify(action.context ?? {})} from ${action.sourceComponentId}`)];
    },
  };
}
