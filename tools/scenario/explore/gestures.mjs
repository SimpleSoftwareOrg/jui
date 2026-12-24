// tools/scenario/explore/gestures.mjs (#1624), rule gesture_kept: a gesture does with a component what tools/scenario/gestures.tsv promises.
// Each row that has a play gets its page (motion_pages.mjs) in a runner of its own, in the Ant and in the Material theme; a finger (or a mouse, when the play begins with it)
// makes the steps, and what stands after the step marked * is compared with the row's expectations.
//
// RUNNER=... node gestures.mjs [--table FILE] [--only COMPONENT] [--jobs N] [--out DIR]
// A gap names the issue because of which a row is not kept yet: it must then still fail; when it is kept, the gap has to go (a warning in a
// pull request, red at night, as in stale.mjs). Rows that another check judges (by:NAME), rows nobody plays and rows without a source are
// told at the end and are never red. Writes OUT/gestures.json and exits 1 on a finding.
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { dataValue } from '../js/check.mjs';
import { componentsOf } from './hover_table.mjs';
import { judgedBy, nameOf, played, readTable, sourcesOf, tableFindings } from './gestures_table.mjs';
import { contextOf, Scene } from './motion.mjs';
import { themes } from './motion_table.mjs';
import { pool } from './reach.mjs';
import { tellStale } from './stale.mjs';
import { dataOf } from './twin_page.mjs';

const moves = 8;
const moveMs = 16;
const tapMs = 60;
const doubleMs = 120;
const frameMs = 50;
const textKind = 2;

class Hand extends Scene {
  constructor(context, row, theme) {
    const mouse = row.steps[0].word === 'mouse';
    super(context, row.probed, theme, { density: 'touch', header: mouse ? {} : { pointer: 'touch' } });
    this.look = { expect: { data: dataOf(this.lines).data } };
  }

  // The time passes in frames, as on a screen: a control that repeats or moves by itself needs them.
  wait(ms) {
    const lines = [];
    for (let left = ms; left > 0; left -= frameMs) lines.push(this.frame(Math.min(left, frameMs)));
    return lines;
  }

  pointer(phase, [across, down] = [0, 0]) {
    const [x, y] = this.aim();
    return { pointer: [phase, x + across, y + down], time: this.time * 1000 };
  }

  tap() {
    return [this.pointer('down'), ...this.wait(tapMs), this.pointer('up')];
  }

  pull(text) {
    const way = text.split(',').map(Number);
    const steps = Array.from({ length: moves }, (none, index) => way.map((share) => Math.round((share * (index + 1)) / moves)));
    this.pulled = way;
    return [this.pointer('down'), ...steps.flatMap((step) => [...this.wait(moveMs), this.pointer('move', step)])];
  }

  linesFor(step) {
    const { word, argument } = step;
    if (word === 'mouse') return [];
    if (word === 'tap') return this.tap();
    if (word === 'double') return [...this.tap(), ...this.wait(doubleMs), ...this.tap()];
    if (word === 'hold') return [this.pointer('down'), ...this.wait(Number(argument)), this.pointer('up')];
    if (word === 'drag') return this.pull(argument);
    if (word === 'slide') return [...this.pull(argument), ...this.wait(moveMs), this.pointer('up', this.pulled)];
    if (word === 'lift') return [this.pointer('up', this.pulled)];
    if (word === 'compose') return [{ ime: { phase: 'preedit', text: argument, start: Buffer.byteLength(argument), end: Buffer.byteLength(argument) }, time: this.time * 1000 }];
    if (word === 'data') {
      const cut = argument.indexOf('=');
      return [this.lineOf({ word, argument: { path: argument.slice(0, cut), value: JSON.parse(argument.slice(cut + 1)) } })];
    }
    return [this.lineOf({ word, argument })];
  }

