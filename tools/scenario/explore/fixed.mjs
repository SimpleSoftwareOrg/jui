// An input that has nowhere to write to says so and takes nothing (#1500). The components that write are not listed by hand: each property of
// each component of each catalog is given a path (settings_base.mjs has the pages), the component is pressed all over and gets keys and
// letters, and a property whose path changes is one it writes. Then all of them are given fixed values and the same hands play again: no data
// changes, no action goes out, and the tree says read-only. A component that writes nothing never says read-only. `stays` names the
// components that write and are no input: with a fixed value they still do their work, so they must not say read-only; a line whose component
// writes nothing is red. A number in `needsPath` is then given what no input can hold (`unheld`, #1543): read-only and unchanged again; one in `chooses`
// may write, but only one of its own options.
// `turns` are the read-only ones that still send an action for what they show. `keeps` are the ones that keep their state themselves: the hands must still change what is drawn.
// Each input also plays as the field of a FormItem with an error of the agent, which must go with the first change of the value and not before (#1559),
// and as a required field without a value: the press on the form's button sends nothing and a message stands (#1583).
//
// RUNNER=... node fixed.mjs [--jobs N] [--out DIR] [Component ...]
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { needsPath } from '../js/inputs.mjs';
import { flagNames } from '../js/invariants.mjs';
import { loadTable } from '../js/records.mjs';
import { matrixIds } from './play.mjs';
import { componentsOf, pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';
import { Stepper } from './stepper.mjs';

const stays = {
  DataGrid: 'sorts, scrolls and sends its row action',
  Dock: 'opens its tabs and sends its action',
  Dialog: 'shows what it holds', Drawer: 'shows its items', Popover: 'shows what it holds', Sheet: 'shows what it holds',
  NavBar: 'its items navigate, by /nav/route when its own route is fixed', NavigationRail: 'as NavBar',
  Palette: 'finds what is typed, sends its action and closes itself',
  List: 'its rows are the page\'s own components',
  Menu: 'its items act', Toast: 'its button acts',
  Tree: 'opens its branches and sends its action', TreeItem: 'opens for the time it is shown',
};
const turns = { Calendar: 'turns its months, and says so for the days it marks' };
const keeps = ['Tabs', 'Modal'];
const unheld = { 'a text': 'abc', 'a list': [1, 2], 'a number beyond 2^53': 2 ** 53 + 2 };
const chooses = { DataPager: { pageSize: [10, 20, 50, 100] } };
const act = { event: { name: 'go' } };
const agentError = 'The agent says no';
const needed = 'This field is required';
const second = 1000000;
const tapMicroseconds = 50000;
const across = 30;
const down = 24;
const pressesMost = 120;
const tabsMost = 6;
const keys = ['ArrowRight', 'ArrowDown', 'Space', 'Enter', 'ArrowUp', 'End', 'Escape'];
const readOnly = 2 ** flagNames.indexOf('readOnly');

const initial = (component, name) => {
  const { x, data } = bases[component.name];
  const value = x[name];
  return value?.['@path'] ? value['@path'].split('/').slice(1).reduce((at, part) => at?.[part], data) : value;
};

// The page with `paths` bound under /w and `fixed` as they are; an action wherever the component takes one.
function page(all, component, paths, fixed, values = {}) {
  const given = { ...bases[component.name].x };
  if (component.properties.some(({ name }) => name === 'action')) given.action = act;
  for (const name of paths) given[name] = { '@path': `/w/${name}` };
  Object.assign(given, fixed);
  const data = paths.map((name) => [name, values[name] ?? initial(component, name)]).filter(([, value]) => value !== undefined);
  return pageOf(all, component, given, { w: Object.fromEntries(data) });
}

async function play(context, lines, paths) {
  const stepper = new Stepper(context);
  const expect = { expect: { data: Object.fromEntries(paths.flatMap((name) => [`/w/${name}`, `/w/${name}/0`]).map((path) => [path, null])) } };
  const script = [{ scenario: {} }, ...lines, expect];
  let time = second;
  const advance = async (inputs) => {
    for (const input of inputs) script.push(...[input].flat().map((each, at) => ({ ...each, time: (time += at ? tapMicroseconds : second) })), { frame: true, time: (time += tapMicroseconds) }, expect);
    return (await stepper.advance(script)).results;
  };
  const slot = () => stepper.names.components.findIndex((each) => each?.componentId === 'x');
  try {
    const [first] = (await stepper.advance(script)).results;
    if (first.applied.refused + first.frameRefused > 0) return null;
    const results = [first, ...await advance([...Array(tabsMost).fill({ key: 'Tab' }).flatMap((tab) => [tab, { type: '7' }, ...keys.map((key) => ({ key }))])])];
    const box = first.places.find(([each]) => each === slot());
    if (box) {
      const [, , left, top, width, height] = box;
      const spots = [];
      for (let y = top + down / 2; y < top + height; y += down) for (let x = left + across / 2; x < left + width; x += across) spots.push([Math.floor(x), Math.floor(y)]);
      results.push(...await advance(spots.slice(0, pressesMost).map((at) => [{ pointer: ['down', ...at] }, { pointer: ['up', ...at] }])));
    }
    return { results, slot: slot() };
  } finally {
    await stepper.close();
  }
}

const said = (result) => JSON.stringify(result.data);
const changed = ({ results }, name) => results.some(({ data }) => [`/w/${name}`, `/w/${name}/0`].some((path) => JSON.stringify(data[path]) !== JSON.stringify(results[0].data[path])));
const tells = ({ results, slot }) => results[0].a11y.some(([each, , , flags]) => each === slot && (flags & readOnly) !== 0);
const valueOf = (entry) => (entry.kind === 'number' ? Number(entry.value) : entry.kind === 'bool' ? entry.value === 'true' : entry.kind === 'string' ? Buffer.from(entry.value, 'hex').toString() : undefined);

async function written(context, all, component) {
  const names = [];
  const after = {};
  for (const { name } of component.properties) {
    const played = await play(context, page(all, component, [name], {}), [name]).catch(() => null);
    if (!played || !changed(played, name)) continue;
    names.push(name);
    after[name] = played.results.map(({ data }) => valueOf(data[`/w/${name}`])).find((value) => value !== undefined);
  }
  return { names, after };
}

// The line in js/inputs.mjs: every property that makes the component read-only when it alone has no path, and none that is not written.
async function listed(context, all, component, fixed) {
  const names = Object.keys(fixed);
  const line = needsPath[component.name] ?? [];
  const faults = line.filter((name) => !names.includes(name)).map((name) => `needsPath names ${name}, which it does not write`);
  for (const name of names.filter((each) => !line.includes(each))) {
    const others = names.filter((each) => each !== name);
    const played = await play(context, page(all, component, others, { [name]: fixed[name] }), others);
    if (played && tells(played)) faults.push(`read-only without a path in ${name}, which needsPath in js/inputs.mjs does not name`);
  }
  return faults;
}

async function cut(context, all, component, names, after) {
  const faults = [];
  for (const name of (needsPath[component.name] ?? []).filter((each) => typeof (after[each] ?? initial(component, each)) === 'number')) {
    for (const [what, value] of Object.entries(unheld)) {
      const played = await play(context, page(all, component, names, {}, { [name]: value }), names);
      const options = chooses[component.name]?.[name];
      if (!played) faults.push(`the core refuses its page with ${what} in ${name}`);
      else if (options) {
        const others = played.results.slice(1).map(({ data }) => data[`/w/${name}`]).filter((each) => JSON.stringify(each) !== JSON.stringify(played.results[0].data[`/w/${name}`])).map(valueOf);
        faults.push(...others.filter((each) => !options.includes(each)).map((each) => `writes ${each} over ${what} in ${name}`));
      } else if (!tells(played)) faults.push(`does not say read-only with ${what} in ${name}`);
      else if (changed(played, name)) faults.push(`writes over ${what} in ${name}`);
    }
  }
  return faults;
}

// The input as the field of a FormItem that has an error of the agent (#1559): the error is drawn until the hands change the value, then no more.
function inItem(lines, all) {
  const catalogId = all.find(({ name }) => name === 'FormItem').catalog;
  const around = [{ id: 'form', '@catalogId': catalogId, component: 'Form', layout: 'vertical', children: ['item'] },
    { id: 'item', '@catalogId': catalogId, component: 'FormItem', label: 'Item', error: agentError, child: 'x' }];
  return lines.map((line) => {
    const parts = line.updateComponents?.components;
    if (!parts?.some(({ id }) => id === 'x')) return line;
    const held = parts.map((part) => (Array.isArray(part.children) ? { ...part, children: part.children.map((id) => (id === 'x' ? 'form' : id)) } : part));
    return { ...line, updateComponents: { ...line.updateComponents, components: [...held, ...around] } };
  });
}

const drawsText = ({ draws }, words) => draws.some((draw) => Buffer.from(draw.split(' ')[7] ?? '', 'hex').toString().includes(words));
const drawsError = (result) => drawsText(result, agentError);

async function answers(context, all, component, names) {
  const played = await play(context, inItem(page(all, component, names, {}), all), names).catch(() => null);
  if (!played) return ['not judged in a FormItem: the core refuses the page'];
  if (!drawsError(played.results[0])) return ['the error of its FormItem is not drawn'];
  const differs = (result, name) => changed({ results: [played.results[0], result] }, name);
  const first = played.results.findIndex((result) => needsPath[component.name].some((name) => differs(result, name)));
  if (first < 0) return ['not judged in a FormItem: no press or key changes its value'];
  const other = names.filter((name) => name !== 'open');
  const faults = [];
  if (played.results.slice(first).some(drawsError)) faults.push('the error of its FormItem about the old value stands beside the new one');
  if (played.results.slice(0, first).some((result) => !drawsError(result) && !other.some((name) => differs(result, name)))) faults.push('the error of its FormItem goes though nobody changed the value');
  return faults;
}

async function asks(context, all, component, names) {
  const button = [{ id: 'send', component: 'Button', variant: 'primary', child: 'send_t', action: { event: { name: 'send' } } }, { id: 'send_t', component: 'Text', text: 'Send' }];
  const lines = inItem(page(all, component, names, {}), all).map((line) => {
    if (line.updateDataModel) return { ...line, updateDataModel: { ...line.updateDataModel, value: { w: {} } } };
    const parts = line.updateComponents?.components;
    if (!parts?.some(({ id }) => id === 'item')) return line;
    const changedParts = parts.map((part) => (part.id === 'form' ? { ...part, children: ['send', 'item'] } : part.id === 'item' ? { id: 'item', '@catalogId': part['@catalogId'], component: 'FormItem', label: 'Item', required: true, child: 'x' } : part));
    return { ...line, updateComponents: { ...line.updateComponents, components: [...changedParts, ...button] } };
  });
  const stepper = new Stepper(context);
  try {
    const expect = { expect: {} };
    const { results } = await stepper.advance([{ scenario: {} }, ...lines, expect, { a11y: ['activate', 'send'] }, expect]);
    const [before, after] = results;
    if (before.applied.refused + before.frameRefused > 0) return ['not judged as a required field: the core refuses the page'];
    const faults = drawsText(before, needed) ? ['says that it is required before anybody has tried to send'] : [];
    if (after.actions.length > 0) faults.push('a required field without a value lets the form be sent');
    if (!drawsText(after, needed)) faults.push('a required field without a value says nothing when the form is sent');
    return faults;
  } finally {
    await stepper.close();
  }
}

async function judge(context, all, component) {
  const { names, after } = await written(context, all, component);
  const stay = stays[component.name];
  const fixed = Object.fromEntries(names.map((name) => [name, initial(component, name) ?? after[name]]));
  const played = await play(context, page(all, component, [], fixed), names);
  if (!played) return { names, faults: ['the core refuses its page with fixed values'] };
  const faults = [];
  const told = tells(played);
  if (needsPath[component.name] && (stay || names.length === 0)) faults.push('has a line in needsPath and is no input');
  if (stay && names.length === 0) faults.push('has a line in `stays` and writes nothing');
  if (keeps.includes(component.name) && played.results.every(({ digest }) => digest === played.results[0].digest)) faults.push('keeps its state itself, and no press or key changes what is drawn');
  if (names.length === 0 || stay) return { names, faults: told ? [...faults, 'says read-only and is no input'] : faults };
  faults.push(...await listed(context, all, component, fixed), ...await cut(context, all, component, names, after));
  faults.push(...await answers(context, all, component, names));
  faults.push(...await asks(context, all, component, names));
  if (!told) faults.push(`writes ${names.join(', ')}; with fixed values the tree does not say read-only`);
  if (played.results.some((result) => said(result) !== said(played.results[0]))) faults.push('changes data with fixed values');
  const acts = played.results.some(({ actions }) => actions.length > 0);
  if (turns[component.name] && !acts) faults.push('has a line in `turns` and sends nothing');
  if (!turns[component.name] && acts) faults.push(`sends an action with fixed values of ${names.join(', ')}`);
  return { names, faults };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const words = process.argv.slice(2);
  const option = (name, fallback) => (words.includes(name) ? words.splice(words.indexOf(name), 2)[1] : fallback);
  const jobs = Number(option('--jobs', 6));
  const out = option('--out', process.env.OUT ?? join(root, 'buck-out/fixed'));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  mkdirSync(out, { recursive: true });
  const catalogs = loadCatalogs(root);
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs };
  const all = componentsOf(catalogs, root);
  const asked = all.filter(({ name }) => words.length === 0 || words.includes(name));
  const results = [];
  let next = 0;
  const started = Date.now();
  await Promise.all(Array.from({ length: jobs }, async (_, lane) => {
    const context = { root, runner: process.env.RUNNER, out: join(out, `lane${lane}`), ids: matrixIds(root, 'ant-light-comfortable'), table };
    while (next < asked.length) {
      const component = asked[next++];
      const found = bases[component.name] ? await judge(context, all, component).catch((error) => ({ names: [], faults: [`not judged: ${error.message.slice(0, 200)}`] })) : { names: [], faults: ['no page in settings_base.mjs'] };
      results.push({ name: component.name, ...found });
    }
  }));
  const bad = results.flatMap(({ name, faults }) => faults.map((fault) => `FAIL ${name}: fixed_input: ${fault}`)).sort();
  for (const line of bad) console.log(line);
  const inputs = results.filter(({ name, names }) => names.length > 0 && !stays[name]).map(({ name, names }) => `${name}(${names.join(' ')})`).sort();
  console.log(`fixed_input: ${asked.length} components, ${inputs.length} inputs: ${inputs.join(', ')}; ${bad.length} fail, ${Math.round((Date.now() - started) / 1000)} s`);
  process.exit(bad.length > 0 || (words.length === 0 && inputs.length === 0) ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
