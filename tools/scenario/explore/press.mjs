// tools/scenario/explore/press.mjs, rules hold_acts and tap_stays (#1230): a press that lasts is still a press. Each opening is shown in a
// small phone's window (320 x 480, as in swipe.mjs) and the sweep goes down the page. The first two controls of each type are pressed in
// their middle by a finger and by a mouse, each time on the page as it opened: a tap of 100 ms, then a press of 700 ms at the same place.
//   hold_acts  the hold sends the actions of the tap and leaves the same data and states. It is excused when it did something itself
//              before the lift: it changed data or a state, opened or closed something, or began a selection of text.
//   tap_stays  after the tap the control stands where it stood, unless a component came or went or another one's text changed.
//
// RUNNER=... node press.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]   (default: every scenario, one per distinct opening)
// Known findings stand in `known` below with their issue; an entry that excuses nothing in a run over every scenario fails as stale. The
// last line says how many controls were pressed; none at all fails. Writes OUT/press.json and exits 1 on a finding.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { actionMessage } from '../js/check.mjs';
import { pool, sdkEnums } from './reach.mjs';
import { Sweep, argumentsOf, emptyPages, everyOpening, middle, pageStep, phoneOpening, placesOf } from './swipe.mjs';
import { contextOf } from './twins.mjs';

const restMicroseconds = 2000000;
const tapMicroseconds = 100000;
const heldMicroseconds = 600000;
const liftMicroseconds = 100000;
const focusedFlag = 128;
const checksPerControl = 5;
const controlsPerType = 2;
const pointers = { touch: 'a finger', mouse: 'a mouse' };
const known = [{ issue: 1250, covers: ({ type }, finding) => type === 'Keypad' && finding.startsWith('tap_stays') }];

export class Press extends Sweep {
  constructor(context, enums, openings) {
    super(context, enums, openings.touch);
    Object.assign(this, { openings, pressed: 0, types: new Map() });
  }

  async fresh(pointer, page) {
    this.opening = this.openings[pointer];
    return this.start(page);
  }

  chosen(rest) {
    return this.controls(rest, 0).filter((control) => {
      const { type, slot } = control;
      this.seen.add(slot);
      this.types.set(type, (this.types.get(type) ?? 0) + 1);
      return this.types.get(type) <= controlsPerType;
    });
  }

  states(result) {
    return result.a11y.map(([slot, item, , flags]) => `${slot} ${item} ${flags & ~focusedFlag & ~this.enums.away}`).join('\n');
  }

  facts(result) {
    const actions = result.actions.map((bytes) => {
      const { action: { timestamp, ...action } } = actionMessage(this.context.table, this.stepper.names, bytes);
      return action;
    });
    return { action: JSON.stringify(actions), data: JSON.stringify(result.data), state: this.states(result) };
  }

  content(result) {
    return JSON.stringify([result.nodes.map(({ texts }) => texts), result.data, this.states(result)]);
  }

  // As the page opened, but for the focus: the next press needs no fresh opening.
  untouched(before, after) {
    return !after.edit && this.content(before) === this.content(after) && placesOf(before) === placesOf(after);
  }

  linesOf({ point }, held) {
    const down = [this.at({ pointer: ['down', ...point] }, restMicroseconds), this.check];
    const stay = held ? [this.at({ pointer: ['move', ...point] }, heldMicroseconds), this.check] : [];
    return [...down, ...stay, this.at({ pointer: ['up', ...point] }, held ? liftMicroseconds : tapMicroseconds), this.check];
  }

  acted(pressed, stayed) {
    const seen = (result) => JSON.stringify([result.data, this.states(result), result.edit?.selection ?? null, result.nodes.length, result.places.length]);
    return seen(pressed) !== seen(stayed);
  }

  moved({ slot, index }, before, after) {
    const others = (result) => JSON.stringify(result.a11y.map(([own], at) => [own, own === slot ? '' : result.nodes[at]?.texts]));
    if (others(before) !== others(after)) return false;
    const [from, to] = [before, after].map(({ places }) => places[index]);
    return to?.[0] === slot && (from[2] !== to[2] || from[3] !== to[3]) && `it moves by ${to[2] - from[2]}, ${to[3] - from[3]} px`;
  }

