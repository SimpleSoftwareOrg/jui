import assert from 'node:assert/strict';
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { Compiler, Interner } from '../js/a2ui.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { NONE, loadTable } from '../js/records.mjs';
import { compileScenario } from '../js/compile.mjs';
import { numberOf } from '../js/fingers.mjs';
import { unreadKeys } from '../js/forms.mjs';
import { liveFailures } from '../js/refusals.mjs';
import { Pace, readMicroseconds, stepMicroseconds } from '../js/pace.mjs';
import { createIssues, filterIssues, issue } from '../../../demo/agent/issues.mjs';

const root = join(fileURLToPath(import.meta.url), '../../../..');
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const records = [];
const compiler = new Compiler(table, new Interner(table), (kind, values) => records.push({ kind, ...values }));

compiler.message({ createSurface: { surfaceId: 'main', catalogId: basic } });
compiler.message({
  updateComponents: {
    surfaceId: 'main',
    components: [
      { id: 'root', component: 'Modal', trigger: 'open', content: 'tabs' },
      { id: 'tabs', component: 'Tabs', tabs: [{ title: 'One', child: 'one' }, { title: 'Two', child: 'two' }] },
      { id: 'open', component: 'Button', child: 'label', variant: 'primary', action: { event: { name: 'open' } } },
    ],
  },
});

const kinds = (id) => {
  const slot = records.find((record) => record.kind === 'component' && record.component_id === id).component;
  return records.filter((record) => record.component === slot && record.kind !== 'component').map((record) => `${record.kind} ${record.key_name} ${record.key}`);
};
const catalog = records.find((record) => record.kind === 'catalog');
assert.equal(catalog.catalog_hash, 0x4d625000da803693n);
assert.equal(catalog.type_count, 18);
const modal = records.find((record) => record.component_id === 'root');
assert.equal(modal.type, 10);
assert.equal(modal.property_count, 0);
assert.deepEqual(kinds('root'), ['children trigger 0', 'children content 1']);
assert.deepEqual(kinds('tabs'), ['property tabs 0', 'children tabs/0/child 0', 'children tabs/1/child 0']);
assert.deepEqual(kinds('open'), ['children child 0', 'property variant 1', 'property action 2']);
const refused = (component) => {
  const strict = new Compiler(table, new Interner(table), () => {});
  strict.message({ createSurface: { surfaceId: 'main', catalogId: basic } });
  return assert.throws(() => strict.message({ updateComponents: { surfaceId: 'main', components: [component] } }));
};
refused({ id: 'bare', component: 'Button', child: 'label' });
refused({ id: 'odd', component: 'Icon', name: 'notAnIcon' });
assert.equal(records.find((record) => record.key_name === 'variant').key, 1);
const call = { '@call': 'openUrl', args: { url: 'https://example.org' } };
compiler.message({ updateComponents: { surfaceId: 'main', components: [{ id: 'go', component: 'Button', child: 'label', action: { functionCall: call } }] } });
const wrapped = records.findLast((record) => record.kind === 'property' && record.key_name === 'action');
assert.deepEqual(wrapped.text, compiler.program({ functionCall: call }));
assert.notDeepEqual(wrapped.text, compiler.program(call));
compiler.message({ juiAppendLog: { surfaceId: 'main', componentId: 'out', lines: ['ab', 'é'], clear: true } });
const log = records.findLast((record) => record.kind === 'log_append');
assert.equal(log.count, 2);
assert.equal(log.flags, table.enums.log_clear);
assert.deepEqual([...log.lines], [0x61, 0x62, 0, 0xc3, 0xa9, 0]);
assert.equal(records.at(-1).kind, 'commit');
compiler.message({ juiAnswered: { press: '0123456789abcdef-7' } });
assert.deepEqual(records.slice(-2).map(({ kind, input }) => [kind, input]), [['answered', 7], ['commit', undefined]]);
assert.throws(() => compiler.message({ juiAnswered: { press: '0123456789abcdef-07' } }), /no number of a press/);
assert.notEqual(NONE, 0);
assert.deepEqual(issue(0), { id: '101', number: 101, title: 'Fix the grid', labels: 'core' });
const logged = filterIssues('log');
assert.equal(logged.length, 50);
assert.deepEqual(logged.slice(0, 3).map((item) => item.number), [104, 114, 124]);
const picker = createIssues();
assert.deepEqual(picker.act({ name: 'issues.pick', context: { picked: ['124'] } }),
  [{ version: '1.0', updateDataModel: { surfaceId: 'issues', path: '/status', value: 'Picked #124' } }]);
assert.deepEqual(picker.act({ name: 'issues.pick', context: { picked: [] } }), []);
assert.equal(picker.act({ name: 'issues.filter', context: { query: 'log' } })[0].updateDataModel.juiWindow.length, 50);
// a wrong form of each kind of step, which was compiled into something else (#1762)
const wrong = [{ hover: 'delete' }, { hover: [1] }, { scroll: [1, 2] }, { viewport: 'phone' }, { pointer: ['down', 'ok'] }, { key: 7 }, { key: [] }, { type: 5 },
  { leave: [1, 2] }, { frame: 'next' }, { tap: 'open', time: '5' }, { refused: 'full' }, { ime: 'a' }, { preferences: 'dark' }, { burst: {} }, { burst: [{ hover: 'open' }] },
  { burst: [] }, { pointer: ['scroll', 1, 1] }, { ime: { text: 'a' } }, { ime: { phase: 'preedit', cursor: 1 } }, { preferences: { textScale: 'big' } }, { tap: 5 }, { tap: [1, 2] },
  { a11y: 'open' }, { a11y: ['focus'] }, { a11y: ['set_value', 'open', '9'] }, { agent: 'answer' }, { packages: 'late' }, { packages: 'load', bound: 'all' }, { expect: 'open' },
  { record: 7 }, { record: 'pointer', values: { pos_z: 1 } }, { record: 'pointer', values: { time: 5 } }];
