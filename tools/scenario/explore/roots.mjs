// tools/scenario/explore/roots.mjs, rule all_in_reach (#1611): what stands at the end of a page can be reached, whatever components hold it.
// Every component that takes children (catalogs/, with the uses of settings_base.mjs) holds more of them than the window of a small phone
// (320 x 480) shows: as the root of the page, as a part with a weight in a Column, and inside every component that can hold any other. The last
// child must come into sight whole by the wheel and by a finger that swipes up, both on an entry in sight; Tab must reach it too where the
// component is not nested. The nested ones are shown once more in a low window (240) with text at 200 %. `fits` names what is not meant to
// scroll, each with its reason.
//
// Rule room_filled (#1663): a List with a weight, in a Column with a Button after it, takes the room of the page. The Column stands in every component
// of `given`, alone and one inside the other, as the page and with a weight in a Column.
//
// RUNNER=... node roots.mjs [--jobs N] [--out DIR] [Component ...]
// The last line says how much was judged; nothing at all fails. Writes OUT/roots.json and exits 1 on a finding or a line of `fits` or `known`
// that nothing needs any more.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { matrixIds } from './play.mjs';
import { pool } from './reach.mjs';
import { bases } from './settings_base.mjs';
import { componentsOf } from './settings.mjs';
import { tellStale } from './stale.mjs';
import { Stepper } from './stepper.mjs';

const width = 320;
// In the low window an entry with its label is higher than the place of a Modal, so a part as high as a finger's target is enough there.
const windows = { usual: { height: 480, scale: 100, part: Infinity }, low: { height: 240, scale: 200, part: 44 } };
const count = 24;
const tries = 40;
const tabs = 40;
const rest = 1000000;
const step = 16000;
// No page, or one that has another way to its last part; not judged, each with its reason.
const fits = {
  Row: 'lays its children side by side; what is too wide scrolls sideways. It holds the others',
  NavBar: 'shares its width among a few entries',
  Button: 'holds a label',
  HistoryButton: 'holds a label',
  Tooltip: 'wraps one control',
  LineChart: 'its children are series of values, not parts of a page; it draws into the height it has',
  BarChart: 'as LineChart',
  ScatterChart: 'as LineChart',
  SplitBar: 'its children are the shares of one bar, at most 8; what is more is left out',
  DataGrid: 'its children are columns, and it scrolls its rows itself',
  Dock: 'gives each content the space of its group and scrolls nothing itself: the content does (docs/catalogs/dock.md)',
  Select: 'opens a list of its own over the page, which scrolls by itself; many.mjs plays it with 40 entries (#1556)',
  AutoComplete: 'as Select',
  Menu: 'as Select',
  ContextMenu: 'as Select',
};
const known = [
  { names: ['Tabs'], holder: 'Modal', issue: '#1731' },
  { names: ['Tabs'], holder: 'Sheet', issue: '#1731' },
];

const overlays = ['Modal'];
// These give their whole place to one child.
const given = ['Card', 'Tabs', 'NavHost'];
const wide = ['Row'];

const act = { event: { name: 'go' } };
const button = (id) => [{ id, component: 'Button', child: `${id}t`, action: act }, { id: `${id}t`, component: 'Text', text: `Entry ${id}` }];
const entries = Array.from({ length: count }, (_, index) => `e${index}`);
const last = entries.at(-1);

// The children of a use, many times over: its own last child where the component asks for a kind, else Buttons.
function highPage(name) {
  const { x, also = [], data = {} } = bases[name];
  const pattern = Array.isArray(x.children) ? also.find((each) => each.id === x.children.at(-1)) : null;
  const plain = !pattern || pattern.component === 'Text' || pattern.component === 'Column';
  const { children: under, ...one } = pattern ?? {};
  const made = entries.flatMap((id) => (plain ? button(id) : [{ ...one, id, ...(pattern.label ? { label: `Entry ${id}` } : {}), ...(pattern.title ? { title: `Entry ${id}` } : {}),
    ...(pattern.key ? { key: id } : {}), ...(pattern.child ? { child: `${id}c` } : {}) }, ...(pattern.child ? button(`${id}c`) : [])]));
  const column = { id: 'inner', component: 'Column', children: entries };
  if (['Dialog', 'Sheet', 'Popover'].includes(name)) return { x: { ...x, children: [...x.children.slice(0, -1), 'inner'] }, parts: [...also, column, ...made], data };
  if (x.routes) return { x: { ...x, routes: [data.route], children: ['inner'] }, parts: [column, ...made], data };
  if (name === 'ListDetail') return { x: { ...x, children: ['inner'] }, parts: [column, ...made], data };
  if (x.children) return { x: { ...x, children: entries }, parts: made, data };
  if (x.tabs) return { x: { tabs: [{ title: 'First', child: 'inner' }] }, parts: [column, ...made], data };
  if (x.content) return { x: { ...x, content: 'inner' }, parts: [...also.filter((each) => each.id === x.trigger), column, ...made], data };
  return { x: { ...x, child: 'inner' }, parts: [column, ...made], data };
}

