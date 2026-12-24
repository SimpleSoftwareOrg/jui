// tools/scenario/explore/smooth.mjs, rule nothing_jumps (#1595): from one picture to the next nothing may change that pulls the eye and that
// the person did not ask for. Every opening is scrolled by the wheel and by a finger, the mouse goes over its controls and to the edge, the
// window changes its size, and the scenario itself is played with its data, presses and keys. A picture is drawn every 32 ms; what only
// scrolled is taken away, and smooth_judge.mjs gives every other change a number from 0 to 100 (docs/smooth.md). From 50 on a change by the
// wheel, a finger or the mouse is red unless tools/scenario/smooth_known.tsv lists it with its issue; from 20 to 49 it is counted. The window
// and the own steps of a scenario are listed only, with --only window,own.
//
// RUNNER=... node smooth.mjs [--matrix ant-light-comfortable] [--only wheel,finger,mouse,window,own] [--motion reduced] [--jobs N] [--out DIR] [--known FILE] [--top N] [SCENARIO.jsonl ...]
// Writes OUT/smooth.json: every kind of finding with its strongest example and the number of pages.
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { readScenario } from '../js/compile.mjs';
import { openingOf, pool } from './reach.mjs';
import { bands, judge, pictureOf, pxPerDegree, rowsWent, shiftsOf, smoothed, stepMs, together, touchedAt } from './smooth_judge.mjs';
import { judged, readKnown, verdictOf } from './smooth_known.mjs';
import { tellStale } from './stale.mjs';
import { Stepper, wallOf } from './stepper.mjs';
import { everyOpening } from './swipe.mjs';
import { contextOf } from './twins.mjs';

const none = 4294967295;
const microseconds = 1000;
const restMs = 1200;
const askedMs = 500;
// Two pictures of a scenario further apart than this may hold a whole fade between them: not judged.
const gapMs = 40;
const mouseStops = 10;
// The hover comes back 100 ms after the last wheel step and its colour takes 200 more: a pass that ends sooner judges half a way.
const returnPictures = 12;
const phoneWidth = 600;
const wheels = [40, 40, 120, 120, 120, 40];
const nearby = 2;
const inputs = ['pointer', 'tap', 'key', 'type', 'ime', 'a11y', 'burst'];
export const passes = ['wheel', 'finger', 'mouse', 'window', 'own'];

const touches = (one, other) => one[0] <= other[0] + other[2] + nearby && other[0] <= one[0] + one[2] + nearby && one[1] <= other[1] + other[3] + nearby && other[1] <= one[1] + one[3] + nearby;

// One page in one runner; `steps` holds for each picture what the person did for it.
class Play {
  constructor(context, header, lines, viewport) {
    this.stepper = new Stepper(context);
    context.opened.push(this.stepper);
    this.header = { ...header, ...context.motion, trace: 'paint', cadence: 'checks' };
    this.lines = [{ scenario: this.header }, ...lines];
    this.viewport = viewport;
    this.time = Math.max(...lines.map((line) => line.time ?? 0), lines.length * 16 * microseconds);
    this.wall = wallOf(this.lines);
    this.pictures = [];
    this.steps = [];
  }

  tick(ms = stepMs) {
    this.time += ms * microseconds;
    this.wall += ms;
    return [{ frame: this.wall, time: this.time }, { expect: {} }];
  }

  async show(steps) {
    this.lines.push(...steps.flatMap((step) => [...(step.input ?? []).map((line) => ({ ...line, time: this.time })), ...(step.resize ? [{ viewport: step.resize }] : []), ...this.tick(step.ms)]));
    const { results } = await this.stepper.advance(this.lines);
    this.keep(results, steps);
    return results.at(-1);
  }

  keep(results, steps) {
    const offset = results.length - steps.length;
    steps.forEach((step, at) => {
      this.steps.push(step);
      this.pictures.push(results[offset + at]);
    });
  }

