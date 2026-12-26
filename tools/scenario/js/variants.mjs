import { spawn } from 'node:child_process';
import { createHash } from 'node:crypto';
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { fileURLToPath } from 'node:url';
import { basename, dirname, join, relative } from 'node:path';
import { isMainThread, workerData } from 'node:worker_threads';
import { inOrder, serveJobs } from './pool.mjs';
import { actionMessage, parseResult } from './check.mjs';
import { compileScenario, readScenario } from './compile.mjs';
import { KnownViolations, invariantFailures, readFindings, savePictures } from './invariants.mjs';
import { loadTable } from './records.mjs';
import { bindableSettings, loadCatalogs } from './catalogs.mjs';
import { boundSettings, openingAt, splitMoves, typeByCharacter, typeThroughIme, withDeviceScale, withPreferences } from './transforms.mjs';
import { needsPath } from './inputs.mjs';
import { matrixIds } from '../explore/play.mjs';
import { inCyrillic, typesOrFilters, wordsDifference } from './script.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';

const none = 4294967295;
const touch = 0;
const comfortable = 1;
const compact = 2;
const light = 0;
const dark = 1;
const at = (density, mode = light, theme = 0) => [theme, mode, density];
const touchSide = 48;
const bindable = bindableSettings(fileURLToPath(new URL('../../..', import.meta.url)));
// Nothing bound would pass the relation without judging anything.
if (!bindable.get('Icon')?.has('name') || !bindable.get('Toast')?.has('message')) throw new Error('bound: the catalogs give no bindable settings');
const narrow = openingAt({ textScale: 200 }, ([width, height, scale = 1]) => [Math.min(width, 320), height, scale]);
const high = openingAt({}, ([, , scale = 1]) => [720, 2100, scale]);

// Fingers press where the scenario says, so on the page it was written for.
const asWritten = (scenario) => matrixIds(scenario.root, scenario.header.matrix?.[0] ?? 'ant-light-comfortable');
const presses = (entries) => entries.some(({ value }) => (value.burst ?? [value]).some((each) => each.tap !== undefined || each.pointer?.[0] === 'down'));

