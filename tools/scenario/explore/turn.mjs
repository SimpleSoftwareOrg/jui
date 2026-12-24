// tools/scenario/explore/turn.mjs, rule turned_back (review 27, a trial): a phone turned and turned back leaves the page as it was. Each opening
// in a small phone's window; the first two controls of each type are tapped, each on the page as it opened; then the window becomes 480 x 320
// and 320 x 480 again. Between the state after the tap and the state after the second turn nothing may differ: data, states, focus,
// selection, what is open, where the page stands. Turned once, a focus and what is open must still be there.
//
// A colour that eases, or a panel that comes in, is over long before a turn that waits `settle`. So the first control of each type that moves is
// tapped once more and the phone turned there and back `early` after it, with full motion and with reduced: in the end both must look the same
// (#1501). Both pages get the time before each input, so that a Toast's time runs out in both or in neither.
//
// Known findings stand in `known` below with their issue; an entry that excuses nothing in a run over every scenario is named as stale
// (stale.mjs). What a list reports of the rows in view (jui.visibleRange) is no action of the person's and is not counted.
//
// RUNNER=... node turn.mjs [--jobs N] [--out DIR] [SCENARIO.jsonl ...]
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { actionMessage } from '../js/check.mjs';
import { pool, sdkEnums } from './reach.mjs';
import { tellStale } from './stale.mjs';
import { Press, sweep } from './press.mjs';
import { argumentsOf, everyOpening, middle, pageStep, viewport } from './swipe.mjs';
import { contextOf } from './twins.mjs';

const settle = 600000;
const tap = 100000;
const early = 30000;
const moving = new Set(['Button', 'CheckBox', 'DateTimeInput', 'ProductTile', 'TextField']);

const lists = (scenario, id) => ({ issue: 1592, scenario, id, changes: ['the place of', 'what is shown'] });
const field = (scenario, id) => ({ issue: 1674, scenario, id, changes: ['the place of', 'what is shown'] });
const toast = (scenario) => ({ issue: 1604, scenario, id: 'toast', changes: ['changes focus', 'focus toast'] });
const known = [
  lists('basic/named_in_front', 'page'),
  lists('basic/targets_phone', 'page'),
  lists('basic/textfield_grow_caret', 'page'),
  lists('packages/dock_list', 'page'),
  { ...lists('packages/dock_list_five', 'page'), changes: ['the place of', 'was first in sight'] },
  field('basic/states', 'field'),
  field('packages/cursor', 'guest'),
  field('packages/form', 'note'),
  field('packages/inputs_held', 'till'),
  field('packages/keyboard_editors', 'city'),
  field('packages/keypad_cut', 'pad'),
  field('packages/field_above_keyboard', 'plain'),
  field('packages/form', 'amount'),
  field('packages/form_error_answered', 'mail'),
  field('packages/mouse_keypad', 'part'),
  field('packages/own_change', 'pad'),
  { issue: 1674, scenario: 'hosts/club/today_wide', id: 'page', changes: ['was first in sight'] },
  toast('packages/overlay_toast_beside'),
  toast('packages/overlay_toast_dialog'),
];

export class Turn extends Press {
  window(size, wait = settle) {
    return [this.at({ viewport: size }, wait), this.check];
  }

  tapped({ point }) {
    return [this.at({ pointer: ['down', ...point] }, 2000000), this.at({ pointer: ['up', ...point] }, tap), this.check];
  }

  // The same tap again, and the turns in the middle of what it sets off with full motion: the end is the one with reduced motion.
  async turnedEarly(control) {
    const moved = await this.playedEarly('full', control);
    const still = await this.playedEarly('still', control);
    if (moved.digest !== still.digest) this.note(control, `turned_back: tapped, turned twice within ${(2 * early) / 1000} ms: the page looks different in the end`);
  }

  async playedEarly(opening, control, left = 2 * (settle - early)) {
    await this.fresh(opening, 0);
    const turns = [...this.window([480, 320], early), ...this.window(viewport, early), ...this.window(viewport, left)];
    return (await this.play([...this.tapped(control), ...turns])).at(-1);
  }

  // The opening with the time before each input, which a header with full motion gives; what moves in the page is said by its preferences.
  timed(motion) {
    const { touch } = this.openings;
    const said = ({ preferences, ...line }) => (preferences ? { ...line, preferences: { ...preferences, motion } } : line);
    const [first, ...lines] = touch.lines;
    return { ...touch, header: { ...touch.header, motion: 'full' }, lines: [first, { preferences: { motion } }, ...lines.map(said)] };
  }

