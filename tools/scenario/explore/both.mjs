// tools/scenario/explore/both.mjs, rule both_at_once (#1222, #1280, #1317): the agent writes while a person acts, and the person's act keeps its
// meaning. Each opening is shown in a small phone's window (320 x 480, as in swipe.mjs) and the sweep goes down the page.
//   press    a tap on the first controls of each type, once on a quiet page and then for each thing the agent writes and each moment. The
//            action and the data are those of the control that stood under the pointer in the last picture. A mouse may also do nothing,
//            when the page then says that it has just changed (#1440).
//              front  components: a text of three lines in front of the page's children     before   in one batch before the press
//              grow   data: a text that is there grows to three lines                        between  after the press, and drawn
//              rows   one more entry in front of every bound list and of all options         lift     in one batch before the lift
//              other  every row keeps its id and gets other contents; only the action is compared
//              anew   the surface is deleted and built again; doing nothing is right too
//              turn   a Calendar or DateRangePicker gets a day of another month and a DataPager another page: a press on it does what it did,
//                     or nothing, and the page says so (#1654). Which of the Tabs is chosen stands neither in the data nor in an action, so
//                     this sweep cannot see it: scenarios/packages/parts_changed.jsonl does
//              log    three lines for every LogView                                          drawn    drawn 60 ms before the press, too late
//                                                                                                     for the person (#1284)
//   quick    five clicks 40 ms apart send and leave what five slow ones do, each alone and with an agent that answers each one with the values
//            the page has already: what the person changed is no news to them (#1334). Once a click put something else there, quick ones do nothing.
//   double   the first press on a row's control takes the row away, as Remove does, and the next row comes under the pointer: a second press
//            180, 300 and 450 ms after it acts on nothing (#1557).
//   letters  two letters typed into a field; the text of `front` comes between them. Then the agent writes the field's own value with a
//            word in front: the next letter still lands behind the same letters.
//   glide    a flick in the middle of the page; the text of `front` comes while it glides. The page glides on as far as it would have.
//   then     two actions, the first keys and the second ones of `turns`; `rows` comes between them and is drawn. What is chosen, where the
//            keyboard stands and what a tab or a card shows are those of a quiet page, and the second action leaves the same.
//   read     a wheel scrolls the page, then `rows` comes: what stands in the window, and the first row of a grid away from its top, stay.
//   held     a finger comes down on the page at its very top, then `rows` comes: what the finger is on stays under it.
//
// RUNNER=... node both.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [--since REV] [SCENARIO.jsonl ...]   (default: every scenario, one
// per distinct opening, as at night; --since REV: the openings in `watched` and the scenarios that changed since REV, as on a pull request)
// Known findings stand in `known` below with their issue; in a run without named files each must excuse something in an opening of `watched`,
// which every run plays: else it fails there, in the pull request that adds it, and not in a later one that does not play its page. The
// last line says how much was judged; nothing at all fails. Writes OUT/both.json and exits 1 on a finding.
import { execFileSync } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Press, sweep } from './press.mjs';
import { pool, sdkEnums } from './reach.mjs';
import { argumentsOf, everyOpening, middle, viewport } from './swipe.mjs';
import { dataValue, drawText, saysNote } from '../js/check.mjs';
import { flagNames } from '../js/invariants.mjs';
import { contextOf } from './twins.mjs';
import { wallOf } from './stepper.mjs';
import { tellStale } from './stale.mjs';
import { belowNew, holds, madeRoom, moved, standing, under } from './steady.mjs';

const restMicroseconds = 2000000;
const tapMicroseconds = 60000;
const frameMicroseconds = 16000;
const readStep = 60;
const quickClicks = 5;
const quickMicroseconds = 20000;
const doubleMicroseconds = [180000, 300000, 450000];
const flickMoves = 5;
const flickStep = 12;
const glideFrames = 12;
const glideMicroseconds = 32000;
const glideSlack = 2;
const noteId = 'both-note';
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const olderId = 'both-older';
const newer = 'new ';
// Components that have parts, the keys of a first action after the tap and those of the second. `shows`: their card or page shows what was chosen.
// The second goes down, not up: upwards it would rightly reach the entry that came in front.
const turns = [
  [/^(ChoicePicker|DataGrid)$/, ['ArrowDown'], ['Enter']],
  [/^DataGrid$/, ['Space'], ['ArrowDown', 'ArrowDown', 'shift and Space']],
  [/^Tabs$|Chart$|^HeatMap$/, [], ['ArrowRight']],
  [/^Dock$/, [], ['ArrowLeft', 'Enter']],
];
// What a card says without the place of its value and its share of the whole: both move with a new entry.
const said = (text) => text.replace(/^\d+: /, '').replace(/, [\d.]+%$/, '');
const drawn = /Chart$|^HeatMap$/;
const shows = /^Tabs$|Chart$|^HeatMap$/;
const marks = ['checked', 'selected', 'current', 'active'].reduce((sum, name) => sum + 2 ** flagNames.indexOf(name), 0);
const unsorted = JSON.stringify('More than 256 rows: not sorted or filtered');
const saysUnsorted = ({ draws }) => draws.some((draw) => drawText(draw).endsWith(` ${unsorted}`));
const rowFlags = 4;
const noItem = 0xffffffff;
const word = '77';
const short = 'One line';
const long = 'One line\nand another\nand one more';
const offWindow = 'out of the window';
const version = '1.0';
const whats = ['front', 'grow', 'rows', 'other', 'turn', 'anew', 'log'];
const whens = { touch: ['drawn', 'before', 'between', 'lift'], mouse: ['drawn', 'before', 'between', 'lift'] };
const pointers = { touch: 'a finger', mouse: 'a mouse' };
// Openings that have shown a fault of this kind, one or two for each fault.
const watched = [
  'basic/choice_pressed_moves_touch', 'basic/disabled', 'basic/hover_parts', 'basic/list', 'basic/surface_anew', 'basic/targets_touch', 'basic/textfield',
  'basic/scroll_caret', 'basic/shared_template', 'basic/tabs', 'basic/weight_fits', 'packages/a11y_menu', 'packages/chart_kinds',
  'packages/chart_touch', 'packages/cursor', 'packages/form_dates_today', 'packages/form_reach', 'packages/hover_parts_dates', 'packages/hover_parts_table',
  'packages/keyboard_editors', 'packages/overlay_popover_press', 'packages/overlay_toast_held', 'packages/overlay_toast_menu', 'packages/slide_off',
  'packages/finger_edge', 'packages/finger_rows', 'packages/grid_text_columns_stay', 'packages/table_grid_pair',
  'packages/table_header', 'packages/table_pick_window', 'packages/table_pressed_moves_touch',
].map((name) => `scenarios/${name}.jsonl`);
const known = [
  // A List keeps the item its upper edge cuts: not what is below the new row of a grid there, nor what was tapped, which may be the item that went.
  { issue: 1927, covers: ({ id }, finding) => id === 'root' && (finding === 'read: a page scrolled by the wheel, rows: what is below the new entry moves by 48 px'
    || finding.startsWith('read: a finger tapped "row6" of a page scrolled by the wheel, rows: ')) },
  // The core does not know which row of a grid a finger is on: one above the new row goes up on a scrolled page.
  { issue: 1927, covers: ({ type }, finding) => type === 'DataGrid' && finding === 'read: a finger is on "Ale" of a page scrolled by the wheel, rows: it moves by -48 px' },
  // One digit more in a number column: the row stays, the column gets the few pixels it needs, so the number stands elsewhere across.
  { issue: 1977, covers: ({ id }, finding) => id === 'root' && finding === 'read: a finger is on "9" of a page scrolled by the wheel, rows: it is gone' },
  { issue: 1328, covers: ({ id }, finding) => id === 'send' && /^press, a finger, (front|grow|anew) .*: another data$/.test(finding) },
];
// As many options with a label and a value fit into one message (256 values, docs/limits.md); a browser refuses a longer list whole.
const optionsFit = 51;
const names = new Set(['id', 'key', 'value', 'label', 'name', 'title']);

