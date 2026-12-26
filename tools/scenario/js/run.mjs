import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { basename, dirname, join, relative } from 'node:path';
import { isMainThread, workerData } from 'node:worker_threads';
import { inOrder, serveJobs } from './pool.mjs';
import { Checker, parseResult } from './check.mjs';
import { compileScenario, readScenario, uncheckedEnd, unseenPage } from './compile.mjs';
import { unreadKeys } from './forms.mjs';
import { lateChange } from './late_change.mjs';
import { KnownViolations, invariantFailures, readFindings, savePictures } from './invariants.mjs';
import { SameLook } from './same_look.mjs';
import { itemFailures } from './item_identity.mjs';
import { Rest, screenScenarios } from './rest.mjs';
import { refusalFailures } from './refusals.mjs';
import { loadTable } from './records.mjs';
import { loadCatalogs } from './catalogs.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';

const density = 'comfortable';

function matrixOf(root) {
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  return matrix.themes.flatMap((theme, themeId) => matrix.axes.modes.flatMap((mode, modeId) => matrix.axes.densities.map((named, densityId) => ({
    name: `${theme.theme}-${mode}-${named}`, ids: [themeId, modeId, densityId], usual: named === density && !theme.asked,
  }))));
}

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

function runOne(context, path) {
  const name = basename(path, '.jsonl');
  const read = readScenario(path);
  const unchecked = uncheckedEnd(read) ?? unreadKeys(read) ?? unseenPage(read) ?? lateChange(read);
  if (unchecked) return { name, checks: 0, failures: [`${name}: ${unchecked}`] };
  const compiled = compileScenario(context.table, readScenario(path), createAgent);
  if (compiled.unpinned) return { name, checks: compiled.checks.length, failures: [`${name}: ${compiled.unpinned}`] };
  const header = readScenario(path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const refused = refusalFailures(context.runner, compiled.messages, header.refusedMessages);
  if (refused.length) return { name, checks: compiled.checks.length, failures: refused.map((text) => `${name}: ${text}`) };
  const failures = [];
  const known = new KnownViolations(header);
  const looks = new SameLook(compiled.checks);
  const entries = context.matrix.filter((item) => (header.matrix ? header.matrix.includes(item.name) : item.usual));
  if (!entries.length) failures.push(`${name}: its matrix names no entry of theme/matrix.json, so nothing ran`);
  for (const entry of entries) {
    const group = relative(join(context.root, 'scenarios'), dirname(path));
    const out = join(context.out, group.startsWith('..') ? basename(dirname(path)) : group, name, entry.name);
    rmSync(out, { recursive: true, force: true });
    mkdirSync(out, { recursive: true });
    writeFileSync(join(out, 'steps.bin'), compiled.steps);
    const run = spawnSync(context.runner, [join(out, 'steps.bin'), out, ...entry.ids.map(String)], { encoding: 'utf8' });
    if (run.status !== 0) failures.push(`${name} [${entry.name}]: the runner stopped (exit ${run.status}) ${run.stderr.trim()}`);
    const checker = new Checker({
      table: context.table, names: compiled.names, out, matrix: entry.name, goldens: join(dirname(path), 'goldens'),
      name, density: `${entry.name.split('-')[0]}-${entry.name.split('-').at(-1)}`, update: context.update, tolerance: context.tolerance,
    });
    compiled.checks.forEach((check, index) => {
      const result = join(out, `check-${index}.txt`);
      const item = { ...check, index };
      if (existsSync(result)) checker.run(item, parseResult(readFileSync(result, 'utf8')));
      else checker.fail(item, 'the runner wrote no result (it stopped before this check)');
    });
    failures.push(...checker.failures);
    looks.judge(out);
    const findings = readFindings(out);
    if (findings.length) savePictures(out);
    failures.push(...invariantFailures({ compiled, known, out, label: `${name} [${entry.name}]`, findings }));
    failures.push(...context.rest.judge(relative(join(context.root, 'scenarios'), path).replace(/\.jsonl$/, ''), out).map((text) => `${name} [${entry.name}]: ${text}`));
  }
  failures.push(...itemFailures(relative(join(context.root, 'scenarios'), path).replace(/\.jsonl$/, ''), compiled.messages, known));
  failures.push(...looks.failures().map((text) => `${name}: ${text}`));
  failures.push(...known.stale().map((stale) => `${name}: ${stale}`));
  return { name, checks: compiled.checks.length, failures };
}

function contextOf(root, runner, out) {
  return {
    root, runner, out, table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) }, matrix: matrixOf(root),
    update: process.env.UPDATE === '1', tolerance: Number(process.env.TOLERANCE ?? 0),
  };
}

// One scenario, with what it adds to the count of runs judged at rest.
function judged(context, path) {
  const rest = new Rest(context.root);
  let outcome;
  try {
    outcome = runOne({ ...context, rest }, path);
  } catch (error) {
    outcome = { name: basename(path), checks: 0, failures: [`${basename(path)}: ${error.message}`] };
  }
  return { ...outcome, path, rest: { runs: rest.runs, scenarios: [...rest.scenarios], running: [...rest.running] } };
}

async function main() {
  const [root, runner, out, ...picked] = process.argv.slice(2);
  const rest = new Rest(root);
  let failed = 0;
  let total = 0;
  const paths = scenarioFiles(root, picked);
  if (!picked.length) paths.push(...screenScenarios(out));
  await inOrder(new URL(import.meta.url), { root, runner, out }, paths, (outcome) => {
    total += 1;
    failed += outcome.failures.length ? 1 : 0;
    rest.add(outcome.rest);
    console.log(`${outcome.failures.length ? 'FAIL' : 'ok  '} ${relative(root, outcome.path)} (${outcome.checks} checks)`);
    for (const failure of outcome.failures) console.log(`  ${failure}`);
  });
  const missing = picked.length ? [] : rest.missing();
  for (const text of missing) console.log(`FAIL ${text}`);
  console.log(rest.line());
  console.log(`scenarios: ${total - failed} of ${total} passed${process.env.UPDATE === '1' ? ' (goldens written)' : ''}`);
  process.exit(failed || missing.length ? 1 : 0);
}

if (isMainThread) {
  main();
} else {
  const context = contextOf(workerData.root, workerData.runner, workerData.out);
  serveJobs((path) => judged(context, path));
}
