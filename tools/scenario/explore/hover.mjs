// tools/scenario/explore/hover.mjs (#870), rule hover_expected: every part of every component does under the mouse what catalogs/hover.tsv
// says, no less (missing hover) and no more (unwanted hover). One stepping runner (stepper.mjs) per opening plays all of its probes: the
// frame at rest, then the pointer on each point; only the draws of the probed component count, its children have rows of their own.
//
// RUNNER=... node hover.mjs [--sweep] [--table FILE] [--matrix ant-light-comfortable] [--jobs N] [--out DIR]
// --sweep also hovers the centre of every a11y node and target of every demo agent screen: a component whose rows are all none, and a
// disabled control, must not react anywhere.
// The mouse cursor at each point (the dump's `cursor`) must be the row's, unless its column says - or the whole row has a gap. A row that
// says default passes where the point is also on a target of another component (a Tree on its last TreeItem): the cursor is that one's.
// A probe that finds no component fails, also in a row with a gap; a row with a gap that does what it should fails as fixed. Writes
// OUT/hover.json and exits 1 on a finding.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { screens } from '../../../demo/agent/agent.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { readScenario } from '../js/compile.mjs';
import { loadTable } from '../js/records.mjs';
import { keyboardAfterTap, keyboardFault } from './hover_keyboard.mjs';
import { componentsOf, nameOf, quiet, readTable, saysHint, tableFindings } from './hover_table.mjs';
import { dead, deadPresses } from './hover_press.mjs';
import { matrixIds } from './play.mjs';
import { Stepper, wallOf } from './stepper.mjs';

const none = 4294967295;
const stepMicroseconds = 16000;
const restMicroseconds = 200000;
const holdMicroseconds = 1000000;
const screenSize = [1000, 4000];
const sweepBatch = 32;
const keyCap = 40;
const gridRows = 12;
const gridColumns = 24;
const marks = ['hover_mark_first', 'hover_mark_second', 'hover_mark_last'];
const inputWords = ['pointer', 'key', 'tap', 'a11y', 'hover', 'scroll', 'type', 'ime', 'leave', 'record', 'burst'];
const rectKind = 1;
const textKind = 2;
const shapeKinds = [4, 5, 6, 7];

export function sdkValues(root) {
  const values = new Map();
  for (const line of readFileSync(join(root, 'core/sdk/sdk.tsv'), 'utf8').split('\n')) {
    const [word, family, name, value] = line.split('\t');
    if (word === 'enum') values.set(`${family} ${name}`, Number(value));
  }
  const of = (name) => {
    if (!values.has(name)) throw new Error(`core/sdk/sdk.tsv has no ${name}`);
    return values.get(name);
  };
  return { hover: of('sdk_variant hover') << of('sdk_variant shift'), placeholder: of('sdk_box placeholder'), disabled: of('sdk_a11y disabled') };
}

export function contextOf(root, options) {
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  return { root, runner: options.runner, out: options.out, ids: matrixIds(root, options.matrix), table, sdk: sdkValues(root), openings: 0 };
}

function openingLines(root, where) {
  if (!where.includes('.jsonl')) return { header: { title: where, agent: where }, lines: [{ viewport: screenSize }, { agent: 'start' }] };
  const [file, golden] = where.split(':');
  const entries = readScenario(join(root, 'scenarios', file)).map((entry) => entry.value);
  const { pointer, device, ...header } = entries.find((entry) => entry.scenario)?.scenario ?? {};
  const lines = entries.filter((entry) => !entry.scenario);
  const cut = lines.findIndex((line) => (golden ? line.expect?.golden === golden : inputWords.some((word) => line[word] !== undefined)));
  if (golden && cut < 0) throw new Error(`no golden ${golden} in scenarios/${file}`);
  const kept = lines.slice(0, cut < 0 ? lines.length : cut);
  return { header, lines: kept.map((line) => (line.expect ? { expect: { actions: line.expect.actions } } : line)) };
}

function treeOf(messages) {
  const tree = new Map();
  for (const message of messages) {
    for (const component of message.updateComponents?.components ?? []) tree.set(component.id, { type: component.component, values: component });
  }
  const link = (value, parent) => {
    if (typeof value === 'string' && value !== parent && tree.has(value)) tree.get(value).parent ??= parent;
    else if (value !== null && typeof value === 'object') Object.entries(value).forEach(([key, each]) => (key === 'id' || key === 'text' || key === 'label' ? null : link(each, parent)));
  };
  for (const [id, { values }] of tree) link(values, id);
  return tree;
}

