// The live player's own rules, without a browser (#1875): how a page is excused, where an excused one ends, and which finger a line moves.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';

const root = process.argv[2];
const { byFinger, excuseOf, playSteps, StillFails } = await import('./live/excuse.mjs');
const { Fingers } = await import('./live/fingers.mjs');
const { Live } = await import('./live/player.mjs');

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