  differ(before, after) {
    const words = [];
    if (JSON.stringify(before.data) !== JSON.stringify(after.data)) words.push('data');
    const acted = after.actions.filter((bytes) => actionMessage(this.context.table, this.stepper.names, bytes).action.name !== 'jui.visibleRange');
    if (acted.length > 0) words.push('an action');
    if (String(before.focus) !== String(after.focus)) words.push(`focus (${this.name(before)}, then ${this.name(after)})`);
    if (JSON.stringify(before.edit?.selection ?? null) !== JSON.stringify(after.edit?.selection ?? null)) words.push('selection');
    // A List keeps another number of rows built outside its window after a turn (targets_phone): only what is in sight counts.
    const [was, is] = [before, after].map((result) => this.inSight(result));
    if (was.length !== is.length) words.push(`what is shown (${was.length} parts, then ${is.length})`);
    else if (before.nodes.length === after.nodes.length && this.states(before) !== this.states(after)) words.push('a state');
    const [a, b] = [was, is];
    if (words.length === 0 && String(a.map((place) => place.slice(0, 4))) !== String(b.map((place) => place.slice(0, 4)))) {
      const at = a.findIndex((place, index) => String(place.slice(0, 4)) !== String(b[index]?.slice(0, 4)));
      words.push(`the place of ${this.idOf(a[at][0])} (${a[at].slice(2, 4)}, then ${b[at]?.slice(2, 4)})`);
    }
    return words;
  }

  inSight(result) {
    return result.places.filter((place) => place[4] > 0 && place[5] > 0 && place[3] < viewport[1] && place[3] + place[5] > 0);
  }

  // The first whole part in sight of a page that was scrolled is in sight in the other direction too, unless it stood deeper than the turned
  // window is high: then a text above it was the first thing in sight, and that one is kept (posting_keys).
  turned(before, once) {
    const holds = (one, other) => one !== other && [0, 1].every((axis) => one[2 + axis] <= other[2 + axis] && one[2 + axis] + one[4 + axis] >= other[2 + axis] + other[4 + axis]);
    const parts = before.places.filter((place) => place[4] > 0 && place[5] > 0);
    const [first] = parts.filter((place) => place[3] >= 0 && place[3] < viewport[1] && !parts.some((other) => holds(place, other))).sort((one, other) => one[3] - other[3]);
    const now = first && once.places.find(([slot, item]) => slot === first[0] && item === first[1]);
    if (first && first[3] < 320 && parts.some((place) => place[3] < 0) && (!now || now[3] + now[5] <= 0 || now[3] >= 320)) this.note({ id: 'page' }, `turned_back: 1 pages down, turned once: ${this.idOf(first[0])} was first in sight and is at ${now?.[3]}`);
  }

  note({ id }, problem) {
    this.findings.set(id, (this.findings.get(id) ?? new Set()).add(problem));
  }

  name(result) {
    return result.focus ? this.idOf(result.focus[0]) : 'none';
  }

  async run() {
    Object.assign(this.openings, { full: this.timed('full'), still: this.timed('reduced') });
    const rest = await this.fresh('touch', 0);
    const controls = this.chosen(rest);
    for (const scrolled of [0, 1]) {
      const page = await this.fresh('touch', scrolled);
      const steps = await this.play([...this.window([480, 320]), ...this.window(viewport)]);
      const back = steps.at(-1);
      if (scrolled) this.turned(page, steps[0]);
      for (const word of this.differ(page, back)) this.note({ id: 'page' }, `turned_back: ${scrolled} pages down, turned twice changes ${word}`);
    }
    const eased = new Set();
    for (const control of controls) {
      await this.fresh('touch', 0);
      const [before] = (await this.play(this.tapped(control))).slice(-1);
      const [once, back] = await this.play([...this.window([480, 320]), ...this.window(viewport)]);
      this.pressed += 1;
      if (moving.has(control.type) && !eased.has(control.type)) {
        eased.add(control.type);
        await this.turnedEarly(control);
      }
      for (const word of this.differ(before, back)) this.note(control, `turned_back: tapped, turned twice changes ${word}`);
      if (this.name(before) !== this.name(once)) this.note(control, `turned_back: tapped, turned once: focus ${this.name(before)}, then ${this.name(once)}`);
    }
  }
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/turn');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, sdkEnums(root), file.replace(`${root}/`, ''), file, options, Turn));
  writeFileSync(join(out, 'turn.json'), `${JSON.stringify(results, null, 1)}\n`);
  const used = new Set();
  const lines = results.flatMap(({ name, findings }) => findings.flatMap((finding) => {
    const [id] = finding.split(': ', 1);
    const fresh = finding.slice(id.length + 2).split('; ').filter((problem) => {
      const at = known.findIndex((entry) => name === `scenarios/${entry.scenario}.jsonl` && entry.id === id && entry.changes.some((words) => problem.includes(words)));
      used.add(at);
      return at < 0;
    });
    return fresh.length ? [`${name}: ${id}: ${fresh.join('; ')}`] : [];
  }));
  for (const line of lines) console.log(`FAIL ${line}`);
  const stale = options.files.length ? [] : known.filter((unused, index) => !used.has(index));
  const red = tellStale(stale.map(({ issue, scenario, id }) => `turned_back: fixed: remove ${id} of ${scenario} (#${issue}) from known in tools/scenario/explore/turn.mjs`));
  const taps = results.reduce((sum, each) => sum + each.pressed, 0);
  const issues = [...new Set(known.filter((unused, index) => used.has(index)).map(({ issue }) => `#${issue}`))].join(' ');
  console.log(`turned_back: ${taps} taps in ${files.length} openings, ${lines.length} fail, known ${issues || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(lines.length > 0 || red > 0 || taps === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) await main();