export class Opening {
  constructor(context, where, touch = false) {
    context.openings += 1;
    const { header, lines } = openingLines(context.root, where);
    this.sdk = context.sdk;
    this.stepper = new Stepper({ ...context, out: join(context.out, String(context.openings)) });
    this.lines = [{ scenario: { ...header, ...(touch ? { pointer: 'touch' } : {}) } }, ...lines];
    this.size = lines.findLast((line) => line.viewport).viewport;
    this.time = lines.reduce((time, line) => line.time ?? time + stepMicroseconds, 0);
  }

  async play(batch) {
    const asked = batch.filter((line) => line.expect).length;
    for (const line of batch) this.lines.push(line.expect ? line : { ...line, time: this.time += line.wait ?? stepMicroseconds });
    const { results } = await this.stepper.advance(this.lines);
    this.names = this.stepper.names.components;
    this.tree ??= treeOf(this.stepper.messages);
    return results.slice(-asked);
  }

  async rest() {
    return (await this.play([{ frame: wallOf(this.lines), wait: restMicroseconds }, { leave: true }, { expect: {} }]))[0];
  }

  async alone(id) {
    const { weight, ...plain } = this.tree.get(id).values;
    const surfaceId = this.stepper.messages.find((message) => message.updateComponents?.components.some((component) => component.id === id)).updateComponents.surfaceId;
    const lines = marks.map((mark) => ({ id: mark, component: 'Divider' }));
    const root = { id: 'root', component: 'Column', children: [marks[0], marks[1], id, marks[2]] };
    this.lines.push({ version: '1.0', updateComponents: { surfaceId, components: [root, ...lines, plain] } });
    const frame = await this.rest();
    const [first, second, last] = marks.map((mark) => boxOf(frame, this.slotOf(mark), null));
    const gap = second[1] - first[1] - first[3];
    const top = second[1] + second[3] + gap;
    return { frame, box: [second[0], top, second[2], last[1] - gap - top] };
  }

  async hovers(points) {
    const results = await this.play(points.flatMap((hover) => [{ leave: true }, { expect: {} }, { hover }, { expect: {} }]));
    return points.map((point, index) => ({ point, rest: results[2 * index], now: results[2 * index + 1] }));
  }

  slotOf(id) {
    return this.names.findIndex((name) => name?.componentId === id);
  }

  idOf(slot) {
    return this.names[slot]?.componentId ?? `slot ${slot}`;
  }

  async close() {
    await this.stepper.close();
  }
}

// A shape (stroke, fill, area, arc) names its points where a text draw names its text: that field moves when any text of the frame does.
function drawsOf(frame) {
  return frame.draws.map((draw) => (shapeKinds.includes(Number(draw.split(' ', 1)[0])) ? draw.slice(0, draw.lastIndexOf(' ')) : draw));
}

function drawsWhere(frame, wanted) {
  return drawsOf(frame).filter((draw, index) => wanted(frame.a11y[frame.owners[index]]?.[0] ?? none));
}

export function drawsBySlot(frame) {
  const owned = new Map();
  drawsOf(frame).forEach((draw, index) => {
    const slot = frame.a11y[frame.owners[index]]?.[0] ?? none;
    owned.set(slot, [...(owned.get(slot) ?? []), draw]);
  });
  return owned;
}

function without(list, other) {
  const left = new Map();
  for (const each of other) left.set(each, (left.get(each) ?? 0) + 1);
  return list.filter((each) => {
    const count = left.get(each) ?? 0;
    left.set(each, count - 1);
    return count <= 0;
  });
}

const fieldsOf = (draw) => draw.split(' ');
const textsOf = (draws) => draws.map(fieldsOf).filter((fields) => Number(fields[0]) === textKind).map((fields) => Buffer.from(fields.at(-1), 'hex').toString());

export function reaction(sdk, rest, now) {
  const added = without(now, rest);
  const gone = without(rest, now);
  const texts = without(textsOf(now), textsOf(rest));
  const lit = added.map(fieldsOf).some((fields) => Number(fields[0]) === rectKind && (Number(fields[5]) & sdk.hover) !== 0);
  const feedback = gone.length > 0 || lit || (added.length > 0 && texts.length === 0);
  const what = [feedback ? 'feedback' : null, texts.length > 0 ? 'hint' : null].filter(Boolean).join('+') || 'none';
  return { what, texts };
}

