import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { basename, dirname, join, relative } from 'node:path';
import { actionMessage, parseResult } from './check.mjs';
import { compileScenario, readScenario } from './compile.mjs';
import { loadTable } from './records.mjs';
import { loadCatalogs } from './catalogs.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';

const entryName = 'ant-light-comfortable';
const entryIds = [0, 0, 1];

export const relations = {
  cadence: {
    variants: [{ name: 'input', variant: {} }, { name: 'every', variant: { cadence: 'extra', seed: 0 } },
      { name: 'random', variant: { cadence: 'extra', seed: 7 } }],
  },
};

function scenarioFiles(root, picked) {
  if (picked.length) return picked;
  const found = [];
  const pending = [join(root, 'scenarios')];
  while (pending.length) {
    const directory = pending.pop();
    for (const entry of readdirSync(directory, { withFileTypes: true })) {
      const path = join(directory, entry.name);
      if (entry.isDirectory() && entry.name !== 'goldens') pending.push(path);
      else if (entry.name.endsWith('.jsonl')) found.push(path);
    }
  }
  return found.sort();
}

function runVariant(context, path, entries, { name, variant }) {
  const compiled = compileScenario(context.table, entries, createAgent, variant);
  const group = relative(join(context.root, 'scenarios'), dirname(path));
  const out = join(context.out, group.startsWith('..') ? basename(dirname(path)) : group, basename(path, '.jsonl'), name);
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'steps.bin'), compiled.steps);
  const run = spawnSync(context.runner, [join(out, 'steps.bin'), out, ...entryIds.map(String)], { encoding: 'utf8' });
  const results = compiled.checks.map((check, index) => {
    const file = join(out, `check-${index}.txt`);
    return { line: check.line, result: existsSync(file) ? parseResult(readFileSync(file, 'utf8')) : null };
  });
  const shown = (bytes) => JSON.stringify(actionMessage(context.table, compiled.names, bytes));
  for (const { result } of results) if (result) result.shown = result.actions.map(shown);
  return { name, status: run.status, stderr: run.stderr.trim(), results };
}

function firstDifference(one, two) {
  if (!one.result || !two.result) return 'no result';
  const actions = one.result.shown.findIndex((action, index) => action !== two.result.shown[index]);
  if (actions >= 0 || one.result.shown.length !== two.result.shown.length) {
    return `action ${actions >= 0 ? actions : one.result.shown.length} differs: ${one.result.shown[actions] ?? '(none)'} against ${two.result.shown[actions] ?? '(none)'}`;
  }
  const paths = Object.keys(one.result.data).find((path) => JSON.stringify(one.result.data[path]) !== JSON.stringify(two.result.data[path]));
  if (paths) return `data ${paths} differs`;
  if (one.result.digest === two.result.digest) return null;
  const index = one.result.draws.findIndex((draw, at) => draw !== two.result.draws[at]);
  return `display list differs at record ${index}: ${one.result.draws[index] ?? '(none)'} against ${two.result.draws[index] ?? '(none)'}`;
}

function compare(name, runs) {
  const [base, ...others] = runs;
  const failures = [];
  for (const run of runs) {
    if (run.status !== 0) failures.push(`${name} [${run.name}]: the runner stopped (exit ${run.status}) ${run.stderr}`);
  }
  for (const other of others) {
    base.results.forEach((result, index) => {
      const difference = firstDifference(result, other.results[index]);
      if (difference) failures.push(`${name} expect #${index} (line ${result.line}): ${base.name} and ${other.name}: ${difference}`);
    });
  }
  return failures;
}

export function runRelations(context, path) {
  const entries = readScenario(path);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const optedOut = header.variants ?? {};
  const failures = [];
  const skipped = [];
  for (const [relation, { variants }] of Object.entries(relations)) {
    if (optedOut[relation]) {
      skipped.push(`${relation}: ${optedOut[relation]}`);
      continue;
    }
    failures.push(...compare(`${basename(path, '.jsonl')} ${relation}`, variants.map((variant) => runVariant(context, path, entries, variant))));
  }
  return { failures, skipped };
}

const [root, runner, out, ...picked] = process.argv.slice(2);
const context = { root, runner, out, table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) } };
let failed = 0;
let total = 0;
for (const path of scenarioFiles(root, picked)) {
  let outcome;
  try {
    outcome = runRelations(context, path);
  } catch (error) {
    outcome = { failures: [`${basename(path)}: ${error.message}`], skipped: [] };
  }
  total += 1;
  failed += outcome.failures.length ? 1 : 0;
  console.log(`${outcome.failures.length ? 'FAIL' : 'ok  '} ${relative(root, path)}${outcome.skipped.length ? ` (skipped ${outcome.skipped.join('; ')})` : ''}`);
  for (const failure of outcome.failures) console.log(`  ${failure}`);
}
console.log(`variants: ${total - failed} of ${total} scenarios keep every relation`);
process.exit(failed ? 1 : 0);
