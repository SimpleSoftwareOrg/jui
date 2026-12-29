// tools/scenario/explore/finger.mjs, rule finger_reaches (#1395): what a wheel moves, a finger moves. Each opening is shown in a small
// phone's window at touch density, as swipe.mjs shows it, 480 and 240 high (the low one makes short lists and grids scroll). At points over
// every component a wheel step down and one across are tried. Where the text on the screen moves, a finger that swipes from the same point the
// same way must move it too, Page Down with the focus there must move it or change the value of the focused control (a Slider takes the key
// itself, #2257; Page Down without the focus on it must then move the place), and what the wheel shows at the end must come by swipes alone.
//
// RUNNER=... node finger.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]
//   (default: every scenario, one per distinct opening)
// Writes OUT/finger.json and exits 1 on a finding. The known ones stand in `known` below, per component and rule with their issue: rows and
// columns (the wheel moves them, a finger does not), end (swipes never show what the wheel shows at its end) and page_down. A line that
// excuses nothing in its scenario fails too: the change that cures it takes it out. JUI_FINGER_STILL (a finger that lifts where it came
// down) and JUI_PAGE_KEY (keys in place of Page Down, of Page Up and of Page Down without the focus on the control: 'Home End PageDown'; the
// last one is the first when it is left out) break what is judged, for the self test.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { pool, sdkEnums } from './reach.mjs';
import { argumentsOf, everyOpening, phoneOpening, Sweep } from './swipe.mjs';
import { contextOf } from './twins.mjs';
import { tellStale } from './stale.mjs';

const none = 4294967295;
const heights = [480, 240];
const width = 320;
// a wheel step, and the longer way of the finger: it loses a few pixels before the page takes it
const distance = 60;
const longest = 140;
// columns change place as a whole: a long swipe passes the one that the wheel brought. A grid that shows one row brings none of the
// wheel's words after a swipe past it, so a last one goes about as far as the wheel step (and the few pixels lost before it takes)
const lengths = [longest, 90, distance + 8];
// on the way to the end: shorter than two rows, so that the next rows still stand beside the last ones seen
const shortest = 60;
const leastDistance = 24;
const edge = 4;
const slidUnit = 65536;
const pointsPerRegion = 2;
const tabs = 24;
const wheelSteps = 30;
const swipeSteps = 120;
const ways = [{ name: 'down', rule: 'rows', wheel: [1, 0], finger: [0, -1] }, { name: 'across', rule: 'columns', wheel: [0, 1], finger: [-1, 0] }];
const [pageKey, backKey = 'PageUp', freeKey = pageKey] = (process.env.JUI_PAGE_KEY ?? 'PageDown').split(' ');
const known = [];
// "packages/table grid" for the component grid of scenarios/packages/table.jsonl
const placeOf = (name, id) => `${name.replace(/^scenarios\/|\.jsonl$/g, '')} ${id}`;

// What moves when something scrolls, and not when a press only changes a colour: where each component is (the places) and each line of
// text with its place (draws of kind 2). Text under a scroll container keeps its draws, so the places are needed beside them.
// Only what is in the window: a list builds rows past its edge, and they are not seen.
const texts = (result) => result.draws.filter((line) => {
  const [kind, left, top] = line.split(' ').map(Number);
  return kind === 2 && left < width && top < result.window;
});
const written = (result) => new Set([...texts(result), ...result.places.map((place) => `place ${place.join(' ')}`)]);
const same = (one, other) => one.size === other.size && [...one].every((entry) => other.has(entry));
const gone = (before, after) => [...before].filter((entry) => !after.has(entry));
const words = (result) => texts(result).map((line) => Buffer.from(line.slice(line.lastIndexOf(' ') + 1), 'hex').toString()).filter(Boolean);

// What the control with the focus says its value is.
function valueOf({ focus, a11y, nodes }) {
  const index = a11y.findIndex(([slot, item]) => String([slot, item]) === String(focus));
  return nodes[index]?.texts[1] ?? '';
}

// Where each component and each line of text stands. A scroll takes some of them the way the finger went; a tap that the swipe was taken
// for (a button that jumps to the end of a log) takes them away or changes them, and is no scroll.
function stands(result) {
  const at = new Map(result.places.map((place) => [`place ${place[0]} ${place[1]}`, [place[2], place[3]]]));
  // a text that stands twice on the screen says nothing about where it went
  // a line that its component moves sideways keeps its place and says in the upper half of its style how far it is moved
  const lines = texts(result).map((line) => line.split(' ')).map(([kind, left, top, across, down, style, ...rest]) => [
    `text ${kind} ${across} ${down} ${style % slidUnit} ${rest.join(' ')}`, [Number(left) - Math.floor(style / slidUnit), Number(top)]]);
  for (const [key, place] of lines) if (lines.filter(([other]) => other === key).length === 1) at.set(key, place);
  return at;
}