  names() {
    const types = new Map(this.stepper.messages.flatMap((message) => message.updateComponents?.components ?? []).map(({ id, component }) => [id, component]));
    return (slot) => {
      const id = this.stepper.names.components[slot]?.componentId;
      return { id: id ?? 'the page', type: types.get(id) ?? 'the page' };
    };
  }
}

const still = (count, cause) => Array.from({ length: count }, () => ({ cause }));
// The page as it opens, and again when what came in with it has faded in: that belongs to the opening, not to the wheel, the finger or the mouse.
const opened = [{ skip: true, cause: 'rest' }, { ms: restMs, skip: true, cause: 'rest' }];

function openingLines(opening, viewport, preferences) {
  return [{ viewport }, { preferences }, ...opening.lines.filter((line) => !line.viewport && !line.preferences)];
}

const sizeOf = (opening) => (opening.lines.find((line) => line.viewport)?.viewport ?? [800, 600]).slice(0, 2);

const players = {
  async wheel(context, opening) {
    const size = sizeOf(opening);
    const point = size.map((side) => Math.floor(side / 2));
    const play = new Play(context, { ...opening.header, pointer: undefined, device: undefined }, openingLines(opening, size, { scroll: 'desktop' }), size);
    const wheel = (amount) => ({ input: [{ scroll: [...point, amount] }], wheel: amount, cause: 'wheel', scrolls: true });
    await play.show([...opened, { input: [{ hover: point }], skip: true, cause: 'rest' }, ...wheels.map(wheel), ...still(2, 'after the wheel'), ...wheels.map((amount) => wheel(-amount)), ...still(returnPictures, 'after the wheel')]);
    return play;
  },
  async finger(context, opening) {
    const size = sizeOf(opening);
    const [across, from] = [Math.floor(size[0] / 2), Math.floor(size[1] * 0.75)];
    const play = new Play(context, { ...opening.header, pointer: 'touch' }, openingLines(opening, size, { scroll: 'android' }), size);
    const way = Math.min(200, Math.floor(size[1] / 2));
    const move = (share) => ({ input: [{ pointer: ['move', across, Math.round(from - way * share)] }], cause: 'finger', scrolls: true });
    const swipe = [{ input: [{ pointer: ['down', across, from] }], cause: 'finger', scrolls: true }, ...[0.2, 0.4, 0.6, 0.8, 1].map(move),
      { input: [{ pointer: ['up', across, from - way] }], cause: 'finger', scrolls: true }, ...still(4, 'finger').map((step) => ({ ...step, scrolls: true }))];
    await play.show([...opened, ...swipe, ...swipe, ...still(3, 'finger').map((step) => ({ ...step, scrolls: true }))]);
    return play;
  },
  async mouse(context, opening) {
    const size = sizeOf(opening);
    const play = new Play(context, { ...opening.header, pointer: undefined, device: undefined }, openingLines(opening, size, { scroll: 'desktop' }), size);
    const { places } = await play.show([...opened, { cause: 'rest', skip: true }]);
    const middles = places.filter(([, , left, top, width, height, away]) => away === 0 && width > 0 && left + width / 2 < size[0] && top + height / 2 < size[1] && top + height / 2 > 0)
      .map(([, , left, top, width, height]) => [Math.floor(left + width / 2), Math.floor(top + height / 2)]);
    const points = [...middles.slice(0, mouseStops), [size[0] - 4, Math.floor(size[1] / 3)], [Math.floor(size[0] / 2), 1]];
    await play.show(points.flatMap((point) => [{ input: [{ hover: point }], cause: 'mouse', pointer: point }, { cause: 'mouse', pointer: point }]));
    return play;
  },
  async window(context, opening) {
    const size = sizeOf(opening);
    const play = new Play(context, opening.header, openingLines(opening, size, { scroll: 'desktop' }), size);
    const [width, height] = size;
    const sizes = [[width, height - Math.min(100, Math.floor(height / 4))], size, [width + 40, height], size];
    await play.show([...opened, ...sizes.flatMap((resize) => [{ resize, cause: 'window' }, { cause: 'window' }])]);
    return play;
  },
  // The scenario as it stands, with a picture after every line that had none, from its first picture on.
  async own(context, opening, file) {
    const entries = readScenario(file).map(({ value }) => value);
    const header = entries.find((entry) => entry.scenario)?.scenario ?? {};
    const { known, knownInVariants, knownAtOpening, variants, matrix, title, cadence, ...kept } = header;
    const lines = entries.filter((entry) => !entry.scenario);
    const size = sizeOf(opening);
    const play = new Play(context, kept, [], size);
    play.lines = [{ scenario: play.header }];
    const steps = [];
    let clock = 0;
    let since = [];
    let shown = false;
    lines.forEach((line, at) => {
      if (line.expect === undefined) {
        clock = line.time === undefined ? clock + 16 : line.time / microseconds;
        play.lines.push(line);
        since.push(line);
        if (!shown || lines[at + 1]?.expect !== undefined) return;
      }
      const { golden, digest, ...expect } = line.expect ?? {};
      play.lines.push({ expect: line.expect === undefined ? {} : { ...(expect.actions ? { actions: expect.actions } : {}) } });
      steps.push({ given: since, clock, cause: causeOf(since), skip: !shown });
      since = [];
      shown = true;
    });
    if (steps.length < 2) return null;
    const { results } = await play.stepper.advance(play.lines);
    play.keep(results, steps);
    return play;
  },
};