export const relations = {
  cadence: {
    compare: sameSettled,
    variants: [
      { name: 'input', ids: at(comfortable), variant: {} },
      { name: 'checks', ids: at(comfortable), variant: { cadence: 'checks' } },
      { name: 'every', ids: at(comfortable), variant: { cadence: 'extra', seed: 0 } },
      { name: 'random', ids: at(comfortable), variant: { cadence: 'extra', seed: 7 } },
    ],
  },
  density: {
    compare: growingTargets,
    variants: [
      { name: 'compact', ids: at(compact), variant: {} },
      { name: 'comfortable', ids: at(comfortable), variant: {} },
      { name: 'touch', ids: at(touch), variant: {} },
    ],
  },
  textScale: {
    compare: () => [],
    variants: [100, 150, 200].map((scale) => ({ name: `${scale}`, ids: at(comfortable), variant: { reach: true }, transform: withPreferences({ textScale: scale }) })),
  },
  opening: {
    compare: cutSideways,
    variants: [
      { name: 'narrow_ant', ids: at(touch), variant: { reach: true }, transform: narrow },
      { name: 'narrow_material', ids: at(touch, light, 1), variant: { reach: true }, transform: narrow },
      { name: 'high', ids: at(touch), variant: { reach: true }, transform: high },
    ],
  },
  deviceScale: {
    compare: sameResults,
    variants: [1, 2, 3].map((ratio) => ({ name: `dpr${ratio}`, ids: at(comfortable), variant: {}, transform: withDeviceScale(ratio) })),
  },
  theme: {
    compare: sameGeometry,
    variants: [
      { name: 'light', ids: at(comfortable), variant: {}, transform: withPreferences({ scheme: 'light', contrast: 'normal' }) },
      { name: 'dark', ids: at(comfortable, dark), variant: {}, transform: withPreferences({ scheme: 'dark', contrast: 'normal' }) },
      { name: 'contrast', ids: at(comfortable), variant: {}, transform: withPreferences({ scheme: 'light', contrast: 'high' }) },
      { name: 'dark_contrast', ids: at(comfortable, dark), variant: {}, transform: withPreferences({ scheme: 'dark', contrast: 'high' }) },
    ],
  },
  bound: {
    compare: samePage,
    variants: [
      { name: 'written', ids: at(comfortable), variant: {} },
      { name: 'data', ids: at(comfortable), variant: {}, transform: boundSettings(bindable, needsPath) },
    ],
  },
  desktop: {
    compare: () => [],
    variants: [{ name: 'desktop', ids: at(comfortable), variant: {}, transform: withPreferences({ scroll: 'desktop' }) }],
  },
  coalescing: {
    compare: sameResults,
    variants: [
      { name: 'whole', ids: at(comfortable), variant: {} },
      { name: 'moves', ids: at(comfortable), variant: {}, transform: splitMoves },
      { name: 'characters', ids: at(comfortable), variant: {}, transform: typeByCharacter },
      { name: 'ime', ids: at(comfortable), variant: {}, transform: typeThroughIme },
    ],
  },
  finger: {
    compare: sameResults,
    fits: presses,
    variants: [
      { name: 'one', ids: asWritten, variant: { finger: true } },
      { name: 'two', ids: asWritten, variant: { finger: true, beside: true } },
    ],
  },
  script: {
    compare: sameWords,
    fits: typesOrFilters,
    variants: [
      { name: 'written', ids: at(comfortable), variant: {} },
      { name: 'cyrillic', ids: at(comfortable), variant: {}, transform: inCyrillic },
    ],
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

function outDirectory(context, path, relation, name) {
  const group = relative(join(context.root, 'scenarios'), dirname(path));
  return join(context.out, group.startsWith('..') ? basename(dirname(path)) : group, basename(path, '.jsonl'), relation, name);
}

function runner(context, args) {
  return new Promise((resolve) => {
    const child = spawn(context.runner, args, { stdio: ['ignore', 'ignore', 'pipe'] });
    let stderr = '';
    child.stderr.on('data', (chunk) => { stderr += chunk; });
    child.on('close', (status) => resolve({ status, stderr }));
  });
}

// The same steps at the same theme, mode and density are the same run: relations that start from the scenario as written share it.
async function played(context, scenario, steps, ids, out) {
  const key = `${ids.join(' ')} ${createHash('sha256').update(steps).digest('hex')}`;
  const first = scenario.played.get(key);
  if (first) {
    const { from, run } = await first;
    cpSync(from, out, { recursive: true });
    return run;
  }
  writeFileSync(join(out, 'steps.bin'), steps);
  const running = runner(context, [join(out, 'steps.bin'), out, ...ids.map(String)]).then((run) => ({ from: out, run }));
  scenario.played.set(key, running);
  return (await running).run;
}

async function runVariant(context, scenario, relation, { name, ids, variant, transform }) {
  const entries = transform ? transform(scenario.entries) : scenario.entries;
  const compiled = compileScenario(context.table, entries, createAgent, variant);
  const out = outDirectory(context, scenario.path, relation, name);
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  const run = await played(context, scenario, compiled.steps, typeof ids === 'function' ? ids({ ...scenario, root: context.root }) : ids, out);
  const results = compiled.checks.map((check, index) => {
    const file = join(out, `check-${index}.txt`);
    return { line: check.line, result: existsSync(file) ? parseResult(readFileSync(file, 'utf8')) : null };
  });
  const shown = (bytes) => JSON.stringify(actionMessage(context.table, compiled.names, bytes));
  for (const { result } of results) if (result) result.shown = result.actions.map(shown);
  const findings = readFindings(out);
  if (findings.some((finding) => finding.image)) savePictures(out);
  const label = `${basename(scenario.path, '.jsonl')} [${relation} ${name}]`;
  const broken = invariantFailures({ compiled, known: relation === 'opening' ? scenario.opening : scenario.known, out, label, findings });
  const width = entries.findLast((entry) => entry.value.viewport)?.value.viewport[0];
  return { name, width, status: run.status, stderr: run.stderr.trim(), results, broken, names: compiled.names };
}

function firstDifference(one, two) {
  if (!one.result || !two.result) return 'no result';
  const actions = one.result.shown.findIndex((action, index) => action !== two.result.shown[index]);
  if (actions >= 0 || one.result.shown.length !== two.result.shown.length) {
    const index = actions >= 0 ? actions : one.result.shown.length;
    return `action ${index}: ${one.result.shown[index] ?? '(none)'} against ${two.result.shown[index] ?? '(none)'}`;
  }
  const paths = new Set([...Object.keys(one.result.data), ...Object.keys(two.result.data)]);
  const path = [...paths].find((key) => JSON.stringify(one.result.data[key]) !== JSON.stringify(two.result.data[key]));
  if (path) return `data ${path}: ${JSON.stringify(one.result.data[path])} against ${JSON.stringify(two.result.data[path])}`;
  if (one.result.digest === two.result.digest) return null;
  const index = one.result.draws.findIndex((draw, place) => draw !== two.result.draws[place]);
  const record = index >= 0 ? index : one.result.draws.length;
  return `display list record ${record}: ${one.result.draws[record] ?? '(none)'} against ${two.result.draws[record] ?? '(none)'}`;
}

function outcomeDifference(one, two) {
  if (!one.result || !two.result) return 'no result';
  const actions = one.result.shown.findIndex((action, index) => action !== two.result.shown[index]);
  if (actions >= 0 || one.result.shown.length !== two.result.shown.length) {
    const index = actions >= 0 ? actions : one.result.shown.length;
    return `action ${index}: ${one.result.shown[index] ?? '(none)'} against ${two.result.shown[index] ?? '(none)'}`;
  }
  const paths = new Set([...Object.keys(one.result.data), ...Object.keys(two.result.data)]);
  const path = [...paths].find((key) => JSON.stringify(one.result.data[key]) !== JSON.stringify(two.result.data[key]));
  return path ? `data ${path}: ${JSON.stringify(one.result.data[path])} against ${JSON.stringify(two.result.data[path])}` : null;
}

const geometry = (draw) => draw.split(' ').slice(0, 5).join(' ');
const targetKey = (target) => target.join(' ');

function geometryDifference(one, two) {
  const outcome = outcomeDifference(one, two);
  if (outcome) return outcome;
  const draws = [one.result.draws.map(geometry), two.result.draws.map(geometry)];
  const index = draws[0].findIndex((draw, place) => draw !== draws[1][place]);
  if (index >= 0 || draws[0].length !== draws[1].length) {
    const record = index >= 0 ? index : draws[0].length;
    return `display list record ${record} (kind x y width height): ${draws[0][record] ?? '(none)'} against ${draws[1][record] ?? '(none)'}`;
  }
  const targets = [one.result.targets.map(targetKey), two.result.targets.map(targetKey)];
  const target = targets[0].findIndex((key, place) => key !== targets[1][place]);
  if (target >= 0 || targets[0].length !== targets[1].length) {
    const place = target >= 0 ? target : targets[0].length;
    return `target ${place} (slot item width height): ${targets[0][place] ?? '(none)'} against ${targets[1][place] ?? '(none)'}`;
  }
  return null;
}

function related(differ, label, [base, ...others]) {
  const failures = [];
  for (const other of others) {
    base.results.forEach((result, index) => {
      const difference = differ(result, other.results[index]);
      if (difference) failures.push(`${label} expect #${index} (line ${result.line}): ${base.name} and ${other.name} differ: ${difference}`);
    });
  }
  return failures;
}

function pageDifference(one, two) {
  if (!one.result || !two.result) return 'no result';
  const [written, data] = [one.result, two.result].map(({ draws, a11y, a11yRows }) => [draws, a11y.map((row) => row.join(' ')), a11yRows.map((row) => `${row.numbers.join(' ')} ${row.name}`)]);
  for (const [part, what] of ['display list record', 'accessibility node', 'accessibility row'].entries()) {
    const index = written[part].findIndex((line, place) => line !== data[part][place]);
    const at = index >= 0 ? index : written[part].length;
    if (index >= 0 || written[part].length !== data[part].length) return `${what} ${at}: ${written[part][at] ?? '(none)'} against ${data[part][at] ?? '(none)'}`;
  }
  return null;
}

function samePage(label, runs) {
  return related(pageDifference, label, runs);
}

function sameOutcome(label, runs) {
  return related(outcomeDifference, label, runs);
}

function sameWords(label, runs) {
  const named = runs.map((run) => ({ ...run, results: run.results.map((each) => ({ ...each, names: run.names })) }));
  return related(wordsDifference, label, named);
}

function sameGeometry(label, runs) {
  return related(geometryDifference, label, runs);
}

function sameResults(label, runs) {
  return related(firstDifference, label, runs);
}

const boxRecord = '1';
const styleField = 5;
const pressedBit = 512;

function unpressed(draw) {
  const fields = draw.split(' ');
  if (fields[0] !== boxRecord) return draw;
  fields[styleField] = String(Number(fields[styleField]) & ~pressedBit);
  return fields.join(' ');
}

function standingDifference(one, two) {
  const [from, to] = [one.result.focus, two.result.focus].map((focus) => focus.join(' '));
  if (from !== to) return `focus ${from} against ${to}`;
  const [places, others] = [one.result.places, two.result.places].map((all) => all.map((place) => place.join(' ')));
  const index = places.findIndex((place, at) => place !== others[at]);
  return index < 0 && places.length === others.length ? null : `target ${index}: ${places[index] ?? '(none)'} against ${others[index] ?? '(none)'}`;
}

function settledDifference(one, two) {
  const difference = firstDifference(one, two);
  if (difference && !difference.startsWith('display list')) return difference;
  const draws = (result) => result.draws.map(unpressed).join('\n');
  return standingDifference(one, two) ?? (draws(one.result) === draws(two.result) ? null : difference);
}

function sameSettled(label, runs) {
  return related(settledDifference, label, runs);
}

function sides(result) {
  const sizes = new Map();
  for (const [slot, item, width, height] of result?.targets ?? []) {
    if (slot === none) continue;
    const key = `${slot} ${item}`;
    sizes.set(key, Math.min(sizes.get(key) ?? Infinity, Math.min(width, height)));
  }
  return sizes;
}

function instance(names, key) {
  const [slot, item] = key.split(' ').map(Number);
  const id = names.components[slot]?.componentId ?? `slot ${slot}`;
  return item === none ? id : `${id} item ${item}`;
}

function growingTargets(label, runs) {
  const failures = [];
  runs[0].results.forEach((result, index) => {
    const measured = runs.map((run) => sides(run.results[index]?.result));
    for (const [key, size] of measured[0]) {
      const sizes = measured.map((sizesOf) => sizesOf.get(key));
      if (sizes.some((side) => side === undefined)) continue;
      const shrinks = sizes.findIndex((side, place) => place > 0 && side < sizes[place - 1] && side < touchSide);
      if (shrinks < 0) continue;
      const named = runs.map((run, place) => `${run.name} ${sizes[place]}`).join(', ');
      failures.push(`${label} expect #${index} (line ${result.line}): ${instance(runs[0].names, key)}: target shrinks towards touch (${named} CSS px)`);
      break;
    }
  });
  return failures;
}

function cutTargets({ results, names, width }) {
  const shown = results[0]?.result?.places ?? [];
  return shown.filter(([slot, , x, , wide, high]) => slot !== none && wide > 0 && high > 0 && x < width && x + wide > 0 && (x < 0 || x + wide > width))
    .map(([slot]) => instance(names, `${slot} ${none}`));
}

function cutSideways(label, runs, { cutAtOpening = {} }) {
  const cut = new Set(runs.flatMap(cutTargets));
  return [
    ...[...cut].filter((id) => !Object.hasOwn(cutAtOpening, id)).map((id) => `${label}: ${id} is cut at the side when the screen opens: fix it, or name it in cutAtOpening in the header, with the reason`),
    ...Object.keys(cutAtOpening).filter((id) => !cut.has(id)).map((id) => `${label}: fixed: remove ${id} from cutAtOpening`),
  ];
}

async function runRelation(context, scenario, relation, dropped) {
  const { compare, variants } = relations[relation];
  const kept = variants.filter((variant, place) => place === 0 || !dropped.has(`${relation}.${variant.name}`));
  const runs = await Promise.all(kept.map((variant) => runVariant(context, scenario, relation, variant)));
  const failures = [];
  for (const run of runs) {
    if (run.status !== 0) failures.push(`${basename(scenario.path, '.jsonl')} [${relation} ${run.name}]: the runner stopped (exit ${run.status}) ${run.stderr}`);
    failures.push(...run.broken);
  }
  return failures.concat(compare(`${basename(scenario.path, '.jsonl')} ${relation}`, runs, scenario.header));
}

function checkOptOut(key) {
  const [relation, variant] = key.split('.');
  const known = relations[relation];
  const fits = known && (variant === undefined || known.variants.slice(1).some((each) => each.name === variant));
  if (!fits) {
    const names = Object.entries(relations).map(([name, { variants }]) => [name, ...variants.slice(1).map((each) => `${name}.${each.name}`)]);
    throw new Error(`variants: "${key}" is not a relation or a variant one may leave out (${names.flat().join(', ')})`);
  }
}

export async function runRelations(context, path, picked) {
  const entries = readScenario(path);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const optedOut = header.variants ?? {};
  Object.keys(optedOut).forEach(checkOptOut);
  const scenario = { path, entries, header, played: new Map(), known: new KnownViolations(header, { variants: true }),
    opening: new KnownViolations(header, { variants: true, opening: true }) };
  const dropped = new Set(Object.keys(optedOut));
  const failures = [];
  const skipped = Object.entries(optedOut).filter(([key]) => picked.includes(key.split('.')[0])).map(([key, reason]) => `${key}: ${reason}`);
  const passed = [];
  const left = [];
  for (const relation of picked) {
    if (dropped.has(relation)) continue;
    if (relations[relation].fits && !relations[relation].fits(entries)) {
      left.push(relation);
      continue;
    }
    const found = await runRelation(context, scenario, relation, dropped);
    if (!found.length) passed.push(dirname(outDirectory(context, path, relation, 'any')));
    failures.push(...found);
  }
  // only now: a later relation copies what an earlier one played
  for (const folder of passed) rmSync(folder, { recursive: true, force: true });
  if (picked.includes('opening') && !dropped.has('opening')) failures.push(...scenario.opening.stale('knownAtOpening'));
  const every = Object.keys(relations).every((relation) => picked.includes(relation));
  if (every) failures.push(...scenario.known.stale('knownInVariants'));
  return { failures, skipped, left };
}

function contextOf(root, runner, out) {
  return { root, runner, out, table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) } };
}

