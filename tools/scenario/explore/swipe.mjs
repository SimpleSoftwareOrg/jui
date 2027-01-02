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
const barProfiles = ['ios', 'android'];
const barModes = ['rest', 'glide', 'pull', 'glide_pull'];
const barDistances = [5, 15, 25, 35, 42];
const barTrembles = [[3, 3], [-3, -3], [3, -3], [-3, 3], [0, 0]];
const restFrames = Array(8).fill(100000);
const barInset = 2;
const barLeast = 44;
const barHoldUs = 110000;
const barReachShare = 3;
const pressedBit = 512;

// The top of a control. Not by its place in the list: a chart that scrolled out of the window stays in it only while it has the focus.
const topOf = (result, { slot, item }) => result.places.find((place) => place[0] === slot && place[1] === item)?.[3];

export const placesOf = (result) => result.places.map((place) => place.slice(0, 4).join(' ')).join('\n');

// With full motion the runner gets the time before each input, so a Toast closes by itself: a sweep that compares two presses plays reduced (#1501).
export function phoneOpening(file, matrix, pointer = 'touch', motion = 'full', scroll = undefined) {
  const opening = openingOf(file, 100, matrix);
  const own = ({ preferences, ...line }) => (preferences ? { ...line, preferences: { ...preferences, motion, ...(scroll ? { scroll } : {}) } } : line); // the sweep says the motion, not the page
  const lines = opening.lines.filter((line) => !line.viewport).map(own);
  // the mouse is a desk's: its scroll bar and its strip (#1403), not Android's
  const desk = scroll ? [{ preferences: { scroll, motion } }] : pointer === 'touch' ? [] : [{ preferences: { scroll: 'desktop' } }];
  return { ...opening, header: { ...opening.header, pointer: pointer === 'touch' ? pointer : undefined, trace: scroll ? 'paint' : undefined, cadence: 'checks', motion }, lines: [{ viewport }, ...desk, ...lines] };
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

const thumbOf = ([slot, place, axis, left, top, width, height, content, offset]) => {
  const vertical = axis === 1;
  const [view, breadth] = vertical ? [height, width] : [width, height];
  const room = content - view;
  if (room <= 0 || view <= barInset * 2) return null;
  const track = view - barInset * 2;
  const length = Math.max(Math.min(track, barLeast), Math.floor((track * view) / content));
  const trackStart = (vertical ? top : left) + barInset;
  const start = trackStart + Math.floor(((track - length) * Math.min(offset, room)) / room);
  return { slot, place, axis, vertical, left, top, width, height, view, breadth, room, track, length, trackStart, start, offset };
};

const sameBar = (entry, target) => entry[0] === target.slot && entry[1] === target.place && entry[2] === target.axis;
const pressedCount = (result) => result.draws.filter((line) => line.startsWith('1 ') && (Number(line.split(' ')[5]) & pressedBit) !== 0).length;

function barPoints(bar, all) {
  const [x0, x1] = [Math.max(bar.left, 0), Math.min(bar.left + bar.width, viewport[0])];
  const [y0, y1] = [Math.max(bar.top, 0), Math.min(bar.top + bar.height, viewport[1])];
  if (x1 <= x0 || y1 <= y0) return [];
  const [cx, cy] = [(x0 + x1) >> 1, (y0 + y1) >> 1];
  const raw = [[cx, cy], [cx, y0 + 12], [cx, y1 - 12], [x0 + 12, cy], [x1 - 12, cy]].filter(([x, y]) => x > x0 && x < x1 && y > y0 && y < y1);
  const inside = (other, [x, y]) => !sameBar(other, bar) && other.width * other.height < bar.width * bar.height
    && x >= other.left && x < other.left + other.width && y >= other.top && y < other.top + other.height;
  return [...raw.filter((point) => !all.some((other) => inside(other, point))), ...raw.filter((point) => all.some((other) => inside(other, point)))];
}

const wallOf = (runner) => Math.max(0, ...runner.opening.lines.map((line) => (typeof line.frame === 'number' ? line.frame : 0)));

async function showBar(runner, target, find, mode) {
  const start = await runner.start();
  const base = find(start);
  if (!base) return null;
  const bar = thumbOf(base);
  if (!bar) return null;
  const gliding = mode === 'glide' || mode === 'glide_pull';
  const all = (start.scrolls ?? []).map(thumbOf).filter(Boolean);
  const dir = bar.offset < bar.room / 2 ? -1 : 1;
  const step = gliding ? Math.max(24, Math.min(Math.floor(bar.room / 2), 96)) : 24;
  const count = gliding ? 3 : moves;
  const move = bar.vertical ? [0, dir * step] : [dir * step, 0];
  const wall = wallOf(runner);
  for (const point of barPoints(bar, all)) {
    const path = Array.from({ length: count }, (unused, index) => point.map((from, axis) => Math.round(from + (move[axis] * (index + 1)) / count)));
    const end = path.at(-1);
    const lines = [runner.at({ frame: wall }, restMicroseconds), runner.at({ pointer: ['down', ...point] })];
    for (const at of path) lines.push(runner.at({ pointer: ['move', ...at] }));
    if (!gliding) lines.push(runner.at({ pointer: ['move', ...end] }, 120000));
    lines.push(runner.at({ pointer: ['up', ...end] }), ...(mode === 'pull' ? restFrames : [gliding ? 32000 : stepMicroseconds]).map((later) => runner.at({ frame: wall }, later)), runner.check);
    const after = (await runner.play(lines)).at(-1);
    const entry = find(after);
    const moving = !gliding || ['glide', 'spring'].includes(after.wake?.cause);
    if (entry && thumbOf(entry)?.offset !== bar.offset && moving) return { before: after, thumb: thumbOf(entry), dir, cause: after.wake?.cause };
    await runner.start();
  }
  return null;
}

async function catchBar(runner, target, distance, mode) {
  const find = (result) => result.scrolls?.find((entry) => sameBar(entry, target));
  const shown = await showBar(runner, target, find, mode);
  if (!shown?.thumb) return null;
  const { before, thumb, dir, cause } = shown;
  if (Math.min(42, Math.floor(thumb.breadth / barReachShare)) + barInset < distance) return null;
  const along = thumb.start + Math.floor(thumb.length / 2);
  const edgeSide = thumb.vertical ? thumb.left + thumb.width : thumb.top + thumb.height;
  const point = thumb.vertical ? [edgeSide - distance, along] : [along, edgeSide - distance];
  if (point[0] < 0 || point[0] >= viewport[0] || point[1] < 0 || point[1] >= viewport[1]) return null;
  const wait = barHoldUs - barTrembles.length * stepMicroseconds + stepMicroseconds;
  const wall = wallOf(runner);
  const atEnd = (value) => (thumb.vertical ? [point[0], value] : [value, point[1]]);
  const slide = (from, to, firstWait = stepMicroseconds) => Array.from({ length: moves }, (unused, index) => runner.at({ pointer: ['move', ...atEnd(Math.round(from + ((to - from) * (index + 1)) / moves))] }, index === 0 ? firstWait : stepMicroseconds));
  const immediate = mode === 'pull' || mode === 'glide_pull';
  const toStartFirst = mode !== 'glide_pull' || (cause === 'spring' ? thumb.offset >= thumb.room / 2 : dir > 0);
  const [first, second] = toStartFirst ? [thumb.trackStart, thumb.trackStart + thumb.track] : [thumb.trackStart + thumb.track, thumb.trackStart];
  // The press comes at the time of the picture: on a short list a glide is a bounce one frame later, and there the same way means the page.
  const lines = [runner.at({ pointer: ['down', ...point] }, mode.startsWith('glide') ? 0 : stepMicroseconds)];
  if (!immediate) {
    for (const [dx, dy] of barTrembles) lines.push(runner.at({ pointer: ['move', point[0] + dx, point[1] + dy] }));
    lines.push(runner.at({ frame: wall }, wait));
  }
  lines.push(runner.check, ...slide(along, first, mode === 'glide_pull' ? 8000 : stepMicroseconds), runner.check,
    ...slide(first, second), runner.check,
    runner.at({ pointer: ['up', ...atEnd(second)] }), runner.check);
  const [held, firstStop, secondStop, after] = await runner.play(lines);
  const [topBar, endBar] = (toStartFirst ? [find(firstStop), find(secondStop)] : [find(secondStop), find(firstStop)]).map((entry) => entry && thumbOf(entry));
  const problems = [];
  if (topBar?.offset !== 0 || endBar?.offset !== endBar?.room) problems.push(`did not follow full length (${topBar?.offset ?? '?'}..${endBar?.offset ?? '?'} of 0..${endBar?.room ?? thumb.room}, start ${thumb.offset}/${thumb.room})`);
  if (pressedCount(held) > pressedCount(before)) problems.push('looks pressed');
  const otherActions = (result) => result.actions.map((bytes) => actionMessage(runner.context.table, runner.stepper.names, bytes).action.name).filter((name) => name !== 'jui.visibleRange');
  const changed = new Set([...runner.changes(before, held), ...runner.changes(before, after)]);
  changed.delete('an action');
  const sent = [...otherActions(held), ...otherActions(after)];
  if (sent.length > 0) changed.add(`an action (${sent.join(', ')})`);
  if (changed.size > 0) problems.push(`changed ${[...changed].join(', ')}`);
  return problems;
}

async function checkBars(context, enums, name, file, matrix) {
  let caught = 0;
  const findings = [];
  for (const profile of barProfiles) {
    const own = { ...context, out: join(context.out, `${name.replaceAll('/', '_')}_bar_${profile}`) };
    const runner = new Sweep(own, enums, phoneOpening(file, matrix, 'touch', 'full', profile));
    try {
      const rest = await runner.start();
      const targets = (rest.scrolls ?? []).map(thumbOf).filter(Boolean);
      for (const target of targets) {
        for (const mode of barModes) {
          for (const distance of barDistances) {
            const problems = await catchBar(runner, target, distance, mode);
            if (problems === null) continue;
            caught += 1;
            if (problems.length > 0) findings.push(`scrollbar (${profile}, ${mode}, ${distance} px, ${runner.idOf(target.slot)}): ${problems.join('; ')}`);
          }
        }
      }
    } catch (caughtError) {
      findings.push(`scrollbar (${profile}): not judged: ${caughtError.message}`);
    }
    await runner.close();
  }
  return { caught, findings };
}

export async function sweep(context, enums, name, file, { matrix, pointer }) {
  const own = { ...context, out: join(context.out, name.replaceAll('/', '_')) };
  const runner = new Sweep(own, enums, phoneOpening(file, matrix, pointer));
  let error = null;
  let caught = 0;
  const barFindings = [];
  try {
    await runner.run();
    if (pointer === 'touch') await runner.slidesByMouse(own, phoneOpening(file, matrix, 'mouse'));
  } catch (caught) {
    error = caught.message;
  }
  await runner.close();
  if (pointer === 'touch') {
    const bars = await checkBars(context, enums, name, file, matrix);
    caught = bars.caught;
    barFindings.push(...bars.findings);
  }
  const findings = [...[...runner.findings].map(([id, problems]) => `${id}: ${[...problems].join('; ')}`), ...barFindings];
  if (error) findings.push(`not judged: ${error}`);
  return { name, long: runner.long === true, swiped: runner.swiped, slid: runner.slid, caught, findings, known: [...runner.known] };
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
  const caught = results.reduce((sum, each) => sum + each.caught, 0);
  const pages = results.filter((each) => each.swiped > 0).length;
  const bad = results.filter((each) => each.findings.length > 0).length;
  const long = results.filter((each) => each.long).length;
  const used = new Set(results.flatMap((each) => each.known));
  const stale = options.files.length ? [] : known.filter((unused, index) => !used.has(index));
  const red = tellStale(stale.map(({ issue, type }) => `swipe_scrolls: fixed: remove the entry of #${issue}${type ? ` for ${type}` : ''} from known in tools/scenario/explore/swipe.mjs`));
  console.log(`swipe_scrolls: a finger swiped from ${swiped} controls on ${pages} pages that scroll, caught scroll bars ${caught} times, and with the mouse slid over controls ${slid} times, of ${files.length} openings (${long} left before the end of a long page); ${bad} fail, known ${[...new Set([...used].map((index) => `#${known[index].issue}`))].join(' ') || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || red > 0 || swiped === 0 || slid === 0 || (options.pointer === 'touch' && caught === 0) ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`swipe: ${error.message}`);
    process.exit(2);
  });
}