  // The steps before the judged one, then the judged one: the page before it, right after it, and at rest.
  async play(steps) {
    for (const step of steps.slice(0, -1)) {
      this.time += 1;
      await this.ask([...this.linesFor(step), this.frame(moveMs), this.look]);
      this.now = await this.rest();
    }
    const before = this.now;
    this.time += 1;
    const [after] = await this.ask([...this.linesFor(steps.at(-1)), this.frame(moveMs), this.look]);
    // a finger that is still down is judged as it stands; a panel that leaves may need its time
    const end = steps.at(-1).word === 'drag' ? after : await this.rest();
    return { before, end, actions: after.actions.length + (end === after ? 0 : end.actions.length) };
  }

  placeOf(result, id) {
    const slot = this.stepper.names.components.findIndex((name) => name?.componentId === id);
    const place = result.places.find((each) => each[0] === slot && each[6] === 0);
    const node = result.a11y.findIndex((each) => each[0] === slot);
    return place?.slice(2, 6) ?? (node >= 0 ? result.nodes[node].numbers.slice(2, 6) : null);
  }
}

const shown = (result) => result.draws.filter((line) => Number(line.split(' ')[0]) === textKind).map((line) => Buffer.from(line.slice(line.lastIndexOf(' ') + 1), 'hex').toString()).join('\n');

function valueAt(result, path) {
  const found = dataValue(result.data[path]);
  return found?.$count === undefined ? found : `${found.$count} entries`;
}

// What stands on the page instead of the expected, or null when it is kept.
function faultOf(hand, word, { before, end, actions }) {
  const [kind, ...rest] = word.split(':');
  const argument = rest.join(':');
  if (kind === 'nothing') {
    const same = JSON.stringify([before.data, before.places]) === JSON.stringify([end.data, end.places]);
    return actions === 0 && same ? null : `something happened (${actions} actions, ${JSON.stringify(before.data) === JSON.stringify(end.data) ? 'the same data' : 'other data'})`;
  }
  if (kind === 'action') return actions === Number(argument) ? null : `${actions} actions were sent, not ${argument}`;
  if (kind === 'selects') {
    const [from, to] = end.edit?.selection ?? [0, 0];
    return from !== to ? null : 'no text is selected';
  }
  if (kind === 'words!') return shown(before) !== shown(end) ? null : 'the same words stand on the page';
  if (kind === 'words') return shown(end).includes(argument.replaceAll('_', ' ')) ? null : `"${argument.replaceAll('_', ' ')}" is not on the page`;
  if (kind === 'seen') return hand.placeOf(end, argument) ? null : `${argument} is not on the page`;
  if (kind === 'gone') return hand.placeOf(end, argument) ? `${argument} is still on the page` : null;
  if (kind === 'moved') {
    const [from, to] = [before, end].map((result) => JSON.stringify(hand.placeOf(result, argument)));
    return from !== to ? null : `${argument} stands where it stood`;
  }
  const [, path, sign, wanted] = /^(\/[^=<>!]+)([=<>!])(.*)$/.exec(argument);
  const [old, now] = [before, end].map((result) => valueAt(result, path));
  if (sign === '!') return old !== now ? null : `${path} is still ${JSON.stringify(now)}`;
  const kept = { '=': now === JSON.parse(wanted || 'null'), '<': now < Number(wanted), '>': now > Number(wanted) }[sign];
  return kept ? null : `${path} is ${JSON.stringify(now)}, not ${sign === '=' ? '' : sign}${wanted}`;
}

async function handed(context, { row, theme }, work) {
  const hand = new Hand(context, row, theme);
  try {
    await hand.open();
    return await work(hand);
  } finally {
    await hand.close();
  }
}

// The promise that a slide presses nothing says little where nothing can be pressed: a tap at the place where the slide begins has to act.
async function tapActs(context, played) {
  const taps = [...played.row.steps.slice(0, -1), { word: 'tap', argument: '', judged: true }];
  const nothing = await handed(context, played, async (hand) => faultOf(hand, 'nothing', await hand.play(taps)) === null);
  if (nothing) throw new Error('a tap where the slide begins does nothing: the probe hits no part');
}

