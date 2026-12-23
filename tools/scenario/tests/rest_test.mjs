// The verdicts of the rest check (tools/scenario/js/rest.mjs, #1089): node --test tools/scenario/tests/rest_test.mjs
import assert from 'node:assert/strict';
import { mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import test from 'node:test';
import { Rest, parseRest, restFailures } from '../js/rest.mjs';

const root = join(import.meta.dirname, '../../..');
const clock = { every: 1000 };
const told = (text, listed) => restFailures(parseRest(text), listed).join('; ');

test('a scenario that comes to rest in the first 10 s passes', () => {
  assert.equal(told('window 90 88 60\nwindow 0 0 0\nstill 1600000 glide\n'), '');
});

test('a page that asks for a frame at every tick fails, drawn or not', () => {
  assert.match(told('window 600 0 60\nwindow 600 0 60\nstill 19990000 component\n'), /does not come to rest: 600 calls of the core and 0 frames drawn .*\(component\)/);
  assert.match(told('window 600 0 60\nwindow 600 0 60\nstill 19990000 component\n', clock), /runs faster than .* allows: 600 calls .* up to 60 in one second/);
});

test('a wake-up that is left fails', () => {
  assert.match(told('window 0 0 0\nwindow 0 0 0\nstill 0 nothing\nnext 60000000\n'), /a wake-up is left, 60\.0 s after the last line/);
});

test('a listed clock passes at its rate and fails when it is gone', () => {
  assert.equal(told('window 9 9 1\nwindow 10 10 1\nstill 19000000 component\nnext 20000000\n', clock), '');
  assert.match(told('window 0 0 0\nwindow 0 0 0\nstill 0 nothing\n', clock), /^fixed: remove it from/);
});

test('a run without an answer of the runner is not judged, and fails', () => {
  const out = mkdtempSync(join(tmpdir(), 'rest-'));
  const rest = new Rest(root);
  assert.deepEqual(rest.judge('demo/till', out), ['rest: not judged, the runner wrote no rest.txt']);
  assert.match(rest.line(), /judged 0 scenarios/);
  writeFileSync(join(out, 'rest.txt'), 'window 0 0 0\nwindow 0 0 0\nstill 0 nothing\n');
  assert.deepEqual(rest.judge('demo/till', out), []);
  assert.match(rest.line(), /judged 1 scenarios/);
  assert.ok(rest.missing().includes('rest: tools/scenario/rest.tsv lists demo/run_status, which did not run'));
  rmSync(out, { recursive: true });
});
