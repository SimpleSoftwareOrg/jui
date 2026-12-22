// RUNNER=... node tools/scenario/tests/twins_test.mjs OUT: the rule twins (explore/twins.mjs, #999) on pages that are wrong on purpose. The
// page as it is passes; a second copy that sends another action, shows another text or takes no input fails with its message, and so do a
// known entry that excuses nothing, an opening without room for two copies that does not say so, and one that has room but says it has none.
import { deepStrictEqual, match, ok } from 'node:assert';
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { openingOf } from '../explore/reach.mjs';
import { twinPage } from '../explore/twin_page.mjs';
import { contextOf, judge } from '../explore/twins.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
mkdirSync(out, { recursive: true });
const matrix = 'ant-light-comfortable';
const context = contextOf(root, { runner: process.env.RUNNER, out, matrix });
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const surfaceId = 'main';

const components = [
  { id: 'root', component: 'Column', children: ['pay', 'note'] },
  { id: 'pay', component: 'Button', child: 'label', action: { event: { name: 'pay' } } },
  { id: 'label', component: 'Text', text: 'Pay' },
  { id: 'note', component: 'TextField', label: 'Note', value: { '@path': '/note' } },
];
const opening = (header = {}) => ({
  header: { title: 'twins', ...header },
  time: 16000,
  lines: [
    { viewport: [320, 300] }, { version: '1.0', createSurface: { surfaceId, catalogId } },
    { version: '1.0', updateDataModel: { surfaceId, value: { note: '' } } }, { version: '1.0', updateComponents: { surfaceId, components } },
  ],
});

const changed = (id, change) => (table, page, shared) => {
  const lines = twinPage(table, page, shared);
  if (!shared) return lines;
  return lines.map((line) => (line.updateComponents ? { ...line, updateComponents: { ...line.updateComponents, components: line.updateComponents.components.map((each) => (each.id === id ? { ...each, ...change } : each)) } } : line));
};

async function failsWith(name, page, pageOf, message) {
  const { findings, error } = await judge(context, name, page, pageOf);
  ok(error === null && findings.length > 0, `${name}: no finding (${error})`);
  match(findings[0], message);
}

const good = await judge(context, 'good', opening());
deepStrictEqual({ findings: good.findings, error: good.error, left: good.left }, { findings: [], error: null, left: false });
ok(good.judged > 30, `the good page has only ${good.judged} cases`);
await failsWith('action', opening(), changed('pay', { action: { event: { name: 'refund' } } }), /^pay\[0\] in the second List, tap: actions differ: .*refund.*"name":"pay"/);
await failsWith('text', opening(), changed('label', { text: 'Buy' }), /^the page as it opens: picture differ/);
await failsWith('typing', opening(), changed('note', { value: { '@path': '/other' } }), /^note\[0\] in the second List, typing: data differ: .*\/note/);
await failsWith('stale', opening({ knownTwins: ['pay#1'] }), twinPage, /^fixed: remove pay#1 from knownTwins$/);
await failsWith('room', opening({ noTwins: 'too large' }), twinPage, /^fixed: remove noTwins, the page has room for both copies$/);
const known = await judge(context, 'known', opening({ knownTwins: ['pay#1'] }), changed('pay', { action: { event: { name: 'refund' } } }));
deepStrictEqual(known.findings, []);
const { noTwins, ...silent } = openingOf(join(root, 'scenarios/packages/log.jsonl'), 100, matrix).header;
ok(noTwins, 'log.jsonl has room for two copies now: take another opening for this test');
await failsWith('silent', { ...openingOf(join(root, 'scenarios/packages/log.jsonl'), 100, matrix), header: silent }, twinPage, /^not judged: the core refused a part of the page with two copies/);
const empty = await judge(context, 'empty', { ...opening(), lines: opening().lines.slice(0, 3) });
match(empty.error ?? '', /the two copies are not on the page/);
