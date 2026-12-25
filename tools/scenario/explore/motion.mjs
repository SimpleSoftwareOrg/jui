// tools/scenario/explore/motion.mjs (#1501), rule motion_expected: when a component changes its state, it moves or jumps as catalogs/motion.tsv
// says, in the Ant and in the Material theme. Each row has a small page (motion_pages.mjs) and the steps that make its change; after a
// step marked * the page is played in steps of 16 ms until nothing changes any more, and motion_judge.mjs judges the pictures:
//   jumps      it should move, and no picture shows it on its way
//   moves      it should not
//   long       it ends later than the table says
//   flickers, runs backwards
//   coarse     it stands still for more than 34 ms on its way: under 30 pictures a second an ease is worse than none (motion_course.mjs)
//   course     it does not follow the course of its look (theme/ways.tsv) for the length the table says: 20 ms late and 0.06 off are let through
//   asks       it wants frames after its end; still: it moves without asking for one, so a browser would not show it
//   waits      a press, the focus or the accessibility tree is not in its end state at the first picture
//   reduced    with reduced motion a picture still shows it on its way
//   flashes    a panel that comes in is lighter or darker on its way than before and after (motion_pictures.mjs, on real pictures)
//   end        its last picture is not, item by item, the one with reduced motion: scenarios play reduced and would not see it
//   turned     turned round half way by the row's next step, it does not go back from where it is
//
// RUNNER=... node motion.mjs [--table FILE] [--only NAME] [--jobs N] [--out DIR]
// A gap names the issue because of which a row does not do this yet: its verdict must then still fail, else it is `fixed`. Writes
// OUT/motion.json and exits 1 on a finding. --only Button plays the rows of one component, or of one change (Button.hover).
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { componentsOf } from './hover_table.mjs';
import { frameMs, frameOf, judge, middleOf, sameItems, turnFault, withoutRipple } from './motion_judge.mjs';
import { dataLine, linesOf } from './motion_pages.mjs';
import { readWays } from './motion_course.mjs';
import { flashOf, pixelsOf } from './motion_pictures.mjs';
import { gapOf, nameOf, readTable, tableFindings, themes } from './motion_table.mjs';
import { matrixIds } from './play.mjs';
import { pool } from './reach.mjs';
import { Stepper, wallOf } from './stepper.mjs';

const restMs = 1000;
const firstFrames = 5;
const moreFrames = 20;
const mostFrames = 100;
// The end of Ant's ring changes only every 65.5 ms (core/frame/src/motion.c, wave_calm_us): a page that asks for a picture this soon is not at rest.
const calmMs = 66;
const turnMs = 4;
const none = 4294967295;
const excused = ['jumps', 'moves'];

// player: the class that plays the pages; tests/motion_test.mjs gives one that plants animations.
export function contextOf(root, { runner, out, player = Stepper }) {
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  return { root, runner, out, table, player, ways: readWays(readFileSync(join(root, 'theme/ways.tsv'), 'utf8')), played: 0 };
}

// One page in one runner, and the clock that goes with it.
export class Scene {
  constructor(context, probe, theme, { reduced = false, density = 'comfortable', header = {}, drawn = false } = {}) {
    context.played += 1;
    this.probe = probe;
    this.look = { expect: drawn ? { golden: 'way' } : {} };
    this.checks = [];
    this.folder = join(context.out, String(context.played));
    this.stepper = new context.player({ ...context, ids: matrixIds(context.root, `${theme}-light-${density}`), out: this.folder });
    this.lines = [{ scenario: { title: probe.page, trace: 'paint', ...header } }, { preferences: { motion: reduced ? 'reduced' : 'full' } }, ...linesOf(probe.page)];
    this.time = this.lines.length * frameMs;
    this.wall = wallOf(this.lines);
  }

  async ask(lines) {
    const asked = lines.filter((line) => line.expect).length;
    this.lines.push(...lines);
    const { results } = await this.stepper.advance(this.lines);
    return results.slice(-asked);
  }

  frame(ms) {
    this.time += ms;
    this.wall += ms;
    return { frame: this.wall, time: this.time * 1000 };
  }

  async rest() {
    const [, result] = await this.ask([this.frame(restMs), this.look, this.frame(restMs), this.look]);
    return result;
  }

  async open() {
    this.now = await this.rest();
    this.slot = this.stepper.names.components.findIndex((name) => name?.componentId === this.probe.id);
    if (this.slot < 0) throw new Error(`the page ${this.probe.page} has no component ${this.probe.id}`);
  }

  // The place the pointer goes to: found when it first goes there, since a list that opens has no rows before.
  aim() {
    if (this.point) return this.point;
    const { id, item, point: [across, down] } = this.probe;
    const mine = ([slot, each]) => slot === this.slot && (item === null || each === item);
    const node = this.now.a11y.findIndex(mine);
    const box = node >= 0 ? this.now.nodes[node].numbers.slice(2, 6) : this.now.places.find(mine)?.slice(2, 6);
    if (!box) throw new Error(`${id} is not on the screen`);
    this.point = [Math.floor(box[0] + ((box[2] - 1) * across) / 100), Math.floor(box[1] + ((box[3] - 1) * down) / 100)];
    return this.point;
  }