function isPlaceholder(sdk, draws) {
  const [kind, , , , , style] = fieldsOf(draws[0] ?? '').map(Number);
  return draws.length === 1 && kind === rectKind && style === sdk.placeholder;
}

function boxOf(frame, slot, item) {
  const mine = ([owner, each]) => owner === slot && (item === null || each === item);
  const nodes = frame.a11y.flatMap((entry, index) => (mine(entry) && frame.nodes[index].numbers[6] === 0 ? [frame.nodes[index].numbers.slice(2, 6)] : []));
  const places = frame.places.filter((entry) => mine(entry) && entry[6] === 0);
  // two places of one component and item are a field and its panel
  const panel = new Set(places.map(([, each]) => each)).size < places.length;
  const boxes = [...nodes, ...places.map((entry) => entry.slice(2, 6))];
  if (!panel) return boxes[0] ?? null;
  const left = Math.min(...boxes.map(([each]) => each));
  const top = Math.min(...boxes.map(([, each]) => each));
  const right = Math.max(...boxes.map(([each, , width]) => each + width));
  const bottom = Math.max(...boxes.map(([, each, , height]) => each + height));
  return [left, top, right - left, bottom - top];
}

export const inside = ([left, top, width, height], [across, down]) => [Math.floor(left + ((width - 1) * across) / 100), Math.floor(top + ((height - 1) * down) / 100)];

function typeFault(opening, row, probe) {
  const component = opening.tree.get(probe.id);
  if (!component) return `the opening has no component ${probe.id}`;
  const parent = opening.tree.get(component.parent)?.type;
  if (row.component === '*' || row.component === component.type || row.component === parent) return null;
  return `${probe.id} is a ${component.type}, not a ${row.component} or its child`;
}

export async function place(opening, row, probe, frame) {
  const fault = typeFault(opening, row, probe);
  if (fault) return { fault };
  const slot = opening.slotOf(probe.id);
  const { frame: rest, box: between } = probe.alone ? await opening.alone(probe.id) : { frame };
  const box = between ?? boxOf(rest, slot, probe.item);
  const root = opening.slotOf('root');
  if (!probe.alone && box && !rest.a11y.some(([owner]) => owner === slot)) return { fault: `${probe.id} has no accessibility node, so its draws cannot be told from its parent's: probe it alone, as ${probe.id}!` };
  const wanted = (owner) => owner === slot || (probe.alone && (owner === none || owner === root));
  const draws = drawsWhere(rest, wanted);
  if (row.catalog !== 'basic' && isPlaceholder(opening.sdk, draws)) return { fault: `${probe.id} is drawn as a placeholder: the runner is older than its catalog` };
  if (!box || box[2] < 1 || box[3] < 1 || (probe.alone && draws.length === 0)) return { fault: `${probe.id} is not on the screen` };
  const points = probe.points.map((point) => inside(box, point));
  const [width, height] = opening.size;
  const off = points.find(([across, down]) => across < 0 || down < 0 || across >= width || down >= height);
  return off ? { fault: `the point ${off.join(',')} is outside the viewport ${width} x ${height}` } : { slot, wanted, points };
}

const holds = ([, , left, top, width, height, hidden], [across, down]) => hidden === 0 && across >= left && down >= top && across - left < width && down - top < height;

function judged(opening, placed, frames) {
  const others = (now, point) => now.places.some((each) => each[0] !== placed.slot && holds(each, point));
  const looks = frames.map(({ point, rest, now }) => ({ ...reaction(opening.sdk, drawsWhere(rest, placed.wanted), drawsWhere(now, placed.wanted)), look: drawsWhere(now, placed.wanted).join('\n'), cursor: now.cursor, shared: others(now, point) }));
  return { looks, asOne: looks.length > 1 && looks.some(({ what }) => what !== 'none') && new Set(looks.map(({ look }) => look)).size < looks.length };
}

const seenAs = ({ what, texts }) => (texts.length ? `${what} (${texts.map((text) => `"${text}"`).join(', ')})` : what);

