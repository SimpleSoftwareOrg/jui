// [RUNNER=...] node tools/scenario/tests/smooth_test.mjs [OUT]: the judge of nothing_jumps (explore/smooth_judge.mjs, #1595) on made pictures: who is who after a
// row left, a list scrolled or a text became a button, and the number of what the scroll bar did before #1607.
import { deepStrictEqual, match, ok, strictEqual, throws } from 'node:assert';
import { spawnSync } from 'node:child_process';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { bands, changesOf, judge, pictureOf, pxPerDegree, rowsWent, shiftsOf, smoothed, together, touchedAt } from '../explore/smooth_judge.mjs';
import { busiest } from '../explore/smooth.mjs';
import { knownIn, verdictOf } from '../explore/smooth_known.mjs';

const none = 4294967295;
const roles = { text: 1, button: 2, list: 7, option: 4 };
const page = [0, 0, 400, 400];
const colours = { white: 'ffffffff', blue: '1677ffff', dark: '000000e0', clear: '00000000' };
const hundred = (numbers) => numbers.map((value) => String(Math.round(value * 100)));
const ends = ([left, top, width, height]) => [left, top, left + width, top + height];

// One picture: `parts` are { slot, item, role, at, kind, fill, border, says }, `bars` are boxes with their fill.
function picture(parts, { scrolls = [], bars = [], clip = page, view = null } = {}) {
  const line = (draw, { kind = 0, at, fill = colours.white, says = 0 }, within) => [String(draw), String(kind), ...hundred(at), ...hundred(ends(within)), fill, colours.clear, '0', '0', '0', '0', '0', '0', String(says)];
  return pictureOf({
    a11y: parts.map(({ slot, item = none, role = roles.text }) => [slot, item, role, 0]), owners: parts.map((part, at) => at), draws: parts.map(({ line: whole }) => whole ?? ''),
    paint: [...parts.map((part, at) => line(at, part, clip)), ...bars.map((bar) => line(parts.length, bar, page))], scrolls, clear: 'f5f5f5ff',
  }, 1, view);
}

const text = (says, left, top, more = {}) => ({ kind: 2, at: [left, top, 60, 14], fill: colours.dark, says, ...more });
const box = (left, top, width, height, more = {}) => ({ at: [left, top, width, height], ...more });
const changed = (before, after, shifts = [[0, 0]]) => changesOf(before, after, shifts);
const told = (changes) => changes.map(({ old, now }) => (!old ? `new ${now.raw[1]}` : !now ? `gone ${old.raw[1]}` : `${old.raw[1]} to ${now.raw[1]}`)).toSorted();
const rule = (before, after, more = {}) => judge(before, after, { shifts: [[0, 0]], perDegree: pxPerDegree.phone, ...more });
const strongest = (changes) => changes.toSorted((one, two) => two.pull - one.pull)[0];

const row = (item, says, top) => [box(0, top, 400, 40, { slot: 5, item, fill: colours.blue }), text(says, 10, top + 10, { slot: 5, item })];
const three = [...row(0, 11, 0), ...row(1, 12, 40), ...row(2, 13, 80)];

// A row removed in the middle: it is gone, the last one goes up by its height, and the first stays.
deepStrictEqual(told(changed(picture(three), picture([...row(0, 11, 0), ...row(1, 13, 40)]))), ['80 to 40', '90 to 50', 'gone 40', 'gone 50']);
// A row put in front: it is new, all others go down; none of them got other words.
deepStrictEqual(told(changed(picture(three.slice(0, 4)), picture([...row(0, 10, 0), ...row(1, 11, 40), ...row(2, 12, 80)]))), ['0 to 40', '10 to 50', '40 to 80', '50 to 90', 'new 0', 'new 10']);
// A row with other words is still that row, at its place.
deepStrictEqual(told(changed(picture(three), picture([...row(0, 11, 0), ...row(1, 22, 40), ...row(2, 13, 80)]))), ['50 to 50']);
// Rows that all say the same, scrolled by half a row: of the last one only the first text is painted, before and after. It is another row
// that is cut now, and nothing changed (packages/late_line_goes).
const alike = (item, top, whole = true) => [text(21, 10, top, { slot: 5, item }), ...(whole ? [text(22, 10, top + 55, { slot: 5, item })] : [])];
const cutRows = [picture([...alike(0, 0), ...alike(1, 80), ...alike(2, 160, false)], { clip: [0, 0, 400, 210] }), picture([...alike(0, -40), ...alike(1, 40), ...alike(2, 120), ...alike(3, 200, false)], { clip: [0, 0, 400, 210] })];
deepStrictEqual(told(changed(...cutRows, [[0, 0], [0, -40]])), []);