const keys = new Set(['id', 'key']);

// A key no other entry has, of the same kind: a grid keeps to the row with the key it knows, so a copy with that key is the old row.
const freeKey = (value, taken) => {
  let next = typeof value === 'number' ? 0 : `${newer}${value}`;
  while (taken.has(String(next))) next = typeof next === 'number' ? next + 1 : `${newer}${next}`;
  return next;
};

// A copy of the first entry that is another one: its keys, names and texts are its own.
export const fresh = (entries, own = keys) => Object.fromEntries(Object.entries(entries[0]).map(([key, value]) => {
  if (own.has(key)) return [key, freeKey(value, new Set(entries.map((each) => String(each[key]))))];
  return [key, names.has(key) && typeof value === 'string' ? `${newer}${value}` : value];
}));

// The same entry with other contents.
export const changed = (entry, own = keys) => Object.fromEntries(Object.entries(entry).map(([key, value]) => {
  if (own.has(key)) return [key, value];
  return [key, typeof value === 'string' ? `${newer}${value}` : typeof value === 'number' ? value + 1 : value];
}));

// What `rows` brings says so, but for the text of `longer`.
const isNew = (text) => text.startsWith(newer) || text === short;

const plotted = ['labels', 'values', 'rowLabels', 'columnLabels'];
// What the agent turns to another month or page, by component: the bound properties and their new values.
const turned = { Calendar: { value: '2031-10-20' }, DateRangePicker: { start: '2031-10-20', end: '2031-10-22' }, DataPager: { page: 1 } };
const ahead = (entry) => (typeof entry === 'string' ? `${newer}${entry}` : entry);

export class Both extends Press {
  constructor(context, enums, openings) {
    super(context, enums, openings);
    Object.assign(this, { fields: 0, glides: 0, excused: 0, taps: 0, pictures: new Map(), messages: [], quickOf: new Set() });
  }

  surfaceOf({ slot }) {
    return this.stepper.names.components[slot]?.surfaceId;
  }

  typeOf(slot) {
    const { surfaceId, componentId } = this.stepper.names.components[slot] ?? {};
    return this.components(surfaceId).get(componentId)?.component;
  }

  sent(surfaceId) {
    return this.messages.filter((message) => Object.values(message).some((body) => body?.surfaceId === surfaceId));
  }

  components(surfaceId) {
    return new Map(this.sent(surfaceId).flatMap(({ updateComponents }) => updateComponents?.components ?? []).map((each) => [each.id, each]));
  }

  // A page whose children may be any component; those of a DataGrid are its columns, those of a NavHost its pages, by the place of their route,
  // and those of a ListDetail its list, its detail and what stands there without one.
  root(surfaceId) {
    const components = this.components(surfaceId);
    const first = components.get('root');
    const root = ['NavHost', 'ListDetail'].includes(first?.component) ? first.children.map((id) => components.get(id)).find((page) => Array.isArray(page?.children)) : first;
    return Array.isArray(root?.children) && root.component !== 'DataGrid' ? root : null;
  }

  // The agent's text in front of the page's children.
  front(surfaceId, text = long) {
    const root = this.root(surfaceId);
    const note = { id: noteId, component: 'Text', '@catalogId': basic, text };
    return root && [{ version, updateComponents: { surfaceId, components: [{ ...root, children: [noteId, ...root.children.filter((id) => id !== noteId)] }, note] } }];
  }

  // The same text, bound to the data model; it is there from the start with one line, and grows.
  grow(surfaceId) {
    return this.root(surfaceId) && [{ version, updateDataModel: { surfaceId, path: `/${noteId}`, value: long } }];
  }