  judge(control, hand, tap, [pressed, stayed, lifted]) {
    const hold = this.facts(lifted);
    const other = Object.keys(tap).filter((word) => tap[word] !== hold[word]);
    if (other.length > 0 && !this.acted(pressed, stayed)) this.note(control, `leaves another ${other.join(' and ')} than a tap`, `hold_acts: a press of 700 ms by ${hand}`);
  }

  // One runner plays the presses in turn; a press that changed the page is followed by a fresh opening.
  async presses(controls, page, pointer) {
    const hand = pointers[pointer];
    for (let left = controls; left.length > 0;) {
      const rest = await this.fresh(pointer, page);
      const results = await this.play(left.flatMap((control) => [...this.linesOf(control, false), ...this.linesOf(control, true)]));
      let done = 0;
      for (let clean = true; clean && done < left.length; done += 1) {
        const control = left[done];
        const [, after, ...hold] = results.slice(done * checksPerControl, (done + 1) * checksPerControl);
        const moved = this.moved(control, rest, after);
        if (moved) this.note(control, moved, `tap_stays: after a tap by ${hand}`);
        const tap = this.facts(after);
        clean = this.untouched(rest, after);
        if (!clean) await this.fresh(pointer, page);
        const held = clean ? hold : await this.play(this.linesOf(control, true));
        this.judge(control, hand, tap, held);
        clean = clean && this.untouched(rest, held.at(-1));
      }
      left = left.slice(done);
    }
  }

  note(control, problem, how) {
    const entry = known.find(({ covers }) => covers(control, `${how} ${problem}`));
    if (entry) this.known.add(entry.issue);
    else this.findings.set(control.id, (this.findings.get(control.id) ?? new Set()).add(`${how} ${problem}`));
  }

  async run() {
    for (let page = 0, empty = 0; empty < emptyPages; page += 1) {
      const rest = await this.fresh('touch', page);
      const found = this.seen.size;
      const controls = this.chosen(rest);
      const [next] = await this.play(this.wheel({ point: middle }, pageStep));
      empty = this.seen.size > found ? 0 : empty + 1;
      for (const pointer of Object.keys(pointers)) await this.presses(controls, page, pointer);
      this.pressed += controls.length;
      if (placesOf(next) === placesOf(rest)) return;
    }
    this.long = true;
  }
}

export async function sweep(context, enums, name, file, { matrix }, Kind = Press) {
  const openings = { touch: phoneOpening(file, matrix), mouse: phoneOpening(file, matrix, 'mouse') };
  const runner = new Kind({ ...context, out: join(context.out, name.replaceAll('/', '_')) }, enums, openings);
  let error = null;
  try {
    await runner.run();
  } catch (caught) {
    error = caught.message;
  }
  await runner.close();
  const findings = [...runner.findings].map(([id, problems]) => `${id}: ${[...problems].join('; ')}`);
  if (error) findings.push(`not judged: ${error}`);
  return { name, long: runner.long === true, pressed: runner.pressed, findings, known: [...runner.known] };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/press');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const enums = sdkEnums(root);
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, enums, file.replace(`${root}/`, ''), file, options));
  writeFileSync(join(out, 'press.json'), `${JSON.stringify(results, null, 1)}\n`);
  for (const { name, findings } of results) for (const finding of findings) console.log(`${name}: press: ${finding}`);
  const pressed = results.reduce((sum, each) => sum + each.pressed, 0);
  const bad = results.filter((each) => each.findings.length > 0).length;
  const long = results.filter((each) => each.long).length;
  const used = new Set(results.flatMap((each) => each.known));
  const stale = options.files.length ? [] : known.filter(({ issue }) => !used.has(issue));
  for (const { issue } of stale) console.log(`press: fixed: remove the entry of #${issue} from known in tools/scenario/explore/press.mjs`);
  console.log(`press: ${pressed} controls tapped and held by finger and by mouse, of ${files.length} openings (${long} left before the end of a long page); ${bad} fail, known ${[...used].map((issue) => `#${issue}`).join(' ') || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || stale.length > 0 || pressed === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`press: ${error.message}`);
    process.exit(2);
  });
}
