// tools/scenario/explore/press.mjs, rules hold_acts, tap_stays (#1230), unseen_key (#1473) and named_parts (#1440): a press that lasts is still a press. Each opening is shown in a
// small phone's window (320 x 480, as in swipe.mjs) and the sweep goes down the page. The first two controls of each type are pressed in
// their middle by a finger and by a mouse, each time on the page as it opened: a tap of 100 ms, then a press of 700 ms at the same place.
//   hold_acts  the hold sends the actions of the tap and leaves the same data and states. It is excused when it did something itself
//              before the lift: it changed data or a state, opened or closed something, or began a selection of text.
//   tap_stays  after the tap the control stands where it stood, unless a component came or went or another one's text changed.
//              The same where an edge of the window cuts the control in half (#1551): only a caret that the edge would cover may be
//              brought into view, and only as far as it needs.
//   window_rests  the page that got a lower window for that stands still in the next frame.
//   unseen_key where the focus stands on another control than the one the press went to, or on one in a page as it opened, nobody sees
//              it without a ring or a caret: Enter, Space and the first of the keys that change a value (#1521) then send nothing and change no data.
//   first_key  such a first key only shows where the focus is. Whichever it was, Enter after it does the same, as long as the focus stands on
//              the same part. Else the control has moved a mark of its own, such as the day of a Calendar (#1752).
//   named_parts  the first control of each type is also clicked at fifteen points. Where two of them send another action or leave other data,
//              it draws several things to press, and it must name them to the core (`sdk_event_part`): else a click lands on the part
//              that has just moved under the pointer. A Slider has places, not parts.
//
// RUNNER=... node press.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]   (default: every scenario, one per distinct opening)
// Known findings stand in `known` below with their issue; an entry that excuses nothing in a run over every scenario fails as stale. The
// last line says how many controls were pressed; none at all fails. Writes OUT/press.json and exits 1 on a finding.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { actionMessage } from '../js/check.mjs';
import { pool, sdkEnums } from './reach.mjs';
import { Sweep, argumentsOf, emptyPages, everyOpening, middle, pageStep, phoneOpening, placesOf, viewport } from './swipe.mjs';
import { contextOf } from './twins.mjs';
import { tellStale } from './stale.mjs';

const valueKeys = ['ArrowLeft', 'ArrowRight', 'ArrowUp', 'Home', 'End', 'PageUp', 'PageDown'];
const restMicroseconds = 2000000;
const tapMicroseconds = 100000;
const heldMicroseconds = 600000;
const liftMicroseconds = 100000;
const nowhere = 2 ** 32 - 1;
const focusedFlag = 128;
const checksPerControl = 5;
const controlsPerType = 2;
const leastWindow = 48;
const widestCaret = 4;
const pointers = { touch: 'a finger', mouse: 'a mouse' };
const spots = [1, 3, 5].flatMap((down) => [1, 4, 8, 12, 20].map((across) => [across / 24, down / 6]));
const placed = new Set(['Slider']);
const known = [
  // the sort brings longer names into view, and the columns are measured anew
  { issue: 1538, covers: ({ id, type }, problem) => type === 'DataColumn' && id === 'c1' && /^tap_stays: .* it moves by -?\d+, 0 px$/.test(problem) },
  // a card in a List above a bar: after a lower window the page moves by 16 px in the next frame
  { issue: 1555, covers: ({ id }, problem) => problem.startsWith('window_rests:') && ['_alerts_go', 'channel_switch'].includes(id) },
  // the line of the error in the list above the form goes with the error: the ticked list keeps it in its place
  { issue: 1559, covers: ({ id }, problem) => id === 'agree' && /^tap_stays: cut at the bottom, .* it moves by 0, -24 px$/.test(problem) },
];