  // One more entry in front of all that has places: every array of objects in the data model, the labels and values of a chart, options, tabs
  // and the children a List names one by one.
  rows(surfaceId) {
    const messages = [];
    const all = [...this.components(surfaceId).values()];
    const model = this.model(surfaceId);
    const fixed = this.fixed(surfaceId, all);
    this.arrays(surfaceId, '', model, messages, (rows, path) => (fixed(path) ? null : [fresh(rows, this.keysOf(surfaceId, path)), ...rows]));
    // A HeatMap gets a whole row: its columns are what they were.
    const wide = new Map(all.filter((each) => each.component === 'HeatMap').flatMap((each) => [[each.values?.['@path'], each.columns ?? 1], [each.columnLabels?.['@path'], 0]]));
    for (const path of new Set(all.flatMap((each) => plotted.map((name) => each[name]?.['@path'])).filter((each) => each?.startsWith('/')))) {
      const value = path.slice(1).split('/').reduce((at, name) => at?.[name], model);
      const entries = wide.get(path) ?? 1;
      if (!Array.isArray(value) || value.length === 0 || entries === 0) continue;
      this.shifted.push(path);
      this.wide.set(path, entries);
      messages.push({ version, updateDataModel: { surfaceId, path, value: [...value.slice(0, entries).map(ahead), ...value] } });
    }
    const components = all.map((each) => this.longer(each)).filter(Boolean);
    if (components.length > 0) messages.push({ version, updateComponents: { surfaceId, components: [...components, { id: olderId, component: 'Text', '@catalogId': basic, text: short }] } });
    return messages.length > 0 ? messages : null;
  }

  turn(surfaceId) {
    const messages = [...this.components(surfaceId).values()].flatMap((each) => Object.entries(turned[each.component] ?? {})
      .filter(([name]) => each[name]?.['@path']?.startsWith('/'))
      .map(([name, value]) => ({ version, updateDataModel: { surfaceId, path: each[name]['@path'], value } })));
    return messages.length > 0 ? messages : null;
  }

  // Arrays that take no entry in front: one of which only a window is here, and one whose entries a component names by their number.
  fixed(surfaceId, all) {
    const windows = this.sent(surfaceId).filter(({ updateDataModel }) => updateDataModel?.juiWindow).map(({ updateDataModel }) => updateDataModel.path);
    const paths = all.flatMap((each) => Object.values(each).map((value) => value?.['@path'])).filter((path) => typeof path === 'string');
    return (path) => windows.some((each) => `${each}/`.startsWith(`${path}/`)) || paths.some((each) => each.startsWith(`${path}/`) && /^\d/.test(each.slice(path.length + 1)));
  }

  // The fields that name the entries of the array at `path`: `id` and `key`, and the `rowKey` of a grid that shows it.
  keysOf(surfaceId, path) {
    const grids = [...this.components(surfaceId).values()].filter(({ component, rows }) => component === 'DataGrid' && rows?.['@path'] === path);
    return new Set([...keys, ...grids.map(({ rowKey }) => rowKey).filter(Boolean)]);
  }

  // A grid whose rows have no key counts by the place (docs/catalogs/table.md), so a row in front is another row there; so does a HeatMap
  // without row labels (docs/catalogs/chart.md).
  keyed({ surfaceId, id, type }) {
    const { rows, rowKey = 'id', rowLabels } = this.components(surfaceId).get(id) ?? {};
    if (type === 'HeatMap') return rowLabels !== undefined;
    if (type !== 'DataGrid' || !rows?.['@path']?.startsWith('/')) return true;
    const value = rows['@path'].slice(1).split('/').reduce((at, name) => at?.[name], this.model(surfaceId));
    return !Array.isArray(value) || value.every((row) => row?.[rowKey] !== undefined);
  }

  longer(each) {
    if (each.component === 'List' && Array.isArray(each.children) && each.children.length > 0) return { ...each, children: [olderId, ...each.children] };
    if (each.component === 'Dock') return { ...each, tabs: [fresh(each.tabs), ...each.tabs], children: [each.children[0], olderId, ...each.children.slice(1)] };
    if (Array.isArray(each.tabs) && each.tabs.length > 0) return { ...each, tabs: [{ ...fresh(each.tabs), child: olderId }, ...each.tabs] };
    return Array.isArray(each.options) && each.options.length > 0 ? { ...each, options: [fresh(each.options), ...each.options].slice(0, optionsFit) } : null;
  }

  // The data model as the page's messages leave it.
  model(surfaceId) {
    const whole = { '': {} };
    for (const { updateDataModel } of this.sent(surfaceId)) {
      if (!updateDataModel) continue;
      const names = ['', ...(updateDataModel.path ?? '').replace(/\/$/, '').split('/').slice(1).map((name) => name.replace(/~1/g, '/').replace(/~0/g, '~'))];
      const last = names.pop();
      const parent = names.reduce((at, name) => (at[name] ??= {}), whole);
      parent[last] = structuredClone(updateDataModel.value);
    }
    return whole[''];
  }

  arrays(surfaceId, path, value, messages, turned) {
    if (path !== '' && Array.isArray(value) && value.length > 0 && value.every((each) => each !== null && typeof each === 'object' && !Array.isArray(each))) {
      const rows = turned(value, path);
      if (!rows) return;
      this.shifted.push(path);
      messages.push({ version, updateDataModel: { surfaceId, path, value: rows } });
    } else if (value !== null && typeof value === 'object' && !Array.isArray(value)) {
      for (const [key, each] of Object.entries(value)) this.arrays(surfaceId, `${path}/${key.replace(/~/g, '~0').replace(/\//g, '~1')}`, each, messages, turned);
    }
  }

  // Every row keeps its id and says something else.
  other(surfaceId) {
    const messages = [];
    this.arrays(surfaceId, '', this.model(surfaceId), messages, (rows, path) => rows.map((row) => changed(row, this.keysOf(surfaceId, path))));
    return messages.length > 0 ? messages : null;
  }

  // The page goes and comes again, with the text in front.
  anew(surfaceId) {
    return this.root(surfaceId) && [{ version, deleteSurface: { surfaceId } }, ...this.sent(surfaceId).filter((message) => !message.deleteSurface), ...this.front(surfaceId)];
  }

  log(surfaceId) {
    const logs = [...this.components(surfaceId).values()].filter(({ component }) => component === 'LogView');
    return logs.length > 0 && this.root(surfaceId) ? logs.map(({ id }) => ({ version, juiAppendLog: { surfaceId, componentId: id, lines: long.split('\n') } })) : null;
  }

