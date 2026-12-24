// Every setting a catalog accepts changes something (#1158): for every property of every component in every catalog, a page of the component
// (settings_base.mjs) is played with each of a set of values and without the property, and by the same hands after each: what is drawn, what
// assistive technology reads, what is sent and written. No difference at all is red, unless settings.tsv names the property with an issue;
// such a line is red again once the property does something. A value the core refuses does not count. Then figures.mjs asks whether the numbers a
// person reads are the numbers that were sent (#1543).
//
// RUNNER=... node settings.mjs [--jobs N] [--out DIR] [Component[.property] ...]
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

const step = 16000;
const rest = 1000000;
const viewport = [390, 844];
const tapsMost = 10;
const causeAt = 12;
const watched = { data: Object.fromEntries(['/chosen', '/route', '/text', '/number', '/date', '/picked', '/flag', '/open', '/from', '/to', '/nav/route', '/nav/stack'].map((path) => [path, null])) };
const common = [true, false, 0, 1, 2, 3, 100, 1000, -5, 'Zed', 'two', '/home', '2026-12-23', '2027-06-01', '2026-01-05', ['two'], ['one', 'two'], [9, 1, 4], { '@path': '/text' }, { event: { name: 'other' } }];
const hands = ['Enter', 'Space', 'ArrowRight', 'Enter', 'ArrowDown', 'Escape'];

export function componentsOf(catalogs, root) {
  const basic = loadBasic(root);
  const found = [];
  for (const [catalog, loaded] of catalogs) {
    if (catalog === basic.id) {
      for (const [name, type] of basic.types) found.push({ pack: 'basic', catalog, name, properties: type.schema.map((each) => ({ name: each.name, values: each.values, kind: each.kind })) });
      continue;
    }
    const pack = catalog.split('.').at(-2);
    const document = JSON.parse(readFileSync(join(root, 'catalogs', pack, 'catalog.json'), 'utf8'));
    for (const [name, schema] of Object.entries(document.components)) {
      const properties = Object.entries(schema.properties ?? {}).filter(([key]) => key !== 'component').map(([key, value]) => ({ name: key, values: value.enum ?? [], type: value.type, ref: value.$ref }));
      found.push({ pack, catalog, name, properties });
    }
  }
  return found;
}

// The page of a component with `x` given: a root Column with it (or its parent) and a line after it, so that weight has room to take.
export function pageOf(all, component, given, state) {
  const base = bases[component.name];
  const x = { ...given, id: 'x', component: component.name };
  const parts = [x, ...(base.also ?? [])];
  const under = base.under && { ...base.under, id: 'u' };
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
    { frame: true, time: step }];
}

// A record without its `cause`, the number of the input's record: a page with one property more has one record more before it, which nobody sees or hears.
const uncaused = (bytes) => Buffer.concat([bytes.subarray(0, causeAt), bytes.subarray(causeAt + 4)]).toString('hex');

function seen(result) {
  return JSON.stringify([result.digest, result.a11y, result.a11yRows.map((row) => [row.numbers, row.name]), result.actions.map(uncaused),
    result.records.map(uncaused), result.cursor, result.keyboard, result.focus, result.data, result.nodes.map((node) => node.texts)]);
}

async function play(context, lines) {
  const stepper = new Stepper(context);
  const script = [{ scenario: {} }, ...lines, { expect: watched }];
  const [wide, high] = lines[0].viewport;
  const trace = [];
  let time = step;
  try {
    let { result } = await stepper.advance(script);
    const refused = result.applied.refused + result.frameRefused;
    trace.push(seen(result));
    const centres = result.places.filter(([, , left, top, width, height, hidden]) => !hidden && width > 0 && height > 0 && left + width / 2 < wide && top + height / 2 < high)
      .map(([, , left, top, width, height]) => [Math.floor(left + width / 2), Math.floor(top + height / 2)]).slice(-tapsMost);
    const act = async (input) => {
      time += step * 20;
      script.push({ frame: true, time }, { ...input, time }, { expect: watched });
      ({ result } = await stepper.advance(script));
      trace.push(seen(result));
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

async function judge(context, all, component, property) {
  const base = bases[component.name].x;
  const without = { ...base };
  delete without[property.name];
  const values = bases[component.name].values?.[property.name] ?? (property.values.length ? property.values : common);
  const tried = [...(property.name in base ? [base[property.name]] : []), ...values];
  const page = (given) => pageOf(all, component, given, bases[component.name].judgedWith?.[property.name]);
  // A required property has no page without it: the first use that compiles is what the others are held against.
  let plain = await play(context, page(without)).catch(() => null);
  if (!plain) plain = await play(context, page({ ...without, [property.name]: tried.shift() }));
  let taken = 0;
  for (const value of tried) {
    const other = await play(context, page({ ...without, [property.name]: value })).catch(() => null);
    if (!other || other.refused > plain.refused) continue;
    taken += 1;
    if (other.trace !== plain.trace) return { changes: true };
  }
  return { changes: false, taken };
}

function knownOf(root) {
  const lines = readFileSync(join(root, 'tools/scenario/settings.tsv'), 'utf8').split('\n').filter((line) => line && !line.startsWith('#'));
  return new Map(lines.map((line) => { const [component, property, why] = line.split('\t'); return [`${component}.${property}`, why]; }));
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
  const cases = all.filter((each) => bases[each.name]).flatMap((component) => component.properties.map((property) => ({ component, property })))
    .filter(({ component, property }) => words.length === 0 || words.includes(component.name) || words.includes(`${component.name}.${property.name}`));
  const chosen = all.map((component) => ({ ...component, properties: cases.filter((each) => each.component === component).map((each) => each.property) }));
  const known = knownOf(root);
  const results = [];
  let next = 0;
  const started = Date.now();
  const contexts = Array.from({ length: jobs }, (_, lane) => ({ root, runner: process.env.RUNNER, out: join(out, `lane${lane}`), ids: matrixIds(root, 'ant-light-comfortable'), table }));
  await Promise.all(contexts.map(async (context) => {
    while (next < cases.length) {
      const { component, property } = cases[next++];
      const name = `${component.name}.${property.name}`;
      const found = await judge(context, all, component, property).catch((error) => ({ error: error.message.slice(0, 200) }));
      results.push({ pack: component.pack, name, ...found });
    }
  }));
  writeFileSync(join(out, 'settings.json'), `${JSON.stringify(results, null, 1)}\n`);
  let bad = bare.length;
  for (const name of bare) console.log(`FAIL ${name}: settings: no page in settings_base.mjs`);
  const cured = [];
  for (const { pack, name, changes, taken, error } of results.sort((a, b) => `${a.pack} ${a.name}`.localeCompare(`${b.pack} ${b.name}`))) {
    let line = null;
    if (error) line = `not judged: ${error}`;
    else if (!changes && !known.has(name)) line = taken ? 'changes nothing' : 'judged nothing: the core refused every value';
    else if (changes && known.has(name)) cured.push(`${pack} ${name}: settings: fixed: remove it from settings.tsv`);
    if (line) console.log(`FAIL ${pack} ${name}: settings: ${line}`);
    bad += line ? 1 : 0;
  }
  bad += tellStale(cured);
  const figures = await figuresOf(contexts, chosen, all);
  bad += figures.lines.length;
  for (const line of figures.lines) console.log(line);
  console.log(`settings: ${results.length} properties of ${all.length} components, ${known.size} known, ${figures.shown} show a number, ${bad} fail, ${Math.round((Date.now() - started) / 1000)} s`);
  process.exit(bad > 0 || results.length === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(error);
    process.exit(1);
  });
}
