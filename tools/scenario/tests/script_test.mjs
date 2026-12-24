// node tools/scenario/tests/script_test.mjs: the relation `script` maps the words a person reads and types, and nothing the page is made of,
// and it is red when a filter finds another row.
import assert from 'node:assert/strict';
import { inCyrillic, typesOrFilters, wordsDifference } from '../js/script.mjs';

const mapped = (value) => inCyrillic([{ line: 1, value }])[0].value;
const update = (component) => mapped({ updateComponents: { surfaceId: 'main', components: [component] } }).updateComponents.components[0];

assert.deepEqual(mapped({ type: 'Tea 7' }), { type: 'Уда 7' });
assert.deepEqual(mapped({ ime: { phase: 'preedit', text: 'ab', start: 1, end: 2 } }).ime, { phase: 'preedit', text: 'аб', start: 2, end: 4 });
assert.deepEqual(update({ id: 'tea', component: 'Text', text: 'Tea ${/tea}', variant: 'body' }), { id: 'tea', component: 'Text', text: 'Уда ${/tea}', variant: 'body' });
assert.deepEqual(update({ id: 'tea', component: 'Modal', trigger: 'open', content: 'tea' }), { id: 'tea', component: 'Modal', trigger: 'open', content: 'tea' });
const data = (value) => mapped({ updateDataModel: { surfaceId: 'main', value } }).updateDataModel.value;
assert.deepEqual(data({ filter: 'price:ge:2,name:contains:Tea', link: 'https://example.com', day: '2026-12-24' }),
  { filter: 'price:ge:2,name:contains:Уда', link: 'https://example.com', day: '2026-12-24' });
const sent = { id: 'go', component: 'Button', child: 'go_t', action: { event: { name: 'go', context: { name: { '@path': '/name' } } } } };
const page = [{ updateComponents: { surfaceId: 'main', components: [sent] } }, { updateDataModel: { surfaceId: 'main', path: '/name', value: 'Tea' } }];
assert.equal(inCyrillic(page.map((value, line) => ({ line, value })))[1].value.updateDataModel.value, 'Уда');
assert.equal(typesOrFilters([{ value: { type: '12' } }, { value: { key: 'Tab' } }]), false);
assert.equal(typesOrFilters([{ value: { type: 'a' } }]), true);

const none = 4294967295;
const seen = (name, value) => ({ names: { components: [{ componentId: 'root' }] }, result: { shown: [], focus: [0, none], a11yRows: [{ name }],
  nodes: [{ numbers: [0, none], texts: ['', '', ''] }], owners: [0], draws: [`2 0 0 9 9 0 0 ${Buffer.from(name).toString('hex')}`], data: { '/name': { kind: 'string', value: Buffer.from(value).toString('hex') } } } });
assert.equal(wordsDifference(seen('Tea', 'Tea'), seen('Уда', 'Уда')), null);
assert.match(wordsDifference(seen('Tea', 'Tea'), seen('Мдлк', 'Уда')), /^rows 0: "Tea" against /);
assert.match(wordsDifference(seen('Tea', 'Tea'), seen('Уда', 'уда')), /^data \/name: /);
assert.match(wordsDifference(seen('Tea', 'Tea'), { ...seen('Уда', 'Уда'), result: { ...seen('Уда', 'Уда').result, draws: [] } }), /^drawn 0: "Tea" against ""/);
console.log('script_test: ok');