  // The page's own wall clock: a Calendar opens on its day, and a jump would show another month (#1418).
  started() {
    return wallOf(this.opening.lines);
  }

  // The page as it opens, for `grow` with the short text on it. Its picture is kept: the next time its lines are only played with what follows.
  async shown(pointer, page, grows) {
    this.opening = this.openings[pointer];
    const lines = await this.opened(page);
    if (grows) lines.push({ version, updateDataModel: { surfaceId: grows, path: `/${noteId}`, value: short } }, ...this.front(grows, { '@path': `/${noteId}` }), this.check);
    const key = `${pointer} ${page} ${grows}`;
    if (this.pictures.has(key)) return { rest: this.pictures.get(key), lines };
    this.pictures.set(key, (await this.play(lines)).at(-1));
    return { rest: this.pictures.get(key), lines: [] };
  }

  // `what` the agent writes and `when`: drawn just before the press, directly before it, between press and lift, or with the lift; all but
  // `drawn` and `between` come in one batch with the input, no frame is drawn between them.
  placeOf(places, { slot, item, ordinal }) {
    const matches = places.filter(([own, each]) => own === slot && each === item);
    return matches[ordinal] ?? matches[0];
  }

  async tap(control, pointer, page, what, when) {
    this.shifted = [];
    this.wide = new Map();
    const messages = what ? this[what](control.surfaceId) : [];
    if (!messages) return null;
    const { rest, lines } = await this.shown(pointer, page, what === 'grow' ? control.surfaceId : '');
    const place = this.placeOf(rest.places, control);
    const point = place ? control.inside.map((at, axis) => at + place[2 + axis]) : control.point;
    if (point.some((at, axis) => at >= viewport[axis])) return null;
    const batch = (at) => (when === at ? messages : []);
    const drawn = when === 'drawn' ? [this.at({ frame: this.started() }, restMicroseconds), ...messages, this.at({ frame: this.started() }, frameMicroseconds), this.check] : [];
    const down = this.at({ pointer: ['down', ...point] }, when === 'drawn' ? tapMicroseconds : restMicroseconds);
    const up = this.at({ pointer: ['up', ...point] }, tapMicroseconds);
    const results = await this.play([...lines, ...drawn, ...batch('before'), down, this.check, ...batch('between'), this.check, ...batch('lift'), up, this.check]);
    const [pressed, pushed, lifted] = results.slice(-3);
    this.taps += 1;
    return { rest, down: pressed, lifted, place, point, gone: !this.inWindow(control, point, rest, when === 'between' ? pushed : lifted) };
  }

  // Whether the point that was pressed still stands in the window, wherever the control went.
  inWindow(control, point, rest, pushed) {
    const [was, now] = [rest, pushed].map(({ places }) => this.placeOf(places, control));
    return was !== undefined && now !== undefined && point.every((at, axis) => at + now[2 + axis] - was[2 + axis] < viewport[axis]);
  }

  // What the person sent; the window a grid asks for by itself is not.
  facts(result) {
    const facts = super.facts(result);
    return { ...facts, action: JSON.stringify(JSON.parse(facts.action).filter(({ name }) => name !== 'jui.visibleRange')) };
  }

  // The data as it would be without the entries that came in front.
  data(result) {
    const entries = Object.entries(result.data).flatMap(([path, value]) => {
      const base = this.shifted.find((each) => path.startsWith(`${each}/`));
      if (!base) return this.shifted.includes(path) ? [] : [[path, value]];
      const [index, ...rest] = path.slice(base.length + 1).split('/');
      const old = Number(index) - (this.wide.get(base) ?? 1);
      return old >= 0 ? [[[base, old, ...rest].join('/'), value]] : [];
    });
    return new Map(entries.map(([path, value]) => [path, JSON.stringify(value)]));
  }

  differing(quiet, busy) {
    const words = this.facts(quiet).action === this.facts(busy).action ? [] : ['action'];
    const one = new Map(Object.entries(quiet.data).map(([path, value]) => [path, JSON.stringify(value)]));
    const other = this.data(busy);
    const longer = (path) => path === `/${noteId}` || this.shifted.some((each) => path === each || path.startsWith(`${each}/`));
    const differs = [...new Set([...one.keys(), ...other.keys()])].some((path) => one.get(path) !== other.get(path) && (!longer(path) || (one.has(path) && other.has(path))));
    return differs ? [...words, 'data'] : words;
  }

  async presses(controls, page, pointer) {
    for (const found of controls) {
      const { slot, index, point } = found;
      const item = this.resting[index][1];
      const ordinal = this.resting.slice(0, index).filter(([own, each]) => own === slot && each === item).length;
      const control = { ...found, item, ordinal, inside: point.map((at, axis) => at - this.resting[index][2 + axis]), surfaceId: this.surfaceOf(found) };
      const quiet = await this.tap(control, pointer, page, null, null);
      // The text of one line that grows has moved the control already; what no longer shows there cannot be pressed.
      const moved = await this.tap(control, pointer, page, 'grow', null);
      const there = moved && this.differing(quiet.lifted, moved.lifted).length === 0;
      for (const what of whats.filter((each) => (each !== 'grow' || there) && (each !== 'turn' || turned[control.type]))) for (const when of whens[pointer]) await this.judged(control, pointer, page, { what, when, quiet });
      await this.quick(control, pointer, page, quiet);
      await this.double(control, pointer, page, quiet);
      if (pointer === 'touch' && control.text) await this.letters(control, page);
      if (pointer === 'touch') await this.later(control, page);
    }
    if (pointer !== 'touch' || controls.length === 0) return;
    await this.glide(page);
    await this.read(page);
  }