async function faultsOf(context, played) {
  const { row } = played;
  if (row.expects.includes('tap_acts')) await tapActs(context, played);
  const words = row.expects.filter((word) => word !== 'tap_acts');
  return handed(context, played, async (hand) => {
    const seen = await hand.play(row.steps);
    return words.map((word) => faultOf(hand, word, seen)).filter(Boolean);
  });
}

export async function check(context, rows, jobs = 4) {
  const plays = rows.filter(played).flatMap((row) => themes.map((theme) => ({ row, theme })));
  const judged = await pool(plays, jobs, async (play) => {
    try {
      return { ...play, faults: await faultsOf(context, play) };
    } catch (error) {
      return { ...play, broken: error.message, faults: [] };
    }
  });
  // the same words in both themes are one line
  const told = (each) => {
    const lines = new Map();
    for (const { row, theme, faults } of each) {
      const text = `promised "${row.promise}", but ${faults.join('; ')} (${row.probe} ${row.play})`;
      const key = `${nameOf(row)} ${text}`;
      lines.set(key, { row, text, themes: [...(lines.get(key)?.themes ?? []), theme] });
    }
    return [...lines.values()].map((line) => `${line.row.gap === '-' ? '' : `${line.row.gap} `}${nameOf(line.row)} [${line.themes.join(', ')}]: ${line.text}`);
  };
  const failed = judged.filter(({ faults }) => faults.length > 0);
  const open = new Set([...failed, ...judged.filter(({ broken }) => broken)].map(({ row }) => row));
  return {
    findings: [...judged.filter(({ broken }) => broken).map(({ row, theme, broken }) => `${nameOf(row)} [${theme}]: not played: ${broken}`), ...told(failed.filter(({ row }) => row.gap === '-'))],
    stale: rows.filter((row) => played(row) && row.gap !== '-' && !open.has(row)).map((row) => `gesture_kept: fixed: remove the gap ${row.gap} of ${nameOf(row)} from tools/scenario/gestures.tsv`),
    known: told(failed.filter(({ row }) => row.gap !== '-')),
    plays: judged.length,
  };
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
  const out = options.out ?? OUT ?? join(root, 'buck-out/gestures');
  mkdirSync(out, { recursive: true });
  const started = Date.now();
  const context = contextOf(root, { runner, out });
  const table = readTable(readFileSync(options.table ?? join(root, 'tools/scenario/gestures.tsv'), 'utf8'));
  const rows = table.filter((row) => !options.only || row.component.split(' ').includes(options.only));
  const components = new Set([...componentsOf(context.table.catalogs)].map((name) => name.split('.')[1]));
  const faults = tableFindings(table, components, root, sourcesOf(readFileSync(join(root, 'docs/gestures.md'), 'utf8')));
  const result = faults.length ? { findings: [], stale: [], known: [], plays: 0 } : await check(context, rows, Number(options.jobs));
  const findings = [...faults, ...result.findings];
  const others = rows.filter((row) => judgedBy(row));
  const silent = rows.filter((row) => row.play === '-');
  const bare = rows.filter((row) => row.source === '-');
  writeFileSync(join(out, 'gestures.json'), `${JSON.stringify({ rule: 'gesture_kept', rows: rows.length, ...result, findings }, null, 1)}\n`);
  for (const finding of findings) console.log(`gesture_kept: ${finding}`);
  for (const known of result.known) console.log(`known ${known}`);
  for (const row of silent) console.log(`not played: ${nameOf(row)}${row.gap === '-' ? '' : ` ${row.gap}`}: ${row.reason}`);
  for (const row of bare) console.log(`no source: ${nameOf(row)}`);
  const red = tellStale(result.stale);
  console.log(`gesture_kept: ${rows.length} rows: ${result.plays} plays in ${themes.length} themes, ${others.length} judged by other checks, ${silent.length} not played, ${bare.length} without a source; ${findings.length} fail, known ${result.known.length}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(findings.length > 0 || red > 0 || result.plays === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`gestures: ${error.message}`);
    process.exit(2);
  });
}
