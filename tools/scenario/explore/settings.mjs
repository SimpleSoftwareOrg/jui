// Every setting a catalog accepts changes something (#1158): for every property of every component in every catalog, and for every field of a list
// it takes, a page of the component (settings_base.mjs) is played with each of a set of values the catalog accepts (settings_values.mjs), by the
// same hands after each: what is drawn, what assistive technology reads, what is sent and written. Two values must differ, and each word of a closed
// list from every other; that leaving the setting out differs is not enough. No difference is red, unless settings.tsv names the setting with an
// issue; such a line is red once the setting does something (stale.mjs), and at once when no catalog has the setting. A value the core refuses does
// not count. Then figures.mjs asks whether the numbers a person reads are the numbers that were sent (#1543).
//
// RUNNER=... node settings.mjs [--jobs N] [--out DIR] [Component[.property[.field]] ...]
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadBasic } from '../js/basic.mjs';
import { loadTable } from '../js/records.mjs';
import { Stepper } from './stepper.mjs';
import { matrixIds } from './play.mjs';
import { bases } from './settings_base.mjs';
import { figuresOf } from './figures.mjs';
import { tellStale } from './stale.mjs';
import { basicSetting, entriesWith, pathOf, schemaSetting, spare, valuesOf } from './settings_values.mjs';

const step = 16000;
const rest = 1000000;
const viewport = [390, 844];
const tapsMost = 10;
const causeAt = 12;
const watched = { data: Object.fromEntries(['/chosen', '/route', '/text', '/number', '/date', '/picked', '/flag', '/open', '/from', '/to', '/nav/route', '/nav/stack'].map((path) => [path, null])) };
const hands = ['Enter', 'Space', 'ArrowRight', 'Enter', 'ArrowDown', 'Escape'];

export function componentsOf(catalogs, root) {
  const basic = loadBasic(root);
  const found = [];
  for (const [catalog, loaded] of catalogs) {
    if (catalog === basic.id) {
      for (const [name, type] of basic.types) found.push({ pack: 'basic', catalog, name, properties: type.schema.map((each) => ({ name: each.name, values: each.values, kind: each.kind, ...basicSetting(name, each) })) });
      continue;
    }
    const pack = catalog.split('.').at(-2);
    const document = JSON.parse(readFileSync(join(root, 'catalogs', pack, 'catalog.json'), 'utf8'));
    for (const [name, schema] of Object.entries(document.components)) {
      const properties = Object.entries(schema.properties ?? {}).filter(([key]) => key !== 'component').map(([key, value]) => ({ name: key, values: value.enum ?? [], type: value.type, ref: value.$ref, ...schemaSetting(value, document) }));
      found.push({ pack, catalog, name, properties });
    }
  }
  return found;
}