// What the wheel left where it was.
function kept(before, after) {
  const [old, now] = [stands(before), stands(after)];
  return new Map([...old].filter(([key, place]) => now.has(key) && String(now.get(key)) === String(place)));
}

function followed(before, after, finger) {
  const [old, now] = [stands(before), stands(after)];
  const axis = finger[0] !== 0 ? 0 : 1;
  return [...old].some(([key, place]) => now.has(key) && (now.get(key)[axis] - place[axis]) * finger[axis] > 0);
}

// A grid with room for a single row (demo/result at 240 px): once it moves, nothing is left that could be seen to follow. Another row in the
// place of the only one says it, while all that the wheel leaves in place stays.
function exchanged(before, after, stays) {
  const [old, now] = [stands(before), stands(after)];
  const rows = (one, other) => [...one].filter(([key]) => key.startsWith('text') && !stays.has(key) && !other.has(key)).map(([, place]) => place[1]);
  const [went, came] = [new Set(rows(old, now)), new Set(rows(now, old))];
  const left = [...old.keys()].some((key) => key.startsWith('text') && !stays.has(key) && now.has(key));
  return !left && went.size === 1 && came.size === 1 && came.has([...went][0]);
}

class Finger extends Sweep {
  constructor(context, enums, opening, height) {
    const lines = opening.lines.map((line) => (line.viewport ? { viewport: [width, height] } : line));
    super(context, enums, { ...opening, lines });
    this.height = height;
    // what was given up without a verdict, by rule
    this.skipped = { rows: 0, columns: 0, page_down: 0, end: 0 };
    // where Page Down moved nothing and the focused control's own value answered for it
    this.byValue = 0;
  }

  async play(lines) {
    const results = await super.play(lines);
    for (const result of results) result.window = this.height;
    return results;
  }

  wheelBy([x, y], [down, across]) {
    return [this.at({ scroll: [x, y, down, across] }, 2000000), this.check];
  }

  // A finger that rests where it is before it lifts, so that the page does not glide on and pass rows unseen.
  slowSwipe(point, way, length) {
    const lines = this.from(point, way, length);
    if (lines === null) return [];
    const up = lines.findIndex((line) => line.pointer?.[0] === 'up');
    const rest = this.at({ pointer: ['move', ...lines[up].pointer.slice(1)] }, 300000);
    return [...lines.slice(0, up), rest, this.at({ pointer: lines[up].pointer }, 300000), this.check];
  }

  points(rest) {
    const seen = new Map();
    rest.places.forEach(([slot, item, left, top, boxWidth, boxHeight, hidden], index) => {
      if (hidden !== 0 || boxWidth <= 0 || boxHeight <= 0 || (rest.modal !== none && index < rest.modal)) return;
      const [low, high] = [Math.max(top, 0), Math.min(top + boxHeight, this.height)];
      const [from, to] = [Math.max(left, 0), Math.min(left + boxWidth, width)];
      if (high <= low || to <= from) return;
      // the middle, and low and right of it (away from a scroll bar, which a finger drags), where a swipe up or across has room
      for (const point of [[(from + to) >> 1, (low + high) >> 1], [(from + 3 * to) >> 2, high - 8]]) {
        if (point[0] > 0 && point[1] > 0) seen.set(`${point[0] >> 4} ${point[1] >> 4}`, { point, slot, item });
      }
    });
    return [...seen.values()];
  }

  // Where the wheel moves the text: per region (what moved) the first points found.
  async regions(way) {
    let rest = await this.start();
    const points = this.points(rest);
    const regions = new Map();
    const step = way.wheel.map((part) => part * distance);
    for (let left = points; left.length > 0;) {
      const before = written(rest);
      const results = await this.play(left.flatMap(({ point }) => [...this.wheelBy(point, step), ...this.wheelBy(point, step.map((part) => -part))]));
      let done = 0;
      let clean = true;
      for (; clean && done < left.length; done += 1) {
        const [away, back] = [results[2 * done], results[2 * done + 1]];
        const lost = gone(before, written(away));
        if (lost.length > 0) {
          const key = lost.sort().join('\n');
          const found = regions.get(key) ?? { lost, come: gone(new Set(words(away)), new Set(words(rest))), kept: kept(rest, away), points: [], all: [], id: this.idOf(left[done].slot) };
          found.all.push(left[done].point);
          if (found.points.length < pointsPerRegion) found.points.push(left[done].point);
          regions.set(key, found);
        }
        clean = same(written(back), before);
      }
      if (!clean) rest = await this.start();
      left = left.slice(done);
    }
    return [...regions.values()];
  }