  // Five clicks, each followed by its answer.
  async clicks(control, pointer, page, gap, answers) {
    const { inside, point: seen } = control;
    const { rest, lines } = await this.shown(pointer, page, '');
    const place = this.placeOf(rest.places, control);
    const point = place ? inside.map((at, axis) => at + place[2 + axis]) : seen;
    const taps = Array.from({ length: quickClicks }, (_, index) => [
      this.at({ pointer: ['down', ...point] }, index === 0 ? restMicroseconds : gap), this.check,
      this.at({ pointer: ['up', ...point] }, quickMicroseconds), this.check, ...(answers?.[index] ?? []),
    ]);
    const results = await this.play([...lines, ...taps.flat(), this.check]);
    this.taps += quickClicks;
    const [downs, lifts] = [0, 1].map((odd) => results.slice(-2 * quickClicks - 1, -1).filter((_, index) => index % 2 === odd));
    return { downs, lifts, last: results.at(-1) };
  }

  async quick(control, pointer, page, quiet) {
    if (this.quickOf.has(`${pointer} ${control.type}`) || (this.facts(quiet.lifted).action === '[]' && this.differing(quiet.rest, quiet.lifted).length === 0)) return;
    this.quickOf.add(`${pointer} ${control.type}`);
    const slow = await this.clicks(control, pointer, page, restMicroseconds);
    // Once a slow click has put something else at that place, a quick one there does nothing (#1557).
    const pressed = slow.downs.map((each) => JSON.stringify(each.pressed));
    const other = pressed.findIndex((each) => each !== pressed[0]);
    const count = other < 0 ? quickClicks : other;
    const answers = slow.lifts.slice(0, count).map(({ data }, index) => {
      const before = index === 0 ? quiet.rest.data : slow.lifts[index - 1].data;
      const news = Object.keys(data).filter((path) => JSON.stringify(before[path]) !== JSON.stringify(data[path]) && ['bool', 'number', 'string'].includes(data[path].kind));
      return news.map((path) => ({ version, updateDataModel: { surfaceId: control.surfaceId, path, value: dataValue(data[path]) } }));
    });
    const wanted = JSON.stringify([slow.lifts.map((each, index) => (index < count ? this.facts(each).action : '[]')), slow.lifts[count - 1].data]);
    const sent = ({ lifts, last }) => JSON.stringify([lifts.map((each) => this.facts(each).action), last.data]);
    for (const [how, each] of [['alone', null], ['answered', answers]]) {
      const fast = await this.clicks(control, pointer, page, quickMicroseconds, each);
      if (sent(fast) !== wanted) this.note(control, `leaves or sends something else than ${count} slow ones${saysNote(fast.last, 'pageChanged') ? ', and one was refused' : ''}`, `quick, ${pointers[pointer]}, ${how}: five clicks`);
    }
  }

  async double(control, pointer, page, { lifted, point }) {
    const [action] = JSON.parse(this.facts(lifted).action);
    if (control.item === noItem || !action) return;
    const sent = new Set(Object.values(action.context ?? {}));
    const messages = [];
    this.shifted = [];
    this.wide = new Map();
    this.arrays(control.surfaceId, '', this.model(control.surfaceId), messages, (rows) => {
      const index = rows.findIndex((row) => Object.values(row).some((value) => sent.has(value)));
      return index < 0 || index + 1 >= rows.length ? null : rows.toSpliced(index, 1);
    });
    if (messages.length === 0) return;
    for (const gap of doubleMicroseconds) {
      const { lines } = await this.shown(pointer, page, '');
      const press = (wait) => [this.at({ pointer: ['down', ...point] }, wait), this.check, this.at({ pointer: ['up', ...point] }, tapMicroseconds), this.check];
      const last = (await this.play([...lines, ...press(restMicroseconds), ...messages, this.check, ...press(gap - tapMicroseconds)])).at(-1);
      const [second] = JSON.parse(this.facts(last).action);
      this.doubles = (this.doubles ?? 0) + 1;
      if (second && JSON.stringify(second.context) !== JSON.stringify(action.context)) this.note(control, `the second one after ${gap / 1000} ms acts on the next row`, `double, ${pointers[pointer]}:`);
    }
  }

  // Whether the point that was pressed, carried with its control, fell off the control's end: a grid that shrinks to fit loses its last row.
  clipped(control, { lifted }) {
    const now = this.placeOf(lifted.places, control);
    return now !== undefined && control.inside.some((at, axis) => at >= now[4 + axis]);
  }

  async judged(control, pointer, page, { what, when, quiet }) {
    const busy = await this.tap(control, pointer, page, what, when);
    if (!busy) return;
    if (what === 'turn') return this.judgedTurn(control, pointer, when, quiet, busy);
    // What the action carries was changed under the press: nothing is sent, and the page says so (#1334). Where nothing is sent anyway, nothing is refused.
    const [silent, unsent] = [quiet, busy].map(({ lifted }) => this.facts(lifted).action === '[]');
    if (['rows', 'other'].includes(what) && !silent && unsent && saysNote(busy.lifted, 'pageChanged')) return;
    const words = this.differing(quiet.lifted, busy.lifted).filter((word) => what !== 'other' || word === 'action');
    // `other` writes the data itself.
    const nothing = unsent && (what === 'other' || this.differing(quiet.rest, busy.lifted).length === 0);
    // The new row is one too many for the grid to sort itself, and the grid answers the press with that line (#1148).
    if (what === 'rows' && nothing && saysUnsorted(busy.lifted)) return;
    const slipped = [[quiet.down, busy.down], [busy.down, busy.lifted]].every(([one, other]) => this.differing(one, other).length === 0);
    const told = pointer === 'mouse' && (nothing || slipped) && saysNote(busy.lifted, 'pageChanged');
    if (words.length === 0 || told || (nothing && what === 'anew')) return;
    // The page must say so (#1440).
    if (nothing && this.clipped(control, busy) && saysNote(busy.lifted, 'pageChanged')) {
      this.excused += 1;
      return;
    }
    const where = nothing && busy.gone ? `, its place was pushed ${offWindow}` : '';
    this.note(control, `${nothing ? 'nothing happens' : `another ${words.join(' and ')}`}${where}`, `press, ${pointers[pointer]}, ${what} ${when}:`);
  }