// One child in a component that can hold any other, else null: in its only place, among its children, or in an entry of its own that takes a child.
function around(name, child) {
  const { x, also = [], data = {} } = bases[name];
  const pattern = Array.isArray(x.children) ? also.find((each) => each.id === x.children.at(-1)) : null;
  if (x.layout) return null;
  if (x.routes) return { x: { ...x, routes: [data.route], children: [child] }, parts: [], data };
  if (pattern?.child) return { x: { ...x, children: ['held'] }, parts: [{ ...pattern, id: 'held', child }], data };
  if (pattern && !['Text', 'Column'].includes(pattern.component)) return null;
  if (x.children) return { x: { ...x, children: [child] }, parts: [], data };
  if (x.tabs) return { x: { tabs: [{ title: 'First', child }] }, parts: [], data };
  if (x.content) return { x: { ...x, content: child }, parts: also.filter((each) => each.id === x.trigger), data };
  return x.child ? { x: { ...x, child }, parts: [], data } : null;
}

const holderText = (holder) => ({ root: 'as the root', weight: 'with a weight in a Column' }[holder] ?? `inside a ${holder} that is the root`);

function linesOf(all, { name, holder, size }) {
  const { x, parts, data } = highPage(name);
  const { weight, ...own } = x;
  const nested = !['root', 'weight'].includes(holder);
  const id = holder === 'root' ? 'root' : 'x';
  const held = nested ? around(holder, 'x') : { x: { children: ['x'] }, parts: [], data: {} };
  const outer = holder === 'root' ? [] : [{ ...held.x, id: 'root', component: nested ? holder : 'Column' }, ...held.parts];
  const page = [...outer, { ...own, id, component: name, ...(holder === 'weight' ? { weight: 1 } : {}) }, ...parts].map((each) => {
    const owner = all.find((other) => other.name === each.component);
    return owner.pack === 'basic' ? each : { ...each, '@catalogId': owner.catalog };
  });
  const basic = all.find((each) => each.pack === 'basic').catalog;
  const trigger = bases[name].x.trigger ?? (nested ? bases[holder].x.trigger : null);
  const open = trigger ? [{ pointer: ['down', 20, 12], time: 2 * step }, { pointer: ['up', 20, 12], time: 3 * step }] : [];
  const { height, scale } = windows[size];
  return [{ viewport: [width, height] }, ...(scale === 100 ? [] : [{ preferences: { textScale: scale } }]),
    { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } }, { version: '1.0', updateDataModel: { surfaceId: 'main', value: { ...held.data, ...data } } },
    { version: '1.0', updateComponents: { surfaceId: 'main', components: page } }, { frame: true, time: step }, ...open];
}

const check = { expect: {} };

class Page {
  constructor(context, all, each) {
    this.stepper = new Stepper(context);
    Object.assign(this, windows[each.size]);
    this.lines = [{ scenario: { pointer: 'touch' } }, ...linesOf(all, each)];
    this.time = 4 * step;
  }

  at(line, wait = step) {
    this.time += wait;
    return { ...line, time: this.time };
  }

  async play(...lines) {
    this.lines.push(...lines, check);
    const { result } = await this.stepper.advance(this.lines);
    const slots = this.stepper.names.components.flatMap((each, slot) => ([last, `${last}c`, `${last}t`].includes(each?.componentId) ? [slot] : []));
    const boxes = result.a11y.flatMap(([slot], index) => (slots.includes(slot) ? [{ all: result.nodes[index].numbers, seen: result.seen[index] }] : []));
    this.whole = boxes.length > 0 && boxes.every(({ all, seen }) => all[4] > 0 && all[5] > 0 && all[6] === 0 && seen[3] >= Math.min(all[5], this.part) && seen[1] >= 0 && seen[1] + seen[3] <= this.height);
    this.aim = this.aimed(result);
    this.known = boxes.length > 0;
    this.focus = slots.includes(result.focus?.[0]);
    const held = result.a11y.findIndex(([slot, item]) => slot === result.focus?.[0] && item === result.focus?.[1]);
    this.held = this.focus && held >= 0 && result.seen[held][3] === result.nodes[held].numbers[5];
    this.control = this.control || result.targets.some(([slot]) => slots.includes(slot));
    return this;
  }

