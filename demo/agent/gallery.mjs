import { catalogId } from './till.mjs';

export const iconNames = [
  'accountCircle', 'add', 'arrowBack', 'arrowForward', 'attachFile', 'calendarToday', 'call', 'camera', 'check', 'close',
  'delete', 'download', 'edit', 'event', 'error', 'fastForward', 'favorite', 'favoriteOff', 'folder', 'help',
  'home', 'info', 'locationOn', 'lock', 'lockOpen', 'mail', 'menu', 'moreVert', 'moreHoriz', 'notificationsOff',
  'notifications', 'pause', 'payment', 'person', 'phone', 'photo', 'play', 'print', 'refresh', 'rewind',
  'search', 'send', 'settings', 'share', 'shoppingCart', 'skipNext', 'skipPrevious', 'star', 'starHalf', 'starOff',
  'stop', 'upload', 'visibility', 'visibilityOff', 'volumeDown', 'volumeMute', 'volumeOff', 'volumeUp', 'warning',
];

export const event = (name, context = {}) => ({ event: { name, context } });
export const text = (id, value, variant) => ({ id, component: 'Text', text: value, ...(variant ? { variant } : {}) });
const bound = (path) => ({ '@path': path });
const picture = 'data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAgAAAAICAIAAABLbSncAAAAI0lEQVR42mPQWHBJY8GlZxU2zypskNkMOCUwhSBs3BJ0sAMADSBmgcTarnMAAAAASUVORK5CYII=';

export function section(id, title, children, extra) {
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
  const field = (id, label, variant, extra = {}) => ({ id, component: 'TextField', label, variant, value: bound(`/fields/${id}`), ...extra });
  const ids = ['field_empty', 'field_filled', 'field_number', 'field_obscured', 'field_long', 'field_read', 'field_max'];
  return section('fields', 'TextField', ids, [
    field('field_empty', 'Empty, with a placeholder', 'shortText', { placeholder: 'Type here' }),
    field('field_filled', 'Filled', 'shortText'),
    field('field_number', 'Number', 'number'),
    field('field_obscured', 'Obscured', 'obscured'),
    field('field_long', 'Long text', 'longText'),
    field('field_read', 'Read only', 'shortText', { readOnly: true }),
    field('field_max', 'At most 8 characters', 'shortText', { maxLength: 8 }),
  ]);
}

function choiceSection() {
  const options = (labels) => labels.map((label) => ({ label, value: label.toLowerCase() }));
  const choice = (id, label, variant, extra) => ({ id, component: 'ChoicePicker', label, variant, value: bound(`/choices/${id}`), ...extra });
  const extras = options(['Oat milk', 'Extra shot', 'Syrup', 'Ice']);
  return section('choices', 'ChoicePicker', ['choice_one', 'choice_chips', 'choice_filter', 'choice_checked'], [
    choice('choice_one', 'Size, one choice', 'mutuallyExclusive', { options: options(['Small', 'Medium', 'Large']) }),
    choice('choice_chips', 'Extras, chips', 'multipleSelection', { displayStyle: 'chips', options: extras }),
    choice('choice_filter', 'Drink, filterable', 'mutuallyExclusive', { filterable: true, options: options(['Tea', 'Coffee', 'Water', 'Juice', 'Lemonade']) }),
    choice('choice_checked', 'Extras, with a failed check', 'multipleSelection', {
      options: extras, '@checks': [{ condition: bound('/choices/agreed'), message: 'Pick at least one extra' }],
    }),
  ]);
}

function sliderSection() {
  return section('sliders', 'Slider', ['slider_volume', 'slider_steps', 'slider_value'], [
    { id: 'slider_volume', component: 'Slider', label: 'Volume', min: 0, max: 100, value: bound('/sliders/volume') },
    { id: 'slider_steps', component: 'Slider', label: 'Size, 4 steps', min: 0, max: 4, steps: 4, value: bound('/sliders/size') },
    text('slider_value', { '@call': 'formatString', args: { value: 'Volume ${/sliders/volume}, size ${/sliders/size}' } }, 'caption'),
  ]);
}

