// RUNNER=... node tools/scenario/tests/settings_test.mjs OUT: the check that every setting changes something (explore/settings.mjs, #1158) on
// settings that do nothing on purpose. A setting that works is found working; the same one, taken off its pages as if nothing read it, is found
// dead, and a word that is drawn as another is named with it. Then the values, and the verdicts on tools/scenario/settings.tsv.
import { deepStrictEqual, ok } from 'node:assert';
import { join } from 'node:path';
import { judgeTrial, knownOf, settingsOf, trialsOf, componentsOf, verdictOf } from '../explore/settings.mjs';
import { kindOfSchema, valuesOf } from '../explore/settings_values.mjs';
import { contextOf } from '../explore/twins.mjs';

const root = join(import.meta.dirname, '../../..');
const context = contextOf(root, { runner: process.env.RUNNER, out: process.argv[2], matrix: 'ant-light-comfortable' });
const all = componentsOf(context.table.catalogs, root);

function setting(name) {
  const component = all.find((each) => each.name === name.split('.')[0]);
  return component.properties.flatMap((property) => settingsOf(component, property)).find((each) => each.name === name);
}

const trialOf = (name) => trialsOf(all, setting(name).component, setting(name))[0];
const listedIn = (name) => setting(name).property.takes.listed;

// The pages of a property as a component would see them that does not read it, or reads `word` as `other`.
function changed(name, change) {
  const { without, given } = structuredClone(trialOf(name));
  for (const [, page] of given) change(page.find((line) => line.updateComponents).updateComponents.components.find(({ id }) => id === 'x'));
  return { without, given };
}

const judged = async (name, trial) => {
  const { changes, taken, onlySet = false, alike } = await judgeTrial(context, trial, 0, listedIn(name));
  ok(taken > 1, `${name}: ${taken} values taken`);
  return { changes, onlySet, alike };
};

const works = { changes: true, onlySet: false, alike: [] };
const dead = { changes: false, onlySet: false, alike: [] };
for (const name of ['Image.fit', 'DateTimeInput.min', 'DateTimeInput.max', 'MenuItem.shortcut', 'Text.juiSize',
  'Calendar.days', 'Calendar.min', 'Calendar.max']) {
  const property = name.split('.')[1];
  deepStrictEqual(await judged(name, trialOf(name)), works, name);
  const { changes, onlySet } = await judged(name, changed(name, (part) => { delete part[property]; }));
  deepStrictEqual({ changes, onlySet, alike: [] }, dead, `${name}, not read`);
}
deepStrictEqual((await judged('Image.fit', changed('Image.fit', (part) => { if (part.fit === 'cover') part.fit = 'fill'; }))).alike, [['fill', 'cover']]);
deepStrictEqual(await judged('DateTimeInput.min', changed('DateTimeInput.min', (part) => { part.min = '2027-06-01'; })), { changes: false, onlySet: true, alike: [] });
deepStrictEqual((await judgeTrial(context, trialsOf(all, setting('Tabs.tabs.title').component, setting('Tabs.tabs.title'))[0], 0)).changes, true);

const min = setting('DateTimeInput.min').property;
deepStrictEqual(valuesOf(min.takes, undefined, ['2027-06-01', 2, 1, true, null], {}), ['2027-06-01']);
deepStrictEqual(valuesOf(kindOfSchema({ type: 'integer', minimum: 1, maximum: 3 }, {}), 2, undefined, {}), [2, 1, 3]);
deepStrictEqual(valuesOf(kindOfSchema({ enum: ['one', 'two'] }, {}), 'one', undefined, {}), ['one', 'two']);

const table = (text) => knownOf(text, all).faults;
deepStrictEqual(table('# a line\n\nSelect\tsearchable\tnot read (#1)\nForm\tlayout=inline\tas vertical (#2)\nTabs\ttabs.title\tnot drawn (#3)'), []);
deepStrictEqual(table('Select\tgone\tnot read (#1)'), ['Select.gone: no catalog has this setting']);
deepStrictEqual(table('Form\tlayout=round\tnot read (#1)'), ['Form.layout=round: the catalog does not list this word']);
deepStrictEqual(table('Select\tsearchable\tnot read (#1)\nSelect\tsearchable\tnot read (#1)'), ['Select.searchable: named twice']);
deepStrictEqual(table('Select\tsearchable\tnot read').length, 1);

const known = new Map([['A.dead', ''], ['A.word=two', '']]);
const verdict = (name, found) => verdictOf({ name, taken: 2, changes: true, ...found }, known);
deepStrictEqual(verdict('A.live', {}), { faults: [], cured: [] });
deepStrictEqual(verdict('A.other', { changes: false }), { faults: ['changes nothing'], cured: [] });
deepStrictEqual(verdict('A.dead', { changes: false }), { faults: [], cured: [] });
deepStrictEqual(verdict('A.dead', {}), { faults: [], cured: ['A.dead'] });
deepStrictEqual(verdict('A.word', { alike: [['two', 'one']] }), { faults: [], cured: [] });
deepStrictEqual(verdict('A.word', { alike: [['three', 'one']] }), { faults: ['three does the same as one'], cured: ['A.word=two'] });
deepStrictEqual(verdict('A.live', { error: 'no runner' }).faults, ['not judged: no runner']);
console.log('settings_test: a setting that is not read, a word read as another and a table with a wrong line are red');
