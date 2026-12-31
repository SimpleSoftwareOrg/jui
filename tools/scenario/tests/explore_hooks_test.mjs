import assert from 'node:assert/strict';
import { chmodSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { Explorer, coverageReport, signature } from '../explore/explore.mjs';
import { matrixIds, play } from '../explore/play.mjs';
import { shrink } from '../explore/shrink.mjs';

const [out] = process.argv.slice(2);
const runner = process.env.RUNNER;
assert.ok(out, 'OUT directory argument is required');
assert.ok(runner, 'RUNNER env var is required');
rmSync(out, { recursive: true, force: true });
mkdirSync(out, { recursive: true });

const root = join(import.meta.dirname, '../../..');
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const ids = matrixIds(root, 'ant-light-comfortable');

const calls = [];
const context = { table, runner, ids, out: join(out, 'steps') };
const baseOptions = {
  start: 'till',
  seed: 5,
  steps: 10,
  seconds: null,
  until: null,
  matrix: 'ant-light-comfortable',
  viewport: '390x844',
  scale: 1,
  textScale: 100,
  pointer: 'mouse',
  out: join(out, 'found'),
  trace: join(out, 'with-hook.trace'),
  episode: 60,
  shrinkRuns: 400,
};
const explorer = await new Explorer(context, {
  ...baseOptions,
  onStep(steps, facts, pictureDir) {
    calls.push({ count: steps.length, last: steps.at(-1), digest: facts.results.at(-1)?.digest, pictureDir, exists: existsSync(pictureDir) });
  },
}).run();

assert.equal(explorer.steps, 10, 'the_call_sees_every_step_once: expected 10 steps');
assert.equal(calls.length, explorer.steps, 'the_call_sees_every_step_once: call count must match steps');
for (const [index, call] of calls.entries()) {
  assert.ok(call.count > 0, `step ${index}: steps must be non-empty`);
  assert.ok(call.last?.expect !== undefined, `step ${index}: steps must end in expect`);
  assert.ok(typeof call.digest === 'string' && call.digest.length > 0, `step ${index}: facts must hold last check digest`);
  assert.ok(call.exists, `step ${index}: pictureDir must exist`);
}

for (const seed of [1, 5, 11]) {
  const plainTrace = join(out, `seed-${seed}-plain.trace`);
  const hookedTrace = join(out, `seed-${seed}-hooked.trace`);
  await new Explorer({ table, runner, ids, out: join(out, `seed-${seed}-plain`) }, {
    ...baseOptions,
    seed,
    out: join(out, `seed-${seed}-plain-found`),
    trace: plainTrace,
  }).run();
  await new Explorer({ table, runner, ids, out: join(out, `seed-${seed}-hooked`) }, {
    ...baseOptions,
    seed,
    out: join(out, `seed-${seed}-hooked-found`),
    trace: hookedTrace,
    onStep() {},
  }).run();
  const plain = readFileSync(plainTrace, 'utf8');
  const hooked = readFileSync(hookedTrace, 'utf8');
  assert.equal(plain.trim().split('\n').length, 10, `the_steps_of_a_seed_are_the_same_as_before: seed ${seed} must have 10 steps`);
  assert.equal(hooked, plain, `the_steps_of_a_seed_are_the_same_as_before: seed ${seed} trace differs with onStep`);
}

assert.ok(explorer.coverage instanceof Map && explorer.coverage.size > 0, 'coverage Map must be exposed and non-empty');
assert.ok(coverageReport(explorer.coverage).length > 0, 'coverageReport must be exported and non-empty');
assert.equal(signature({ rule: 'accessible_name', type: 'Button', component: 'b', detail: 3 }), 'accessible_name|Button|3');

let fakeNow = 1766000000000;
Date.now = () => fakeNow;
const advance = (ms) => { fakeNow += ms; };
const noisy = Array.from({ length: 120 }, (_, index) => ({ key: 'Tab', time: index + 1 }));
let shrinkCalls = 0;
const started = fakeNow;
const shrunk = shrink([], noisy, () => {
  shrinkCalls += 1;
  advance(150);
  return shrinkCalls <= 2;
}, 400, false, started + 5000);
assert.equal(shrunk.stopped, true, 'the_end_holds_during_the_shortening: shrink must mark stopped when until hits');
assert.equal(shrunk.runs, shrinkCalls, 'the_end_holds_during_the_shortening: shrink runs must match calls');
assert.equal(fakeNow - started, shrinkCalls * 150, 'the_end_holds_during_the_shortening: clock advances only by simulated work');
assert.ok(fakeNow >= started + 5000 && fakeNow - 150 < started + 5000, `the_end_holds_during_the_shortening: stopped at ${fakeNow - started} simulated ms instead of first step past 5000`);
assert.ok(shrunk.lines.length < noisy.length, 'the_end_holds_during_the_shortening: must keep shortest steps so far');
assert.ok(shrinkCalls < 40, `the_end_holds_during_the_shortening: ran ${shrinkCalls} calls instead of stopping`);

const plantedPath = join(root, 'tools/scenario/tests/invariants/unnamed_button.jsonl');
const planted = readFileSync(plantedPath, 'utf8')
  .split('\n').filter(Boolean).map((line) => JSON.parse(line));
const [plantedHeader, viewport, frame, ...messages] = planted;
const quietStartPath = join(out, 'quiet-start.jsonl');
writeFileSync(quietStartPath, `${[plantedHeader, viewport, frame, { expect: {} }].map((line) => JSON.stringify(line)).join('\n')}\n`);
const plantedWithNoise = [
  viewport,
  frame,
  ...messages.slice(0, -1),
  { key: 'Tab', time: 100000 },
  { key: 'Tab', time: 116000 },
  { key: 'Tab', time: 132000 },
  { expect: {} },
];

const reportContext = { table, runner, ids, out: join(out, 'report') };
const reportExplorer = new Explorer(reportContext, {
  ...baseOptions,
  start: quietStartPath,
  until: fakeNow - 1000,
  out: join(out, 'report-found'),
  trace: null,
});
await reportExplorer.report(
  { rule: 'accessible_name', type: 'Button', component: 'close', detail: 2 },
  plantedWithNoise,
);
assert.equal(reportExplorer.found.length, 1, 'report must save finding');
assert.equal(reportExplorer.found[0].notFullyShortened, true, 'report must set notFullyShortened');
assert.equal(reportExplorer.found[0].runs, 0, 'expired until must do 0 shrink runs');
const saved = JSON.parse(readFileSync(reportExplorer.found[0].path, 'utf8').split('\n')[0]);
assert.match(saved.scenario.title, /not fully shortened/, 'saved scenario title must mark not fully shortened');

const secondsExplorer = new Explorer({ table, runner, ids, out: join(out, 'seconds') }, {
  ...baseOptions,
  start: quietStartPath,
  seconds: 1,
  until: null,
  out: join(out, 'seconds-found'),
  trace: null,
});
secondsExplorer.started = fakeNow - 2000;
await secondsExplorer.report(
  { rule: 'accessible_name', type: 'Button', component: 'close', detail: 2 },
  plantedWithNoise,
);
assert.equal(secondsExplorer.found.length, 1, '--seconds must still save finding');
assert.ok(secondsExplorer.found[0].runs > 0, '--seconds must not stop shrinking');
assert.equal(secondsExplorer.found[0].notFullyShortened, undefined, '--seconds must not set notFullyShortened');
assert.ok(secondsExplorer.found[0].lines < plantedWithNoise.length, '--seconds must shrink the scenario');
const secondsSaved = JSON.parse(readFileSync(secondsExplorer.found[0].path, 'utf8').split('\n')[0]);
assert.doesNotMatch(secondsSaved.scenario.title, /not fully shortened/, '--seconds must not mark not fully shortened');

const slowCalls = join(out, 'slow-calls');
const slowDone = join(out, 'slow-done');
const slowWrapper = join(out, 'slow-runner.sh');
const quotedRunner = runner.replaceAll("'", "'\\''");
const quotedSlowCalls = slowCalls.replaceAll("'", "'\\''");
const quotedSlowDone = slowDone.replaceAll("'", "'\\''");
writeFileSync(slowWrapper, `#!/usr/bin/env bash
count=0
[ -f '${quotedSlowCalls}' ] && count="$(cat '${quotedSlowCalls}')"
count=$((count + 1))
echo "$count" > '${quotedSlowCalls}'
if [ "$count" -gt 1 ]; then
  exec tail -f /dev/null
fi
echo done >> '${quotedSlowDone}'
exec '${quotedRunner}' "$@"
`);
chmodSync(slowWrapper, 0o755);

const readCalls = (file) => (existsSync(file) ? Number(readFileSync(file, 'utf8').trim()) || 0 : 0);
const useBudgetClock = (start, callsFile, afterFirstMs, afterSecondMs) => {
  let stage = 0;
  Date.now = () => {
    if (stage === 0 && readCalls(callsFile) >= 1) {
      stage = 1;
      fakeNow = start + afterFirstMs;
    } else if (stage === 1) {
      stage = 2;
      fakeNow = start + afterSecondMs;
    }
    return fakeNow;
  };
};

const slowStart = fakeNow;
const slowExplorer = new Explorer({ table, runner, ids, out: join(out, 'slow-report') }, {
  ...baseOptions,
  start: quietStartPath,
  until: slowStart + 5000,
  out: join(out, 'slow-found'),
  trace: null,
});
slowExplorer.context = { table, runner: slowWrapper, ids, out: join(out, 'slow-report') };
useBudgetClock(slowStart, slowCalls, 4000, 5000);
try {
  await slowExplorer.report(
    { rule: 'accessible_name', type: 'Button', component: 'close', detail: 2 },
    plantedWithNoise,
  );
} finally {
  Date.now = () => fakeNow;
}
const slowCallCount = readCalls(slowCalls);
const slowFinished = existsSync(slowDone) ? readFileSync(slowDone, 'utf8').trim().split('\n').filter(Boolean).length : 0;
assert.equal(slowCallCount, 2, 'the_end_holds_during_the_shortening: filled must not invoke a third play once budget is spent');
assert.equal(slowFinished, 1, 'the_end_holds_during_the_shortening: second slow play must be killed by timeout');
assert.equal(slowExplorer.found[0].notFullyShortened, true, 'slow report must set notFullyShortened when timed out');
const slowSaved = JSON.parse(readFileSync(slowExplorer.found[0].path, 'utf8').split('\n')[0]);
assert.match(slowSaved.scenario.title, /not fully shortened/, 'slow report title must mark not fully shortened');

const exhaustedCalls = join(out, 'exhausted-calls');
const exhaustedWrapper = join(out, 'exhausted-runner.sh');
const quotedExhaustedCalls = exhaustedCalls.replaceAll("'", "'\\''");
writeFileSync(exhaustedWrapper, `#!/usr/bin/env bash
count=0
[ -f '${quotedExhaustedCalls}' ] && count="$(cat '${quotedExhaustedCalls}')"
count=$((count + 1))
echo "$count" > '${quotedExhaustedCalls}'
exec '${quotedRunner}' "$@"
`);
chmodSync(exhaustedWrapper, 0o755);

const exhaustedStart = fakeNow;
const exhaustedExplorer = new Explorer({ table, runner, ids, out: join(out, 'exhausted-report') }, {
  ...baseOptions,
  start: quietStartPath,
  until: exhaustedStart + 5000,
  out: join(out, 'exhausted-found'),
  trace: null,
});
exhaustedExplorer.context = { table, runner: exhaustedWrapper, ids, out: join(out, 'exhausted-report') };
useBudgetClock(exhaustedStart, exhaustedCalls, 5000, 5000);
try {
  await exhaustedExplorer.report(
    { rule: 'accessible_name', type: 'Button', component: 'close', detail: 2 },
    plantedWithNoise,
  );
} finally {
  Date.now = () => fakeNow;
}
assert.equal(readCalls(exhaustedCalls), 1, 'the_end_holds_during_the_shortening: report must not reset budget after the first play');
assert.equal(exhaustedExplorer.found[0].notFullyShortened, true, 'exhausted budget must set notFullyShortened');
const exhaustedSaved = JSON.parse(readFileSync(exhaustedExplorer.found[0].path, 'utf8').split('\n')[0]);
assert.match(exhaustedSaved.scenario.title, /not fully shortened/, 'exhausted budget title must mark not fully shortened');

const stoppedCalls = join(out, 'stopped-calls');
const stoppedWrapper = join(out, 'stopped-runner.sh');
writeFileSync(stoppedWrapper, `#!/usr/bin/env bash
count=0
[ -f '${stoppedCalls.replaceAll("'", "'\\''")}' ] && count="$(cat '${stoppedCalls.replaceAll("'", "'\\''")}')"
count=$((count + 1))
echo "$count" > '${stoppedCalls.replaceAll("'", "'\\''")}'
if [ "$count" -gt 1 ]; then
  exec tail -f /dev/null
fi
exec '${quotedRunner}' "$@"
`);
chmodSync(stoppedWrapper, 0o755);

const stoppedStart = fakeNow;
const stoppedExplorer = new Explorer({ table, runner, ids, out: join(out, 'stopped-report') }, {
  ...baseOptions,
  start: quietStartPath,
  until: stoppedStart + 5000,
  out: join(out, 'stopped-found'),
  trace: null,
});
stoppedExplorer.context = { table, runner: stoppedWrapper, ids, out: join(out, 'stopped-report') };
useBudgetClock(stoppedStart, stoppedCalls, 4000, 5000);
try {
  await stoppedExplorer.report(
    { rule: 'runner_stopped', type: null, component: null, stderr: 'timed out' },
    plantedWithNoise,
  );
} finally {
  Date.now = () => fakeNow;
}
assert.equal(readCalls(stoppedCalls), 2, 'runner_stopped timeout must not invoke a third play once budget is spent');
assert.equal(stoppedExplorer.found[0].notFullyShortened, true, 'runner_stopped timeout must set notFullyShortened');
assert.equal(stoppedExplorer.found[0].lines, plantedWithNoise.length, 'timed out play must not match runner_stopped');

const fractionRun = play({ table, runner, ids, out: join(out, 'fraction') }, planted, 3000.5);
assert.equal(fractionRun.timedOut, undefined, 'a_limit_with_a_fraction_ends_like_a_whole_one: 3000.5 ms must play');
assert.equal(fractionRun.status, 0, 'a_limit_with_a_fraction_ends_like_a_whole_one: 3000.5 ms must exit 0');
assert.ok(fractionRun.results.length > 0, 'a_limit_with_a_fraction_ends_like_a_whole_one: 3000.5 ms must return results');

const fractionWrapper = join(out, 'fraction-runner.sh');
writeFileSync(fractionWrapper, `#!/usr/bin/env bash
exec tail -f /dev/null
`);
chmodSync(fractionWrapper, 0o755);
const fractionTimedOut = play({ table, runner: fractionWrapper, ids, out: join(out, 'fraction-timeout') }, planted, 200.5);
assert.equal(fractionTimedOut.timedOut, true, 'a_limit_with_a_fraction_ends_like_a_whole_one: 200.5 ms must answer timedOut');

console.log(`explore_hooks_test: ${calls.length} steps seen, shrink stopped after ${shrunk.runs} runs (${noisy.length} -> ${shrunk.lines.length} lines), slow report stopped with ${slowFinished} finished`);