function dateSection() {
  const date = (id, label, extra) => ({ id, component: 'DateTimeInput', label, value: bound(`/dates/${id}`), ...extra });
  return section('dates', 'DateTimeInput', ['date_day', 'date_time', 'date_both', 'date_empty'], [
    date('date_day', 'Day', { enableDate: true, min: '2026-01-01', max: '2027-12-31' }),
    date('date_time', 'Time', { enableTime: true }),
    date('date_both', 'Day and time', { enableDate: true, enableTime: true }),
    date('date_empty', 'Empty day', { enableDate: true }),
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


function imageSection() {
  const image = (id, url, description, extra) => ({ id, component: 'Image', url, description, ...extra });
  return section('images', 'Image', ['image_faces', 'image_feature', 'image_header', 'image_note'], [
    { id: 'image_faces', component: 'Row', align: 'start', children: ['image_icon', 'image_avatar', 'image_small', 'image_data', 'image_broken'] },
    image('image_icon', picture, 'Logo', { variant: 'icon' }),
    image('image_avatar', picture, 'Avatar', { variant: 'avatar' }),
    image('image_small', picture, 'Thumbnail', { variant: 'smallFeature' }),
    image('image_data', picture, 'Checker from a data URL', { variant: 'smallFeature', fit: 'fill' }),
    image('image_broken', 'https://example.org/missing-logo.png', 'Missing logo', { variant: 'icon' }),
    image('image_feature', picture, 'Feature, cover', { variant: 'mediumFeature', fit: 'cover' }),
    image('image_header', picture, 'Header', { variant: 'header' }),
    text('image_note', 'Pictures from a data: URL (a browser draws them, the scenario runner keeps placeholders); the missing logo never loads', 'caption'),
  ]);
}

function mediaSection() {
  return section('media', 'Video and AudioPlayer', ['media_video', 'media_audio'], [
    { id: 'media_video', component: 'Video', url: 'https://example.com/intro.mp4', posterUrl: picture },
    { id: 'media_audio', component: 'AudioPlayer', url: 'https://example.com/jingle.ogg', description: 'Jingle' },
  ]);
}

function tabsSection() {
  const tabs = [['Menu', 'Espresso, Americano, Cortado'], ['Orders', 'No open orders'], ['Staff', 'Two on shift']];
  return section('tabs', 'Tabs', ['tabs_bar'], [
    { id: 'tabs_bar', component: 'Tabs', tabs: tabs.map(([title], index) => ({ title, child: `tabs_panel_${index}` })), '@accessibility': { label: 'Pages' } },
    ...tabs.map(([, body], index) => text(`tabs_panel_${index}`, body)),
  ]);
}

function modalContent(id) {
  return [
    { id: `${id}_sheet`, component: 'Card', child: `${id}_body` },
    { id: `${id}_body`, component: 'Column', children: [`${id}_question`, `${id}_choices`] },
    text(`${id}_question`, 'Remove all 3 items? Escape closes this.'),
    { id: `${id}_choices`, component: 'Row', children: [`${id}_keep`, `${id}_drop`] },
    { id: `${id}_keep`, component: 'Button', child: `${id}_keep_label`, action: event('modal', { step: 'keep' }) },
    text(`${id}_keep_label`, 'Keep'),
    { id: `${id}_drop`, component: 'Button', variant: 'primary', child: `${id}_drop_label`, action: event('modal', { step: 'remove' }) },
    text(`${id}_drop_label`, 'Remove'),
  ];
}

function modalSection() {
  return section('modals', 'Modal', ['modal_button', 'modal_text'], [
    { id: 'modal_button', component: 'Modal', trigger: 'modal_button_open', content: 'modal_button_sheet' },
    { id: 'modal_button_open', component: 'Button', child: 'modal_button_label', action: event('modal', { step: 'open' }) },
    text('modal_button_label', 'Open the modal (Button trigger)'),
    ...modalContent('modal_button'),
    { id: 'modal_text', component: 'Modal', trigger: 'modal_text_open', content: 'modal_text_sheet' },
    text('modal_text_open', 'Open the modal (Text trigger)'),
    ...modalContent('modal_text'),
  ]);
}

const sections = [
  textSection, buttonSection, checkSection, fieldSection, iconSection, layoutSection, dividerSection, listSection,
];
const moreSections = [choiceSection, sliderSection, dateSection, tabsSection, modalSection, imageSection, mediaSection];

export function describe(action) {
  return `${action.name} ${JSON.stringify(action.context ?? {})} from ${action.sourceComponentId}`;
}

export function createPage(surfaceId, builders, model, answer = () => []) {
  const update = (path, value) => ({ version: '1.0', updateDataModel: { surfaceId, path, value } });
  const replace = (components) => ({ version: '1.0', updateComponents: { surfaceId, components } });
  const parts = builders.map((build) => build());
  const components = [
    { id: 'root', component: 'List', children: ['last_action', ...parts.map((part) => part[0].id)] },
    text('last_action', { '@call': 'formatString', args: { value: 'Last action: ${/lastAction}' } }, 'caption'),
    ...parts.flat(),
  ];
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId } },
        { version: '1.0', updateDataModel: { surfaceId, value: { lastAction: 'none', ...model } } },
        replace(components),
      ];
    },
    act(action) {
      return [update('/lastAction', describe(action)), ...answer(action, { update, replace })];
    },
  };
}

export function createGallery(surfaceId = 'gallery') {
  return createPage(surfaceId, sections, {
    venue: 'the Club', amount: 1234.5,
    checks: { off: false, on: true },
    fields: {
      field_empty: '', field_filled: 'Filled text', field_number: '42', field_obscured: 'secret', field_long: 'A longer text that wraps',
      field_read: 'Can be selected, not edited', field_max: 'Eight ch',
    },
    items: Array.from({ length: 100 }, (unused, index) => ({ id: index + 1, name: `Item ${index + 1}` })),
  });
}

export function createMore(surfaceId = 'gallery_more') {
  return createPage(surfaceId, moreSections, {
    choices: { choice_one: ['medium'], choice_chips: ['oat milk', 'ice'], choice_filter: [], choice_checked: [], agreed: false },
    sliders: { volume: 40, size: 2 },
    dates: { date_day: '2026-12-19', date_time: '18:30', date_both: '2026-12-31T23:59', date_empty: '' },
  });
}
