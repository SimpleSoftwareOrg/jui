// RUNNER=... node tools/scenario/tests/gestures_test.mjs OUT: gesture_kept (explore/gestures.mjs, #1624) must see every way to be wrong: changed
// copies of tools/scenario/gestures.tsv, each with one fault, must fail with their own message, and the table as it stands must not.
import { deepStrictEqual, match, ok } from 'node:assert';
import { mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { check } from '../explore/gestures.mjs';
import { readTable, sourcesOf, tableFindings } from '../explore/gestures_table.mjs';
import { componentsOf } from '../explore/hover_table.mjs';
import { contextOf } from '../explore/motion.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
const { RUNNER: runner } = process.env;
ok(runner, 'RUNNER: the scenario runner binary');
mkdirSync(out, { recursive: true });
const text = readFileSync(join(root, 'tools/scenario/gestures.tsv'), 'utf8');
const [head] = text.split('\n');
const context = contextOf(root, { runner, out });
const components = new Set([...componentsOf(context.table.catalogs)].map((name) => name.split('.')[1]));
const sources = sourcesOf(readFileSync(join(root, 'docs/gestures.md'), 'utf8'));
const faultsOf = (table) => tableFindings(readTable(table), components, root, sources);

deepStrictEqual(faultsOf(text), []);

const good = { component: 'Button', part: 'more', gesture: 'hold', promise: 'P', ant: '?', material: '?', android: '?', ios: '?', gap: '-', probe: 'button#pay@50,50', play: 'hold:700*', expect: 'action:1', source: 'S1', reason: 'R' };
const lineOf = (change) => Object.values({ ...good, ...change }).join('\t');
deepStrictEqual(faultsOf(`${text}${lineOf({})}\n`), []);
const wrong = [
  [{ component: 'Buton' }, /no catalog has a component Buton/],
  [{ gesture: 'pinch' }, /unknown gesture "pinch"/],
  [{ source: 'S99' }, /a source of "S99" does not stand/],
  [{ source: '' }, /a column is empty/],
  [{ gap: 'soon' }, /the gap "soon" is not/],
  [{ play: 'by:nothing.mjs' }, /judged by nothing\.mjs, which does not exist/],
  [{ play: 'hold:700' }, /the last step, and only that one, is judged/],
  [{ play: 'knock*' }, /has a step this check does not know/],
  [{ expect: 'fine' }, /has an expectation this check does not know/],
  [{ probe: 'pay' }, /is not PAGE#component/],
];
for (const [change, message] of wrong) match(faultsOf(`${text}${lineOf(change)}\n`).join('\n'), message);
match(faultsOf(`${text}${lineOf({})}\n${lineOf({})}\n`).join('\n'), /Button more hold: two rows/);
match(faultsOf(text.split('\n').filter((line) => !line.startsWith('Toast\t')).join('\n')).join('\n'), /^Toast: no row says what swipe_away does/m);

const playOf = (change) => check(context, readTable(`${head}\n${lineOf(change)}\n`));
const kept = await playOf({});
deepStrictEqual([kept.findings, kept.stale, kept.known, kept.plays], [[], [], [], 2]);
// each row plays what the page does not do; the message names it
const broken = [
  [{ expect: 'nothing' }, /something happened \(1 actions, the same data\)/],
  [{ expect: 'action:0' }, /1 actions were sent, not 0/],
  [{ expect: 'selects' }, /no text is selected/],
  [{ expect: 'gone:other' }, /other is still on the page/],
  [{ expect: 'seen:nobody' }, /nobody is not on the page/],
  [{ expect: 'moved:pay' }, /pay stands where it stood/],
  [{ expect: 'words:Pay_later' }, /"Pay later" is not on the page/],
  [{ expect: 'words!' }, /the same words stand on the page/],
  [{ probe: 'check#on@10,50', play: 'tap*', expect: 'data:/on=false' }, /\/on is true, not false/],
  [{ probe: 'check#on@10,50', play: 'double*', expect: 'data:/on!' }, /\/on is still false/],
  [{ probe: 'slider#volume@25,75', play: 'slide:180,0*', expect: 'data:/volume<40' }, /\/volume is \d+, not <40/],
  [{ probe: 'text#words@50,50', play: 'slide:60,0*', expect: 'nothing tap_acts' }, /the probe hits no part/],
  [{ probe: 'button#nobody@50,50' }, /not played: the page button has no component nobody/],
];
for (const [change, message] of broken) {
  const { findings } = await playOf(change);
  ok(findings.length > 0, `passes: ${JSON.stringify(change)}`);
  match(findings.join('\n'), message);
}
const known = await playOf({ gap: '#1', expect: 'action:0' });
deepStrictEqual([known.findings, known.stale, known.known.length], [[], [], 1]);
match(known.known[0], /^#1 Button \(more\) hold \[ant, material\]: promised "P", but 1 actions were sent, not 0/);
const cured = await playOf({ gap: '#1' });
match(cured.stale.join('\n'), /fixed: remove the gap #1 of Button \(more\) hold/);
console.log('gestures_test: ok');
