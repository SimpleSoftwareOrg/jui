import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../../js/catalogs.mjs';
import { diffImage, encodePng, readPpm } from '../../js/png.mjs';
import { loadTable } from '../../js/records.mjs';
import { Explorer } from '../explore.mjs';
import { matrixIds, playBeside } from '../play.mjs';

export const channelLimit = 1;
export const pixelShareDenominator = 1000;
export const freshInterval = 50;
export const cpuShareLimit = 0.1;
export const findingRule = 'picture_depends_on_history';

let clockTicksPerSecond = 100;
try {
  const ticks = Number(execFileSync('getconf', ['CLK_TCK'], { encoding: 'utf8' }).trim());
  if (Number.isFinite(ticks) && ticks > 0) clockTicksPerSecond = ticks;
} catch {
}

function childCpuMs() {
  try {
    const stat = readFileSync('/proc/self/stat', 'utf8');
    const after = stat.slice(stat.lastIndexOf(')') + 2).split(' ');
    const cutime = Number(after[13]);
    const cstime = Number(after[14]);
    if (!Number.isFinite(cutime) || !Number.isFinite(cstime)) return 0;
    return ((cutime + cstime) * 1000) / clockTicksPerSecond;
  } catch {
    return 0;
  }
}

export function cpuMs() {
  const usage = process.cpuUsage();
  return (usage.user + usage.system) / 1000 + childCpuMs();
}

const usage = 'usage: pictures.mjs --start gallery|till|rows|table|nav|overlay|form|pos|chart|SCENARIO.jsonl [--seed N] [--steps N | --seconds N | --until MS] '
  + '[--matrix ENTRY] [--viewport WIDTHxHEIGHT] [--scale N] [--text-scale 100|150|200] [--pointer mouse|touch] [--out DIR] '
  + '[--fresh-every N] [--episode N] [--shrink-runs N]';

function argumentsOf(list) {
  const options = {
    start: null, seed: 1, steps: 200, seconds: null, until: null, matrix: 'ant-light-comfortable', viewport: '390x844', scale: 1, textScale: 100,
    pointer: 'mouse', out: null, trace: null, episode: 60, shrinkRuns: 400, freshEvery: freshInterval,
  };
  const names = { '--text-scale': 'textScale', '--shrink-runs': 'shrinkRuns', '--fresh-every': 'freshEvery' };
  for (let index = 0; index < list.length; index += 2) {
    const key = names[list[index]] ?? list[index].replace(/^--/, '');
    if (!(key in options)) throw new Error(`${list[index]}: unknown option\n${usage}`);
    options[key] = ['start', 'matrix', 'viewport', 'pointer', 'out', 'trace'].includes(key) ? list[index + 1] : Number(list[index + 1]);
  }
  if (!options.start) throw new Error(usage);
  return options;
}

export function drawKey(draws, result = null, steps = []) {
  const viewport = steps.findLast((line) => line.viewport)?.viewport ?? null;
  const preferences = steps.findLast((line) => line.preferences)?.preferences ?? null;
  const hash = createHash('sha256');
  if (result?.paint?.length) {
    hash.update(JSON.stringify({ viewport, clear: result.clear ?? null, scrolls: result.scrolls ?? [], paint: result.paint }));
    return hash.digest('hex');
  }
  hash.update(JSON.stringify({ viewport, preferences, digest: result?.digest ?? null }));
  hash.update('\n');
  hash.update(draws.join('\n'));
  return hash.digest('hex');
}

export function checkCount(lines) {
  let count = 0;
  for (const line of lines) {
    if (line.expect !== undefined) count += 1;
  }
  return count;
}

export function withFinalGolden(lines) {
  const last = lines.findLastIndex((line) => line.expect !== undefined);
  if (last < 0) return [...lines, { expect: { golden: 'picture' } }];
  return lines.map((line, index) => (index === last ? { ...line, expect: { ...line.expect, golden: line.expect.golden ?? 'picture' } } : line));
}

export function withAllGoldens(lines) {
  let count = 0;
  return lines.map((line) => {
    if (line.expect === undefined) return line;
    count += 1;
    return { ...line, expect: { ...line.expect, golden: line.expect.golden ?? `h${count}` } };
  });
}

export function withDrawnGoldens(lines, drawnIndices) {
  let check = 0;
  return lines.map((line) => {
    if (line.expect === undefined) return line;
    const index = check;
    check += 1;
    if (!drawnIndices.has(index)) return line;
    return { ...line, expect: { ...line.expect, golden: line.expect.golden ?? `p${index}` } };
  });
}

