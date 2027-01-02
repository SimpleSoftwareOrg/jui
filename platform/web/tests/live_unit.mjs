// The live player's own rules, without a browser (#1875): how a page is excused, where an excused one ends, which finger a line moves, and
// what the check of the element that takes the keys waits for (#1917), and the steps of a burst and of raw records (#1163). And the
// player with the clock of the test: what its list says of a scenario, and when it asks again whether the page is at rest.
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';

const root = process.argv[2];
const { byFinger, excuseOf, ownRules, playSteps, StillFails } = await import('./live/excuse.mjs');
const { Fingers } = await import('./live/fingers.mjs');
const { Live } = await import('./live/player.mjs');
const { HeldFiles, OwnTimeLive } = await import('./live/own_time.mjs');

const mouse = { webkit: false, webgl: false, touch: false };
const passes = { mouse, touch: { ...mouse, touch: true }, webgl: { ...mouse, webgl: true }, webglTouch: { ...mouse, webgl: true, touch: true }, webkit: { webkit: true, webgl: false, touch: true } };
const excusedIn = (header) => Object.keys(passes).filter((pass) => excuseOf(header, passes[pass]));
const byTouch = { notLive: { touch: '#1 a reason' } };
assert.deepEqual(excusedIn(byTouch), ['touch', 'webglTouch']);
for (const own of [{ pointer: 'touch' }, { device: 'phone' }]) assert.deepEqual(excusedIn({ ...own, ...byTouch }), ['mouse', 'touch', 'webgl', 'webglTouch'], 'a page of a finger is one in every pass');
assert.deepEqual(excusedIn({ notLive: { mouse: '#1 a reason' } }), ['mouse']);
assert.deepEqual(excusedIn({ notLive: { webgl: '#1 a reason' } }), ['webgl', 'webglTouch']);
assert.deepEqual(excusedIn({ notLive: { webkit: '#1 a reason' } }), ['webkit']);
assert.deepEqual(excusedIn({ notLive: { all: '#1 a reason' } }), Object.keys(passes));
assert.deepEqual(excusedIn({}), []);
assert.deepEqual(excuseOf({ pointer: 'touch', ...byTouch }, passes.webgl), { why: '#1: a reason', sometimes: false, name: 'touch' });
assert.equal(excuseOf({ pointer: 'touch', notLive: { 'sometimes:touch': '#1 a reason' } }, passes.webgl).sometimes, true);
assert.equal(byFinger({}, false), false);
console.log('ok   an excuse is looked up by how the page is played');

// Three steps, the second and third of which fail.
async function played(excused) {
  const live = new Live(null, null, 'planted');
  const seen = [];
  live.excused = excused;
  live.step = async (step) => {
    seen.push(step);
    live.checks += 1;
    if (step > 1) live.fail(`step ${step}`);
  };
  const over = await playSteps(live, [1, 2, 3], async () => {});
  assert.equal(live.excused, false, 'what comes after the steps is told as ever');
  return { over, seen, failures: live.failures.length, firstFailed: live.firstFailed };
}
assert.deepEqual(await played(true), { over: true, seen: [1, 2], failures: 1, firstFailed: 2 });
assert.deepEqual(await played(false), { over: false, seen: [1, 2, 3], failures: 2, firstFailed: 2 });
const thrown = new Live(null, null, 'planted');
await assert.rejects(playSteps(Object.assign(thrown, { excused: true, step: async () => { throw new Error('hung'); } }), [1], async () => {}), /^Error: hung$/);
assert.ok(new StillFails('x') instanceof Error);
console.log('ok   an excused page ends at its first failing check, any other one plays to its end');