function causeOf(lines) {
  if (lines.some((line) => line.preferences)) return 'settings';
  if (lines.some((line) => line.viewport)) return 'window';
  if (lines.some((line) => line.scroll)) return 'wheel';
  const input = lines.findLast((line) => inputs.some((word) => line[word] !== undefined));
  if (input) return ['key', 'type', 'ime'].some((word) => input[word] !== undefined) ? 'key' : 'press';
  if (lines.some((line) => line.hover || line.leave)) return 'mouse';
  return lines.some((line) => line.version !== undefined || line.agent !== undefined) ? 'data' : 'time';
}

// The boxes of what the person last pressed, pointed at or typed into.
function askedBoxes(step, before, after, names) {
  const boxes = [];
  for (const line of step.given ?? step.input ?? []) {
    const point = line.pointer ? line.pointer.slice(1, 3) : line.hover;
    if (point && point.length === 2) boxes.push(...touchedAt(point, before));
    if (line.tap !== undefined || line.a11y !== undefined) {
      const target = line.tap ?? line.a11y[1];
      const id = [].concat(target).find((word) => typeof word === 'string');
      boxes.push(...before.places.filter(([slot]) => names(slot).id === id).map((each) => each.slice(2, 6)));
    }
    if (['key', 'type', 'ime', 'burst', 'tap', 'pointer'].some((word) => line[word] !== undefined)) {
      for (const result of [before, after]) boxes.push(...result.places.filter(([slot, item]) => result.focus?.[0] === slot && result.focus?.[1] === item && slot !== none).map((each) => each.slice(2, 6)));
    }
  }
  if (step.pointer) boxes.push(...touchedAt(step.pointer, before), [step.pointer[0] - 8, step.pointer[1] - 8, 16, 16]);
  return boxes;
}