export class Press extends Sweep {
  constructor(context, enums, openings) {
    super(context, enums, openings.touch);
    Object.assign(this, { openings, pressed: 0, types: new Map(), partsOf: new Set() });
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

  // `point`: where the press was, on the page `before`; the control that took it was there and under it.
  unseen({ focus, edit }, before, [across, down] = []) {
    const [slot, item] = focus ?? [nowhere];
    const pressed = before.places.some(([own, part, left, top, width, height, hidden]) => own === slot && part === item && hidden === 0
      && across >= left && across < left + width && down >= top && down < top + height);
    return slot !== nowhere && !edit && !pressed;
  }

  // Enter and Space, then each of valueKeys, on the page as `lines` leave it.
  async keysUnseen(lines, page, pointer, control, how) {
    await this.fresh(pointer, page);
    const keys = ['Enter', 'Space'].flatMap((key) => [this.at({ key }, restMicroseconds), this.check]);
    const [entered, spaced] = (await this.play([...lines, this.check, ...keys])).slice(-2);
    const [before] = (await this.fresh(pointer, page), await this.play([...lines, this.check])).slice(-1);
    const [quiet, ...after] = [before, entered, spaced].map((result) => this.facts(result));
    after.forEach(({ action, data }, index) => {
      if (action === '[]' && data === quiet.data) return;
      this.note(control, `${['Enter', 'Space'][index]} acts on a control without a ring or a caret`, `unseen_key: ${how}`);
    });
    const alike = new Map();
    for (const key of valueKeys) {
      await this.fresh(pointer, page);
      const [moved, then] = (await this.play([...lines, ...[key, 'Enter'].flatMap((each) => [this.at({ key: each }, restMicroseconds), this.check])])).slice(-2);
      const { action, data } = this.facts(moved);
      if (action !== '[]' || data !== quiet.data) this.note(control, `${key} acts on a control without a ring or a caret`, `unseen_key: ${how}`);
      const does = [this.facts(then).action, this.facts(then).data].join();
      const first = alike.get(String(moved.focus)) ?? { key, does };
      alike.set(String(moved.focus), first);
      if (first.does !== does) this.note(control, `Enter does one thing after ${first.key} and another after ${key}`, `first_key: ${how}`);
    }
    this.unseenKeys = (this.unseenKeys ?? 0) + 1;
  }

  // One runner plays the presses in turn; a press that changed the page is followed by a fresh opening.
  async presses(controls, page, pointer) {
    const hand = pointers[pointer];
    const news = controls.filter(({ type }) => pointer === 'mouse' && !placed.has(type) && !this.partsOf.has(type) && this.partsOf.add(type));
    for (const control of news) await this.parts(control, page);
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
        if (this.unseen(after, rest, control.point)) {
          await this.keysUnseen(this.linesOf(control, false), page, pointer, control, `after a tap by ${hand}`);
          clean = false;
        }
      }
      left = left.slice(done);
    }
    for (const control of controls) for (const edge of ['bottom', 'top']) await this.cut(control, page, pointer, edge);
  }

  // The page is scrolled until an edge of the window cuts the control in half, and its part in sight is tapped. What stands too near the
  // start of the page for the lower edge gets a lower window.
  async cut(control, page, pointer, edge) {
    const rest = await this.fresh(pointer, page);
    const boxOf = (result) => result.places.find(([slot, item]) => slot === control.slot && item === control.item);
    const [, , , top, , height] = boxOf(rest) ?? [];
    const seen = Math.min(Math.floor(height / 2), viewport[1] / 2);
    const amount = edge === 'bottom' ? top + seen - viewport[1] : top + height - seen;
    const low = edge === 'bottom' && amount < 0 ? Math.max(top + seen, leastWindow) : viewport[1];
    const [first, placed = first] = await this.play(low < viewport[1] ? [this.at({ viewport: [viewport[0], low] }), this.check, this.check] : this.wheel({ point: middle }, amount));
    if (placesOf(first) !== placesOf(placed)) this.note(control, 'the page moves in the next frame, without input', 'window_rests: a lower window');
    const box = boxOf(placed);
    const [from, to] = box ? [Math.max(box[3], 0), Math.min(box[3] + box[5], low)] : [0, 0];
    if (!(to > from) || box[6] !== 0 || (edge === 'bottom' ? box[3] + box[5] <= low : box[3] >= 0)) return;
    const point = [control.point[0], Math.floor((from + to) / 2)];
    const [, after] = await this.play(this.linesOf({ point }, false));
    const moved = this.moved({ ...control, index: placed.places.indexOf(box) }, placed, after);
    this.cuts = (this.cuts ?? 0) + 1;
    if (moved && !this.follows(after, placed, control, low)) this.note(control, moved, `tap_stays: cut at the ${edge}, after a tap by ${pointers[pointer]}`);
  }

  // A caret that the edge would cover may be brought into view, and only as far as it needs. Of a component with its own keys and no caret
  // the core tells the whole box.
  follows({ caret, places }, before, { slot, item }, low) {
    if (!caret || caret[2] > widestCaret) return false;
    const [from, to] = [before.places, places].map((list) => list.find((place) => place[0] === slot && place[1] === item)[3]);
    const [top, bottom] = [caret[1], caret[1] + caret[3]];
    return to < from ? bottom >= low - 1 : top <= 1;
  }

  // The outcome of a click at each point, and the part that the core was told of.
  async parts(control, page) {
    const [, , left, top, width, height] = (await this.fresh('mouse', page)).places[control.index];
    const outcomes = new Map();
    for (const [across, down] of spots) {
      const point = [Math.floor(left + width * across), Math.floor(top + height * down)];
      if (point.some((at, axis) => at < 0 || at >= viewport[axis])) continue;
      const rest = await this.fresh('mouse', page);
      const [pressed, lifted] = await this.play(this.linesOf({ point }, false));
      if (pressed.pressed[2] !== 0) return;
      if (pressed.focus?.[0] !== control.slot) continue;
      const { action, data } = this.facts(lifted);
      const draws = lifted.edit ? '' : JSON.stringify(lifted.draws);
      if (action !== '[]' || data !== this.facts(rest).data || draws !== JSON.stringify(rest.draws)) outcomes.set(`${action} ${data} ${draws}`, point);
    }
    this.parted = (this.parted ?? 0) + 1;
    if (outcomes.size > 1) this.note(control, `does another thing at ${[...outcomes.values()].slice(0, 2).join(' and at ')}, and names no part to the core`, 'named_parts:');
  }

  note(control, problem, how) {
    const entry = known.find(({ covers }) => covers(control, `${how} ${problem}`));
    if (entry) this.known.add(known.indexOf(entry));
    else this.findings.set(control.id, (this.findings.get(control.id) ?? new Set()).add(`${how} ${problem}`));
  }

  async run() {
    for (let page = 0, empty = 0; empty < emptyPages; page += 1) {
      const rest = await this.fresh('touch', page);
      const found = this.seen.size;
      const controls = this.chosen(rest);
      if (page === 0 && this.unseen(rest, rest)) {
        await this.keysUnseen([], page, 'touch', { id: 'page' }, 'as the page opened');
        await this.fresh('touch', page);
      }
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
  const openings = { touch: phoneOpening(file, matrix, 'touch', 'reduced'), mouse: phoneOpening(file, matrix, 'mouse', 'reduced') };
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
  return { name, long: runner.long === true, pressed: runner.pressed, unseen: runner.unseenKeys ?? 0, cuts: runner.cuts ?? 0, fields: runner.fields, glides: runner.glides, doubles: runner.doubles ?? 0, excused: runner.excused, findings, known: [...runner.known] };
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
  const unseen = results.reduce((sum, each) => sum + each.unseen, 0);
  const cuts = results.reduce((sum, each) => sum + each.cuts, 0);
  const used = new Set(results.flatMap((each) => each.known));
  const stale = options.files.length ? [] : known.filter((unused, index) => !used.has(index));
  const red = tellStale(stale.map(({ issue }) => `press: fixed: remove the entry of #${issue} from known in tools/scenario/explore/press.mjs`));
  console.log(`press: ${pressed} controls tapped and held by finger and by mouse, ${cuts} taps on one cut by the window's edge, ${unseen} times Enter and Space on a focus nobody sees, of ${files.length} openings (${long} left before the end of a long page); ${bad} fail, known ${[...new Set([...used].map((index) => `#${known[index].issue}`))].join(' ') || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || red > 0 || pressed === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`press: ${error.message}`);
    process.exit(2);
  });
}