export function mismatch(row, { looks, asOne }) {
  const want = quiet(row) ? 'none' : row.verdict;
  const wrong = looks.filter(({ what }) => what !== want);
  const shown = row.verdict === 'hint' || row.verdict === 'feedback+hint' ? `${row.verdict} (${row.shows})` : row.verdict;
  const told = `expected ${shown}: ${row.reason}; saw ${[...new Set(looks.map(seenAs))].join(' and ')}`;
  if (wrong.length > 0) return `${want === 'none' ? 'unwanted hover' : wrong.some(({ what }) => what === 'none') ? 'missing hover' : 'wrong hover'}: ${told}`;
  return asOne ? `reacts as one: the points must react separately; ${told}` : null;
}

function cursorFault(row, { looks }) {
  const own = looks.filter(({ shared }) => row.cursor !== '-' && !(shared && row.cursor === 'default'));
  const wrong = own.map(({ cursor }) => cursor).filter((cursor) => cursor !== row.cursor);
  return wrong.length > 0 ? `wrong cursor: expected ${row.cursor}; saw ${[...new Set(wrong)].join(' and ')}` : null;
}

const covers = (texts, wanted) => wanted.length > 0 && wanted.every((text) => texts.includes(text));

async function touchWay(opening, row, placed, texts) {
  const [across, down] = placed.points[0];
  const at = (phase, wait) => ({ pointer: [phase, across, down], wait });
  const held = row.touch === 'long_press' ? [at('move', holdMicroseconds), { expect: {} }] : [];
  const [rest, ...frames] = await opening.play([{ expect: {} }, at('down'), ...held, at('up'), { expect: {} }]);
  return frames.some((now) => covers(reaction(opening.sdk, drawsWhere(rest, placed.wanted), drawsWhere(now, placed.wanted)).texts, texts));
}

async function keyWay(opening, row, placed, texts, rest) {
  if (row.keyboard === 'name') return rest.nodes.some((node, index) => rest.a11y[index][0] === placed.slot && texts.every((text) => node.texts.some((said) => said.includes(text))));
  const shown = (now) => covers(reaction(opening.sdk, drawsWhere(rest, placed.wanted), drawsWhere(now, placed.wanted)).texts, texts);
  const press = async (key) => (await opening.play([{ key }, { expect: {} }]))[0];
  let focused = false;
  for (let count = 0; count < keyCap && !focused; count += 1) {
    const now = await press('Tab');
    if (row.keyboard === 'focus' && shown(now)) return true;
    focused = row.keyboard === 'arrows' && now.focus[0] === placed.slot;
  }
  for (const key of focused ? ['ArrowRight', 'ArrowDown'] : []) {
    for (let count = 0; count < keyCap; count += 1) if (shown(await press(key))) return true;
  }
  for (let count = 0; focused && count < keyCap; count += 1) await press('ArrowUp');
  for (let line = 0; focused && line < gridRows; line += 1) {
    await press('Home');
    for (let count = 0; count < gridColumns; count += 1) if (shown(await press('ArrowRight'))) return true;
    await press('ArrowDown');
  }
  return false;
}

async function tapFaults(context, row, probe) {
  const opening = new Opening(context, probe.where);
  const placed = await place(opening, row, probe, await opening.rest());
  const fault = placed.fault ? `not placed for a tap: ${placed.fault}` : keyboardFault(row, await keyboardAfterTap(opening, placed.points[0]));
  await opening.close();
  return fault ? [fault] : [];
}

async function otherWays(context, row, probe, texts) {
  const way = async (touch, work) => {
    const opening = new Opening(context, probe.where, touch);
    const rest = await opening.rest();
    const placed = await place(opening, row, probe, rest);
    const good = !placed.fault && await work(opening, placed, probe.alone ? await opening.rest() : rest);
    await opening.close();
    return good;
  };
  const findings = [];
  const excused = row.gap.startsWith('touch:');
  const touched = await way(true, (opening, placed) => touchWay(opening, row, placed, texts));
  if (touched && excused) findings.push(`fixed: remove gap ${row.gap}: a ${row.touch} shows the hint`);
  if (!touched && !excused) findings.push(`no touch way: a ${row.touch} does not show the hint that hover shows, ${texts.map((text) => `"${text}"`).join(', ')}`);
  const keyed = await way(false, (opening, placed, rest) => keyWay(opening, row, placed, texts, rest));
  if (!keyed) findings.push(`no keyboard way (${row.keyboard}): it does not give the hint that hover shows, ${texts.map((text) => `"${text}"`).join(', ')}`);
  return findings;
}