for (const value of wrong) assert.throws(() => compileScenario(table, [{ line: 3, value }]), /^Error: line 3: (hover|scroll|viewport|pointer|key|type|leave|frame|time|refused|ime|preferences|burst|tap|a11y|agent|packages|bound|expect|record|record pointer): /, JSON.stringify(value));
// what stands beside a step and nothing reads: a second step in the line did not play, and a misspelled "time" did not count
const beside = (value) => unreadKeys([{ line: 3, value }]);
for (const value of [{ hover: [1, 1], key: 'Tab' }, { key: 'Tab', tiem: 5 }, { expect: {}, time: 5 }, { burst: [{ key: 'Tab', wait: 5 }] }, { hoover: [1, 1] }]) assert.match(beside(value) ?? '', /^line 3: (\w+: nothing reads|unknown step) /, JSON.stringify(value));
for (const value of [{ hover: [1, 1], time: 5 }, { frame: 1, time: 5, jump: true }, { version: '1.0', deleteSurface: {} }, { packages: 'load', bound: 0 }, { agent: 'respond', actions: [] }]) assert.equal(beside(value), null);
// a step of assistive technology takes its time as any other: the browser's player always counted it
const after = (...lines) => compileScenario(table, [...lines, { expect: {} }].map((value, index) => ({ line: index + 1, value }))).steps;
const named = [{ version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } }, { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: 'one' }] } }];
assert.deepEqual(after(...named, { a11y: ['focus', 'root'], time: 5000000 }, { key: 'Tab' }).slice(-80), after(...named, { a11y: ['focus', 'root'] }, { key: 'Tab', time: 5016000 }).slice(-80));

const headed = (scenario) => () => compileScenario(table, [{ line: 1, value: { scenario } }]);
for (const scenario of [{ pointer: 'mouse' }, { pointer: 'touch' }, { pointer: 'touch', device: 'phone' }, {}]) assert.doesNotThrow(headed(scenario));
for (const scenario of [{ pointer: 'mous' }, { pointer: 'mouse', device: 'phone' }]) assert.throws(headed(scenario), /^Error: line 1: pointer: /);
const seenMicroseconds = Number(/jui_shown_us = (\d+)/.exec(readFileSync(join(root, 'core/frame/shown.h'), 'utf8'))[1]);
assert.ok(readMicroseconds > seenMicroseconds, 'a scenario presses before the core takes the new picture as read');
const pace = new Pace();
pace.message();
assert.deepEqual([{ key: 'Tab' }, { tap: 'open' }, { tap: 'open' }].map((step) => pace.before(step)), [stepMicroseconds, readMicroseconds, stepMicroseconds]);
// two clicks close together with an expect between, the second stating its time: refused until a line pins the clock
const clicks = (...first) => compileScenario(table, [...first, { expect: {} }, { pointer: ['down', 1, 1] }, { pointer: ['up', 1, 1] },
  { expect: {} }, { pointer: ['down', 1, 1], time: 500000 }, { expect: {} }].map((value, index) => ({ line: index + 1, value }))).unpinned;
assert.match(clicks(), /^line \d: a click \d+ ms after the last one with an expect between: add \{"frame"/);
assert.equal(clicks({ frame: 1766000000000, time: 0 }), null);
// the list's late question after a clock line, and a scroll before any: refused until one stands before the scroll
const asks = { expect: { actions: [{ name: 'jui.visibleRange' }] } };
const late = (...first) => compileScenario(table, [...first, { scroll: [1, 1, 100] }, { frame: 1766000001000 }, asks].map((value, index) => ({ line: index + 1, value }))).unpinned;
assert.match(late(), /^line 3: a jui\.visibleRange after a "frame" line, and line 1 acts before any/);
assert.equal(late({ frame: 1766000000000 }), null);

const held = [];
const numbers = [['down', 100, 50], ['down', 300, 90], ['move', 120, 50], ['move', 290, 90], ['up', 120, 50], ['down', 110, 50], ['up', 290, 90], ['up', 110, 50], ['down', 9, 9]];
assert.deepEqual(numbers.map(([phase, x, y]) => numberOf(held, phase, x, y)), [0, 1, 0, 1, 0, 2, 1, 2, 0], 'a finger alone is number 0, one that joins it another (#1873)');

console.log('compile_test: ok');

for (const folder of ['scenarios/hosts', 'scenarios/demo']) {
  for (const name of readdirSync(join(root, folder), { recursive: true }).filter((file) => file.endsWith('.jsonl'))) {
    const header = readFileSync(join(root, folder, name), 'utf8').split('\n').find((line) => line.startsWith('{"scenario"'));
    assert.equal(JSON.parse(header ?? '{"scenario":{}}').scenario.page, true, `${folder}/${name}: a page of a host or of the demo fills the window: "page": true`);
  }
}

const said = (message) => ({ type: 'protocol-error', json: JSON.stringify({ error: { path: '/components/1', message } }) });
assert.deepEqual(liveFailures([said('not drawn')], ['/components/1: not drawn']), [], 'an error that the header names is no failure');
assert.equal(liveFailures([said('not drawn'), said('not drawn')], ['/components/1: not drawn']).length, 1, 'the second of the same is one');
assert.equal(liveFailures([], ['/components/1: not drawn']).length, 1, 'a named error that does not come is one');
assert.equal(liveFailures([{ type: 'error', error: 'lost' }], []).length, 1, 'an error of the driver is one');