  report(id, rule, problem) {
    const place = placeOf(this.name, id);
    if (known.some((entry) => entry.rule === rule && entry.covers.includes(place))) this.known.add(`${rule} ${place}`);
    else this.findings.set(id, (this.findings.get(id) ?? new Set()).add(`${rule}: ${problem}`));
  }

  from([x, y], way, length = longest) {
    const reach = way.finger.map((part, axis) => part * Math.min(length, [x, y][axis] - edge));
    return Math.max(...reach.map(Math.abs)) < leastDistance ? null : this.swipe([x, y], process.env.JUI_FINGER_STILL ? [0, 0] : reach);
  }

  async byFinger(region, way) {
    let tried = 0;
    region.good = [];
    for (const point of region.points) {
      for (const length of lengths) {
        const before = await this.start();
        const lines = this.from(point, way, length);
        if (lines === null) continue;
        tried += 1;
        // The finger does what the wheel did when it brings a word the wheel brought (columns that change place stand nowhere new),
        // or when something follows it and what the wheel left in place stays: else it has moved something around the place.
        const after = (await this.play(lines)).at(-1);
        const [now, at] = [new Set(words(after)), stands(after)];
        const around = [...region.kept].some(([key, place]) => at.has(key) && String(at.get(key)) !== String(place));
        if (region.come.some((word) => now.has(word)) || ((followed(before, after, way.finger) || exchanged(before, after, region.kept)) && !around)) {
          region.good.push(point);
          break;
        }
      }
    }
    if (tried === 0) this.skipped[way.rule] += 1;
    else if (region.good.length === 0) this.report(region.id, way.rule, `the wheel moves it ${way.name}, a finger does not`);
  }

  // The focused control took the key itself: its value is another one now. One that stands at its lowest goes up by Page Up, and Page Down
  // brings it back to where it was: a Page Down that is lost somewhere above the lowest value does not.
  async taken(before, after) {
    const value = valueOf(before);
    if (String(after.focus) !== String(before.focus)) return false;
    if (valueOf(after) !== value) return true;
    const [up, down] = await this.play([backKey, pageKey].flatMap((key) => [this.at({ key }), this.check]));
    return [up, down].every(({ focus }) => String(focus) === String(before.focus)) && valueOf(up) !== value && valueOf(down) === value;
  }

  // On a fresh page, where no Tab has led the focus to the control, Page Down moves what the wheel moved.
  async movesFree(region) {
    await this.start();
    const after = written((await this.play([this.at({ key: freeKey }), this.check]))[0]);
    return region.lost.some((entry) => !after.has(entry));
  }

  // Page Down with the focus at the place: Tab until the focused box holds one of the region's points, or is part of what the wheel moved.
  async byKeys(region) {
    let result = await this.start();
    const focused = new Set();
    for (let count = 0; count < tabs; count += 1) {
      const before = written(result);
      result = (await this.play([this.at({ key: 'Tab' }), this.check]))[0];
      const [slot, item] = result.focus ?? [none, none];
      if (slot === none || focused.has(`${slot} ${item}`)) continue;
      focused.add(`${slot} ${item}`);
      const place = result.places.find((each) => each[0] === slot && (each[1] === item || item === none));
      if (!place || !same(written(result), before)) continue;
      const [, , left, top, boxWidth, boxHeight] = place;
      if (!region.points.some(([x, y]) => x >= left && x < left + boxWidth && y >= top && y < top + boxHeight)) continue;
      const after = (await this.play([this.at({ key: pageKey }), this.check]))[0];
      if (!same(written(after), written(result))) return;
      if (!await this.taken(result, after)) this.report(region.id, 'page_down', `the wheel moves it down, Page Down with the focus on ${this.idOf(slot)} does not, nor does it change its value`);
      else if (!await this.movesFree(region)) this.report(region.id, 'page_down', `the wheel moves it down, ${this.idOf(slot)} takes Page Down, and without the focus on it the key does not move the place either`);
      else this.byValue += 1;
      return;
    }
    // no focus came to the place
    this.skipped.page_down += 1;
  }

  // Step after step until no line of `steps` scrolls any more (`goes`): all the text seen on the way, and what is there at the end.
  async toEnd(steps, most, goes) {
    let result = await this.start();
    const seen = new Set(words(result));
    for (let count = 0; count < most; count += 1) {
      let moved = false;
      for (const lines of steps) {
        const before = result;
        result = (await this.play(lines())).at(-1);
        moved = goes(before, result);
        for (const word of words(result)) seen.add(word);
        if (moved) break;
      }
      if (!moved) return { seen, last: words(result), ended: true };
    }
    return { seen, last: words(result), ended: false };
  }