  // What the press writes and sends is the same; where it writes nothing, the agent's value may stand.
  judgedTurn(control, pointer, when, quiet, busy) {
    const agent = new Map(this.turn(control.surfaceId).map(({ updateDataModel: { path, value } }) => [path, JSON.stringify(value)]));
    const [rest, wanted, got] = [quiet.rest, quiet.lifted, busy.lifted].map(({ data }) => new Map(Object.entries(data).map(([path, value]) => [path, JSON.stringify(dataValue(value))])));
    const kept = [...new Set([...wanted.keys(), ...got.keys()])].every((path) => got.get(path) === wanted.get(path)
      || (rest.get(path) === wanted.get(path) && got.get(path) === agent.get(path)));
    const same = kept && this.facts(quiet.lifted).action === this.facts(busy.lifted).action;
    if (same || saysNote(busy.lifted, 'pageChanged')) return;
    this.note(control, 'takes another part than the one that was seen', `press, ${pointers[pointer]}, turn ${when}:`);
  }

  // Two actions, and between them one more entry comes in front of all that has places. What was chosen, where the keyboard stands and what a
  // card or a tab shows is the same as on a quiet page, and so is what the second action does.
  async later(control, page) {
    this.shifted = [];
    this.wide = new Map();
    const messages = this.rows(control.surfaceId);
    if (!messages || !this.keyed(control)) return;
    for (const [type, first, second] of turns.filter(([each]) => each.test(control.type))) {
      const [quiet, busy] = [await this.twice(control, page, first, [], second), await this.twice(control, page, first, messages, second)];
      const how = `then, a finger${first.map((key) => ` and ${key}`).join('')}, rows:`;
      const chosen = shows.test(control.type) ? this.brought(quiet) : [];
      const grown = this.grown(control.surfaceId);
      const [wanted, kept] = [this.kept(quiet.look, chosen, grown, 0), this.kept(busy.look, chosen, grown, 1)];
      if (kept !== wanted) this.note(control, `${kept} instead of ${wanted}`, how);
      const words = this.differing(quiet.done, busy.done);
      if (words.length > 0) this.note(control, `${second.at(-1)} leaves another ${words.join(' and ')}`, how);
    }
  }

  async twice(control, page, first, messages, second) {
    const { rest, lines } = await this.shown('touch', page, '');
    const down = this.at({ pointer: ['down', ...control.point] }, restMicroseconds);
    const up = this.at({ pointer: ['up', ...control.point] }, tapMicroseconds);
    const [before, after] = [first, second].map((keys) => keys.flatMap((key) => [this.at({ key: key.split(' and ').reverse() }), this.check]));
    const results = await this.play([...lines, down, up, this.check, ...before, ...messages, this.check, ...after]);
    this.taps += 1;
    return { rest, look: results.at(-1 - second.length), done: results.at(-1) };
  }

  // The components that stand in the items of a List whose array `rows` gave one more entry in front.
  grown(surfaceId) {
    const components = this.components(surfaceId);
    const inside = (id) => [id, ...[components.get(id)?.child, components.get(id)?.children ?? []].flat().filter((each) => typeof each === 'string').flatMap(inside)];
    const lists = [...components.values()].filter(({ children }) => this.shifted.includes(children?.path));
    return { surfaceId, ids: new Set(lists.flatMap(({ children }) => inside(children.componentId))) };
  }

  // The item of each row, as it was numbered before `added` items came in front; a new one is below 0. Rows are told one item after the other and
  // carry no item, so a row that comes again begins the next one. Null where that does not give as many as there are: then all rows are one.
  itemsOf({ a11yRows, a11y }, slot, added) {
    const items = a11y.filter(([own, item]) => own === slot && item !== noItem).map(([, item]) => item);
    let [index, seen] = [0, new Set()];
    const places = a11yRows.filter(({ numbers }) => numbers[0] === slot).map(({ numbers: [, row, column] }) => {
      const cell = `${row} ${column}`;
      if (seen.has(cell)) [index, seen] = [index + 1, new Set()];
      seen.add(cell);
      return index;
    });
    return places.length > 0 && index + 1 === items.length ? places.map((place) => items[place] - added) : null;
  }

  // The names of what is chosen or active, and which of the texts that the first action brought are there. In a List that got a new item in front
  // each item that was there is told by itself, and what the new one brings is left out.
  kept(result, chosen, grown, added) {
    const { a11yRows, nodes } = result;
    const named = [...new Set(a11yRows.map(({ numbers }) => numbers[0]))].flatMap((slot) => {
      const rows = a11yRows.filter(({ numbers }) => numbers[0] === slot);
      const { surfaceId, componentId } = this.stepper.names.components[slot] ?? {};
      const items = surfaceId === grown.surfaceId && grown.ids.has(componentId) ? this.itemsOf(result, slot, added) : null;
      return rows.flatMap(({ numbers: [, row, , , flags], name }, at) => {
        if (!(flags & marks) || items?.[at] < 0) return [];
        const cells = rows.filter(({ numbers }, other) => numbers[1] === row && items?.[other] === items?.[at]).map((each) => each.name);
        return [`${items ? `item ${items[at]}: ` : ''}${flagNames.filter((unused, bit) => flags & marks & 2 ** bit).join(' ')} ${name || cells.join(' ')}`];
      });
    });
    const there = new Set(nodes.flatMap((node) => node.texts).map(said));
    return JSON.stringify([...named, ...chosen.filter((text) => there.has(text))]);
  }

  brought({ rest, look }) {
    const before = new Set(rest.nodes.flatMap((node) => node.texts).map(said));
    return [...new Set(look.nodes.flatMap((node) => node.texts).map(said))].filter((text) => text && !before.has(text));
  }