// Options of one component, no list items: three of four leave, the last one goes up with its mark (the finding on choice_kept).
const option = (says, top, fill) => [box(0, top, 16, 16, { slot: 6, role: roles.option, fill }), text(says, 26, top, { slot: 6, role: roles.option })];
const options = [...option(31, 0, colours.white), ...option(32, 40, colours.white), ...option(33, 80, colours.white), ...option(34, 120, colours.blue)];
const left = changed(picture(options), picture(option(34, 0, colours.blue)));
deepStrictEqual(told(left), ['120 to 0', '120 to 0', 'gone 0', 'gone 0', 'gone 40', 'gone 40', 'gone 80', 'gone 80']);
ok(left.every(({ old, now }) => !old || !now || old.fill === now.fill), 'no mark changed its colour');

// A list of rows scrolled by one row (table_pick_window): its offset does not say so, its texts do. Nothing changed.
const list = { scrolls: [[4, none, 1, 0, 0, 400, 120, 4000, 0, 0]], clip: [0, 0, 400, 120] };
const scrolled = [picture([...three, ...row(3, 14, 120)], list), picture([...row(0, 12, 0), ...row(1, 13, 40), ...row(2, 14, 80)], list)];
deepStrictEqual(rowsWent(...scrolled), [[0, -40]]);
deepStrictEqual(told(changed(...scrolled, [...shiftsOf(...scrolled, 40), ...rowsWent(...scrolled)])), []);
// A list may be painted further than the window goes: what stood below the window was not seen, and is not new when it comes up.
const lower = { scrolls: [[4, none, 1, 0, 0, 400, 380, 4000, 0, 0]], clip: [0, 0, 400, 440], view: [400, 400] };
const [low, up] = [picture([...three, ...row(3, 14, 360)], lower), picture([...row(0, 12, 0), ...row(1, 13, 40), ...row(3, 14, 320), ...row(4, 15, 370)], lower)];
deepStrictEqual(told(changed(low, up, [[0, 0], [0, -40]])), []);
// The same without a scroll is a change.
ok(told(changed(...scrolled)).length > 0);

// The same rows without numbers, as a table and a log paint them: whole rows under a header, in a clip larger than what is seen of them. The
// first and the last say the same words; one leaves under the header, the other enters below, and the header and a line at the foot stay.
const seen = { scrolls: [[9, none, 1, 0, 40, 400, 120, 4000, 0, 0]] };
const words = (says, top) => text(says, 10, top, { slot: 9 });
const fixed = [box(0, 0, 400, 40, { slot: 9 }), words(61, 13), words(62, 170)];
const ahead = [picture([...fixed, words(63, 53), words(64, 93), words(65, 133)], seen), picture([...fixed, words(64, 53), words(65, 93), words(63, 133)], seen)];
const went = [...shiftsOf(...ahead), ...rowsWent(...ahead)];
deepStrictEqual(told(changed(...ahead, went)), []);
// A line that really appears at the foot is still found.
const foot = picture([...fixed, words(64, 53), words(65, 93), words(63, 133), words(66, 190)], seen);
deepStrictEqual(told(changed(ahead[0], foot, went)), ['new 190']);

// A text half under the edge of its list: fewer letters are painted, but its words and its box are the same.
const half = (top, letters, height) => picture([{ ...text(letters, 10, top, { slot: 9 }), at: [10, top, 60, height], line: `2 10 ${top} 60 14 0 1 616263` }, words(73, top - 60)], seen);
deepStrictEqual(told(changed(half(150, 71, 10), half(130, 72, 14), [[0, 0], [0, -20]])), []);
ok(told(changed(half(150, 71, 10), half(130, 72, 14))).length > 0);

