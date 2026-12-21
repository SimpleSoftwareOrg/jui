import { createHash } from 'node:crypto';
import { appendFileSync, existsSync, mkdirSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { readScenario } from '../js/compile.mjs';
import { loadTable } from '../js/records.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { screens } from '../../../demo/agent/agent.mjs';
import { Clock, generate, generatorVersion, seeded, stateOf } from './generate.mjs';
import { matrixIds, play, runOf } from './play.mjs';
import { openingOf } from './reach.mjs';
import { shrink } from './shrink.mjs';
import { Stepper } from './stepper.mjs';

const areas = ['table', 'nav', 'overlay', 'form', 'pos', 'chart'];
const usage = 'usage: explore.mjs --start gallery|till|rows|table|nav|overlay|form|pos|chart|SCENARIO.jsonl [--seed N] [--steps N | --seconds N] [--matrix ENTRY] '
  + '[--viewport WIDTHxHEIGHT] [--scale N] [--text-scale 100|150|200] [--pointer mouse|touch] [--out DIR] [--trace FILE] [--episode N] [--shrink-runs N]';
const wall = 1766000000000;
const keepDull = 0.5;
const kindDetails = new Set(['one_line', 'paint_semantics', 'focus_visible_after_move', 'accessible_name', 'target_reachable', 'gesture_monotone',
  'input_reflected']);

function argumentsOf(list) {
  const options = {
    start: null, seed: 1, steps: 200, seconds: null, matrix: 'ant-light-comfortable', viewport: '390x844', scale: 1, textScale: 100,
    pointer: 'mouse', out: null, trace: null, episode: 60, shrinkRuns: 400,
  };
  const names = { '--text-scale': 'textScale', '--shrink-runs': 'shrinkRuns' };
  for (let index = 0; index < list.length; index += 2) {
    const key = names[list[index]] ?? list[index].replace(/^--/, '');
    if (!(key in options)) throw new Error(`${list[index]}: unknown option\n${usage}`);
    options[key] = ['start', 'matrix', 'viewport', 'pointer', 'out', 'trace'].includes(key) ? list[index + 1] : Number(list[index + 1]);
  }
  if (!options.start) throw new Error(usage);
  return options;
}

function areaOpening(options, header, viewport, variant) {
  const file = join(dirname(fileURLToPath(import.meta.url)), `../../../scenarios/packages/${options.start}.jsonl`);
  const scale = options.textScale;
  const start = openingOf(file, 100);
  const shown = start.lines.findLast((line) => line.viewport)?.viewport;
  const asked = options.given?.viewport || options.given?.scale;
  const sized = shown && !options.given?.viewport ? [shown[0], shown[1], options.scale] : viewport.viewport;
  const given = shown && !asked ? shown : sized;
  variant.viewport = given.slice(0, 2);
  variant.scale = given[2] ?? 1;
  const lines = !shown ? [viewport, ...start.lines] : asked ? start.lines.map((line) => (line.viewport ? { ...line, viewport: given } : line)) : start.lines;
  const preferences = scale === 100 ? [] : [{ preferences: { textScale: scale }, time: start.time }];
  return { header: { ...start.header, ...header, pointer: options.pointer === 'touch' ? 'touch' : undefined }, lines: [...lines, ...preferences, { expect: {} }], variant };
}

function opening(options) {
  const [width, height] = options.viewport.split('x').map(Number);
  const variant = { viewport: [width, height], scale: options.scale };
  const header = {
    title: '', matrix: [options.matrix], ...(options.pointer === 'touch' ? { pointer: 'touch' } : {}),
    explore: { seed: options.seed, generator: generatorVersion, start: options.start, viewport: options.viewport, scale: options.scale,
      textScale: options.textScale, pointer: options.pointer },
  };
  const viewport = { viewport: options.scale === 1 ? [width, height] : [width, height, options.scale], time: 16000 };
  const preferences = options.textScale === 100 ? [] : [{ preferences: { textScale: options.textScale }, time: 16000 }];
  if (screens[options.start]) {
    return { header: { ...header, agent: options.start }, lines: [viewport, ...preferences, { frame: wall, time: 32000 }, { agent: 'start' }, { expect: {} }], variant };
  }
  if (areas.includes(options.start)) return areaOpening(options, header, viewport, variant);
  const entries = readScenario(options.start).map((entry) => entry.value);
  const given = entries.find((entry) => entry.scenario)?.scenario ?? {};
  const lines = entries.filter((entry) => !entry.scenario);
  const shown = lines.findLast((line) => line.viewport)?.viewport;
  if (shown) Object.assign(variant, { viewport: shown.slice(0, 2), scale: shown[2] ?? 1 });
  return { header: { ...given, ...header, ...(given.agent ? { agent: given.agent } : {}) }, lines: lines.at(-1)?.expect ? lines : [...lines, { expect: {} }], variant };
}

function digestOf(result) {
  return createHash('sha256').update(`${result?.digest} ${JSON.stringify(result?.a11y ?? [])}`).digest('hex').slice(0, 16);
}

function signature(finding) {
  const mode = kindDetails.has(finding.rule) ? `|${finding.detail}` : '';
  return `${finding.rule}|${finding.type ?? finding.component}${mode}`;
}

function filled(context, header, lines) {
  const run = play(context, [{ scenario: header }, ...lines]);
  let check = 0;
  return lines.map((line) => {
    if (!line.expect) return line;
    const actions = run.actions(run.results[check]).map(({ name, sourceComponentId }) => ({ name, sourceComponentId }));
    check += 1;
    return { expect: actions.length ? { actions } : {} };
  });
}

function save(context, options, header, finding, lines) {
  const folder = options.out;
  mkdirSync(folder, { recursive: true });
  const stem = `${finding.rule}-${(finding.type ?? finding.component ?? 'none').toLowerCase()}`;
  let number = 1;
  while (existsSync(join(folder, `${stem}-${number}.jsonl`))) number += 1;
  const path = join(folder, `${stem}-${number}.jsonl`);
  const title = `Explorer: ${finding.rule} on ${finding.type ?? 'a component'} ${finding.component ?? ''} (seed ${options.seed}, generator ${generatorVersion}); file an issue and add it to known`;
  const final = filled(context, header, lines);
  writeFileSync(path, `${[{ scenario: { ...header, title } }, ...final].map((line) => JSON.stringify(line)).join('\n')}\n`);
  return path;
}

async function step(context, stepper, lines) {
  try {
    const { result, findings } = await stepper.advance(lines);
    return runOf(context.table, { status: 0, stderr: '', results: [result], findings, names: stepper.names, messages: stepper.messages });
  } catch (error) {
    const closed = await stepper.close();
    return { status: closed.status || 1, stderr: closed.stderr || error.message, results: [], findings: [] };
  }
}

class Explorer {
  constructor(context, options) {
    Object.assign(this, { context, options, random: seeded(options.seed), coverage: new Map(), seen: new Set(), reported: new Set(), found: [], steps: 0 });
    this.stepping = { ...context, out: `${context.out}-step` };
    this.stepper = null;
    const start = opening(options);
    Object.assign(this, start);
    this.started = Date.now();
    const baseline = play(context, [{ scenario: this.header }, ...this.lines]);
    if (baseline.status !== 0) throw new Error(`the start does not run: ${baseline.stderr}`);
    this.background = new Set(baseline.findings.map(signature));
    this.touch = this.header.pointer === 'touch' || this.header.device === 'phone';
  }

  spent() {
    return this.options.seconds ? (Date.now() - this.started) / 1000 >= this.options.seconds : this.steps >= this.options.steps;
  }

  fresh(finding) {
    return !this.background.has(signature(finding)) && !this.reported.has(signature(finding));
  }

  async resume(lines) {
    await this.stepper?.close();
    this.stepper = new Stepper(this.stepping);
    return step(this.context, this.stepper, [{ scenario: this.header }, ...lines]);
  }

  async episode() {
    let lines = [...this.lines];
    const clock = new Clock(Math.max(...lines.map((line) => line.time ?? 0)));
    const variant = { ...this.variant, touch: this.touch };
    let run = await this.resume(lines);
    for (let count = 0; count < this.options.episode && !this.spent(); count += 1) {
      const last = run.results.at(-1);
      const sent = run.actions(last);
      const answer = this.header.agent && sent.length ? [{ agent: 'respond', actions: sent }] : [];
      const action = generate(this.random, clock, stateOf(last, run.types, run.names), variant, this.coverage);
      if (this.options.trace) appendFileSync(this.options.trace, `${JSON.stringify(action.lines)}\n`);
      const next = [...lines, ...answer, ...action.lines, { expect: {} }];
      const tried = await step(this.context, this.stepper, [{ scenario: this.header }, ...next]);
      this.steps += 1;
      if (tried.status !== 0) return this.report({ rule: 'runner_stopped', component: null, type: null, stderr: tried.stderr }, next);
      const finding = tried.findings.find((each) => this.fresh(each));
      if (finding) return this.report(finding, next);
      const mark = digestOf(tried.results.at(-1));
      const novel = !this.seen.has(mark);
      this.seen.add(mark);
      if (novel || this.random() < keepDull) [lines, run] = [next, tried];
      else run = await this.resume(lines);
    }
    return null;
  }

  async report(finding, lines) {
    await this.stepper?.close();
    this.stepper = null;
    const matches = (run) => {
      if (finding.rule === 'runner_stopped') return run.status !== 0 && run.stderr.split('\n')[0] === finding.stderr.split('\n')[0];
      return run.findings.some((each) => signature(each) === signature(finding));
    };
    const quiet = new Map();
    const reproduces = (head, tail) => {
      const key = JSON.stringify(head);
      if (!quiet.has(key)) quiet.set(key, !matches(play(this.context, [{ scenario: this.header }, ...head, { expect: {} }])));
      return quiet.get(key) && matches(play(this.context, [{ scenario: this.header }, ...head, ...tail]));
    };
    const fixed = this.lines.length - 1;
    const shrunk = shrink(lines.slice(0, fixed), lines.slice(fixed), reproduces, this.options.shrinkRuns, this.touch);
    this.reported.add(signature(finding));
    const path = save(this.context, this.options, this.header, finding, shrunk.lines);
    this.found.push({ ...finding, path, lines: shrunk.lines.length, runs: shrunk.runs, step: this.steps });
    console.log(`found ${finding.rule} on ${finding.type ?? '-'} ${finding.component ?? ''} at step ${this.steps}: ${shrunk.lines.length} lines after ${shrunk.runs} shrink runs, ${path}`);
    return finding;
  }

  async run() {
    while (!this.spent()) await this.episode();
    await this.stepper?.close();
    return this;
  }
}

function coverageReport(coverage) {
  const types = new Map();
  for (const [key, count] of coverage) {
    const [type, state, kind] = key.split('|');
    const entry = types.get(type) ?? { pairs: new Set(), actions: 0 };
    entry.pairs.add(`${state}|${kind}`);
    entry.actions += count;
    types.set(type, entry);
  }
  return [...types.entries()].sort(([one], [two]) => one.localeCompare(two)).map(([type, entry]) => `${type}: ${entry.actions} actions, ${entry.pairs.size} (state, action) pairs`);
}

async function main() {
  const root = join(dirname(fileURLToPath(import.meta.url)), '../../..');
  const options = argumentsOf(process.argv.slice(2));
  options.out ??= join(root, 'scenarios/found');
  const runner = process.env.RUNNER;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const work = process.env.OUT ?? join(root, 'buck-out/explore');
  const context = { table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) }, runner, ids: matrixIds(root, options.matrix), out: work };
  const explorer = await new Explorer(context, options).run();
  const lines = coverageReport(explorer.coverage);
  mkdirSync(work, { recursive: true });
  writeFileSync(join(work, 'coverage.txt'), `${lines.join('\n')}\n`);
  console.log(`explore: ${explorer.steps} steps, seed ${options.seed}, generator ${generatorVersion}, ${explorer.found.length} findings, ${explorer.seen.size} distinct frames`);
  for (const line of lines) console.log(`  ${line}`);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`explore: ${error.message}`);
    process.exit(2);
  });
}

export { Explorer, opening, signature };