function findingsOf(play, pass) {
  const names = play.names();
  const perDegree = pass === 'finger' || play.viewport[0] < phoneWidth ? pxPerDegree.phone : pxPerDegree.desk;
  const views = [play.viewport];
  const pictures = play.pictures.map((result, at) => {
    const given = (play.steps[at].given ?? []).findLast?.((line) => line.viewport)?.viewport;
    views.push(play.steps[at].resize ?? given ?? views.at(-1));
    const [width, height, scale = 1] = views.at(-1);
    return pictureOf(result, scale, [width, height]);
  });
  const asks = [];
  const steps = play.steps.map((step, at) => {
    if (at === 0 || step.skip || step.clock - play.steps[at - 1].clock > gapMs) return [];
    const boxes = askedBoxes(step, play.pictures[at - 1], play.pictures[at], names);
    if (boxes.length) asks.push({ boxes, clock: step.clock ?? at * stepMs });
    const now = step.clock ?? at * stepMs;
    const live = asks.filter(({ clock }) => now - clock <= askedMs).flatMap((ask) => ask.boxes);
    const wheel = step.wheel ?? (step.given ?? []).reduce((sum, line) => sum + (line.scroll?.[2] ?? 0), 0);
    const scrolls = step.scrolls === true || wheel !== 0;
    const shifts = shiftsOf(pictures[at - 1], pictures[at], wheel).concat(scrolls ? rowsWent(pictures[at - 1], pictures[at]) : []);
    return judge(pictures[at - 1], pictures[at], { shifts, perDegree, busy: step.scrolls === true || shifts.length > 1, asked: ({ box, strip }) => live.some((each) => touches(each, strip ?? box)) });
  });
  return smoothed(steps, perDegree).flatMap((changes, at) => together(changes).map(({ facts, strip, ...change }) => ({ ...change, counts: facts.counts, ...(change.part === 'page' ? { id: names(change.slot).id, type: 'the page' } : names(change.slot)), pass, cause: play.steps[at].cause, picture: at, pull: Math.round(change.pull) })))
    .concat(reversals(pictures, play.steps, names, pass));
}

// The bar of a scroller that grows and shrinks again while the page scrolls.
function reversals(pictures, steps, names, pass) {
  const lengths = new Map();
  pictures.forEach((picture, at) => {
    if (steps[at].skip) return;
    for (const [key, { scroll, thumb, along }] of picture.bars) lengths.set(key, [...(lengths.get(key) ?? []), { scroll, size: [thumb.raw[along + 2], thumb.raw[3 - along]], at }]);
  });
  const found = [];
  for (const series of lengths.values()) {
    for (const axis of [0, 1]) {
      let way = 0;
      let turns = 0;
      for (let at = 1; at < series.length; at += 1) {
        const step = series[at].size[axis] - series[at - 1].size[axis];
        if (Math.abs(step) < 2) continue;
        if (way !== 0 && Math.sign(step) !== way) turns += 1;
        way = Math.sign(step);
      }
      if (turns > 0) found.push({ slot: series[0].scroll.slot, ...names(series[0].scroll.slot), part: 'scroll bar', what: 'back and forth', pull: bands.warn, turns, pass, cause: pass, picture: series[0].at, from: { box: [series[0].size[axis]] }, to: null, box: series[0].scroll.box });
    }
  }
  return found;
}

export async function sweep(context, file, wanted) {
  const opening = openingOf(file, 100, context.matrix);
  const name = file.replace(`${context.root}/scenarios/`, '').replace('.jsonl', '');
  const findings = [];
  const errors = [];
  let pictures = 0;
  for (const pass of wanted) {
    const opened = [];
    try {
      const play = await players[pass]({ ...context, opened, out: join(context.out, `${name.replaceAll('/', '_')}-${pass}`) }, opening, file);
      if (play) {
        findings.push(...findingsOf(play, pass).map((finding) => ({ ...finding, page: name })));
        pictures += play.pictures.length;
      }
    } catch (error) {
      errors.push(`${name} ${pass}: not judged: ${error.message.split('\n')[0]}`);
    }
    for (const stepper of opened) {
      stepper.child.kill();
      await stepper.exited;
    }
  }
  return { name, findings, errors, pictures };
}

const listed = ({ type, part, what, cause }) => `${type} | ${part} ${what} | ${cause}`;

// The findings of all pages by what they are: the strongest example, and how many pages show it.
export function ranked(results) {
  const groups = new Map();
  for (const finding of results.flatMap((each) => each.findings)) {
    const key = listed(finding);
    const group = groups.get(key) ?? { key, strongest: finding, pages: new Set(), count: 0 };
    group.count += 1;
    group.pages.add(finding.page);
    if (finding.pull > group.strongest.pull) group.strongest = finding;
    groups.set(key, group);
  }
  return [...groups.values()].map(({ key, strongest, pages, count }) => ({ key, pull: strongest.pull, pages: pages.size, on: [...pages].toSorted(), count, strongest })).toSorted((one, two) => two.pull - one.pull || two.pages - one.pages);
}