const ruled = 'some/page\ttouch\tfails at 3\tthe reason\nsome/page\tmouse,touch\tlate 2 by 30\tit waits\n';
assert.deepEqual(ownRules(ruled, 'some/page', true), { excuse: { why: 'the reason', sometimes: false, name: 'this line', at: 3, from: 'live/own_time.tsv' }, late: { count: 2, by: 30 } });
assert.deepEqual([ownRules(ruled, 'some/page', false), ownRules(ruled, 'some/other', true)], [{ excuse: undefined, late: { count: 2, by: 30 } }, { excuse: undefined, late: { count: 0, by: 0 } }]);
const rows = readFileSync(new URL('./live/own_time.tsv', import.meta.url), 'utf8').split('\n').filter((line) => line && !line.startsWith('#')).map((line) => line.split('\t'));
for (const row of rows) {
  const [name, by, what, why, more] = row;
  assert.ok(existsSync(join(root, 'scenarios', `${name}.jsonl`)), `own_time.tsv: no scenario ${name}`);
  assert.ok(/^(mouse|touch|mouse,touch)$/.test(by) && /^(fails at [1-9]\d*|late [1-9]\d* by [1-9]\d*)$/.test(what) && why && more === undefined, `own_time.tsv: ${row}`);
}
const names = rows.flatMap(([name, by, what]) => by.split(',').map((each) => `${name} ${each} ${what.split(' ')[0]}`));
assert.equal(new Set(names).size, names.length, 'own_time.tsv says one thing once');

// A page that is asked whether it rests: after a look at it, after a file, after something was done to it, and with a picture undrawn.
let [calls, asked, page] = [0, 0, { now: 5, pendingRaf: 0, undrawn: 0, timers: [{ due: 9 }], workers: [] }];
const requested = { moves: 0, heard: async () => {}, knows: () => true, addresses: () => [] };
const files = { now: null, endsPage() {}, next: () => Infinity };
const clock = { idle: async () => { calls += 1; asked += 1; return page; } };
const resting = new OwnTimeLive({ calls: () => calls }, null, 'planted', { clock, sent: requested, files });
const rests = async (times, why) => {
  const { next } = await resting.calm();
  assert.deepEqual([asked, next], [times, 9], why);
};
await rests(1, 'the first time');
await resting.looks(async () => { calls += 1; });
await rests(1, 'what only looked changed nothing');
requested.moves += 1;
await rests(2, 'a file came');
calls += 1;
await rests(3, 'something was done to the page');
assert.deepEqual(resting.failures, []);
for (const [pendingRaf, failures] of [[1, 0], [0, 1], [0, 1]]) {
  page = { ...page, undrawn: 1, pendingRaf };
  calls += 1;
  await resting.calm();
  assert.equal(resting.failures.length, failures, 'a picture is told once, when no frame was asked for');
}
// The browser tells of a request before the server has it: the page is asked again when the server holds the file, and the file's time is known.
const server = {};
const slow = new HeldFiles(server, 100);
const waiting = new OwnTimeLive({ calls: () => calls }, null, 'planted', { clock: { idle: async () => ({ ...page, undrawn: 0 }) }, sent: { ...requested, addresses: () => ['/file'] }, files: slow });
slow.now = 5;
let rested = null;
const rest = waiting.calm().then((state) => { rested = state; });
for (let turns = 0; turns < 20; turns++) await null;
assert.equal(rested, null, 'a page does not rest while a file is on its way to the server');
server.before('/file');
await rest;
assert.equal(rested.next, 9);
page = { ...page, timers: [] };
waiting.rest = null;
assert.equal((await waiting.calm()).next, 105, 'the file comes after its time');

Object.assign(resting.told, { late: 2, latest: 30 });
await resting.lateHolds({ count: 2, by: 30 });
assert.equal(resting.failures.length, 1);
await resting.lateHolds({ count: 1, by: 30 });
await resting.lateHolds({ count: 2, by: 29 });
assert.equal(resting.failures.length, 3);
assert.match(resting.failures[1], /2 answers came after their time/);
for (const [last, failures] of [[{ key: 'Enter' }, 3], [{ expect: {} }, 4]]) {
  Object.assign(resting, { seen: 1, steps: [last], sent: async () => [{ name: 'pay' }, { name: 'pay' }] });
  await resting.lateHolds({ count: 2, by: 30 });
  assert.equal(resting.failures.length, failures, 'an action sent after the last check is red');
}
// The first frame of a moment shows all that there is to show; before the first check the page is still coming.
// A file that lands between two frames excuses the second one; where the browser tells of none (WebKit) the server does.
const none = () => 3;
let at = 0;
for (const [checks, shown, failures, moves = none, asked = none] of [[1, 'bbb', 0], [1, 'abbb', 1], [1, 'abab', 1], [0, 'abbb', 0], [1, 'abbb', 0, () => at], [1, 'abbb', 1, () => Number(at > 1)], [1, 'abbb', 1, () => undefined], [1, 'abbb', 0, () => undefined, () => at]]) {
  const drawing = new OwnTimeLive({}, null, 'planted', { clock, sent: null, files });
  at = 0;
  const asks = async () => {
    drawing.rest = { moves: moves(at) };
    drawing.files = { asked: asked(at) };
    return { now: 5, pendingRaf: shown.length - at };
  };
  Object.assign(drawing, { checks, line: 7, calm: asks, frameAt: asks, page: async () => shown[at++] });
  await drawing.drawn();
  assert.equal(drawing.failures.length, failures, `${checks} checks, the pictures ${shown}, files ${[0, 1, 2].map(moves)}`);
}
console.log('ok   by the clock of the test: the list of scenarios, when the page is asked again, a picture that nobody draws, answers that are late or a frame late');

