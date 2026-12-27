// tools/scenario/explore/rows.mjs, rule rows (review 28): a component in another place than in its own scenario. The page of a scenario is made
// the rows of a short List with rows before and after (its root's children, one row each), and each component is then tried there: scrolled so
// that the List cuts it at its upper and at its lower edge, pressed, opened by the data where its `open` is bound, and scrolled out of sight.
// The rules of tools/scenario/invariants judge every frame, and two more: a press does not move what was pressed (#1551), and opening does not
// move the List (#1539).
//
// RUNNER=... node rows.mjs [--jobs N] [--out DIR] [SCENARIO.jsonl ...]     (default: for each component type, the first scenarios that have it)
// Known findings stand in `known` below with their issue. Exit 1 on a finding.
import { mkdirSync } from 'node:fs';
import { join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';
import { invariantDetail } from '../js/invariants.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { defaultScenarios, openingOf, pool } from './reach.mjs';
import { Stepper } from './stepper.mjs';
import { tellStale } from './stale.mjs';
import { contextOf } from './ux_session.mjs';

const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const viewport = [360, 480];
const stepMicroseconds = 16000;
const perType = 2; // scenarios for each component type: a second one shows it with other properties
const rowsBefore = 2;
const opensAsRow = new Set(['Dialog', 'Sheet', 'Drawer', 'Toast']);
const rowsAfter = 12;
const none = 4294967295;
// What is not a thing of its own in a row: the page, text, and the parts of another component.
const notTried = new Set(['Column', 'Row', 'List', 'Card', 'Text', 'Divider', 'Icon', 'SelectOption', 'MenuItem', 'TreeItem', 'TimelineItem', 'DataColumn',
  'DescriptionItem', 'NavItem', 'Series', 'ProductTile', 'CartLine', 'FormItem']);
// A press that may move what was pressed: into a field, whose caret is brought into view, and one that turns the page to something else.
const mayMove = new Set(['TextField', 'MoneyInput', 'AutoComplete', 'Select', 'DateTimeInput', 'DateRangePicker', 'NavBar', 'NavigationRail', 'Drawer',
  'Breadcrumb', 'Steps', 'Tabs']);

const known = [
  { issue: 1547, rule: 'list_moves', type: 'DateRangePicker' }, // the calendar is a part of the row, which grows and moves the rows below
  // the line of the error in the list above the form goes with the error: the ticked list keeps it in its place
  { issue: 1559, rule: 'press_moves', type: 'CheckBox', id: 'agree' },
];
// What this sweep makes by itself: a List as a row of the List is longer than what is around it, and a control that a scroll step left half out
// of sight is small for as long as it is.
const own = (finding) => (finding.rule === 'scroll_inside' && finding.type === 'List') || (finding.rule === 'target_size' && finding.text.startsWith('scrolled'));

const componentsOf = (messages) => messages.flatMap((message) => message.createSurface?.components ?? message.updateComponents?.components ?? []);

// The opening's messages with the root's children as rows of a List, or null where the page has no such shape.
function asRows(messages) {
  const all = componentsOf(messages);
  const root = all.find((part) => part.id === 'root');
  if (!root) return null;
  const inner = ['Column', 'List'].includes(root.component) && Array.isArray(root.children) ? root.children : null;
  const filler = (at) => ({ id: `row_filler_${at}`, component: 'Text', '@catalogId': basic, text: `Row ${at}` });
  const before = Array.from({ length: rowsBefore }, (_, at) => filler(at));
  const after = Array.from({ length: rowsAfter }, (_, at) => filler(rowsBefore + at));
  // what the data opens is a row itself, wherever the page had it (#1539)
  const lifted = all.filter((part) => opensAsRow.has(part.component) && part.id !== 'root' && !inner?.includes(part.id)).map((part) => part.id);
  const rows = [...before.map(({ id }) => id), ...(inner ?? ['row_page']), ...lifted, ...after.map(({ id }) => id)];
  const without = (part) => (Array.isArray(part.children) && part.children.some((id) => lifted.includes(id))
    ? { ...part, children: part.children.filter((id) => !lifted.includes(id)) } : part);
  const page = [
    { id: 'root', component: 'Column', '@catalogId': basic, children: ['row_list', 'row_rest'] },
    { id: 'row_list', component: 'List', '@catalogId': basic, weight: 1, children: rows },
    { id: 'row_rest', component: 'Column', '@catalogId': basic, weight: 2, children: [] },
    ...before, ...after,
  ];
  const renamed = (part) => {
    if (part.id !== 'root') return without(part);
    return inner ? null : { ...without(part), id: 'row_page' };
  };
  const rewrite = (components) => [...components.map(renamed).filter(Boolean), ...(components.some(({ id }) => id === 'root') ? page : [])];
  return messages.map((message) => {
    if (message.createSurface?.components) return { ...message, createSurface: { ...message.createSurface, components: rewrite(message.createSurface.components) } };
    if (message.updateComponents) return { ...message, updateComponents: { ...message.updateComponents, components: rewrite(message.updateComponents.components) } };
    return message;
  });
}

function pageOf(opening) {
  const messages = opening.lines.flatMap((line) => {
    if (line.agent === 'start') return createAgent(opening.header.agent).start();
    return line.version === undefined ? [] : [line];
  });
  const rows = asRows(messages);
  if (!rows) return null;
  const others = opening.lines.filter((line) => line.version === undefined && !line.viewport && line.agent === undefined);
  const { agent, ...header } = opening.header;
  return { lines: [{ scenario: header }, { viewport }, ...rows, ...others], components: componentsOf(messages), surfaceId: messages.find((each) => each.createSurface)?.createSurface.surfaceId };
}

class Rows {
  constructor(context, page, time) {
    Object.assign(this, { context, page, time, findings: new Map(), tried: 0 });
  }

  async start() {
    await this.stepper?.close();
    this.stepper = new Stepper(this.context);
    this.lines = [...this.page.lines];
    await this.play('as it opens', null, []);
  }

  idOf(slot) {
    return slot === none ? null : this.stepper.names.components[slot]?.componentId;
  }

  async play(when, id, inputs) {
    for (const input of inputs) this.lines.push({ ...input, time: (this.time += stepMicroseconds) });
    this.lines.push({ expect: {} });
    const { result, findings } = await this.stepper.advance(this.lines);
    this.now = result;
    for (const finding of findings) {
      const at = this.idOf(finding.slot);
      const type = this.page.components.find((part) => part.id === at)?.component ?? 'List';
      this.found(finding.rule, type, at, `${when}${id ? ` of ${id}` : ''}: ${invariantDetail(finding)}`);
    }
  }

  found(rule, type, id, text) {
    const key = `${rule} ${type}`;
    if (!this.findings.has(key)) this.findings.set(key, { rule, type, id, text });
  }

  // the component and every component under it
  family(id) {
    const found = new Set([id]);
    const known = new Map(this.page.components.map((part) => [part.id, part]));
    const walk = (value) => {
      if (typeof value === 'string' && known.has(value) && !found.has(value)) {
        found.add(value);
        walk(known.get(value));
      } else if (value !== null && typeof value === 'object') Object.values(value).forEach(walk);
    };
    walk({ ...known.get(id), id: undefined });
    return found;
  }

  // [left, top, width, height] around what is drawn of a component and its parts now, or null when nothing is
  box(id) {
    const family = id === 'row_list' ? new Set([id]) : this.family(id);
    const boxes = [
      ...this.now.places.map(([slot, , left, top, width, height, hidden]) => [slot, left, top, width, height, hidden]),
      ...this.now.a11y.map(([slot], index) => [slot, ...(this.now.nodes[index]?.numbers.slice(2) ?? [0, 0, 0, 0, 1])]),
    ].filter(([slot, , , width, height, hidden]) => family.has(this.idOf(slot)) && hidden === 0 && width > 0 && height > 0);
    if (boxes.length === 0) return null;
    const left = Math.min(...boxes.map((each) => each[1]));
    const top = Math.min(...boxes.map((each) => each[2]));
    return [left, top, Math.max(...boxes.map((each) => each[1] + each[3])) - left, Math.max(...boxes.map((each) => each[2] + each[4])) - top];
  }

  // a field with its panel is two places of one component and item: it is scrolled and pressed by its own nodes, not by all that is in it
  ownBox(id) {
    const items = this.now.places.filter(([slot, , , , , , hidden]) => this.idOf(slot) === id && hidden === 0).map(([, item]) => item);
    if (new Set(items).size === items.length) return this.box(id);
    const boxes = this.now.a11y.map(([slot], index) => [slot, ...(this.now.nodes[index]?.numbers.slice(2) ?? [0, 0, 0, 0, 1])])
      .filter(([slot, , , width, height, hidden]) => this.idOf(slot) === id && hidden === 0 && width > 0 && height > 0);
    if (boxes.length === 0) return this.box(id);
    const left = Math.min(...boxes.map((each) => each[1]));
    const top = Math.min(...boxes.map((each) => each[2]));
    return [left, top, Math.max(...boxes.map((each) => each[1] + each[3])) - left, Math.max(...boxes.map((each) => each[2] + each[4])) - top];
  }

  async scrollTo(id, edge) {
    if (!this.box(id)) await this.play('scrolled into the List', id, [{ scroll: [viewport[0] / 2, 40, 20] }]);
    const list = this.box('row_list');
    const part = this.ownBox(id);
    if (!list || !part) return false;
    const cut = Math.min(20, Math.floor(part[3] / 2));
    const delta = edge === 'upper' ? part[1] - list[1] + cut : part[1] + part[3] - (list[1] + list[3]) - cut;
    const at = [list[0] + Math.floor(list[2] / 2), list[1] + Math.floor(list[3] / 2)];
    await this.play(`scrolled to the ${edge} edge`, id, [{ scroll: [...at, delta] }]);
    return this.box(id) !== null;
  }

  // the middle of what the List shows of the component
  seen(id) {
    const list = this.box('row_list');
    const part = this.ownBox(id);
    if (!list || !part) return null;
    const [top, bottom] = [Math.max(part[1], list[1]), Math.min(part[1] + part[3], list[1] + list[3])];
    return bottom - top < 2 ? null : [part[0] + Math.floor(part[2] / 2), Math.floor((top + bottom) / 2)];
  }

  // the control of the component that lies under the point: [its name, [left, top], [width, height]]
  under(id, point) {
    const family = this.family(id);
    const found = this.now.places
      .filter(([slot, , left, top, width, height, hidden]) => family.has(this.idOf(slot)) && hidden === 0
        && point[0] >= left && point[0] < left + width && point[1] >= top && point[1] < top + height)
      .sort((one, other) => one[4] * one[5] - other[4] * other[5])[0];
    return found ? [`${found[0]} ${found[1]}`, found.slice(2, 4), found.slice(4, 6)] : null;
  }

  async press(part, edge, point, again) {
    const before = this.under(part.id, point);
    await this.play(`pressed${again} at the ${edge} edge`, part.id, [{ pointer: ['down', ...point] }, { pointer: ['up', ...point] }]);
    if (again || !before || mayMove.has(part.component)) return;
    // one that is gone (a page was left) did not move
    const matches = this.now.places.filter(([slot, item, , , , , hidden]) => `${slot} ${item}` === before[0] && hidden === 0);
    const same = matches.filter((entry) => entry[4] === before[2][0] && entry[5] === before[2][1]);
    const candidates = same.length > 0 ? same : matches;
    if (candidates.length > 0 && !candidates.some((entry) => String(entry.slice(2, 4)) === String(before[1]))) {
      this.found('press_moves', part.component, part.id, `pressed at the ${edge} edge it went from ${before[1]} to ${candidates[0].slice(2, 4)}`);
    }
  }

  // where the rows before the component stand: how far the List is scrolled
  scrolled() {
    return new Map(Array.from({ length: rowsBefore + rowsAfter }, (_, at) => [at, this.box(`row_filler_${at}`)?.[1]]).filter(([, top]) => top !== undefined));
  }

  async openedByData(part, edge) {
    const path = part.open?.['@path'];
    if (!path) return;
    const open = (value) => ({ version: '1.0', updateDataModel: { surfaceId: this.page.surfaceId, path, value } });
    const before = this.scrolled();
    await this.play(`opened by the data at the ${edge} edge`, part.id, [open(true)]);
    if (!this.box(part.id)) this.found('does_not_open', part.component, part.id, `its open is true at the ${edge} edge and nothing of it shows`);
    const moved = [...this.scrolled()].find(([at, top]) => before.has(at) && before.get(at) !== top);
    if (moved) this.found('list_moves', part.component, part.id, `opening at the ${edge} edge moved row ${moved[0]} of the List from ${before.get(moved[0])} to ${moved[1]}`);
    await this.play(`closed again at the ${edge} edge`, part.id, [open(false)]);
  }

  async wheelAway(part, edge) {
    const list = this.box('row_list');
    if (!list) return;
    const at = [list[0] + Math.floor(list[2] / 2), list[1] + Math.floor(list[3] / 2)];
    await this.play('scrolled out of sight', part.id, [{ scroll: [...at, (edge === 'upper' ? 1 : -1) * viewport[1]] }]);
  }

  async control(part) {
    for (const edge of ['upper', 'lower']) {
      await this.start();
      if (!(await this.scrollTo(part.id, edge))) {
        // nothing of it is drawn (a closed Dialog): the data opens it in a List that is scrolled all the same
        if (part.open?.['@path']) {
          this.tried += 1;
          const past = edge === 'upper' ? 20 : viewport[1] / 2;
          await this.play('scrolled past it', part.id, [{ scroll: [viewport[0] / 2, 40, past] }]);
          await this.openedByData(part, edge);
        }
        continue;
      }
      const point = this.seen(part.id);
      if (!point) continue;
      this.tried += 1;
      await this.press(part, edge, point, '');
      await this.play(`Escape after a press at the ${edge} edge`, part.id, [{ key: 'Escape' }]);
      await this.openedByData(part, edge);
      await this.press(part, edge, point, ' again');
      await this.wheelAway(part, edge);
    }
  }

  async run(types) {
    await this.start();
    for (const part of this.page.components) {
      if (types.has(part.component) && part.id !== 'root') await this.control(part);
    }
  }
}

async function judge(root, out, file, types) {
  const name = relative(root, file);
  const matrix = 'ant-light-comfortable';
  let rows = null;
  try {
    const opening = openingOf(file, 100, matrix);
    const page = pageOf(opening);
    if (!page) return { name, tried: 0, findings: [], error: null };
    rows = new Rows(contextOf(matrix, join(out, name.replaceAll('/', '_'))), page, opening.time);
    await rows.run(types);
    return { name, tried: rows.tried, findings: [...rows.findings.values()], error: null };
  } catch (error) {
    return { name, tried: rows?.tried ?? 0, findings: [...(rows?.findings.values() ?? [])], error: error.message.slice(0, 300) };
  } finally {
    await rows?.stepper?.close();
  }
}

// For each component type the first `perType` scenarios that have it, and the types each is to try.
function chosen(root) {
  const have = new Map();
  const files = new Map();
  for (const file of defaultScenarios(root)) {
    let components = [];
    try {
      components = pageOf(openingOf(file, 100, 'ant-light-comfortable'))?.components ?? [];
    } catch {
      continue;
    }
    for (const type of new Set(components.filter((part) => part.id !== 'root').map((part) => part.component))) {
      if (notTried.has(type) || (have.get(type) ?? 0) >= perType) continue;
      have.set(type, (have.get(type) ?? 0) + 1);
      if (!files.has(file)) files.set(file, new Set());
      files.get(file).add(type);
    }
  }
  return { files, types: have.size };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const args = process.argv.slice(2);
  const option = (name, value) => {
    const at = args.indexOf(`--${name}`);
    return at < 0 ? value : args.splice(at, 2)[1];
  };
  const jobs = Number(option('jobs', 8));
  const out = option('out', process.env.OUT ?? join(root, 'buck-out/rows'));
  mkdirSync(out, { recursive: true });
  const whole = args.length === 0;
  const started = Date.now();
  const { files, types } = whole ? chosen(root) : { files: new Map(args.map((file) => [file, new Set()])), types: 0 };
  if (!whole) for (const [file] of files) files.set(file, new Set(pageOf(openingOf(file, 100, 'ant-light-comfortable')).components.map((part) => part.component).filter((type) => !notTried.has(type))));
  const results = await pool([...files.keys()], jobs, (file) => judge(root, out, file, files.get(file)));
  const used = new Set();
  let bad = 0;
  for (const { name, findings, error } of results) {
    const wrong = findings.filter((finding) => !own(finding)).filter((finding) => {
      const entry = known.findIndex(({ rule, type, id = finding.id }) => rule === finding.rule && type === finding.type && id === finding.id);
      if (entry >= 0) used.add(entry);
      return entry < 0;
    });
    for (const finding of wrong) console.log(`${name}: rows: ${finding.rule}: ${finding.id} (${finding.type}): ${finding.text}`);
    if (error) console.log(`${name}: rows: ${error}`);
    bad += wrong.length > 0 || error ? 1 : 0;
  }
  const stale = whole ? known.filter((unused, index) => !used.has(index)) : [];
  const red = tellStale(stale.map(({ issue, rule, type }) => `rows: fixed: remove ${rule} of ${type} (#${issue}) from known in tools/scenario/explore/rows.mjs`));
  const tried = results.reduce((sum, each) => sum + each.tried, 0);
  console.log(`rows: ${tried} components at an edge, ${types} types in ${files.size} scenarios; ${bad} fail, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || red > 0 || (whole && tried === 0) ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`rows: ${error.message}`);
    process.exit(2);
  });
}