// A finger on a list asks nothing of the list; on a button in it, of the button.
const under = { places: [[9, none, 0, 0, 400, 400, 0], [3, none, 0, 0, 100, 40, 0]], scrolls: [[9, none, 1, 0, 0, 400, 400, 4000, 0, 0]] };
deepStrictEqual([touchedAt([50, 20], under), touchedAt([50, 200], under)], [[[0, 0, 100, 40]], []]);

// A text becomes a button (item_id_open): the text is gone, the button is new, and what stands below went down by 10.
const below = (top) => [box(0, top, 150, 2, { slot: 8, role: roles.option, fill: colours.blue }), text(41, 20, top - 20, { slot: 8, role: roles.option })];
const became = changed(picture([text(1, 0, 4, { slot: 7 }), ...below(92)]), picture([box(0, 0, 300, 32, { slot: 7, role: roles.button }), text(2, 120, 9, { slot: 7, role: roles.button }), ...below(102)]));
deepStrictEqual(told(became), ['72 to 82', '92 to 102', 'gone 4', 'new 0', 'new 9']);

// A layout that moves three components the same way is one event.
const stack = (top) => [1, 2, 3].map((slot) => text(50 + slot, 0, top + slot * 30, { slot }));
const moved = together(rule(picture(stack(0)), picture(stack(20))));
deepStrictEqual([moved.length, moved[0].part, moved[0].way], [1, 'page', '0,20']);

// The bar before #1607: 6 px at 40 % to 10 px at 80 % when a finger pulls the content. It must fail; the same bar moved along must not show.
const scroller = (offset) => ({ scrolls: [[4, none, 1, 0, 0, 400, 400, 1600, offset, 0]] });
const thumb = (offset, width, fill) => box(400 - 2 - width, 2 + ((396 - 99) * offset) / 1200, width, 99, { fill });
const barAt = (offset, width, fill) => picture([box(0, 0, 400, 400, { slot: 4, role: roles.list })], { ...scroller(offset), bars: [thumb(offset, width, fill)] });
const pulled = (before, after) => rule(before, after, { shifts: shiftsOf(before, after), busy: true });
const jumped = strongest(pulled(barAt(100, 6, '00000066'), barAt(120, 10, '000000cc')));
ok(jumped.part === 'scroll bar' && jumped.pull >= bands.fail, `the old bar: ${jumped.pull}`);
deepStrictEqual(pulled(barAt(100, 6, '00000066'), barAt(120, 6, '00000066')), []);

// Two scrollers that end at the same edge, one bar: it shows the offset of the inner one, so it is that one's, and nothing jumped.
const nested = (offset) => picture([box(0, 0, 400, 400, { slot: 4, role: roles.list })], { scrolls: [[4, none, 1, 0, 0, 400, 400, 500, 0, 0], [5, none, 1, 0, 0, 400, 400, 1600, offset, 0]], bars: [thumb(offset, 6, '00000066')] });
deepStrictEqual([...nested(300).bars.keys()], [`5 ${none} 1`]);
deepStrictEqual(pulled(nested(300), nested(600)), []);

// A strip with a bar of its own scrolls into the view, and its bar with it: nothing appeared. The same bar without a scroll did.
const strip = (top, bars) => picture([box(0, 0, 400, 400, { slot: 4, role: roles.list })], { scrolls: [[4, none, 1, 0, 0, 400, 400, 1600, 100 - top, 0], [6, none, 0, 0, top, 400, 40, 900, 0, 0]], bars });
const cross = box(2, 32, 176, 6, { fill: '00000066' });
const ofBar = (changes) => changes.filter(({ part }) => part === 'scroll bar');
deepStrictEqual(ofBar(pulled(strip(-100, []), strip(0, [cross]))), []);
deepStrictEqual(ofBar(pulled(strip(0, [cross]), strip(-100, []))), []);
ok(strongest(rule(strip(0, []), strip(0, [cross]))).pull >= bands.fail);