  name(slot) {
    return slot === none ? 'the page' : (this.stepper.names.components[slot]?.componentId ?? `slot ${slot}`);
  }

  lineOf({ word, argument }) {
    const timed = (line) => ({ ...line, time: this.time * 1000 });
    if (word === 'data') return dataLine(argument.path, argument.value);
    if (word === 'log') return { version: '1.0', juiAppendLog: { surfaceId: 'main', componentId: this.probe.id, lines: [argument] } };
    if (word === 'hover') return timed({ hover: this.aim() });
    if (word === 'leave') return timed({ hover: [this.lines[2].viewport[0] - 1, this.lines[2].viewport[1] - 1] });
    if (word === 'tab') return timed({ key: 'Tab' });
    if (word === 'shift_tab') return timed({ key: ['Tab', 'shift'] });
    if (word === 'key') return timed({ key: argument });
    if (word === 'type') return timed({ type: argument });
    if (word === 'wheel') return timed({ scroll: [...this.aim(), Number(argument)] });
    if (word === 'drag') return timed({ pointer: ['move', ...argument.split(',').map((share, axis) => this.aim()[axis] + Number(share))] });
    return timed({ pointer: [word, ...this.aim()] });
  }

  // The frames of a change: the page before it, then one picture every `ms` until nothing changes and nothing is asked for.
  async change(step, ms = frameMs, most = mostFrames) {
    const frames = [{ ...frameOf(this.now, 0), actions: 0 }];
    this.time += 1;
    let lines = [this.lineOf(step)];
    const start = this.time;
    let quiet = false;
    while (!quiet && frames.length <= most) {
      const count = Math.min(frames.length === 1 ? firstFrames : moreFrames, most);
      const times = [];
      for (let index = 0; index < count; index += 1) {
        lines.push(this.frame(ms), this.look);
        this.checks.push(this.lines.filter((line) => line.expect).length + lines.filter((line) => line.expect).length - 1);
        times.push(this.time - start);
      }
      const results = await this.ask(lines);
      lines = [];
      frames.push(...results.map((result, index) => frameOf(result, times[index])));
      this.now = results.at(-1);
      const [before, last] = frames.slice(-2);
      quiet = sameItems(before, last) && !(last.wake && last.wake.after <= calmMs * 1000 && last.wake.cause !== 'scrollbar');
    }
    return frames;
  }

  async pass(step) {
    this.time += 1;
    await this.ask([this.lineOf(step), this.frame(frameMs), { expect: {} }]);
    this.now = await this.rest();
  }

  async close() {
    await this.stepper.close();
  }
}

async function scened(context, row, theme, options, work) {
  const scene = new Scene(context, row.probed, theme, options);
  try {
    await scene.open();
    return await work(scene);
  } finally {
    await scene.close();
  }
}

// Every judged step of a row, each on the page the steps before it left.
async function played(context, row, theme, reduced) {
  return scened(context, row, theme, { reduced }, async (scene) => {
    const changes = [];
    const nameOfSlot = (slot) => scene.name(slot);
    for (const step of row.steps) {
      if (!step.judged) {
        await scene.pass(step);
        continue;
      }
      const frames = await scene.change(step);
      changes.push({ step, frames, ...judge(row.verdicts[theme], frames, { reduced, nameOf: nameOfSlot, ways: context.ways.filter((way) => way.look === theme) }) });
      scene.now = await scene.rest();
    }
    return changes;
  });
}

// The step is turned round by the next one in the middle of its way, with pictures every 4 ms.
async function turned(context, row, theme, change) {
  const at = row.steps.indexOf(change.step);
  const middle = middleOf(change.frames);
  if (middle === null || !row.steps[at + 1]) return null;
  return scened(context, row, theme, {}, async (scene) => {
    for (const step of row.steps.slice(0, at)) await scene.pass(step);
    const before = (await scene.change(change.step, turnMs, Math.max(1, Math.round((change.frames[middle].at) / turnMs)))).at(-1);
    const after = (await scene.change(row.steps[at + 1], turnMs, 1))[1];
    return turnFault(change.frames, before, after, (slot) => scene.name(slot));
  });
}

// A panel that comes in, on real pictures.
async function flashed(context, row, theme, change) {
  const { step, frames } = change;
  return scened(context, row, theme, { drawn: true }, async (scene) => {
    const pixels = pixelsOf(frames[0], frames.at(-1), scene.lines[2].viewport);
    if (!pixels) return null;
    for (const earlier of row.steps.slice(0, row.steps.indexOf(step))) await scene.pass(earlier);
    await scene.ask([scene.frame(frameMs), scene.look]);
    const before = scene.lines.filter((line) => line.expect).length - 1;
    const first = scene.checks.length;
    await scene.change(step);
    // The runner answers before it has written the picture: one more step, and the last one is whole.
    await scene.rest();
    return flashOf(scene.folder, [before, ...scene.checks.slice(first)], pixels);
  });
}