function existingDrawnIndices(lines) {
  const drawn = new Set();
  let check = 0;
  for (const line of lines) {
    if (line.expect === undefined) continue;
    if (line.expect.golden !== undefined) drawn.add(check);
    check += 1;
  }
  return drawn;
}

function wayHash(steps) {
  return createHash('sha256').update(JSON.stringify(steps)).digest('hex');
}

export function comparePictures(left, right, limits = {}) {
  const maxChannel = limits.channelLimit ?? channelLimit;
  const shareDenominator = limits.pixelShareDenominator ?? pixelShareDenominator;
  if (left.width !== right.width || left.height !== right.height) {
    return { skipped: true, reason: 'different_sizes', equal: true, differing: 0, largest: 0, total: 0, diff: null };
  }
  const total = left.width * left.height;
  const length = total * 3;
  let differing = 0;
  let largest = 0;
  for (let at = 0; at < length; at += 3) {
    const red = Math.abs(left.rgb[at] - right.rgb[at]);
    const green = Math.abs(left.rgb[at + 1] - right.rgb[at + 1]);
    const blue = Math.abs(left.rgb[at + 2] - right.rgb[at + 2]);
    const delta = red > green ? (red > blue ? red : blue) : (green > blue ? green : blue);
    if (delta > 0) {
      differing += 1;
      if (delta > largest) largest = delta;
    }
  }
  const equal = largest <= maxChannel && differing * shareDenominator <= total;
  return {
    skipped: false,
    equal,
    differing,
    largest,
    total,
    diff: equal ? null : diffImage(left, right).image,
  };
}

function readCompletePpm(path) {
  if (!existsSync(path)) return null;
  const bytes = readFileSync(path);
  try {
    const image = readPpm(bytes);
    const needed = image.width * image.height * 3;
    return image.rgb.length === needed ? { width: image.width, height: image.height, rgb: Buffer.from(image.rgb) } : null;
  } catch {
    return null;
  }
}

function stripPaintTrace(header) {
  if (header?.trace !== 'paint') return header;
  const rest = { ...header };
  delete rest.trace;
  return rest;
}