const fingers = new Fingers();
const sent = (type, x, y) => fingers.send(type, x, y).map((event) => `${event.type} ${event.touchPoints.map((point) => `${point.id}@${point.x},${point.y}`).join(' ')}`.trim());
assert.deepEqual(sent('touchStart', 500, 200), ['touchStart 1@500,200']);
assert.deepEqual(sent('touchMove', 400, 200), ['touchMove 1@400,200']);
assert.deepEqual(sent('touchStart', 800, 250), ['touchStart 1@400,200 2@800,250']);
assert.deepEqual(sent('touchMove', 780, 250), ['touchMove 1@400,200 2@780,250']);
assert.deepEqual(sent('touchEnd', 380, 200), ['touchMove 1@380,200 2@780,250', 'touchEnd 1@380,200'], 'Chrome is told which finger lifts');
assert.deepEqual(sent('touchStart', 20, 20), ['touchStart 2@780,250 1@20,20'], 'a number that is free is used again');
assert.deepEqual(sent('touchEnd', 20, 20), ['touchEnd 1@20,20']);
assert.deepEqual(sent('touchEnd', 780, 250), ['touchEnd'], 'the last one lifts with an empty list');
sent('touchStart', 1, 1);
sent('touchStart', 9, 9);
assert.deepEqual(sent('touchCancel'), ['touchCancel']);
assert.equal(fingers.held.length, 0);
const lines = readFileSync(join(root, 'scenarios/packages/dock_bars_two_fingers.jsonl'), 'utf8').split('\n').filter((line) => line.startsWith('{"pointer"')).map((line) => JSON.parse(line).pointer);
let most = 0;
for (const [phase, x, y] of lines) {
  sent({ down: 'touchStart', move: 'touchMove', up: 'touchEnd' }[phase], x, y);
  most = Math.max(most, fingers.held.length);
}
assert.deepEqual([most, fingers.held.length], [2, 0], 'the scenario of two fingers plays with two and leaves none');
console.log('ok   a second finger comes down, moves and lifts beside the first');

// What the page says of its focus, one answer after the other, the last one again and again; the guard of the wait ends it after ten.
const plainField = { editing: true, textarea: true, keyboard: true, flags: 0, field: [10, 10, 1, 20], caret: [10, 10, 1, 20], visible: [0, 0, 300, 300], scroll: [0, 0], inputMode: 'text', type: 'textarea', autocomplete: 'off' };
const patience = 10;
async function follows(...answers) {
  const live = new Live(null, null, 'planted');
  const { setTimeout: saved } = globalThis;
  let [asked, limit, late] = [0, 0, null];
  live.focusNow = async () => answers[Math.min(asked++, answers.length - 1)];
  live.goesOn = async () => { if (asked === patience) late(); };
  globalThis.setTimeout = (call, milliseconds) => { [late, limit] = [call, milliseconds]; };
  try { await live.keyboardFollows(9); } finally { globalThis.setTimeout = saved; }
  assert.equal(limit, 5000, 'the guard is that of a digest');
  return { asked, failures: live.failures.map((failure) => failure.replace(/^.*line 9: /, '')) };
}
const between = { ...plainField, flags: 1 };
const elsewhere = { ...plainField, field: [10, 90, 1, 20] };
assert.deepEqual(await follows(plainField), { asked: 1, failures: [] });
assert.deepEqual(await follows(between, between, plainField), { asked: 3, failures: [] }, 'the element is the new field\'s and the last answer the old one\'s');
assert.deepEqual(await follows(elsewhere, plainField), { asked: 2, failures: [] });
const [never, astray] = [await follows(between), await follows(elsewhere)];
assert.deepEqual(never.failures, ['the element that takes the keys is a textarea, not a password; autocomplete off, not one-time-code']);
assert.match(astray.failures[0], /^the textarea at 10,90,1,20 is not on the caret at 10,10,1,20$/);
assert.equal(never.asked, patience + 1, 'asked once more after the guard');
assert.deepEqual((await follows({ ...plainField, keyboard: false })).failures, ['the keyboard is down while a text field edits']);
console.log('ok   the element that takes the keys is compared once it agrees with the last answer, or at the deadline');