  // A wheel turns, then one more entry comes in front. The rule is for each part that scrolls by itself, the page or a grid: away from its
  // top, what is read stays where it is; at its very top the new entry shows and the others go down. An entry that comes into the window, as
  // in a sorted grid, has to move something: then what is below it stays, or what a finger is on or pressed last (steady.mjs, #1912).
  async read(page) {
    const surfaceId = this.stepper.names.surfaces[0];
    const scrolls = [...this.components(surfaceId).values()].filter(({ component, children }) => component === 'DataGrid' || (component === 'List' && Array.isArray(children)));
    const messages = this.rows(surfaceId);
    if (scrolls.length === 0 || !messages) return;
    const rest = await this.fresh('touch', page);
    const [before] = await this.play(this.wheel({ point: middle }, readStep));
    const paged = this.travels([rest, before]).some(Boolean);
    const turned = this.firstRow(rest) !== this.firstRow(before) && !this.inItems(before);
    if (!paged && !turned) return;
    const [after] = await this.play([...messages, this.check]);
    const [step] = this.travels([before, after]);
    const [{ id, component: type }] = scrolls;
    const how = 'read: a page scrolled by the wheel, rows:';
    const lower = belowNew(before, after, isNew);
    if (paged && lower === null && step) this.note({ id, type }, `what stands there moves by ${-step} px`, how);
    if (paged && lower) this.note({ id, type }, `what is below the new entry moves by ${lower} px`, how);
    const [was, now] = [before, after].map((result) => this.firstRow(result));
    if (turned && was !== now) this.note({ id, type }, `${now} is the first row instead of ${was}`, how);
    await this.touched(page, { id, type }, messages, before);
    if (paged || turned) await this.held(page, { id, type }, messages, { paged, turned });
  }

  // The same with a finger on the first and on the last text in the window, and after a tap there that sent an action, whose answer this may be:
  // it stays. In a grid that is the row, elsewhere the component. Not in a chart: it sets its labels anew, and none of them has a place.
  async touched(page, list, messages, rest) {
    const once = ({ text }, index, all) => all.filter((each) => each.text === text).length === 1;
    const texts = this.plain(rest).filter(once).sort((one, other) => one.top - other.top);
    for (const at of new Set([texts[0], texts.at(-1)])) for (const lifts of at ? [false, true] : []) {
      const point = [at.left + Math.min(at.width, short.length) / 2, at.top + at.height / 2].map(Math.floor);
      await this.fresh('touch', page);
      await this.play(this.wheel({ point: middle }, readStep));
      const up = lifts ? [this.at({ pointer: ['up', ...point] }, tapMicroseconds)] : [];
      const [before] = await this.play([this.at({ pointer: ['down', ...point] }, restMicroseconds), ...up, this.check]);
      const text = under(before, point); // a tap on a header changes its words, a tap that opens something puts others there
      if (!text || text.top !== at.top || (lifts && JSON.parse(this.facts(before).action).length === 0)) continue;
      const [after] = await this.play([...messages, this.check]);
      if (lifts && madeRoom(text, before, after, isNew)) continue;
      const way = moved(text, before, after);
      const how = `read: a finger ${lifts ? 'tapped' : 'is on'} ${JSON.stringify(text.text)} of a page scrolled by the wheel, rows:`;
      if (way !== 0 && !this.rests(point, before, after)) this.note(list, way === null ? 'it is gone' : `it moves by ${way} px`, how);
    }
  }

  // The texts in the window that no chart drew.
  plain(result) {
    return standing(result).filter(({ owner }) => !drawn.test(this.typeOf(result.a11y[owner]?.[0])));
  }

  // Whether the smallest component at a point stands there still. The rows of a grid are no components.
  rests([left, top], before, after) {
    const around = before.places.filter(([, , x, y, width, height]) => left >= x && left < x + width && top >= y && top < y + height);
    if (around.length === 0) return false;
    const [slot, item, ...place] = around.reduce((least, each) => (each[4] * each[5] <= least[4] * least[5] ? each : least));
    return this.typeOf(slot) !== 'DataGrid' && after.places.some(([own, each, x, y]) => own === slot && each === item && x === place[0] && y === place[1]);
  }

  // At the very top too what a finger is on stays, and the top of the page goes up for it. Where it is on no text, the smallest component there
  // stays, or the page as a whole. A page that has no room to scroll cannot do that.
  async held(page, list, messages, { paged, turned }) {
    await this.fresh('touch', page);
    const [before] = await this.play([this.at({ pointer: ['down', ...middle] }, restMicroseconds), this.check]);
    const [after] = await this.play([...messages, this.check]);
    const [step] = this.travels([before, after]);
    const how = 'held: a finger is down at the top of the page, rows:';
    const text = this.plain(before).findLast((each) => holds(each, middle));
    const way = text ? moved(text, before, after) : -step;
    const on = text ? JSON.stringify(text.text) : 'what stands there';
    if (paged && way !== 0 && !this.rests(middle, before, after)) this.note(list, way === null ? `${on} is gone` : `${on} moves by ${way} px`, how);
    const [was, now] = [before, after].map((result) => this.firstRow(result));
    if (turned && was !== now) this.note(list, `${now} is the first row instead of ${was}`, how);
  }

  // A grid in an item of a List: a new item in front brings a grid of its own, and the first row is one of that.
  inItems({ a11yRows, places }) {
    const slot = a11yRows.find(({ name }) => name)?.numbers[0];
    return places.some(([own, item]) => own === slot && item !== noItem);
  }

  firstRow({ a11yRows }) {
    return a11yRows.find(({ name }) => name)?.name ?? '';
  }

  fieldOf(control, result) {
    const at = result.a11y.findIndex(([slot]) => slot === control.slot);
    return { text: result.nodes[at]?.texts[1] ?? null, caret: result.edit?.selection[1] ?? null };
  }

  pathOf({ surfaceId, id }) {
    const path = this.components(surfaceId).get(id)?.value?.['@path'];
    return path?.startsWith('/') ? path : null;
  }

  async typed(control, page, between) {
    await this.fresh('touch', page);
    await this.play([this.at({ pointer: ['down', ...control.point] }, restMicroseconds), this.at({ pointer: ['up', ...control.point] }, tapMicroseconds), this.check]);
    const [first] = await this.play([this.at({ type: '1' }), this.check]);
    const before = this.fieldOf(control, first);
    const message = between(before);
    const [written] = message.length > 0 ? await this.play(message) : [first];
    const [second] = await this.play([this.at({ type: '2' }), this.check]);
    return { before, written: this.fieldOf(control, written), after: this.fieldOf(control, second) };
  }