export async function renderWay(context, header, lines, mode = 'fresh') {
  const preparedLines = mode === 'history' ? withAllGoldens(lines) : withFinalGolden(lines);
  const lastIndex = checkCount(preparedLines) - 1;
  const work = mkdtempSync(join(tmpdir(), 'jui-pictures-'));
  try {
    const run = await playBeside({ ...context, out: work }, [{ scenario: stripPaintTrace(header) }, ...preparedLines]);
    if (run.status !== 0) throw new Error(`runner failed (${run.status}) while rendering picture: ${run.stderr}`);
    const image = readCompletePpm(join(work, `check-${lastIndex}.ppm`));
    if (!image) throw new Error(`runner did not write a complete check-${lastIndex}.ppm`);
    return image;
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
}

function isLinePrefix(longer, shorter) {
  if (shorter.length > longer.length) return false;
  for (let index = 0; index < shorter.length; index += 1) {
    if (longer[index] !== shorter[index]) return false;
  }
  return true;
}

export function groupTrajectories(entries) {
  const items = entries.map((entry) => ({
    entry,
    checkIndex: checkCount(entry.steps) - 1,
    lines: entry.steps.map((line) => JSON.stringify(line)),
  }));
  items.sort((left, right) => right.lines.length - left.lines.length);
  const groups = [];
  for (const item of items) {
    const match = groups.find((group) => isLinePrefix(group.lines, item.lines));
    if (match) match.wanted.push({ way: item.entry.way, checkIndex: item.checkIndex });
    else groups.push({ steps: item.entry.steps, lines: item.lines, wanted: [{ way: item.entry.way, checkIndex: item.checkIndex }] });
  }
  return groups;
}

async function renderTrajectory(context, header, group) {
  const wanted = new Set(group.wanted.map((item) => item.checkIndex));
  let check = 0;
  const preparedLines = group.steps.map((line) => {
    if (line.expect === undefined) return line;
    const index = check;
    check += 1;
    return wanted.has(index) ? { ...line, expect: { ...line.expect, golden: `p${index}` } } : line;
  });
  const work = mkdtempSync(join(tmpdir(), 'jui-pictures-'));
  try {
    const run = await playBeside({ ...context, out: work }, [{ scenario: stripPaintTrace(header) }, ...preparedLines]);
    if (run.status !== 0) throw new Error(`runner failed (${run.status}) while rendering picture batch: ${run.stderr}`);
    const pictures = new Map();
    const drawn = new Map();
    for (const item of group.wanted) {
      const image = readCompletePpm(join(work, `check-${item.checkIndex}.ppm`));
      if (!image) throw new Error(`runner did not write a complete check-${item.checkIndex}.ppm`);
      pictures.set(item.way, image);
      drawn.set(item.way, new Set([...wanted].filter((index) => index <= item.checkIndex)));
    }
    return { pictures, drawn };
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
}

function jsonl(header, steps) {
  return `${[{ scenario: header }, ...steps].map((line) => JSON.stringify(line)).join('\n')}\n`;
}

export function saveFinding(outDir, index, header, pair, comparison, left, right, drawn = {}) {
  const dir = join(outDir, `${findingRule}-${index}`);
  mkdirSync(dir, { recursive: true });
  const stepsA = drawn.left
    ? withDrawnGoldens(pair.first.steps, drawn.left)
    : (pair.kind === 'fresh_runner' ? withAllGoldens(pair.first.steps) : withFinalGolden(pair.first.steps));
  const stepsB = drawn.right
    ? withDrawnGoldens(pair.second.steps, drawn.right)
    : withFinalGolden(pair.second.steps);
  writeFileSync(join(dir, 'way-a.jsonl'), jsonl(header, stepsA));
  writeFileSync(join(dir, 'way-b.jsonl'), jsonl(header, stepsB));
  writeFileSync(join(dir, 'picture-a.png'), encodePng(left));
  writeFileSync(join(dir, 'picture-b.png'), encodePng(right));
  writeFileSync(join(dir, 'diff.png'), encodePng(comparison.diff));
  const record = {
    rule: findingRule,
    kind: pair.kind,
    drawKey: pair.key,
    stepA: pair.first.step,
    stepB: pair.second.step,
    width: left.width,
    height: left.height,
    differing: comparison.differing,
    total: comparison.total,
    largest: comparison.largest,
  };
  writeFileSync(join(dir, 'finding.json'), `${JSON.stringify(record, null, 2)}\n`);
  return { ...record, dir };
}

export function formatSummary(summary) {
  const leftOut = summary.leftOut ?? 0;
  const share = summary.cpuSharePercent !== undefined ? `, ${summary.cpuSharePercent.toFixed(1)}% cpu` : '';
  if (summary.compared === 0) return `pictures: 0 pairs compared, ${leftOut} left out (no pair compared${share})`;
  return `pictures: ${summary.compared} pairs compared, ${leftOut} left out, ${summary.findings.length} findings (${summary.freshCompared} fresh, ${summary.skipped} skipped${share})`;
}

function orderPairs(pending) {
  const primaryPairs = [];
  const extraPairs = [];
  const freshPairs = [];
  const seenKeys = new Set();
  for (const pair of pending) {
    if (pair.kind === 'fresh_runner') {
      freshPairs.push(pair);
    } else if (!seenKeys.has(pair.key)) {
      seenKeys.add(pair.key);
      primaryPairs.push(pair);
    } else {
      extraPairs.push(pair);
    }
  }
  const byFirstWay = (left, right) => left.first.way.localeCompare(right.first.way);
  primaryPairs.sort(byFirstWay);
  extraPairs.sort(byFirstWay);
  const pairs = [...primaryPairs, ...extraPairs];
  if (pairs.length > 0 && freshPairs.length > 0) {
    return [pairs[0], freshPairs[0], ...pairs.slice(1), ...freshPairs.slice(1)];
  }
  return [...pairs, ...freshPairs];
}

export class PictureWatcher {
  constructor(context, options = {}) {
    this.context = context;
    this.header = options.header ?? {};
    this.out = options.out ?? context.out;
    this.freshEvery = options.freshEvery ?? freshInterval;
    this.cpuShare = options.cpuShare ?? cpuShareLimit;
    this.limits = {
      channelLimit: options.channelLimit ?? channelLimit,
      pixelShareDenominator: options.pixelShareDenominator ?? pixelShareDenominator,
    };
    this.customRender = options.render !== undefined;
    this.render = options.render ?? ((entry, mode) => renderWay(this.context, this.header, entry.steps, mode));
    this.seen = new Map();
    this.pending = [];
    this.findings = [];
    this.steps = 0;
    this.compared = 0;
    this.freshCompared = 0;
    this.skipped = 0;
    this.leftOut = 0;
    this.watchMs = 0;
    this.watchCpuMs = 0;
    this.onStep = this.onStep.bind(this);
  }

  onStep(steps, tried, pictureDir) {
    const cpuStarted = process.cpuUsage();
    const started = performance.now();
    try {
      if (tried.status !== 0) return;
      const result = tried.results?.at(-1);
      if (!result || !Array.isArray(result.draws)) return;
      this.steps += 1;
      const key = drawKey(result.draws, result, steps);
      const way = wayHash(steps);
      const checkIndex = checkCount(steps) - 1;
      const existingPicture = pictureDir && checkIndex >= 0 ? readCompletePpm(join(pictureDir, `check-${checkIndex}.ppm`)) : null;
      const entry = { key, way, steps, step: this.steps, digest: result.digest, picture: existingPicture };
      const first = this.seen.get(key);
      if (!first) this.seen.set(key, entry);
      else if (first.way !== way) this.pending.push({ kind: 'two_ways', key, first, second: entry });
      if (this.freshEvery > 0 && this.steps % this.freshEvery === 0) {
        this.pending.push({ kind: 'fresh_runner', key, first: entry, second: entry });
      }
    } finally {
      const cpuDelta = process.cpuUsage(cpuStarted);
      this.watchCpuMs += (cpuDelta.user + cpuDelta.system) / 1000;
      this.watchMs += performance.now() - started;
    }
  }

  async finish(options = {}) {
    const hasBudget = options.exploreCpuMs !== undefined;
    const cpuShare = options.cpuShare ?? this.cpuShare;
    const budgetCpuMs = hasBudget ? Math.max(0, options.exploreCpuMs * cpuShare) : Infinity;
    const compareStartCpuMs = cpuMs();
    const overheadCpuMs = () => this.watchCpuMs + (cpuMs() - compareStartCpuMs);
    const queue = orderPairs(this.pending);
    const remainingPictures = new Map();
    for (const pair of queue) {
      if (pair.first.picture) remainingPictures.set(pair.first, (remainingPictures.get(pair.first) ?? 0) + 1);
      if (pair.kind === 'two_ways' && pair.second.picture) remainingPictures.set(pair.second, (remainingPictures.get(pair.second) ?? 0) + 1);
    }
    const releasePicture = (entry) => {
      const count = remainingPictures.get(entry);
      if (count === undefined) return;
      if (count <= 1) {
        remainingPictures.delete(entry);
        entry.picture = null;
      } else {
        remainingPictures.set(entry, count - 1);
      }
    };
    let currentFirstWay = null;
    let currentLeft = null;
    let currentLeftDrawn = null;
    for (let index = 0; index < queue.length; index += 1) {
      const pair = queue[index];
      const twoWaysCompared = this.compared - this.freshCompared;
      const isFirstPair = pair.kind === 'two_ways' && twoWaysCompared === 0;
      const isFirstFresh = pair.kind === 'fresh_runner' && this.freshCompared === 0;
      if (!isFirstPair && !isFirstFresh && hasBudget && overheadCpuMs() >= budgetCpuMs) {
        this.leftOut += queue.length - index;
        break;
      }
      let left = null;
      let right = null;
      let leftDrawn = null;
      let rightDrawn = null;
      if (pair.kind === 'fresh_runner') {
        currentFirstWay = null;
        currentLeft = null;
        currentLeftDrawn = null;
        if (pair.first.picture) {
          left = pair.first.picture;
          leftDrawn = existingDrawnIndices(pair.first.steps);
        } else {
          left = await this.render(pair.first, 'history');
          leftDrawn = null;
        }
        right = await this.render(pair.second, 'fresh');
        rightDrawn = null;
      } else {
        let renderedPair = null;
        if (pair.first.way !== currentFirstWay) {
          currentLeft = null;
          currentLeftDrawn = null;
          if (!this.customRender && !pair.first.picture && !pair.second.picture) {
            const groups = groupTrajectories([pair.first, pair.second]);
            if (groups.length === 1) {
              renderedPair = await renderTrajectory(this.context, this.header, groups[0]);
              currentLeft = renderedPair.pictures.get(pair.first.way);
              currentLeftDrawn = renderedPair.drawn.get(pair.first.way);
            }
          }
          if (!currentLeft) {
            if (pair.first.picture) {
              currentLeft = pair.first.picture;
              currentLeftDrawn = existingDrawnIndices(pair.first.steps);
            } else {
              currentLeft = await this.render(pair.first, 'two_ways');
              currentLeftDrawn = null;
            }
          }
          currentFirstWay = pair.first.way;
        }
        left = currentLeft;
        leftDrawn = currentLeftDrawn;
        if (renderedPair) {
          right = renderedPair.pictures.get(pair.second.way);
          rightDrawn = renderedPair.drawn.get(pair.second.way);
          renderedPair = null;
        } else if (pair.second.picture) {
          right = pair.second.picture;
          rightDrawn = existingDrawnIndices(pair.second.steps);
        } else {
          right = await this.render(pair.second, 'two_ways');
          rightDrawn = null;
        }
      }
      const comparison = comparePictures(left, right, this.limits);
      if (comparison.skipped) {
        this.skipped += 1;
      } else {
        this.compared += 1;
        if (pair.kind === 'fresh_runner') this.freshCompared += 1;
        if (!comparison.equal) {
          const finding = saveFinding(this.out, this.findings.length + 1, this.header, pair, comparison, left, right, { left: leftDrawn, right: rightDrawn });
          this.findings.push(finding);
        }
      }
      comparison.diff = null;
      right = null;
      if (pair.kind === 'fresh_runner') {
        left = null;
        releasePicture(pair.first);
      } else {
        releasePicture(pair.first);
        releasePicture(pair.second);
        const next = queue[index + 1];
        if (!next || next.kind !== 'two_ways' || next.first.way !== currentFirstWay) {
          currentFirstWay = null;
          currentLeft = null;
          currentLeftDrawn = null;
        }
      }
    }
    currentLeft = null;
    this.pending = [];
    this.seen.clear();
    const compareCpuMs = cpuMs() - compareStartCpuMs;
    const totalOverheadCpuMs = this.watchCpuMs + compareCpuMs;
    const cpuSharePercent = hasBudget ? (totalOverheadCpuMs / Math.max(1, options.exploreCpuMs)) * 100 : undefined;
    return {
      steps: this.steps,
      compared: this.compared,
      freshCompared: this.freshCompared,
      skipped: this.skipped,
      leftOut: this.leftOut,
      findings: this.findings,
      watchMs: this.watchMs,
      watchCpuMs: this.watchCpuMs,
      compareCpuMs,
      cpuSharePercent,
      ok: this.compared > 0 && this.findings.length === 0,
    };
  }
}

async function main() {
  const root = join(dirname(fileURLToPath(import.meta.url)), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  options.out ??= join(root, 'scenarios/found');
  const runner = process.env.RUNNER;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const work = process.env.OUT ?? join(root, 'buck-out/explore-pictures');
  const context = { table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) }, runner, ids: matrixIds(root, options.matrix), out: work };
  const explorer = new Explorer(context, options);
  explorer.header = { ...explorer.header, trace: 'paint' };
  const watcher = new PictureWatcher(context, { header: explorer.header, out: options.out, freshEvery: options.freshEvery });
  explorer.options.onStep = watcher.onStep;
  const startCpuMs = cpuMs();
  await explorer.run();
  const totalExploreCpuMs = cpuMs() - startCpuMs;
  const pureExploreCpuMs = Math.max(1, totalExploreCpuMs - watcher.watchCpuMs);
  const summary = await watcher.finish({ exploreCpuMs: pureExploreCpuMs, cpuShare: cpuShareLimit });
  const overheadCpuMs = summary.watchCpuMs + summary.compareCpuMs;
  const share = summary.cpuSharePercent ?? 0;
  for (const finding of summary.findings) {
    console.log(`found ${finding.rule} (${finding.kind}) at steps ${finding.stepA}/${finding.stepB}: ${finding.differing}/${finding.total} pixels, max delta ${finding.largest}, ${finding.dir}`);
  }
  console.log(`explore: ${explorer.steps} steps (${Math.round(pureExploreCpuMs)} ms cpu), pictures overhead: ${Math.round(overheadCpuMs)} ms cpu (${share.toFixed(1)}%)`);
  const line = formatSummary(summary);
  if (summary.compared === 0) {
    console.error(line);
    process.exit(1);
  }
  console.log(line);
  if (summary.findings.length > 0) process.exit(1);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`pictures: ${error.message}`);
    process.exit(2);
  });
}