// A page that writes down what it is asked and answers a burst's frame with these kinds of record.
const kinds = { frame: 17, pointer: 13, key: 14, text: 15 };
async function burst(entries, came, { heldFrom, clock } = { heldFrom: 0, clock: 0 }) {
  const live = new Live(null, null, 'planted');
  const asked = [];
  Object.assign(live, { heldFrom, clock });
  live.page = async (call) => { asked.push(call); return call.startsWith('still(false') ? came.map((name) => kinds[name]) : { textarea: false }; };
  for (const name of ['pointer', 'key', 'type']) live[name] = async (value) => { asked.push(`${name} ${value}`); };
  await live.step({ line: 7, burst: entries });
  return { asked, clock: live.clock, wall: live.wall, failures: live.failures.map((failure) => failure.replace(/^.*line 7: /, '')) };
}
const late = [{ frame: 1766000000700, time: 2700000 }, { pointer: ['up', 40, 66], time: 2016000 }];
assert.deepEqual(await burst(late, ['frame', 'pointer'], { heldFrom: 0, clock: 2000000 }), {
  asked: ['still(true)', 'hold(2700)', 'hold(2016)', 'pointer up,40,66', 'hold(2700)', 'still(false, 1766000000700)'],
  clock: 2700000, wall: 1766000000700, failures: [] }, 'each event at its own time, the frame at the latest');
const keys = [{ key: 'Tab' }, { type: 'X' }];
assert.deepEqual((await burst(keys, ['frame', 'key', 'key', 'text'], { clock: 0 })).asked, ['still(true)', 'key Tab', 'type X', 'still(false, undefined)'], 'a clock that runs is not held for keys');
assert.deepEqual((await burst(keys, ['frame', 'key'])).failures, ['1 records of the 2 events of the burst came with its frame']);
await assert.rejects(burst([{ record: 'key', values: {} }], []), /line 7: unknown step/);
console.log('ok   a burst comes in with no frame between, and all of it with the next one');

async function returning(came, route) {
  const live = new Live({ send: async () => ({ result: { result: { value: came } } }) }, null, 'planted');
  await live.act({ record: 'route', values: { route } }, 7);
  return live.failures.map((failure) => failure.replace(/^.*line 7: /, ''));
}
assert.deepEqual(await returning('orders', 'orders'), []);
assert.deepEqual(await returning('staff', 'orders'), ['the way back led to "staff", expected "orders"']);
assert.deepEqual(await returning(false, 'orders'), ['the way back led to false, expected "orders"'], 'no answer in time');
assert.deepEqual(await returning(null, 'orders'), ['the page made no history entry to go back to']);
const turned = [];
const wheel = new Live({ send: async (method, event) => { turned.push([method, event.type, event.x, event.y, event.deltaX, event.deltaY, event.modifiers]); } }, null, 'planted');
await wheel.act({ record: 'pointer', values: { phase: 5, pos_x: 6208, pos_y: 23168, delta_y: 3840, modifiers: 1 } }, 7);
assert.deepEqual(turned, [['Input.dispatchMouseEvent', 'mouseWheel', 97, 362, 0, 60, 8]], 'Shift and the wheel');
await assert.rejects(wheel.act({ record: 'pointer', values: { phase: 1 } }, 7), /line 7: unknown step/);
console.log('ok   a raw record is played as what makes it: the way back, and a wheel with a modifier');

// What a check waits for with `holds`: true when the page says so, false when it does not by the limit, and never a throw.
const says = (...values) => new Live({ events: [], send: async () => ({ result: { result: { value: values.length > 1 ? values.shift() : values[0] } } }) }, null, 'planted');
assert.equal(await says(true).holds('it', 'it', 1), true);
assert.equal(await says(false).holds('it', 'it', 1), false, 'what does not hold by the limit is told');
console.log('ok   a wait for the page tells whether it came');