// A row of another colour comes to lie under a translucent bar that stands still: the bar did not change.
const passing = (fill) => picture([box(380, 0, 20, 40, { slot: 9, fill })], { scrolls: [[4, none, 1, 0, 0, 400, 400, 32000, 0, 0]], bars: [box(392, 2, 6, 24, { fill: '00000066' })] });
deepStrictEqual(ofBar(rule(passing('ffffffff'), passing('303030ff'))), []);

// A clock goes on by a second: one of its letters is another one, not the whole text.
const hex = (words) => Buffer.from(words).toString('hex');
const clock = (words) => picture([{ ...text(hex(words), 10, 10, { slot: 2 }), at: [10, 10, 69, 28] }]);
const [second, other] = [rule(clock('0:03:08'), clock('0:03:09')), rule(clock('0:03:08'), clock('Stopped'))].map((changes) => strongest(changes).pull);
ok(second < 0.7 * other && other >= bands.fail, `${second} ${other}`);
// In large letters too it is counted and does not fail. Another letter does, and so does a number that gets longer.
const large = (words) => picture([{ ...text(hex(words), 10, 10, { slot: 2 }), at: [10, 10, 160, 60] }]);
const [digits, letter, longer] = ['0:03:19', '0:03:0x', '0:03:080'].map((words) => strongest(rule(large('0:03:08'), large(words))).pull);
ok(digits < bands.fail && digits >= bands.warn && letter >= bands.fail && longer >= bands.fail, `${digits} ${letter} ${longer}`);
// The place whose number goes on most often in a second is told: three times here, the change a second later is not among them.
const goesOn = (id, ...pictures) => pictures.map((picture) => ({ page: 'one', pass: 'wheel', id, item: 0, counts: true, picture }));
deepStrictEqual(busiest([...goesOn('clock', 1, 33, 65), ...goesOn('flicker', 1, 9, 30, 33), { ...goesOn('words', 1)[0], counts: false }]), { place: 'one flicker 0 wheel', times: 3 });

// The same change in five steps of one direction is a movement: it pulls less than the jump.
const levels = ['00000066', '0000007a', '0000008e', '000000a2', '000000b8', '000000cc'];
const eased = smoothed(levels.slice(1).map((fill, at) => pulled(barAt(100, 6, levels[at]), barAt(100, 6, fill))), pxPerDegree.phone);
ok(eased.every((changes) => changes.every(({ pull, smooth }) => smooth && pull < bands.fail)));
// The last picture of a fade may be too faint to be seen: it is the same movement. A jump with two faint pictures after it stays a jump.
const fade = (...shades) => smoothed(shades.slice(1).map((fill, at) => pulled(barAt(100, 6, shades[at]), barAt(100, 6, fill))), pxPerDegree.phone).flat();
const [gentle, broken] = [fade('00000050', '00000078', '000000a0', '000000a1'), fade('00000050', '000000a0', '000000a1', '000000a2')];
ok(gentle.length === 2 && gentle.every(({ pull, smooth }) => smooth && pull < bands.fail), JSON.stringify(gentle.map(({ pull, smooth, facts }) => [pull, smooth, facts.step])));
ok(broken.length === 1 && !broken[0].smooth && broken[0].pull >= bands.fail, JSON.stringify(broken.map(({ pull, smooth, facts }) => [pull, smooth, facts.step])));

