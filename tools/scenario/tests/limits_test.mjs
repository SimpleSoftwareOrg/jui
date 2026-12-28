// RUNNER=... node tools/scenario/tests/limits_test.mjs OUT: the rule nothing_lost (explore/limits.mjs, #588) on pages that lose something on
// purpose. The small page as it is loses nothing; each change of it is found as the loss it is. Then the verdicts on tools/scenario/limits.tsv.
import { deepStrictEqual, match, ok, throws } from 'node:assert';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { lossesOf, lossesOn, readTable, refusalsIn, repliesOf, verdictOf } from '../explore/limits.mjs';
import { pages } from '../explore/limits_pages.mjs';
import { contextOf } from '../explore/twins.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
mkdirSync(out, { recursive: true });
const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: 'ant-light-comfortable' });
const rowsMessage = 2;

async function lostKinds(label, page, view = 'phone') {
  const { losses, silent } = await lossesOn(context, label, page, view);
  deepStrictEqual(silent, losses.length > 0);
  return losses.map(({ kind }) => kind);
}

const chat = () => pages.chat_bound.build(12);
const table = () => pages.table_sorted.build(20);
deepStrictEqual(await lostKinds('chat', chat()), []);
deepStrictEqual(await lostKinds('table', table()), []);

const more = chat();
deepStrictEqual(await lostKinds('missing', { ...more, texts: [...more.texts, { mark: 'm9999', text: 'm9999 never sent' }] }), ['missing', 'unread']);
deepStrictEqual(await lostKinds('cut', { ...more, texts: more.texts.map((each, index) => (index === 3 ? { ...each, text: `${each.text} and more` } : each)) }), ['cut']);
deepStrictEqual(await lostKinds('message', { ...more, messages: [...more.messages, { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'more', component: 'Nothing' }] } }] }), ['message']);

const short = table();
delete short.messages[rowsMessage].updateDataModel.value[4].c1;
deepStrictEqual(await lostKinds('cells', short, 'desk'), ['cells']);
deepStrictEqual(await lostKinds('order', { ...table(), presses: 1 }), ['order']);

const text = { mark: 'm0000', text: 'm0000 hi' };
const drawn = (words) => ({ draws: [`text 0 0 200 22 0 0 ${Buffer.from(words).toString('hex')}`], nodes: [], a11yRows: [], applied: { refused: 2 }, frameRefused: 0 });
const judged = (words, errors) => lossesOf({ texts: [text] }, { refused: [], results: [drawn(words)], errors }).silent;
ok(judged('m0000 hi', []), 'a refused record passes in silence');
ok(judged('2 rows are not shown', []), 'a note without an error to the agent passes');
ok(judged('m0000 hi', ['A page holds at most 4,096 components']), 'an error without a note passes');
ok(!judged('2 rows are not shown', ['A page holds at most 4,096 components']), 'a page that says what is missing, to both, fails');

// Two answers to one message: the second line has no number. A note to a Dock is no refusal, every other word to it is (#1770).
const reply = (message) => `{"error":{"message":${JSON.stringify(message)}}}`;
const notes = ['x (Dock): "children" has 4, "tabs" has 51 (expected 52)', 'x (Dock): "tabs" has duplicate value "one"'];
const refusals = ['x (Dock): "tabs" is 5; a list', 'x (Dock): "children" has 4, "tabs" has 51 (expected 52); refused', 'x (Tabs): "tabs" has duplicate value "one"'];
const replies = repliesOf([`3 ${reply(notes[0])}`, reply(notes[1]), `7 ${reply(refusals[0])}`, reply(refusals[1]), reply(refusals[2]), '9 {"page":4}']);
deepStrictEqual(replies.map(({ index }) => index), [3, 3, 7, 7, 7, 9]);
deepStrictEqual(refusalsIn(replies).map(({ error, page }) => error?.message ?? page), [...refusals, 4]);

// A grid's rows: a row's name counts as told, and a row that draws more cells than it tells is untold (#1405).
const grid = { texts: [{ mark: 'r0000', text: 'r0000c0' }], cells: 'c', spoken: true };
const painted = (words) => `text 0 0 200 22 0 0 ${Buffer.from(words).toString('hex')}`;
const gridLosses = (...told) => lossesOf(grid, { refused: [], errors: [], results: [{ draws: [painted('r0000c0'), painted('r0000c1')], nodes: [],
  a11yRows: told.map((name) => ({ name })), applied: { refused: 0 }, frameRefused: 0 }] }).losses.map(({ kind }) => kind);
deepStrictEqual(gridLosses('r0000c0', 'r0000c1'), []);
deepStrictEqual(gridLosses('r0000c0'), ['untold']);
deepStrictEqual(gridLosses(), ['unread']);

const entry = { size: 60, issue: '#1', losses: ['missing'] };
const played = (size, ...kinds) => ({ size, silent: kinds.length > 0, losses: kinds.map((kind) => ({ kind, text: `${kind} lost` })) });
const verdict = (known, ...plays) => verdictOf({ name: 'chat', view: 'phone', entry: known, plays })[0] ?? 'passes';
match(verdict(entry, played(30), played(60, 'missing')), /^passes$/);
match(verdict(undefined, played(480)), /^passes$/);
match(verdict(undefined, played(480, 'frame')), /^chat phone: 480 messages of 300 letters: frame lost$/);
match(verdict(entry, played(30, 'missing')), /lost already here, limits.tsv says from 60 on \(#1\)/);
match(verdict(entry, played(30), played(60)), /nothing is lost any more: remove the line of #1/);
match(verdict(entry, played(30), played(60, 'missing', 'cut')), /more is lost than #1 says: cut lost$/);

const tsv = join(out, 'wrong.tsv');
for (const line of ['chat\tphone\t61\t#1\tcut', 'chat\tphone\t60\t\tcut', 'chat\tphone\t60\t#1\tall', 'chart\tphone\t60\t#1\tcut', 'chat\twatch\t60\t#1\tcut']) {
  writeFileSync(tsv, `${line}\n`);
  throws(() => readTable(tsv), /is not page, views/, line);
}
console.log('limits_test: ok');