// The page of a component with `x` given: a root Column with it (or its parent) and a line after it, so that weight has room to take.
export function pageOf(all, component, given, state, parent) {
  const base = bases[component.name];
  const x = { ...given, id: 'x', component: component.name };
  const parts = [x, ...(base.also ?? [])];
  const around = parent ?? base.under ?? base.room;
  const under = around && { ...around, id: 'u' };
  const list = [{ id: 'root', component: 'Column', children: [under ? 'u' : 'x', ...(base.beside ?? []), 'after'] }, ...(under ? [under] : []), ...parts, { id: 'after', component: 'Text', text: 'After' }];
  const tagged = list.map((each) => {
    const owner = all.find((other) => other.name === each.component);
    return !owner || owner.pack === 'basic' ? each : { ...each, '@catalogId': owner.catalog };
  });
  const basic = all.find((each) => each.pack === 'basic').catalog;
  return [{ viewport: base.viewport ?? viewport }, { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
    { version: '1.0', updateDataModel: { surfaceId: 'main', value: { route: '/home', text: 'Words', rows: [], ...base.data, ...state } } },
    { version: '1.0', updateComponents: { surfaceId: 'main', components: tagged } },
    ...(component.name === 'LogView' ? [{ version: '1.0', juiAppendLog: { surfaceId: 'main', componentId: 'x', lines: ['+ added line', '- removed line', 'a plain line that is long enough to be cut or to wrap'] } }] : []),
    { frame: base.clock ?? true, time: step }];
}

// A record without the number of the input's record, its `cause` and the `input` of an action: a page with one property more has one record more
// before it, which nobody sees or hears.
const uncaused = (bytes) => Buffer.concat([bytes.subarray(0, causeAt), bytes.subarray(causeAt + 4)]);
const unasked = (bytes, table) => {
  const at = table.kinds.action.fields.find(({ name }) => name === 'input').offset;
  return uncaused(Buffer.concat([bytes.subarray(0, at), bytes.subarray(at + 4)])).toString('hex');
};

function seen(result, table) {
  return JSON.stringify([result.digest, result.a11y, result.a11yRows.map((row) => [row.numbers, row.name]), result.actions.map((bytes) => unasked(bytes, table)),
    result.records.map((bytes) => uncaused(bytes).toString('hex')), result.cursor, result.keyboard, result.focus, result.data, result.nodes.map((node) => node.texts)]);
}

export async function play(context, lines, withHands) {
  const stepper = new Stepper(context);
  const script = [{ scenario: {} }, ...lines, { expect: watched }];
  const [wide, high] = lines[0].viewport;
  const trace = [];
  let time = step;
  try {
    let { result } = await stepper.advance(script);
    const refused = result.applied.refused + result.frameRefused;
    trace.push(seen(result, context.table));
    if (!withHands) return { refused, trace: trace[0] };
    const centres = result.places.filter(([, , left, top, width, height, hidden]) => !hidden && width > 0 && height > 0 && left + width / 2 < wide && top + height / 2 < high)
      .map(([, , left, top, width, height]) => [Math.floor(left + width / 2), Math.floor(top + height / 2)]).slice(-tapsMost);
    const act = async (input) => {
      time += step * 20;
      script.push({ frame: lines.at(-1).frame, time }, { ...input, time }, { expect: watched });
      ({ result } = await stepper.advance(script));
      trace.push(seen(result, context.table));
    };
    for (const [across, down] of centres) {
      await act({ pointer: ['move', across, down] });
      await act({ hover: [across, down] });
      time += rest;
      await act({ pointer: ['move', across, down] });
      await act({ pointer: ['move', across, down] });
    }
    for (const [across, down] of centres) {
      await act({ pointer: ['move', across, down] });
      await act({ pointer: ['down', across, down] });
      await act({ pointer: ['up', across, down] });
      await act({ type: '7777' });
    }
    // Outside everything, and a rest on each place long enough for what waits (a hint, a long press).
    await act({ pointer: ['down', 2, high - 2] });
    await act({ pointer: ['up', 2, high - 2] });
    await act({ key: 'Tab' });
    for (const key of hands) await act({ key });
    return { refused, trace: trace.join('\n') };
  } finally {
    await stepper.close();
  }
}

// The pages of a setting, one list for a property and one for each entry of a list with the field: `without` the setting and `given` each value.
export function trialsOf(all, component, { property, field }) {
  const { x: base, data, values, judgedWith, judgedBeside, judgedUnder } = bases[component.name];
  const x = { ...base, ...judgedBeside?.[property.name] };
  const current = x[property.name];
  const page = (given, state) => {
    const lines = pageOf(all, component, given, { ...judgedWith?.[property.name], ...state }, judgedUnder?.[property.name]);
    lines.find((line) => line.updateComponents).updateComponents.components.push(spare);
    return lines;
  };
  const { [property.name]: left, ...rest } = x;
  if (!field) return [{ without: page(rest), given: valuesOf(property.takes, current, values?.[property.name], data).map((value) => [value, page({ ...rest, [property.name]: value })]) }];
  const path = pathOf(current);
  const list = (value) => (path ? page(x, { [path]: value }) : page({ ...rest, [property.name]: value }));
  return entriesWith(current, data, field).map(({ without, given }) => ({ without: list(without), given: given.map(([value, entries]) => [value, list(entries)]) }));
}

// Two values that the core takes and that differ in the opening or, by the same hands, later. A closed list of words is judged word by word: each
// differs from every other, but `auto`, which stands for one of them, and a path to a word.
export async function judgeTrial(context, { without, given }, allowed, listed) {
  const taken = [];
  for (const [value, page] of given) {
    const opening = await play(context, page, false).catch(() => null);
    if (opening && opening.refused <= allowed) taken.push({ value, page, trace: opening.trace });
  }
  const opened = new Set(taken.map(({ trace }) => trace));
  if (opened.size > 1 && (!listed || opened.size === taken.length)) return { changes: true, taken: taken.length, alike: [] };
  const alone = (one) => taken.filter(({ trace }) => trace === one.trace).length === 1;
  const played = [];
  const worded = listed ? taken.filter(({ value }) => typeof value === 'string' && value !== 'auto') : taken;
  for (const one of worded) {
    played.push({ value: one.value, trace: listed && alone(one) ? one.trace : (await play(context, one.page, true)).trace });
    if (!listed && played.at(-1).trace !== played[0].trace) return { changes: true, taken: taken.length, alike: [] };
  }
  const alike = listed ? played.flatMap(({ value, trace }, at) => played.slice(0, at).filter((other) => other.trace === trace).slice(0, 1).map((other) => [value, other.value])) : [];
  if (new Set(played.map(({ trace }) => trace)).size > 1) return { changes: true, taken: taken.length, alike };
  const absent = taken.length ? await play(context, without, true).catch(() => null) : null;
  const differs = absent !== null && absent.refused <= allowed && absent.trace !== played[0].trace;
  return { changes: differs && taken.length === 1, onlySet: differs, taken: taken.length, alike: [] };
}

async function judge(context, all, component, setting) {
  const { refused } = await play(context, pageOf(all, component, bases[component.name].x), false);
  const { listed } = (setting.field?.kind ?? setting.property.takes);
  const found = [];
  for (const trial of trialsOf(all, component, setting)) {
    found.push(await judgeTrial(context, trial, refused, listed));
    if (found.at(-1).changes && !listed) break;
  }
  const best = found.find(({ changes }) => changes) ?? found.find(({ onlySet }) => onlySet) ?? found[0];
  if (!best) return { changes: false, taken: 0 };
  // A word that two entries tell apart from the others in one of them does something.
  const alike = best.alike.filter(([value]) => found.every((each) => !each.changes || each.alike.some(([other]) => other === value)));
  return { ...best, alike };
}

export const settingsOf = (component, property) => [null, ...property.fields].map((field) => ({ component, property, field, name: [component.name, property.name, ...(field ? [field.name] : [])].join('.') }));

// The known lines, and what is wrong with the table itself: each line names a setting there is, once, and says why with the number of its issue.
export function knownOf(text, all) {
  const known = new Map();
  const faults = [];
  const names = new Map(all.flatMap((component) => component.properties.flatMap((property) => settingsOf(component, property))).map((each) => [each.name, each]));
  for (const line of text.split('\n').filter((each) => each && !each.startsWith('#'))) {
    const [component, property, why, ...more] = line.split('\t');
    const name = `${component}.${property}`;
    const [setting, word] = name.split('=');
    const found = names.get(setting);
    if (!found) faults.push(`${name}: no catalog has this setting`);
    else if (word !== undefined && !(found.field?.kind ?? found.property.takes).listed?.includes(word)) faults.push(`${name}: the catalog does not list this word`);
    if (known.has(name)) faults.push(`${name}: named twice`);
    if (more.length > 0 || !/\S.* \(#\d+\)$/.test(why ?? '')) faults.push(`${name}: a line is component, property and the reason with its issue at the end, (#123)`);
    known.set(name, why);
  }
  return { known, faults };
}

// What one judged setting says against the table: `faults` are red, `cured` are lines that are no longer true.
export function verdictOf({ name, changes, taken, onlySet, alike = [], error }, known) {
  if (error) return { faults: [`not judged: ${error}`], cured: [] };
  const words = new Set(alike.map(([word]) => `${name}=${word}`));
  const cured = [...known.keys()].filter((each) => (each === name ? changes : each.startsWith(`${name}=`) && !words.has(each)));
  const faults = alike.filter(([word]) => !known.has(`${name}=${word}`)).map(([word, other]) => `${word} does the same as ${other}`);
  if (!changes && !known.has(name)) faults.push(!taken ? 'judged nothing: the core refused every value, or its page has no entry with it' : onlySet ? 'every value does the same, only leaving it out differs' : 'changes nothing');
  return { faults, cured };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const words = process.argv.slice(2);
  const option = (name, fallback) => (words.includes(name) ? words.splice(words.indexOf(name), 2)[1] : fallback);
  const jobs = Number(option('--jobs', 6));
  const out = option('--out', process.env.OUT ?? join(root, 'buck-out/settings'));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  mkdirSync(out, { recursive: true });
  const catalogs = loadCatalogs(root);
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs };
  const all = componentsOf(catalogs, root);
  const bare = all.filter((each) => !bases[each.name]).map((each) => each.name);
  const { known, faults } = knownOf(readFileSync(join(root, 'tools/scenario/settings.tsv'), 'utf8'), all);
  const cases = all.filter((each) => bases[each.name]).flatMap((component) => component.properties.flatMap((property) => settingsOf(component, property)))
    .filter(({ component, property, field }) => !field || !known.has(`${component.name}.${property.name}`))
    .filter(({ component, name }) => words.length === 0 || words.includes(component.name) || words.includes(name));
  const chosen = all.map((component) => ({ ...component, properties: cases.filter((each) => each.component === component && !each.field).map((each) => each.property) }));
  const results = [];
  let next = 0;
  const started = Date.now();
  const contexts = Array.from({ length: jobs }, (_, lane) => ({ root, runner: process.env.RUNNER, out: join(out, `lane${lane}`), ids: matrixIds(root, 'ant-light-comfortable'), table }));
  await Promise.all(contexts.map(async (context) => {
    while (next < cases.length) {
      const { component, name, ...setting } = cases[next++];
      const found = await judge(context, all, component, setting).catch((error) => ({ error: error.message.slice(0, 200) }));
      results.push({ pack: component.pack, name, ...found });
    }
  }));
  writeFileSync(join(out, 'settings.json'), `${JSON.stringify(results, null, 1)}\n`);
  let bad = bare.length + faults.length;
  for (const name of bare) console.log(`FAIL ${name}: settings: no page in settings_base.mjs`);
  for (const fault of faults) console.log(`FAIL settings.tsv: ${fault}`);
  const cured = [];
  for (const { pack, ...judged } of results.sort((a, b) => `${a.pack} ${a.name}`.localeCompare(`${b.pack} ${b.name}`))) {
    const verdict = verdictOf(judged, known);
    for (const fault of verdict.faults) console.log(`FAIL ${pack} ${judged.name}: settings: ${fault}`);
    bad += verdict.faults.length;
    cured.push(...verdict.cured.map((name) => `${pack} ${name}: settings: fixed: remove it from settings.tsv`));
  }
  bad += tellStale(cured);
  const figures = await figuresOf(contexts, chosen, all);
  bad += figures.lines.length;
  for (const line of figures.lines) console.log(line);
  console.log(`settings: ${results.length} settings of ${all.length} components, ${known.size} known, ${figures.shown} show a number, ${bad} fail, ${Math.round((Date.now() - started) / 1000)} s`);
  process.exit(bad > 0 || results.length === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(error);
    process.exit(1);
  });
}