async function judged(context, path, named) {
  try {
    return { ...await runRelations(context, path, named), path };
  } catch (error) {
    return { failures: [`${basename(path)}: ${error.message}`], skipped: [], left: [], path };
  }
}

async function main() {
  const [root, runner, out, ...rest] = process.argv.slice(2);
  const named = (process.env.RELATIONS ?? Object.keys(relations).join(',')).split(',').filter(Boolean);
  let failed = 0;
  let total = 0;
  const judgedBy = new Map(named.filter((relation) => relations[relation].fits).map((relation) => [relation, 0]));
  await inOrder(new URL(import.meta.url), { root, runner, out, named }, scenarioFiles(root, rest), (outcome) => {
    total += 1;
    failed += outcome.failures.length ? 1 : 0;
    for (const relation of judgedBy.keys()) if (!outcome.left.includes(relation) && !outcome.skipped.some((each) => each.startsWith(`${relation}`))) judgedBy.set(relation, judgedBy.get(relation) + 1);
    const skipped = outcome.skipped.length ? ` (opted out: ${outcome.skipped.join('; ')})` : '';
    console.log(`${outcome.failures.length ? 'FAIL' : 'ok  '} ${relative(root, outcome.path)}${skipped}`);
    for (const failure of outcome.failures) console.log(`  ${failure}`);
  });
  for (const [relation, count] of judgedBy) console.log(`${relation}: judged ${count} of ${total} scenarios; the others hold nothing for it to judge, or opted out with a reason`);
  console.log(`variants (${named.join(', ')}): ${total - failed} of ${total} scenarios keep every relation`);
  process.exit(failed ? 1 : 0);
}

if (isMainThread) {
  main();
} else {
  const context = contextOf(workerData.root, workerData.runner, workerData.out);
  serveJobs((path) => judged(context, path, workerData.named));
}