  // A finger may start anywhere: where it scrolled, else where the wheel moved the same, else low or in the middle of the window. Short
  // swipes here, so that no row passes unseen between two looks.
  async last(region, way) {
    if (region.good.length === 0) return;
    const changed = (before, after) => !same(written(before), written(after));
    const wheel = await this.toEnd([() => this.wheelBy(region.points[0], [200, 0])], wheelSteps, changed);
    if (!wheel.ended) {
      this.skipped.end += 1;
      return;
    }
    const starts = [...new Set([...region.good, ...region.all, [width / 2, this.height - 16], [width / 2, this.height >> 1]])].filter(([, y]) => y - edge >= leastDistance);
    const finger = await this.toEnd(starts.map((point) => () => this.slowSwipe(point, way, shortest)), swipeSteps, (before, after) => followed(before, after, way.finger) || exchanged(before, after, region.kept));
    const missing = wheel.last.filter((word) => !finger.seen.has(word));
    if (!finger.ended) this.skipped.end += 1;
    else if (missing.length > 0) this.report(region.id, 'end', `swipes never show what the wheel shows at its end: ${JSON.stringify(missing.slice(0, 3))}`);
  }

  async run() {
    for (const way of ways) {
      for (const region of await this.regions(way)) {
        this.swiped += 1;
        const found = this.findings.get(region.id)?.size ?? 0;
        await this.byFinger(region, way);
        if (way.name !== 'down') continue;
        await this.byKeys(region);
        if ((this.findings.get(region.id)?.size ?? 0) === found) await this.last(region, way);
      }
    }
  }
}

async function sweep(context, enums, name, file, matrix) {
  const findings = new Map();
  const used = new Set();
  let regions = 0;
  let byValue = 0;
  const skipped = {};
  for (const height of heights) {
    const runner = new Finger({ ...context, out: join(context.out, `${name.replaceAll('/', '_')}-${height}`) }, enums, phoneOpening(file, matrix), height);
    runner.name = name;
    try {
      await runner.run();
    } catch (caught) {
      runner.report('page', 'not judged', caught.message);
    }
    await runner.close();
    regions += runner.swiped;
    byValue += runner.byValue;
    for (const [rule, count] of Object.entries(runner.skipped)) skipped[rule] = (skipped[rule] ?? 0) + count;
    for (const [id, problems] of runner.findings) for (const problem of problems) findings.set(`${id}: ${problem}`, [...(findings.get(`${id}: ${problem}`) ?? []), height]);
    for (const place of runner.known) used.add(place);
  }
  return { name, regions, byValue, skipped, findings: [...findings].map(([text, heightsOf]) => `${text} (window ${heightsOf.join(' and ')} high)`), known: [...used] };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/finger');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const enums = sdkEnums(root);
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, enums, file.replace(`${root}/`, ''), file, options.matrix));
  writeFileSync(join(out, 'finger.json'), `${JSON.stringify(results, null, 1)}\n`);
  for (const { name, findings } of results) for (const finding of findings) console.log(`${name}: finger_reaches: ${finding}`);
  // an excuse is judged where its scenario ran; over every scenario, also one whose scenario is gone
  const used = new Set(results.flatMap((each) => each.known));
  const ran = new Set(results.map((each) => placeOf(each.name, '').trim()));
  const stale = known.flatMap(({ issue, rule, covers }) => covers.filter((place) => (!options.files.length || ran.has(place.split(' ')[0]))
    && !used.has(`${rule} ${place}`)).map((place) => ({ issue, rule, place })));
  const red = tellStale(stale.map(({ issue, rule, place }) => `finger_reaches: fixed: remove '${place}' (${rule}, #${issue}) from known in tools/scenario/explore/finger.mjs`));
  const regions = results.reduce((sum, each) => sum + each.regions, 0);
  const byValue = results.reduce((sum, each) => sum + each.byValue, 0);
  const bad = results.filter((each) => each.findings.length > 0).length;
  const issues = known.filter(({ rule, covers }) => covers.some((place) => used.has(`${rule} ${place}`))).map(({ issue }) => `#${issue}`);
  console.log(`finger_reaches: ${regions} places that a wheel moves, ${byValue} of them judged by the value that Page Down changes, in ${files.length} openings; ${bad} fail, known ${used.size} (${issues.join(' ') || 'none'}), ${Math.round((Date.now() - started) / 100) / 10} s`);
  const unjudged = Object.keys(results[0]?.skipped ?? {}).map((rule) => `${rule} ${results.reduce((sum, each) => sum + each.skipped[rule], 0)}`);
  console.log(`finger_reaches: not judged: ${unjudged.join(', ')}`);
  process.exit(bad > 0 || red > 0 || regions === 0 ? 1 : 0);
}

main().catch((error) => {
  console.error(`finger: ${error.message}`);
  process.exit(2);
});