// The table: what is in it passes, what is not is new, a line without its jump is told as fixed; a page that could not be judged says nothing.
const line = (...fields) => fields.join('\t');
const known = knownIn(line('Button box colour', 'wheel', '#1', 'one,two', 'why'));
const finding = { type: 'Button', part: 'box', what: 'colour', pass: 'wheel', cause: 'after the wheel', pull: 80, picture: 3, id: 'go', from: null, to: { box: [0, 0, 1, 1] } };
const pageOf = (name, findings, errors = []) => ({ name, findings: findings.map((each) => ({ ...finding, ...each, page: name })), errors });
const verdict = (...pages) => verdictOf(pages, known, ['wheel']);
deepStrictEqual(verdict(pageOf('one', [{}]), pageOf('two', [{}])), { fresh: [], gone: [], known: 2 });
strictEqual(verdict(pageOf('three', [{}])).fresh.length, 1);
strictEqual(verdict(pageOf('one', [{}, { part: 'text' }])).fresh.length, 1);
strictEqual(verdict(pageOf('one', [{ cause: 'finger', pass: 'finger' }])).fresh.length, 1);
deepStrictEqual(verdict(pageOf('three', [{ pull: bands.fail - 1 }, { pass: 'own', cause: 'key' }])), { fresh: [], gone: [], known: 0 });
match(verdict(pageOf('one', [])).gone.join('|'), /^nothing_jumps: fixed: remove one from "Button box colour", wheel \(#1\)[^|]*$/);
deepStrictEqual(verdict(pageOf('one', [], ['no picture'])).gone, []);
deepStrictEqual(verdictOf([pageOf('one', [])], known, ['mouse']).gone, []);
for (const wrong of [line('Button box colour', 'key', '#1', 'one', 'why'), line('Button box colour', 'wheel', '1', 'one', 'why'), line('Button box colour', 'wheel', '#1', 'one', ''), line('Button box colour', 'wheel', '#1', 'one,one', 'why'), line('Button box colour', 'wheel', '#1', 'one,*', 'why')]) throws(() => knownIn(wrong), /smooth_known.tsv/);

// A line for every page: a new page with a Tooltip is known by itself, another jump there is new, and the line goes only when all pages were
// played and none needs it.
const tip = { type: 'Tooltip', part: 'text', what: 'appears', pass: 'mouse', cause: 'mouse' };
const tips = knownIn([line('Tooltip text appears', 'mouse', '#1', '*', 'why'), line('Button box colour', 'wheel', '#1', 'one', 'why')].join('\n'));
const all = (whole, ...pages) => verdictOf(pages, tips, ['mouse', 'wheel'], whole);
deepStrictEqual(all(true, pageOf('one', [{}]), pageOf('new', [tip])), { fresh: [], gone: [], known: 2 });
strictEqual(all(true, pageOf('one', [{}]), pageOf('new', [tip, { ...tip, part: 'box' }])).fresh.length, 1);
strictEqual(all(true, pageOf('one', [{}]), pageOf('new', [tip, {}])).fresh.length, 1);
match(all(true, pageOf('one', [{}]), pageOf('new', [])).gone.join('|'), /^nothing_jumps: fixed: remove the line for every page from "Tooltip text appears", mouse \(#1\)[^|]*$/);
deepStrictEqual(all(false, pageOf('one', [{}]), pageOf('new', [])).gone, []);
deepStrictEqual(all(true, pageOf('one', [{}]), pageOf('new', [], ['no picture'])).gone, []);

// The whole way with a runner: a page with a known jump fails without its line, passes with it, and fails for a line too much.
function played(name, table, stale) {
  const out = join(process.argv[2], name);
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'known.tsv'), table);
  const run = spawnSync(process.execPath, [join(import.meta.dirname, '../explore/smooth.mjs'), '--only', 'wheel', '--known', join(out, 'known.tsv'), '--out', out, 'scenarios/basic/page_fill_log.jsonl'], { encoding: 'utf8', env: { ...process.env, JUI_STALE: stale } });
  return { status: run.status, told: `${run.stdout}${run.stderr}` };
}
if (process.env.RUNNER && process.argv[2]) {
  const jump = (what) => line(`LogView ${what} appears`, 'wheel', '#1682', 'basic/page_fill_log', 'the arrow to the end of the log');
  const both = [jump('shadow'), jump('text')].join('\n');
  const without = played('without', '', 'red');
  strictEqual(without.status, 1, without.told);
  match(without.told, /^nothing_jumps: basic\/page_fill_log rows: LogView text appears \(wheel\), \d+ of 100/m);
  const listed = played('listed', both, 'red');
  strictEqual(listed.status, 0, listed.told);
  const much = `${both}\n${jump('box')}`;
  const stale = played('stale', much, 'red');
  strictEqual(stale.status, 1, stale.told);
  match(stale.told, /^nothing_jumps: fixed: remove basic\/page_fill_log from "LogView box appears"/m);
  strictEqual(played('warned', much, '').status, 0);
}
console.log(`smooth_test: ok, the old bar pulls ${Math.round(jumped.pull)}, eased at most ${Math.round(Math.max(...eased.flat().map(({ pull }) => pull)))}`);