function verdictFindings(row, seen) {
  const wrong = mismatch(row, seen);
  if (!row.whole) return [wrong, cursorFault(row, seen)].filter(Boolean);
  return wrong ? [] : [`fixed: remove gap ${row.gap}: it does what the row says`];
}

export async function probeOpening(context, where, rows) {
  const asked = rows.flatMap((row) => row.probes.filter((probe) => probe?.where === where).map((probe) => ({ row, probe })));
  const tell = ({ row, probe }, findings, placed) => ({ row, probe, placed, findings: findings.map((text) => `${nameOf(row)} (${probe.text}): ${text}`) });
  let opening = null;
  const told = [];
  try {
    opening = new Opening(context, where);
    const frame = await opening.rest();
    for (const each of asked.toSorted((one, two) => Number(one.probe.alone) - Number(two.probe.alone))) {
      const placed = await place(opening, each.row, each.probe, frame);
      if (placed.fault) {
        told.push(tell(each, [`not placed: ${placed.fault}`], false));
        continue;
      }
      const seen = judged(opening, placed, await opening.hovers(placed.points));
      const findings = verdictFindings(each.row, seen);
      const deeper = saysHint(each.row) && !each.row.whole && findings.length === 0;
      const hinted = deeper ? await otherWays(context, each.row, each.probe, seen.looks[0].texts) : findings;
      told.push(tell(each, [...hinted, ...await tapFaults(context, each.row, each.probe)], true));
    }
  } catch (error) {
    const done = new Set(told.map(({ probe }) => probe));
    told.push(...asked.filter(({ probe }) => !done.has(probe)).map((each) => tell(each, [`not placed: ${error.message}`], false)));
  }
  await opening?.close();
  return told;
}

function typesDrawing(opening, frame, slot) {
  const noded = new Set(frame.a11y.map(([owner]) => opening.idOf(owner)));
  const owner = (id) => {
    let at = opening.tree.get(id)?.parent;
    for (let depth = 0; at !== undefined && !noded.has(at) && depth < opening.tree.size; depth += 1) at = opening.tree.get(at)?.parent;
    return at;
  };
  const own = opening.idOf(slot);
  const inner = [...opening.tree].filter(([id]) => !noded.has(id) && owner(id) === own).map(([, component]) => component.type);
  return [opening.tree.get(own)?.type, ...inner];
}

function sweepFrame(opening, still, { rest, now, point }) {
  const found = new Map();
  const before = drawsBySlot(rest);
  const after = drawsBySlot(now);
  const off = new Set(rest.a11y.filter(([, , , flags]) => (flags & opening.sdk.disabled) !== 0).map(([slot]) => slot));
  for (const slot of new Set([...before.keys(), ...after.keys()])) {
    const { what } = reaction(opening.sdk, before.get(slot) ?? [], after.get(slot) ?? []);
    if (slot === none || what === 'none') continue;
    const types = typesDrawing(opening, rest, slot);
    const why = types.every((type) => still.has(type)) ? `every row of ${types[0]} says none` : off.has(slot) && what.includes('feedback') ? 'it is disabled' : null;
    if (why) found.set(slot, `${types[0]} ${opening.idOf(slot)}: unwanted hover: expected none, ${why}; saw ${what} with the pointer at ${point.join(',')}`);
  }
  return found;
}

// The engine hit-tests the parts of a component inside one target, so the parts are found by what is drawn there.
function drawnInTargets(frame) {
  const targets = frame.places.filter((entry) => entry[6] === 0);
  const drawn = frame.draws.map((draw) => draw.split(' ', 5).slice(1).map(Number)).filter((box) => targets.some((each) => holds(each, inside(box, [50, 50]))));
  return drawn.map((box) => [...box, 0]);
}

function centresOf(frame) {
  const boxes = [...frame.nodes.map((node) => node.numbers.slice(2)), ...frame.places.map((entry) => entry.slice(2)), ...drawnInTargets(frame)];
  const shown = boxes.filter(([, , width, height, hidden]) => hidden === 0 && width > 0 && height > 0).map((box) => inside(box, [50, 50]));
  const seen = shown.filter(([across, down]) => across >= 0 && down >= 0 && across < screenSize[0] && down < screenSize[1]);
  return [...new Map(seen.map((point) => [point.join(), point])).values()];
}