async function rowFindings(context, row, theme) {
  const told = (step, text) => `${nameOf(row)} [${theme}] (${row.probe} ${step}): ${text}`;
  const gap = gapOf(row, theme);
  const findings = [];
  const changes = await played(context, row, theme, false);
  const open = changes.flatMap(({ step, faults }) => faults.filter(({ kind }) => gap && excused.includes(kind)).map(({ text }) => told(step.text, text)));
  for (const { step, faults } of changes) for (const { kind, text } of faults) if (!gap || !excused.includes(kind)) findings.push(told(step.text, text));
  if (gap && open.length === 0 && findings.length === 0) findings.push(told('', `fixed: remove gap ${gap}: it does what the row says`));
  const movers = changes.filter(({ moved }) => moved.length > 0);
  for (const [index, { step, frames, faults }] of (await played(context, row, theme, true)).entries()) {
    for (const { kind, text } of faults) if (kind === 'reduced') findings.push(told(step.text, text));
    const endOf = (frame) => (step.word === 'down' && row.verdicts[theme].moves.includes('effect') ? withoutRipple(frame) : frame);
    if (!sameItems(endOf(changes[index].frames.at(-1)), frames.at(-1))) findings.push(told(step.text, 'end: its last picture is not the one with reduced motion'));
  }
  for (const change of movers) {
    const fault = await turned(context, row, theme, change);
    if (fault) findings.push(told(change.step.text, fault));
    const flash = change.moved.includes('opacity') ? await flashed(context, row, theme, change) : null;
    if (flash) findings.push(told(change.step.text, flash));
  }
  return { findings, seen: changes.map(({ step, moved, ms }) => ({ row: nameOf(row), theme, step: step.text, moved, ms })) };
}

export async function check(context, rows, jobs = 4) {
  const cases = rows.filter((row) => row.steps.length > 0).flatMap((row) => (context.themes ?? themes).map((theme) => ({ row, theme })));
  const judged = await pool(cases, jobs, async ({ row, theme }) => {
    try {
      return await rowFindings(context, row, theme);
    } catch (error) {
      return { findings: [`${nameOf(row)} [${theme}] (${row.probe}): not played: ${error.message}`], seen: [] };
    }
  });
  return { findings: judged.flatMap((each) => each.findings), seen: judged.flatMap((each) => each.seen), cases: cases.length };
}

export function gapsOf(rows) {
  const gaps = new Map();
  for (const row of rows) for (const gap of row.gaps) gaps.set(gap, [...(gaps.get(gap) ?? []), nameOf(row)]);
  return [...gaps].map(([gap, names]) => ({ gap, rows: names }));
}

function argumentsOf(list) {
  const options = { table: null, only: null, jobs: 4, out: null };
  for (let index = 0; index < list.length; index += 2) {
    const word = list[index].replace(/^--/, '');
    if (word === list[index] || !(word in options) || list[index + 1] === undefined) throw new Error(`${list[index]}: unknown option, or one without its value`);
    options[word] = list[index + 1];
  }
  return options;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  const { RUNNER: runner, OUT } = process.env;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? OUT ?? join(root, 'buck-out/motion');
  mkdirSync(out, { recursive: true });
  const started = Date.now();
  const context = contextOf(root, { runner, out });
  const table = readTable(readFileSync(options.table ?? join(root, 'catalogs/motion.tsv'), 'utf8'));
  const rows = table.filter((row) => !options.only || row.component === options.only || nameOf(row) === options.only);
  const faults = tableFindings(table, componentsOf(context.table.catalogs));
  const result = faults.length ? { findings: [], seen: [], cases: 0 } : await check(context, rows, Number(options.jobs));
  const findings = [...faults, ...result.findings];
  const seconds = Math.round((Date.now() - started) / 100) / 10;
  const gaps = gapsOf(rows);
  writeFileSync(join(out, 'motion.json'), `${JSON.stringify({ rule: 'motion_expected', rows: rows.length, ...result, findings, gaps, seconds }, null, 1)}\n`);
  for (const finding of findings) console.log(`motion_expected: ${finding}`);
  for (const { gap, rows: names } of gaps) console.log(`gap ${gap}: ${names.join(', ')}`);
  console.log(`motion_expected: ${rows.length} rows, ${result.seen.length} changes judged in ${result.cases} pages, ${result.seen.filter(({ moved }) => moved.length).length} move, ${findings.length} failures, ${seconds} s`);
  process.exit(findings.length || result.cases === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`motion: ${error.message}`);
    process.exit(2);
  });
}