  // the middle of the entry of which most is in sight, the one nearest to the middle of the window, so that no narrow panel or list is missed
  aimed(result) {
    const ids = this.stepper.names.components.map((each) => entries.some((id) => [id, `${id}c`, `${id}t`].includes(each?.componentId)));
    const spots = result.a11y.flatMap(([slot], index) => {
      const [left, top, across, down] = result.seen[index];
      const first = Math.max(0, top);
      const room = Math.min(this.height, top + down) - first;
      const spot = { left: Math.round(left + across / 2), top: Math.round(first + room / 2), part: room / result.nodes[index].numbers[5] };
      return ids[slot] && room > 0 && spot.left > 0 && spot.left < width ? [spot] : [];
    });
    const off = (spot) => Math.abs(spot.top - this.height / 2);
    const [best] = spots.sort((one, two) => two.part - one.part || off(one) - off(two));
    return best ? [best.left, best.top] : this.aim ?? [width / 2, Math.round(this.height / 2)];
  }
}

const ways = {
  wheel: async (page) => {
    for (let turn = 0; turn < tries && !page.whole; turn += 1) await page.play(page.at({ scroll: [...page.aim, 400] }, rest));
    return page.whole;
  },
  finger: async (page) => {
    for (let turn = 0; turn < tries && !page.whole; turn += 1) {
      const [left, top] = page.aim;
      const down = page.at({ pointer: ['down', left, top] }, rest);
      const path = [0.8, 0.6, 0.4, 0.2, 0.1].map((part) => page.at({ pointer: ['move', left, Math.max(1, Math.round(top * part))] }));
      await page.play(down, ...path, page.at({ pointer: ['up', left, Math.max(1, Math.round(top * 0.1))] }, rest));
    }
    return page.whole;
  },
  Tab: async (page) => {
    for (let turn = 0; turn < tabs && !page.focus; turn += 1) await page.play(page.at({ key: 'Tab' }));
    for (let turn = 0; turn < tabs && !page.focus; turn += 1) await page.play(page.at({ key: 'ArrowDown' }));
    return page.focus ? page.held : !page.control;
  },
};

async function judge(context, all, each) {
  const { name, holder, size } = each;
  const findings = [];
  let high = false;
  for (const [way, reaches] of Object.entries(ways).filter(([way]) => way !== 'Tab' || ['root', 'weight'].includes(holder))) {
    const page = new Page({ ...context, out: join(context.out, `${name}-${holder}-${size}-${way}`) }, all, each);
    await page.play();
    high = high || !page.whole;
    if (!(await reaches(page))) findings.push(way);
    await page.stepper.close();
  }
  return { name, holder, size, high, findings };
}

const slotOf = (page, id) => page.stepper.names.components.findIndex((each) => each?.componentId === id);

function roomLines(all, { outer, inner, holder }) {
  const wide = around(outer, inner ? 'y' : 'panel');
  const deep = inner ? around(inner, 'panel') : null;
  const catalogOf = (name) => all.find((each) => each.name === name).catalog;
  const part = (name, own) => ({ component: name, '@catalogId': catalogOf(name), ...own });
  const page = [...(holder === 'weight' ? [{ id: 'root', component: 'Column', children: ['x'] }] : []), part(outer, { ...wide.x, id: holder === 'weight' ? 'x' : 'root', ...(holder === 'weight' ? { weight: 1 } : {}) }), ...wide.parts,
    ...(deep ? [part(inner, { ...deep.x, id: 'y' }), ...deep.parts] : []), { id: 'panel', component: 'Column', children: ['list', 'foot'] },
    { id: 'list', component: 'List', weight: 1, accessibility: { label: 'Entries' }, children: ['line'] }, { id: 'line', component: 'Text', text: 'Line' }, ...button('foot')];
  return [{ viewport: [width, windows.usual.height] }, { version: '1.0', createSurface: { surfaceId: 'main', catalogId: catalogOf('Column') } },
    { version: '1.0', updateDataModel: { surfaceId: 'main', value: { ...wide.data, ...deep?.data } } }, { version: '1.0', updateComponents: { surfaceId: 'main', components: page } }, { frame: true, time: step }];
}

