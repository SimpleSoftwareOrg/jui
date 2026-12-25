// tools/scenario/explore/swipe.mjs, rule swipe_scrolls (#677, #1082): on a page that scrolls, a finger may start its swipe on any control.
// The page moves, and no value, action, selection or focus changes. Each opening is shown in a small phone's window (320 x 480) at touch
// density, and the sweep goes down the page by the wheel to its end, or until three windows bring no new control (a long List). Where
// the wheel over a control moves the page, a finger that swipes up from that control must move it too. The finger then swipes back, and
// moves sideways from the control: the page stays, and a text field keeps focus and text.
// Then a finger, and a mouse with its button down, slide across the first control of each type and lift at its other side (#1622). A tap where it began and a tap where it lifted, each on a
// page of its own, say whether these are two parts of the control. If they are, the slide must not do what the tap at its start does. So no
// component has to name its parts. A control that follows the finger (a Slider) ends as the tap at the lift does, and a Button is one part.
//
// RUNNER=... node swipe.mjs [--matrix ant-light-touch] [--pointer touch|mouse] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]   (default: every scenario, one per distinct opening)
// Known findings stand in `known` below with their issue; an entry that excuses nothing in a run over every scenario fails as stale. The
// last line says how many controls a finger swiped from; none at all fails. JUI_SLIDE_STAYS (a slide that lifts where it began, judged as one
// that moved) breaks what is judged, for the self test. Writes OUT/swipe.json and exits 1 on a finding.
import { mkdirSync, readdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { actionMessage } from '../js/check.mjs';
import { openingOf, pool, sdkEnums } from './reach.mjs';
import { Stepper } from './stepper.mjs';
import { dataOf } from './twin_page.mjs';
import { contextOf } from './twins.mjs';
import { tellStale } from './stale.mjs';

const none = 4294967295;
const stepMicroseconds = 16000;
const restMicroseconds = 2000000;
const holdMicroseconds = 400000;
export const viewport = [320, 480];
const distance = 60;
const leastDistance = 24;
const edge = 4;
const moves = 6;
const itemsPerComponent = 2;
export const middle = viewport.map((side) => side / 2);
const swipesPerControl = 3;
const sideMargin = 0.12;
const leastSlide = 48;
const still = 'does not scroll';
const editors = ['TextField', 'AutoComplete'];
const pressesFirst = 'presses the part where it began';
const known = [];
export const pageStep = 400;
export const emptyPages = 3;

// The top of a control. Not by its place in the list: a chart that scrolled out of the window stays in it only while it has the focus.
const topOf = (result, { slot, item }) => result.places.find((place) => place[0] === slot && place[1] === item)?.[3];

export const placesOf = (result) => result.places.map((place) => place.slice(0, 4).join(' ')).join('\n');

// With full motion the runner gets the time before each input, so a Toast closes by itself: a sweep that compares two presses plays reduced (#1501).
export function phoneOpening(file, matrix, pointer = 'touch', motion = 'full') {
  const opening = openingOf(file, 100, matrix);
  const own = ({ preferences, ...line }) => (preferences ? { ...line, preferences: { ...preferences, motion } } : line); // the sweep says the motion, not the page
  const lines = opening.lines.filter((line) => !line.viewport).map(own);
  // the mouse is a desk's: its scroll bar and its strip (#1403), not Android's
  const desk = pointer === 'touch' ? [] : [{ preferences: { scroll: 'desktop' } }];
  return { ...opening, header: { ...opening.header, pointer: pointer === 'touch' ? pointer : undefined, cadence: 'checks', motion }, lines: [{ viewport }, ...desk, ...lines] };
}

export class Sweep {
  constructor(context, enums, opening) {
    Object.assign(this, { context, enums, opening, findings: new Map(), known: new Set(), swiped: 0, slid: 0, seen: new Set(), crossed: new Set() });
  }

  async start(page = 0) {
    return (await this.play(await this.opened(page))).at(-1);
  }

  // A new runner and the lines that show the opening, `page` pages down; they are not played yet.
  async opened(page) {
    await this.close();
    this.stepper = new Stepper(this.context);
    this.time = this.opening.time;
    this.lines = [{ scenario: this.opening.header }, ...this.opening.lines];
    this.check = { expect: { data: dataOf(this.opening.lines.flatMap((line) => (line.agent === 'start' ? createAgent(this.opening.header.agent).start() : [line]))).data } };
    const down = Array.from({ length: page }, () => this.wheel({ point: middle }, pageStep)).flat();
    return [this.check, ...down];
  }

  async play(lines) {
    this.lines.push(...lines);
    return (await this.stepper.advance(this.lines)).results;
  }

  at(line, wait = stepMicroseconds) {
    this.time += wait;
    return { ...line, time: this.time };
  }

  wheel({ point }, amount) {
    return [this.at({ scroll: [...point, amount] }, restMicroseconds), this.check];
  }

  swipe([x, y], [across, down]) {
    const path = Array.from({ length: moves }, (unused, index) => [x, y].map((from, axis) => Math.round(from + ([across, down][axis] * (index + 1)) / moves)));
    return [this.at({ pointer: ['down', x, y] }, restMicroseconds), ...path.map((point) => this.at({ pointer: ['move', ...point] })),
      this.at({ pointer: ['up', ...path.at(-1)] }, holdMicroseconds), this.check];
  }

  controls(result, least = leastDistance) {
    const counts = new Map();
    const types = new Map(this.stepper.messages.flatMap((message) => message.updateComponents?.components ?? []).map(({ id, component }) => [id, component]));
    const roles = new Map(result.a11y.map(([slot, item, , flags]) => [`${slot} ${item}`, { flags }]));
    return result.places.flatMap(([slot, item, left, top, width, height, hidden], index) => {
      const { flags } = roles.get(`${slot} ${item}`) ?? roles.get(`${slot} ${none}`) ?? {};
      const point = [left + Math.floor(width / 2), top + Math.floor(height / 2)];
      const seen = hidden === 0 && width > 0 && point[0] > 0 && point[0] < viewport[0] && point[1] < viewport[1] - edge;
      const live = seen && (result.modal === none || index >= result.modal) && ((flags ?? 0) & this.enums.away) === 0;
      const reach = Math.min(distance, point[1] - edge);
      if (!live || reach < least || this.seen.has(slot) || (counts.get(slot) ?? 0) >= itemsPerComponent) return [];
      counts.set(slot, (counts.get(slot) ?? 0) + 1);
      const type = types.get(this.idOf(slot));
      return [{ slot, item, id: this.idOf(slot), type, index, text: editors.includes(type), point, reach, lines: this.slideLines([left, top], [width, height], point) }];
    });
  }

  // The two slides over a control, across and down: each from near one side to near the other, inside the window.
  slideLines(start, size, middle) {
    return [0, 1].flatMap((axis) => {
      const margin = Math.round(size[axis] * sideMargin);
      const [from, to] = [Math.max(edge, start[axis] + margin), Math.min(viewport[axis] - edge, start[axis] + size[axis] - margin)];
      return to - from < leastSlide ? [] : [[from, to].map((place) => middle.with(axis, place))];
    });
  }

  idOf(slot) {
    return this.stepper.names.components[slot]?.componentId ?? `slot ${slot}`;
  }

  facts(result) {
    const values = new Map(result.a11y.map(([slot, item, , flags], index) => [`${slot} ${item}`, `${flags & ~this.enums.away} ${result.nodes[index]?.texts[1] ?? ''}`]));
    return { data: JSON.stringify(result.data), focus: String(result.focus), selection: JSON.stringify(result.edit?.selection ?? null), values };
  }

  changes(before, after) {
    const [old, now] = [before, after].map((result) => this.facts(result));
    const words = ['data', 'focus', 'selection'].filter((word) => old[word] !== now[word]);
    if (after.actions.length > 0) words.unshift('an action');
    const other = [...now.values].find(([key, value]) => old.values.has(key) && old.values.get(key) !== value);
    if (other) words.push(`the state of ${this.idOf(other[0].split(' ')[0])} (flags and value ${old.values.get(other[0])}, then ${other[1]})`);
    return words;
  }

  note(control, problem, how = 'a swipe from it') {
    const entry = known.find(({ covers }) => covers(control, problem));
    if (entry) {
      this.known.add(known.indexOf(entry));
      return;
    }
    this.findings.set(control.id, (this.findings.get(control.id) ?? new Set()).add(`${how} ${problem}`));
  }

  async scrolling(rest) {
    const controls = this.controls(rest);
    if (controls.length === 0) return [];
    const results = await this.play(controls.flatMap((control) => [...this.wheel(control, control.reach), ...this.wheel(control, -control.reach)]));
    return controls.flatMap((control, index) => {
      const [away, back] = [results[2 * index], results[2 * index + 1]];
      const moved = topOf(rest, control) - (topOf(away, control) ?? NaN);
      if (!(moved > 0 && placesOf(back) === placesOf(rest))) return [];
      this.seen.add(control.slot);
      return [{ ...control, moved }];
    });
  }

  judge(control, before, [up, down, side]) {
    const sideways = 'a finger moved sideways from it';
    const at = placesOf(before);
    if (placesOf(up) === at) this.note(control, still);
    for (const word of new Set([...this.changes(before, up), ...this.changes(up, down)])) this.note(control, `changes ${word}`);
    for (const word of control.text ? this.changes(down, side) : []) this.note(control, `changes ${word}`, sideways);
    // A held send acts too: it leads the focus to the first wrong field, and the message there may move the page (#1583).
    const led = String(side.focus) !== String(down.focus) && ![none, control.slot].includes(side.focus[0]);
    const acted = led || this.changes(down, side).some((word) => ['an action', 'data'].includes(word));
    if (!acted && placesOf(down) === at && topOf(side, control) !== topOf(down, control)) this.note(control, 'scrolls the page', sideways);
    this.swiped += 1;
    // The lift may have opened a modal (#1098): the page behind it rightly stays (#1508), so the next control gets a fresh one.
    return placesOf(side) === at && side.modal === before.modal && !this.changes(before, side).some((word) => ['an action', 'data', 'selection'].includes(word));
  }

  // A corner of the window with no control in it. A press there closes what lies open, as a press on any control does.
  groundOf({ places }) {
    const corners = [1, viewport[0] - 2].flatMap((x) => [1, viewport[1] - 2].map((y) => [x, y]));
    return corners.find(([x, y]) => !places.some(([, , left, top, width, height]) => x >= left && x < left + width && y >= top && y < top + height)) ?? corners[0];
  }

  tapLines([x, y]) {
    return [this.at({ pointer: ['down', x, y] }, restMicroseconds), this.at({ pointer: ['up', x, y] }), this.check];
  }

  // What came of a gesture: the actions sent, without their time, and the data when they changed. Empty when nothing did.
  outcome(before, after) {
    const sent = after.actions.map((bytes) => actionMessage(this.context.table, this.stepper.names, bytes).action).map(({ name, sourceComponentId, context }) => ({ name, sourceComponentId, context }));
    const [old, now] = [before, after].map(({ data }) => JSON.stringify(data));
    return sent.length === 0 && old === now ? '' : JSON.stringify([sent, now]);
  }

  // The first control of each type, also where nothing scrolls. One that did something gets the next one a fresh page.
  async slides(page, from) {
    let rest = from;
    for (const control of this.controls(rest, 0)) {
      if (control.text || control.lines.length === 0 || this.crossed.has(control.type)) continue;
      this.crossed.add(control.type);
      for (const line of control.lines) rest = await this.slide(control, line, page, rest);
    }
    return rest;
  }

  // The same slides by mouse, in the first window of the page only. What they find counts for this sweep.
  async slidesByMouse(context, opening) {
    const mouse = new Sweep(context, this.enums, opening);
    await this.close();
    try {
      await mouse.slides(0, await mouse.start());
    } finally {
      await mouse.close();
    }
    this.slid += mouse.slid;
    for (const index of mouse.known) this.known.add(index);
    for (const [id, problems] of mouse.findings) this.findings.set(id, new Set([...(this.findings.get(id) ?? []), ...problems]));
  }

  async slide(control, [first, last], page, rest) {
    this.slid += 1;
    const [after] = await this.play(this.swipe(first, last.map((place, axis) => (process.env.JUI_SLIDE_STAYS ? 0 : place - first[axis]))));
    const slid = this.outcome(rest, after);
    if (this.changes(rest, after).length === 0 && placesOf(after) === placesOf(rest) && after.modal === rest.modal) return rest;
    const tapped = async (point) => {
      const fresh = await this.start(page);
      return this.outcome(fresh, (await this.play(this.tapLines(point)))[0]);
    };
    const firstPart = slid !== '' && slid !== await tapped(last) && slid === await tapped(first) && slid !== await tapped(this.groundOf(rest));
    if (firstPart) this.note(control, pressesFirst, `a ${this.opening.header.pointer === 'touch' ? 'finger' : 'mouse'} that slid to another part of it`);
    return this.start(page);
  }

  async run() {
    let rest = await this.start();
    for (let page = 0, empty = 0; empty < emptyPages; page += 1) {
      rest = await this.slides(page, rest);
      const controls = await this.scrolling(rest);
      empty = controls.length > 0 ? 0 : empty + 1;
      rest = await this.swipes(controls, page, rest);
      const next = (await this.play(this.wheel({ point: middle }, pageStep)))[0];
      if (placesOf(next) === placesOf(rest)) return;
      rest = next;
    }
    this.long = true;
  }

  async swipes(controls, page, from) {
    let rest = from;
    for (let left = controls; left.length > 0;) {
      const results = await this.play(left.flatMap(({ point: [x, y], reach, moved }) => [...this.swipe([x, y], [0, -reach]), ...this.swipe([x, Math.max(edge, y - moved)], [0, reach]),
        ...this.swipe([x, y], [x > distance ? -distance : distance, 0])]));
      let done = 0;
      let clean = true;
      for (; clean && done < left.length; done += 1) {
        const own = results.slice(done * swipesPerControl, (done + 1) * swipesPerControl);
        clean = this.judge(left[done], rest, own);
        rest = own.at(-1);
      }
      if (!clean) rest = await this.start(page);
      left = left.slice(done);
    }
    return rest;
  }

  async close() {
    await this.stepper?.close();
    this.stepper = null;
  }
}

export async function sweep(context, enums, name, file, { matrix, pointer }) {
  const own = { ...context, out: join(context.out, name.replaceAll('/', '_')) };
  const runner = new Sweep(own, enums, phoneOpening(file, matrix, pointer));
  let error = null;
  try {
    await runner.run();
    if (pointer === 'touch') await runner.slidesByMouse(own, phoneOpening(file, matrix, 'mouse'));
  } catch (caught) {
    error = caught.message;
  }
  await runner.close();
  const findings = [...runner.findings].map(([id, problems]) => `${id}: ${[...problems].join('; ')}`);
  if (error) findings.push(`not judged: ${error}`);
  return { name, long: runner.long === true, swiped: runner.swiped, slid: runner.slid, findings, known: [...runner.known] };
}

export function everyOpening(root, matrix) {
  const seen = new Set();
  return ['demo', 'basic', 'packages', 'found', 'hosts', 'hosts/club'].flatMap((folder) => readdirSync(join(root, 'scenarios', folder)).filter((name) => name.endsWith('.jsonl')).sort()
    .map((name) => join(root, 'scenarios', folder, name))).filter((file) => {
    const { header: { agent, device, packages }, lines } = phoneOpening(file, matrix);
    const shown = lines.filter((line) => line.frame === undefined).map(({ time, ...line }) => line);
    const key = JSON.stringify([agent, device, packages, shown]);
    return !seen.has(key) && seen.add(key);
  });
}

export function argumentsOf(list) {
  const options = { matrix: 'ant-light-touch', pointer: 'touch', jobs: 4, out: null, since: null, files: [] };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index];
    if (!word.startsWith('--')) options.files.push(word);
    else if (word.slice(2) in options) options[word.slice(2)] = list[++index];
    else throw new Error(`${word}: unknown option`);
  }
  return options;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/swipe');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const enums = sdkEnums(root);
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, enums, file.replace(`${root}/`, ''), file, options));
  writeFileSync(join(out, 'swipe.json'), `${JSON.stringify(results, null, 1)}\n`);
  for (const { name, findings } of results) for (const finding of findings) console.log(`${name}: swipe_scrolls: ${finding}`);
  const swiped = results.reduce((sum, each) => sum + each.swiped, 0);
  const slid = results.reduce((sum, each) => sum + each.slid, 0);
  const pages = results.filter((each) => each.swiped > 0).length;
  const bad = results.filter((each) => each.findings.length > 0).length;
  const long = results.filter((each) => each.long).length;
  const used = new Set(results.flatMap((each) => each.known));
  const stale = options.files.length ? [] : known.filter((unused, index) => !used.has(index));
  const red = tellStale(stale.map(({ issue, type }) => `swipe_scrolls: fixed: remove the entry of #${issue}${type ? ` for ${type}` : ''} from known in tools/scenario/explore/swipe.mjs`));
  console.log(`swipe_scrolls: a finger swiped from ${swiped} controls on ${pages} pages that scroll, and with the mouse slid over controls ${slid} times, of ${files.length} openings (${long} left before the end of a long page); ${bad} fail, known ${[...new Set([...used].map((index) => `#${known[index].issue}`))].join(' ') || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || red > 0 || swiped === 0 || slid === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`swipe: ${error.message}`);
    process.exit(2);
  });
}