export async function sweepScreen(context, screen, rows) {
  const types = new Set(rows.map((row) => row.component));
  const still = new Set([...types].filter((type) => rows.every((row) => row.component !== type || (quiet(row) && row.gap === '-'))));
  const opening = new Opening(context, screen);
  const points = centresOf(await opening.rest());
  const found = new Map();
  const silent = [];
  for (let from = 0; from < points.length; from += sweepBatch) {
    for (const frames of await opening.hovers(points.slice(from, from + sweepBatch))) {
      for (const [slot, text] of sweepFrame(opening, still, frames)) if (!found.has(slot)) found.set(slot, text);
      if (dead(opening, frames)) silent.push(frames.point);
    }
  }
  await opening.close();
  const excused = new Set(rows.filter((row) => row.whole && row.verdict === 'feedback' && row.touch === 'press').map((row) => row.component));
  const unshown = await deadPresses(() => new Opening(context, screen), { screen, excused }, silent);
  return { points: points.length, findings: [...[...found.values()].map((text) => `${screen}: ${text}`), ...unshown] };
}

async function pool(items, jobs, work) {
  const results = new Array(items.length);
  let next = 0;
  const lane = async () => {
    while (next < items.length) {
      const index = next++;
      results[index] = await work(items[index]);
    }
  };
  await Promise.all(Array.from({ length: Math.max(1, Number(jobs)) }, lane));
  return results;
}

export async function check(context, rows, options) {
  const openings = [...new Set(rows.flatMap((row) => row.probes).filter(Boolean).map((probe) => probe.where))];
  const probes = (await pool(openings, options.jobs, (where) => probeOpening(context, where, rows))).flat();
  const names = options.sweep ? Object.keys(screens) : [];
  const swept = await pool(names, options.jobs, (screen) => sweepScreen(context, screen, rows));
  return {
    findings: [...probes.flatMap((each) => each.findings), ...swept.flatMap((each) => each.findings)],
    probes: probes.length,
    placed: probes.filter((each) => each.placed).length,
    points: swept.reduce((sum, each) => sum + each.points, 0),
  };
}

function gapsOf(rows) {
  const gaps = new Map();
  for (const row of rows.filter((each) => each.gap !== '-')) gaps.set(row.gap, [...(gaps.get(row.gap) ?? []), nameOf(row)]);
  return [...gaps].map(([gap, names]) => ({ gap, rows: names }));
}

function argumentsOf(list) {
  const options = { table: null, matrix: 'ant-light-comfortable', jobs: 4, out: null, sweep: false };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index].replace(/^--/, '');
    if (word === list[index] || !(word in options)) throw new Error(`${list[index]}: unknown option`);
    options[word] = word === 'sweep' ? true : list[++index];
  }
  return options;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  const { RUNNER: runner, OUT } = process.env;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? OUT ?? join(root, 'buck-out/hover');
  mkdirSync(out, { recursive: true });
  const started = Date.now();
  const context = contextOf(root, { runner, out, matrix: options.matrix });
  const rows = readTable(readFileSync(options.table ?? join(root, 'catalogs/hover.tsv'), 'utf8'));
  const result = await check(context, rows, options);
  const findings = [...tableFindings(rows, componentsOf(context.table.catalogs)), ...result.findings];
  const seconds = Math.round((Date.now() - started) / 100) / 10;
  const gaps = gapsOf(rows);
  const unprobed = rows.filter((row) => row.probes.length === 0).map(nameOf);
  writeFileSync(join(out, 'hover.json'), `${JSON.stringify({ rule: 'hover_expected', rows: rows.length, ...result, findings, gaps, unprobed, seconds }, null, 1)}\n`);
  for (const finding of findings) console.log(`hover_expected: ${finding}`);
  for (const { gap, rows: names } of gaps) console.log(`gap ${gap}: ${names.join(', ')}`);
  if (unprobed.length) console.log(`rows without a probe: ${unprobed.join(', ')}`);
  const swept = options.sweep ? `, ${result.points} points swept` : '';
  console.log(`hover_expected: ${rows.length} rows, ${result.placed} of ${result.probes} probes placed${swept}, ${findings.length} failures, ${seconds} s`);
  process.exit(findings.length ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`hover: ${error.message}`);
    process.exit(2);
  });
}