async function filled(context, all, each) {
  const page = { stepper: new Stepper({ ...context, out: join(context.out, `room-${each.outer}-${each.inner ?? 'alone'}-${each.holder}`) }) };
  const { result } = await page.stepper.advance([{ scenario: { pointer: 'touch' } }, ...roomLines(all, each), check]);
  const slot = slotOf(page, 'list');
  const height = result.nodes[result.a11y.findIndex(([own]) => own === slot)]?.numbers[5] ?? 0;
  await page.stepper.close();
  return height > windows.usual.height / 2 ? [] : [`FAIL room_filled: a List with a weight in a ${[each.inner, each.outer].filter(Boolean).join(' in a ')} ${holderText(each.holder)} is ${height} px high in a window of ${windows.usual.height}`];
}

async function main() {
  const root = fileURLToPath(new URL('../../..', import.meta.url));
  const args = process.argv.slice(2);
  const named = args.filter((each, index) => !each.startsWith('--') && !args[index - 1]?.startsWith('--'));
  const value = (flag, other) => (args.includes(flag) ? args[args.indexOf(flag) + 1] : other);
  const out = value('--out', process.env.OUT ?? join(root, 'buck-out/explore/roots'));
  const catalogs = loadCatalogs(root);
  const context = { root, out, runner: process.env.RUNNER, table: { ...loadTable(join(root, 'records/records.tsv')), catalogs }, ids: matrixIds(root, 'ant-light-touch') };
  const all = componentsOf(catalogs, root);
  const holds = (name) => ['children', 'child', 'content', 'tabs'].some((key) => bases[name].x[key] !== undefined) && !bases[name].under;
  const names = all.map((each) => each.name).filter((name) => holds(name) && fits[name] === undefined && (named.length === 0 || named.includes(name)));
  const excused = known.filter((each) => !each.holder).flatMap((each) => each.names);
  const outers = all.map((each) => each.name).filter((name) => holds(name) && (fits[name] === undefined || wide.includes(name)) && !excused.includes(name) && around(name, 'x'));
  const inners = names.filter((name) => !excused.includes(name) && !overlays.includes(name));
  const cases = [...names.flatMap((name) => ['root', 'weight'].map((holder) => ({ name, holder, size: 'usual' }))),
    ...inners.flatMap((name) => outers.flatMap((holder) => Object.keys(windows).map((size) => ({ name, holder, size }))))];
  mkdirSync(out, { recursive: true });
  const results = await pool(cases, Number(value('--jobs', 8)), (each) => judge(context, all, each).catch((error) => ({ ...each, high: true, findings: [String(error.message).slice(0, 300)] })));
  writeFileSync(join(out, 'roots.json'), `${JSON.stringify(results, null, 2)}\n`);
  const excuses = (each, { name, holder }) => each.names.includes(name) && (each.holder ?? holder) === holder;
  const issueOf = (result) => known.find((each) => excuses(each, result))?.issue;
  const wrong = results.filter(({ high, findings }) => !high || findings.length > 0);
  for (const each of wrong) {
    const { name, holder, size, high, findings } = each;
    const told = high ? `its last child is not reached by ${findings.join(', ')}` : 'its page is not higher than the window, so nothing was judged';
    console.log(`${issueOf(each) ? `known ${issueOf(each)}` : 'FAIL'} all_in_reach: ${name} ${holderText(holder)}${size === 'low' ? ', low window, text at 200 %' : ''}: ${told}`);
  }
  const rooms = named.length > 0 ? [] : given.flatMap((outer) => [undefined, ...given].flatMap((inner) => ['root', 'weight'].map((holder) => ({ outer, inner, holder }))));
  const empty = (await pool(rooms, Number(value('--jobs', 8)), (each) => filled(context, all, each))).flat();
  for (const line of empty) console.log(line);
  const gone = Object.keys(fits).filter((name) => !all.some((each) => each.name === name) || !holds(name));
  const cured = named.length > 0 ? [] : known.flatMap((line) => line.names.filter((name) => !wrong.some((each) => each.name === name && excuses(line, each))));
  for (const name of gone) console.log(`FAIL all_in_reach: ${name} takes no children any more: remove it from fits in tools/scenario/explore/roots.mjs`);
  const stale = tellStale(cured.map((name) => `all_in_reach: fixed: remove ${name} from known in tools/scenario/explore/roots.mjs`));
  const open = wrong.filter(issueOf).length;
  const failed = wrong.length - open + gone.length + stale + empty.length;
  console.log(`room_filled: ${rooms.length} pages, ${empty.length} fail`);
  console.log(`all_in_reach: ${results.length} pages of ${names.length} components, ${results.length - wrong.length} reached by wheel, finger and Tab, ${open} known, ${Object.keys(fits).length} components not judged; ${failed} fail`);
  process.exitCode = failed > 0 || results.length === 0 ? 1 : 0;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`roots: ${error.message}`);
    process.exit(2);
  });
}