  async letters(control, page) {
    const quiet = await this.typed(control, page, () => []);
    if (quiet.after.caret === null || quiet.after.text === quiet.before.text) return;
    this.fields += 1;
    const same = ({ after }) => JSON.stringify(after);
    const front = this.front(control.surfaceId);
    const pushed = front ? await this.typed(control, page, () => [...front, this.check]) : quiet;
    if (same(quiet) !== same(pushed)) this.note(control, `leaves ${same(pushed)}, on a quiet page ${same(quiet)}`, 'letters: a text that pushes the field between two letters');
    const path = this.pathOf(control);
    if (!path) return;
    const surfaceId = control.surfaceId;
    const busy = await this.typed(control, page, ({ text }) => [{ version, updateDataModel: { surfaceId, path, value: `${word}${text}` } }, this.check]);
    if (busy.written.text !== `${word}${busy.before.text}`) return;
    const wanted = `${word}${quiet.after.text}`;
    if (busy.after.text !== wanted) this.note(control, `leaves ${JSON.stringify(busy.after.text)}, wanted ${JSON.stringify(wanted)}`, 'letters: the agent writes a word in front of the text between two letters');
  }

  frame() {
    const started = this.started();
    return this.at({ frame: started + Math.round((this.time + glideMicroseconds) / 1000) }, glideMicroseconds);
  }

  async flick(page, surfaceId, text) {
    await this.fresh('touch', page);
    const [x, y] = middle;
    const down = this.at({ pointer: ['down', x, y] }, restMicroseconds);
    const path = Array.from({ length: flickMoves }, (unused, index) => this.at({ pointer: ['move', x, y - (index + 1) * flickStep] }));
    const up = this.at({ pointer: ['up', x, y - flickMoves * flickStep] });
    const drawn = await this.play([down, ...path, up, ...(text ? this.front(surfaceId) : []), this.frame(), this.check]);
    return [...drawn, ...await this.play(Array.from({ length: glideFrames }, () => [this.frame(), this.check]).flat())];
  }

  // How far the page moves up from each picture to the next, by a target that both show; null when they share none.
  travels(pictures) {
    return pictures.slice(1).map(({ places }, index) => {
      // A DataGrid has two places, its rows and all of it: the first of each name counts in both pictures.
      const tops = new Map(places.map(([slot, item, , top]) => [`${slot} ${item}`, top]).reverse());
      const same = pictures[index].places.find(([slot, item]) => tops.has(`${slot} ${item}`));
      return same ? same[3] - tops.get(`${same[0]} ${same[1]}`) : null;
    });
  }

  async glide(page) {
    const surfaceId = this.stepper.names.surfaces[0];
    if (!this.root(surfaceId)) return;
    const quiet = this.travels(await this.flick(page, surfaceId, null));
    const far = (steps, others) => steps.reduce((sum, step, index) => sum + (step === null || others[index] === null ? 0 : step), 0);
    if (far(quiet, quiet) <= glideSlack) return;
    this.glides += 1;
    const busy = this.travels(await this.flick(page, surfaceId, long));
    const [wanted, glided] = [far(quiet, busy), far(busy, quiet)];
    if (glided < wanted - glideSlack) this.note({ id: 'root', type: 'page' }, `glides ${glided} px further, on a quiet page ${wanted}`, 'glide: a page the agent writes into');
  }

  chosen(rest) {
    this.resting = rest.places;
    this.messages = [...this.stepper.messages];
    return super.chosen(rest);
  }

  note(control, problem, how) {
    const entry = known.find(({ covers }) => covers(control, `${how} ${problem}`));
    if (entry) this.known.add(known.indexOf(entry));
    else this.findings.set(control.id, (this.findings.get(control.id) ?? new Set()).add(`${how} ${problem}`));
  }
}

// The openings a pull request plays: `watched`, and the scenarios it adds or changes.
function openingsSince(root, base) {
  const list = execFileSync('git', ['diff', '--name-only', '--diff-filter=AMR', base, 'HEAD', '--', 'scenarios/*.jsonl'], { cwd: root, encoding: 'utf8' });
  return [...new Set([...watched, ...list.split('\n').filter(Boolean)])].map((file) => join(root, file));
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/both');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const enums = sdkEnums(root);
  const chosen = options.since ? openingsSince(root, options.since)
    : [...new Set([...everyOpening(root, options.matrix), ...watched.map((file) => join(root, file))])];
  const files = options.files.length ? options.files : chosen;
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, enums, file.replace(`${root}/`, ''), file, options, Both));
  writeFileSync(join(out, 'both.json'), `${JSON.stringify(results, null, 1)}\n`);
  for (const { name, findings } of results) for (const finding of findings) console.log(`${name}: both_at_once: ${finding}`);
  const sum = (word) => results.reduce((total, each) => total + each[word], 0);
  const bad = results.filter((each) => each.findings.length > 0).length;
  const used = new Set(results.flatMap((each) => each.known));
  const met = new Set(results.filter(({ name }) => watched.includes(name)).flatMap((each) => each.known));
  const stale = options.files.length ? [] : known.map((entry, index) => index).filter((index) => !met.has(index));
  let red = 0;
  for (const index of stale) {
    const [{ issue }, elsewhere] = [known[index], results.find((each) => each.known.includes(index))];
    if (!elsewhere) red += tellStale([`both_at_once: fixed: remove the entry of #${issue} from known in tools/scenario/explore/both.mjs`]);
    else {
      console.log(`both_at_once: add ${elsewhere.name} to watched in tools/scenario/explore/both.mjs: no watched opening meets #${issue}, so a later pull request would call its entry stale`);
      red += 1;
    }
  }
  console.log(`both_at_once: ${sum('pressed')} controls tapped, ${sum('doubles')} double presses on a row that went, ${sum('fields')} fields typed into and ${sum('glides')} glides while the agent writes, ${sum('excused')} presses that did nothing excused because the point fell off a shrunk control, of ${files.length} openings; ${bad} fail, known ${[...new Set([...used].map((index) => `#${known[index].issue}`))].join(' ') || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || red > 0 || sum('pressed') === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`both_at_once: ${error.message}`);
    process.exit(2);
  });
}