// A number that goes on in its place never fails. The one that does so most often in a second is told, so that one that flickers is noticed.
export function busiest(findings) {
  const places = new Map();
  for (const finding of findings.filter(({ counts }) => counts)) {
    const key = `${finding.page} ${finding.id} ${finding.item} ${finding.pass}`;
    places.set(key, [...(places.get(key) ?? []), finding.picture * stepMs]);
  }
  const most = (times) => Math.max(...times.map((from) => times.filter((time) => time >= from && time < from + 1000).length));
  return [...places].map(([place, times]) => ({ place, times: most(times) })).toSorted((one, two) => two.times - one.times)[0] ?? { place: 'none', times: 0 };
}

function argumentsOf(list) {
  const options = { motion: 'full', matrix: 'ant-light-comfortable', only: judged.join(','), jobs: 8, out: null, known: null, top: 20, files: [] };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index];
    if (!word.startsWith('--')) options.files.push(word);
    else if (word.slice(2) in options) options[word.slice(2)] = list[++index];
    else throw new Error(`${word}: unknown option`);
  }
  return options;
}

const showing = (side) => (side ? `${side.box.join(',')}${side.fill ? ` #${side.fill}` : ''}` : '-');

function tell(groups, top) {
  for (const { key, pull, pages, count, strongest: { page, id, picture, from, to, asked } } of groups.slice(0, top)) {
    console.log(`${pull} | ${key} | ${pages} pages, ${count} times | ${page} ${id} picture ${picture}${asked ? ' (asked)' : ''}: ${showing(from)} -> ${showing(to)}`);
  }
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const wanted = options.only.split(',');
  const strange = wanted.find((pass) => !passes.includes(pass));
  if (strange) throw new Error(`--only ${strange}: not one of ${passes.join(', ')}`);
  const known = readKnown(options.known ?? join(root, 'tools/scenario/smooth_known.tsv'));
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/smooth-sweep');
  mkdirSync(out, { recursive: true });
  const scratch = mkdtempSync(join(tmpdir(), 'smooth-'));
  const context = { ...contextOf(root, { runner: process.env.RUNNER, out: scratch, matrix: options.matrix }), motion: { motion: options.motion } };
  const files = options.files.length ? options.files.map((file) => join(root, file.replace(`${root}/`, ''))) : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, Number(options.jobs), (file) => sweep(context, file, wanted));
  rmSync(scratch, { recursive: true, force: true });
  const all = results.flatMap((each) => each.findings);
  const errors = results.flatMap((each) => each.errors).map((error) => `nothing_jumps: ${error}`);
  const groups = ranked(results);
  writeFileSync(join(out, 'smooth.json'), `${JSON.stringify({ groups, strong: all.filter(({ pull }) => pull >= bands.fail), errors }, null, 1)}\n`);
  tell(groups, Number(options.top));
  const verdict = verdictOf(results, known, wanted, options.files.length === 0);
  for (const line of [...errors, ...verdict.fresh]) console.log(line);
  const stale = tellStale(verdict.gone);
  const pictures = results.reduce((sum, each) => sum + each.pictures, 0);
  const number = busiest(all);
  console.log(`nothing_jumps: judged ${results.length} pages for numbers that go on in their place: at most ${number.times} times in a second (${number.place})`);
  const weaker = all.filter(({ pull }) => pull >= bands.warn && pull < bands.fail).length;
  console.log(`nothing_jumps: judged ${pictures} pictures of ${files.length} openings (${wanted.join(', ')}): ${verdict.fresh.length} new jumps, ${verdict.known} known ones, ${verdict.gone.length} fixed ones still listed, ${weaker} changes from ${bands.warn} to ${bands.fail}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  if (pictures === 0) console.log('nothing_jumps: nothing was judged');
  process.exitCode = pictures === 0 || errors.length + verdict.fresh.length + stale > 0 ? 1 : 0;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`smooth: ${error.stack}`);
    process.exit(2);
  });
}
