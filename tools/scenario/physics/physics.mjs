// RUNNER=... node tools/scenario/physics/physics.mjs [OUT]: the scroll physics of core/engine/src/scroll.c against reference curves per
// platform profile (#275). Each case is a generated scenario on a long List: flicks at several speeds, a pull past the top, a fling into the
// end, a second flick during a glide, wheel steps past the end, reduced motion. The scenario header `"trace": "scroll"` makes the runner
// write scroll.txt, one line per pointer or frame record (see traceLine). The engine's curves are compared with the profile's reference
// (ios.json, android.json, desktop.json next to this file) within the tolerances below. A failing check whose key is in the profile's
// `known` passes with a note; a known check that passes fails as stale. Every case runs twice and must give the same trace.
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { compileScenario } from '../js/compile.mjs';
import { loadTable } from '../js/records.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';

const root = join(import.meta.dirname, '../../..');
const here = import.meta.dirname;
const wall = 1766000000000;
const view = [400, 800];
const rows = 230;
const flickSpeeds = [300, 1000, 2000, 4000, 8000];
const moveMs = 8;
const jitterMs = 2;
const dragMs = 96;
const dragMost = 600;
const glideMs = 4000;
const tickMs = 16;
const tickRates = [8, 16, 33];
const commonMs = 528;
const releaseMs = 2112;
const rateShiftMs = 20;
const pulls = [40, 200, 800];
const tolerance = {
  distance: 0.1, rest: 0.15, curve: 0.1, release: 0.1, rubber: 1, settleMinMs: 300, settleMaxMs: 900, carry: 0.15, series: 0.02, told: 0.01, rates: 1, spring: 2,
  jerkShare: 0.1, jerkPixels: 2,
};

const seriesFlicks = 7;
const endingMs = 80;
const endings = [{ ending: 'sharp', from: 1000, until: 4000 }, { ending: 'half', from: 2000, until: 1000 }, { ending: 'braked', from: 2000, until: 0 }];

const kinds = { pointer: 13, frame: 17 };

function seeded(seed) {
  let state = seed >>> 0;
  return () => {
    state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
    return state / 4294967296;
  };
}

function opening(profile, motion) {
  const items = Array.from({ length: rows }, (unused, index) => ({ name: `Item ${index}` }));
  return [
    { viewport: view, time: 16000 },
    { frame: wall, time: 32000 },
    { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
    { version: '1.0', updateDataModel: { surfaceId: 'main', value: { items } } },
    { version: '1.0', updateComponents: { surfaceId: 'main', components: [
      { id: 'root', component: 'List', children: { path: '/items', componentId: 'row' } },
      { id: 'row', component: 'Button', variant: 'borderless', child: 'label', action: { event: { name: 'pick' } } },
      { id: 'label', component: 'Text', text: { '@path': 'name' } }] } },
    { preferences: { scroll: profile, motion }, time: 48000 },
  ];
}

function ticks(from, to, every) {
  const lines = [];
  for (let at = Math.ceil(from / every) * every; at <= to; at += every) lines.push({ frame: wall + at, time: at * 1000, tick: true });
  return lines;
}

function moveCount(speed, most = dragMost) {
  let count = 0;
  while ((count + 1) * moveMs <= dragMs && (speed * (count + 1) * moveMs) / 1000 <= most) count += 1;
  return count;
}

function drag({ startMs, from, speed, sign, random, most = dragMost, holdMs = 0 }) {
  const lines = [{ pointer: ['down', 200, from], time: startMs * 1000 }];
  const count = moveCount(speed, most);
  let at = 0;
  let place = from;
  for (let index = 1; index <= count; index += 1) {
    at = index * moveMs;
    const shift = random && index < count ? (random() * 2 - 1) * jitterMs : 0;
    place = from + Math.round((sign * speed * at) / 1000);
    lines.push({ pointer: ['move', 200, place], time: Math.round((startMs + at + shift) * 1000) });
  }
  const endMs = startMs + at + holdMs;
  if (holdMs > 0) lines.push({ pointer: ['move', 200, place], time: endMs * 1000 });
  return { lines, endMs, place };
}

function release(endMs, place) {
  return { pointer: ['up', 200, place], time: endMs * 1000 };
}

function scenario(profile, title, body, motion = 'full') {
  const sorted = [...body].sort((one, two) => one.time - two.time || (one.tick ? -1 : 0) - (two.tick ? -1 : 0));
  const header = { title, matrix: ['ant-light-comfortable'], trace: 'scroll', pointer: profile === 'desktop' ? undefined : 'touch' };
  return [{ scenario: header }, ...opening(profile, motion), ...sorted.map(({ tick, ...line }) => line), { expect: {} }];
}

function flickCase(profile, speed, { every = tickMs, jitter = true, seed = speed, releaseAt = releaseMs } = {}) {
  const random = jitter ? seeded(seed) : null;
  const startMs = releaseAt - moveCount(speed) * moveMs;
  const held = drag({ startMs, from: 700, speed, sign: -1, random });
  const body = [...held.lines, release(releaseAt, held.place), ...ticks(startMs - 4 * every, releaseAt + glideMs, every)];
  return { name: `flick ${speed}${jitter ? '' : ' steady'}${every === tickMs ? '' : ` every ${every} ms`}`, lines: scenario(profile, `flick at ${speed} px/s`, body),
    releaseMs: releaseAt, speed };
}

function endingCase(profile, { ending, from, until }) {
  const way = (at) => (from * at + ((until - from) * at * at) / (2 * endingMs)) / 1000;
  const lines = [{ pointer: ['down', 200, 700], time: (releaseMs - endingMs) * 1000 }];
  for (let at = moveMs; at <= endingMs; at += moveMs) lines.push({ pointer: ['move', 200, 700 - Math.round(way(at))], time: (releaseMs - endingMs + at) * 1000 });
  const body = [...lines, release(releaseMs, 700 - Math.round(way(endingMs))), ...ticks(releaseMs - 2 * endingMs, releaseMs + 200, tickMs)];
  return { name: `${ending} end`, lines: scenario(profile, `a finger from ${from} to ${until} px/s`, body), releaseMs, ending, until, most: Math.max(from, until) };
}

function pullCase(profile, pull) {
  const startMs = 1008;
  const held = drag({ startMs, from: 100, speed: (pull * 1000) / dragMs, sign: 1, random: null, most: pull, holdMs: 48 });
  const body = [...held.lines, release(held.endMs, held.place), ...ticks(startMs, held.endMs + 1500, tickMs)];
  return { name: `pull ${pull}`, lines: scenario(profile, `pull ${pull} px past the top`, body), releaseMs: held.endMs, pull: held.place - 100 };
}

function edgeCase(profile) {
  const startMs = 1000;
  const wheels = [rows * 100, 1, -rows * 100, -1, 300].map((delta, index) => ({ scroll: [200, 400, delta], time: (startMs + index * 200) * 1000 }));
  const backStart = startMs + wheels.length * 200;
  const flick = drag({ startMs: backStart, from: 100, speed: 4000, sign: 1, random: null });
  const body = [...wheels, ...flick.lines, release(flick.endMs, flick.place), ...ticks(startMs - 32, flick.endMs + 2000, tickMs)];
  return { name: 'fling into the top', lines: scenario(profile, 'wheel past both ends, then a fling back into the top', body), releaseMs: flick.endMs,
    wheelMs: startMs, wheelEndMs: startMs + 4 * 200 };
}

function carryCase(profile) {
  const first = drag({ startMs: 1000, from: 700, speed: 2000, sign: -1, random: null });
  const secondStart = first.endMs + 200;
  const second = drag({ startMs: secondStart, from: 700, speed: 2000, sign: -1, random: null });
  const body = [...first.lines, release(first.endMs, first.place), ...second.lines, release(second.endMs, second.place),
    ...ticks(1000, second.endMs + glideMs, tickMs)];
  return { name: 'second flick', lines: scenario(profile, 'a second flick during the glide', body), firstMs: first.endMs, pressMs: secondStart, releaseMs: second.endMs };
}

function seriesCase(profile) {
  const lines = [];
  const lifts = [];
  for (let startMs = 1000, index = 0; index < seriesFlicks; index += 1) {
    const flick = drag({ startMs, from: 700, speed: 1000, sign: -1, random: null });
    lines.push(...flick.lines, release(flick.endMs, flick.place));
    lifts.push({ atMs: flick.endMs, way: 700 - flick.place });
    startMs = flick.endMs + 200;
  }
  const endMs = lifts.at(-1).atMs;
  return { name: 'quick flicks', lines: scenario(profile, 'a series of quick flicks, each into the glide before', [...lines, ...ticks(1000, endMs + 200, tickMs)]), releaseMs: endMs, lifts };
}

function reducedCase(profile) {
  const flick = drag({ startMs: 1000, from: 700, speed: 2000, sign: -1, random: null });
  const pullStart = flick.endMs + 1000;
  const pull = drag({ startMs: pullStart, from: 100, speed: 2000, sign: 1, random: null, most: 200 });
  const body = [...flick.lines, release(flick.endMs, flick.place), { scroll: [200, 400, rows * 100, 0], time: (flick.endMs + 500) * 1000 },
    { scroll: [200, 400, -rows * 100, 0], time: (flick.endMs + 600) * 1000 }, ...pull.lines, release(pull.endMs, pull.place),
    ...ticks(1000, pull.endMs + 1500, tickMs)];
  return { name: 'reduced motion', lines: scenario(profile, 'reduced motion: a flick and a pull', body, 'reduced'), flickMs: flick.endMs, pullStart,
    pullEnd: pull.endMs };
}

function traceTimes(lines) {
  return lines.filter((line) => line.pointer || line.scroll || line.frame !== undefined).map((line) => line.time / 1000);
}

function traceLine(text, time) {
  const [kind, offset, over, velocity, speed, forward, dragging, gliding, springing] = text.split(' ').map(Number);
  return { kind, time, offset, over, velocity, speed: speed / 1000, forward: forward === 1, dragging: dragging === 1, gliding: gliding === 1,
    springing: springing === 1, shown: offset - over };
}

function run(context, name, lines) {
  const out = join(context.out, name.replaceAll(' ', '_'));
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  const compiled = compileScenario(context.table, lines.map((value, index) => ({ line: index + 1, value })), null);
  writeFileSync(join(out, 'steps.bin'), compiled.steps);
  const played = spawnSync(context.runner, [join(out, 'steps.bin'), out, ...context.ids.map(String)], { encoding: 'utf8' });
  if (played.status !== 0) throw new Error(`${name}: the runner stopped (${played.status}): ${played.stderr.trim()}`);
  const text = readFileSync(join(out, 'scroll.txt'), 'utf8');
  const times = traceTimes(lines);
  const trace = text.trim().split('\n').map((each, index) => traceLine(each, times[index]));
  if (trace.length !== times.length) throw new Error(`${name}: ${trace.length} trace lines for ${times.length} pointer and frame records`);
  return { text, trace };
}

function androidSpline(momentum) {
  const samples = 100;
  const { inflexion, startTension, endTension } = momentum;
  const first = startTension * inflexion;
  const second = 1 - endTension * (1 - inflexion);
  const position = new Float64Array(samples + 1);
  let low = 0;
  for (let index = 0; index < samples; index += 1) {
    const alpha = index / samples;
    let high = 1;
    let middle = 0;
    let coefficient = 0;
    for (;;) {
      middle = low + (high - low) / 2;
      coefficient = 3 * middle * (1 - middle);
      const reached = coefficient * ((1 - middle) * first + middle * second) + middle ** 3;
      if (Math.abs(reached - alpha) < 1e-5) break;
      if (reached > alpha) high = middle;
      else low = middle;
    }
    position[index] = coefficient * ((1 - middle) * startTension + middle) + middle ** 3;
  }
  position[samples] = 1;
  const deceleration = Math.log(0.78) / Math.log(0.9);
  const physical = momentum.gravity * momentum.inchesPerMetre * momentum.ppi * momentum.tuning;
  return (speed) => {
    const spread = Math.log((inflexion * speed) / (momentum.friction * physical));
    const durationMs = 1000 * Math.exp(spread / (deceleration - 1));
    const distance = momentum.friction * physical * Math.exp((deceleration / (deceleration - 1)) * spread);
    const at = (ms) => {
      if (ms >= durationMs) return distance;
      const share = ms / durationMs;
      const index = Math.floor(samples * share);
      const low = index / samples;
      const slope = (position[index + 1] - position[index]) * samples;
      return (position[index] + (share - low) * slope) * distance;
    };
    return { distance, restMs: durationMs, at };
  };
}

function exponential(momentum) {
  const decay = Math.log(momentum.keepPerMs);
  return (speed) => {
    const restMs = Math.log(momentum.stopSpeed / speed) / decay;
    const at = (ms) => (speed / 1000) * (1 - Math.exp(decay * Math.min(ms, restMs))) / -decay;
    return { distance: at(restMs), restMs, at };
  };
}

function reference(profile) {
  if (profile.momentum.model === 'spline') return androidSpline(profile.momentum);
  if (profile.momentum.model === 'exponential') return exponential(profile.momentum);
  return null;
}

function rubber(pull, extent, constant) {
  return (constant * pull * extent) / (constant * pull + extent);
}

class Report {
  constructor(profile) {
    Object.assign(this, { profile, failed: [], noted: [], passed: 0, used: new Set() });
  }

  check(key, good, detail) {
    const known = this.profile.known?.[key];
    if (known) this.used.add(key);
    if (good && known) this.failed.push(`${key}: passes now, remove it from known in ${this.profile.profile}.json (${known})`);
    else if (good) this.passed += 1;
    else if (known) this.noted.push(`${key} (${known}): ${detail}`);
    else this.failed.push(`${key}: ${detail}`);
  }

  finish() {
    for (const key of Object.keys(this.profile.known ?? {})) {
      if (!this.used.has(key)) this.failed.push(`${key}: known in ${this.profile.profile}.json but no check has that key`);
    }
  }
}

const share = (value, wanted) => (wanted === 0 ? Math.abs(value) : Math.abs(value - wanted) / wanted);
const round = (value) => Math.round(value * 10) / 10;

function afterRelease(trace, releaseAt) {
  const up = trace.findLastIndex((line) => line.kind === kinds.pointer && line.time <= releaseAt);
  return { up: trace[up], after: trace.slice(up + 1).filter((line) => line.kind === kinds.frame) };
}

function glideOf(trace, releaseAt) {
  const { up, after } = afterRelease(trace, releaseAt);
  const restLine = after.find((line) => !line.gliding && !line.springing);
  return { start: up.offset, velocity: up.velocity, speed: up.speed, after, restMs: restLine ? restLine.time - releaseAt : Infinity,
    end: after.at(-1).offset };
}

function toldSpeed(lines, { weights, smooth, slowest }) {
  const told = lines.filter((line) => line.pointer && line.pointer[0] !== 'up').slice(-4).map((line) => ({ place: line.pointer[2], at: line.time }));
  const speeds = told.slice(1).map((each, index) => (1e6 * (told[index].place - each.place)) / (each.at - told[index].at)).reverse();
  const sum = (shares) => shares.reduce((all, each, index) => all + each * speeds[Math.min(index, speeds.length - 1)], 0);
  return Math.abs(sum(smooth)) <= slowest ? 0 : Math.abs(sum(weights));
}

function checkRelease(report, outcome, velocity, speed) {
  const { release } = report.profile;
  const wanted = release ? toldSpeed(outcome.lines, release) : speed;
  const most = release ? tolerance.told * wanted + 1 : tolerance.release * (outcome.most ?? speed);
  report.check(`release:${outcome.ending ?? speed}`, Math.abs(velocity - wanted) <= most, `release velocity ${velocity} px/s against ${round(wanted)} px/s (±${round(most)} px/s)`);
}

function checkFlick(report, curve, outcome, speed, profileMax) {
  const { trace } = outcome;
  const glide = glideOf(trace, outcome.releaseMs);
  if (!curve) {
    report.check(`still:${speed}`, glide.after.every((line) => line.offset === glide.start),
      `the offset moved after the release: ${glide.start} -> ${glide.end}`);
    return;
  }
  checkRelease(report, outcome, glide.velocity, speed);
  const estimated = Math.min(glide.velocity, profileMax);
  const wanted = curve(estimated);
  const distance = glide.end - glide.start;
  report.check(`distance:${speed}`, share(distance, wanted.distance) <= tolerance.distance,
    `${distance} px against ${round(wanted.distance)} px for ${estimated} px/s (±${tolerance.distance * 100} %)`);
  report.check(`rest:${speed}`, share(glide.restMs, wanted.restMs) <= tolerance.rest,
    `rest after ${glide.restMs} ms against ${round(wanted.restMs)} ms (±${tolerance.rest * 100} %)`);
  const worst = glide.after.reduce((most, line) => Math.max(most, Math.abs(line.offset - glide.start - wanted.at(line.time - outcome.releaseMs))), 0);
  report.check(`curve:${speed}`, worst <= tolerance.curve * wanted.distance,
    `the offset is ${round(worst)} px from the reference curve at worst (±${tolerance.curve * 100} % of ${round(wanted.distance)} px)`);
  const backward = glide.after.findIndex((line, index) => index > 0 && line.offset < glide.after[index - 1].offset);
  report.check(`monotone:${speed}`, backward < 0, `the offset goes back at ${backward >= 0 ? glide.after[backward].time : 0} ms`);
  const jerk = glide.after.findIndex((line, index) => {
    if (index < 2) return false;
    const [one, two] = [glide.after[index - 2], glide.after[index - 1]];
    const before = (two.offset - one.offset) / (two.time - one.time);
    const now = (line.offset - two.offset) / (line.time - two.time);
    return Math.abs(now - before) > tolerance.jerkShare * Math.abs(before) + tolerance.jerkPixels / (line.time - two.time);
  });
  report.check(`jerk:${speed}`, jerk < 0, `the speed jumps at ${jerk >= 0 ? glide.after[jerk].time - outcome.releaseMs : 0} ms after the release`);
}

function checkRates(report, outcomes) {
  const at = (outcome, ms) => outcome.trace.find((line) => line.kind === kinds.frame && line.time === ms)?.offset;
  const times = [];
  for (let ms = releaseMs + commonMs; ms <= releaseMs + glideMs; ms += commonMs) times.push(ms);
  const spread = times.map((ms) => {
    const offsets = outcomes.map((outcome) => at(outcome, ms));
    return { ms, offsets, apart: Math.max(...offsets) - Math.min(...offsets) };
  });
  const worst = spread.reduce((most, each) => (each.apart > most.apart ? each : most), spread[0]);
  report.check('rates', worst.apart <= tolerance.rates,
    `ticks of ${tickRates.join(', ')} ms give offsets ${worst.offsets.join(', ')} at ${worst.ms - releaseMs - rateShiftMs} ms after a release between ticks`);
}

function springBack(start, { stiffness, damping, liftLoss }) {
  const mean = damping / 2;
  const spread = Math.sqrt(mean * mean - stiffness);
  return (ms) => {
    const at = ms / 1000;
    return start * Math.exp(-mean * at) * (Math.cosh(spread * at) + ((mean - liftLoss) / spread) * Math.sinh(spread * at));
  };
}

function checkPull(report, outcome, view, band, spring) {
  const held = outcome.trace.findLast((line) => line.kind === kinds.pointer && line.time < outcome.releaseMs);
  const wanted = rubber(outcome.pull - report.profile.slop, view, band.constant);
  report.check(`rubber:${outcome.pull}`, Math.abs(-held.over - wanted) <= tolerance.rubber,
    `a pull of ${outcome.pull} px shows ${-held.over} px against ${round(wanted)} px (±${tolerance.rubber} px)`);
  const { up, after } = afterRelease(outcome.trace, outcome.releaseMs);
  const start = -up.over;
  const curve = springBack(start, spring);
  const worst = after.reduce((most, line) => Math.max(most, Math.abs(-line.over - curve(line.time - outcome.releaseMs))), 0);
  const crossed = after.some((line) => line.over > 0);
  report.check(`spring:${outcome.pull}`, worst <= tolerance.spring && !crossed,
    `the spring back is ${round(worst)} px from the curve of the spring at worst (±${tolerance.spring} px)${crossed ? ', crossing the bound' : ''}`);
}

function checkSettle(report, key, outcome) {
  const after = outcome.trace.filter((line) => line.kind === kinds.frame && line.time >= outcome.releaseMs);
  const rest = after.findIndex((line, index) => after.slice(index).every((each) => Math.abs(each.over) <= tolerance.rubber));
  const crossed = after.some((line, index) => index > 0 && Math.sign(line.over) * Math.sign(after[index - 1].over) < 0);
  const latest = rest >= 0 ? after[rest].time - outcome.releaseMs : Infinity;
  const earliest = rest > 0 ? after[rest - 1].time - outcome.releaseMs : latest;
  const within = latest >= tolerance.settleMinMs && earliest <= tolerance.settleMaxMs;
  report.check(key, rest >= 0 && !crossed && within,
    `${rest >= 0 ? `settles between ${round(earliest)} and ${round(latest)} ms` : 'does not settle'}${crossed ? ', crossing the bound' : ''} (${tolerance.settleMinMs}–${tolerance.settleMaxMs} ms)`);
}

function checkEdge(report, outcome, profile) {
  const span = (from, to) => outcome.trace.filter((line) => line.time >= from && line.time < to);
  const bottom = span(outcome.wheelMs, outcome.wheelMs + 400);
  const top = span(outcome.wheelMs + 400, outcome.wheelMs + 800);
  const shown = (lines) => [...new Set(lines.map((line) => `${line.offset}${line.over ? `${line.over > 0 ? '+' : ''}${line.over}` : ''}`))].join(', ');
  report.check('wheel clamp', bottom[0].offset > 0 && bottom.every((line) => line.offset === bottom[0].offset && line.over === 0)
    && top.every((line) => line.offset === 0 && line.over === 0), `wheel steps past the ends show ${shown(bottom)} and ${shown(top)}`);
  if (profile.rubberBand) {
    const after = outcome.trace.filter((line) => line.kind === kinds.frame && line.time >= outcome.releaseMs);
    const overshoot = after.some((line) => line.over !== 0);
    const hit = after.findIndex((line) => line.offset === 0);
    const before = after[hit - 1];
    const hitMs = hit > 0 && before.speed > 0 ? before.time + (before.offset * 1000) / before.speed : after[Math.max(hit, 0)].time;
    const bounce = { ...outcome, releaseMs: hitMs };
    report.check('bounce', overshoot, 'a fling into the top does not overshoot');
    if (overshoot) checkSettle(report, 'bounce settle', bounce);
  } else {
    const after = outcome.trace.filter((line) => line.time >= outcome.wheelEndMs);
    report.check('edge clamp', after.every((line) => line.over === 0), 'a fling into the top shows an overscroll');
  }
}

function checkCarry(report, outcome, profile) {
  const pressed = outcome.trace.find((line) => line.kind === kinds.pointer && line.time === outcome.pressMs);
  const before = outcome.trace.findLast((line) => line.kind === kinds.frame && line.time <= outcome.pressMs);
  const glided = profile.carry ? before.speed : 0;
  const up = outcome.trace.findLast((line) => line.kind === kinds.pointer && line.time <= outcome.releaseMs);
  const fresh = Math.min(up.velocity, profile.momentum.flickMax ?? Infinity);
  const wanted = glided + fresh;
  report.check('carry', pressed && before.gliding && share(up.speed, wanted) <= tolerance.carry,
    `the second flick starts at ${round(up.speed)} px/s against ${round(glided)} + ${fresh} = ${round(wanted)} px/s, out of a glide of ${round(before.speed)} (±${tolerance.carry * 100} %)`);
}

function checkSeries(report, outcome, { normalFlicks, mostWay, wholeWay, mostGain }, slop) {
  let gain = 1;
  outcome.lifts.forEach(({ atMs, way }, before) => {
    if (before >= normalFlicks) gain = Math.min(gain + ((before - 1) * Math.min(way - slop, mostWay)) / wholeWay, mostGain);
    const { up } = afterRelease(outcome.trace, atMs);
    report.check(`series:${before + 1}`, up.gliding && share(up.speed, up.velocity * gain) <= tolerance.series,
      `flick ${before + 1} starts at ${round(up.speed)} px/s against ${up.velocity} · ${round(gain)} (±${tolerance.series * 100} %)`);
  });
}

function checkReduced(report, outcome) {
  const { trace } = outcome;
  const afterFlick = trace.filter((line) => line.time > outcome.flickMs && line.time < outcome.flickMs + 400);
  report.check('reduced glide', afterFlick.every((line) => !line.gliding && line.offset === afterFlick[0].offset), 'reduced motion still glides');
  report.check('reduced overscroll', trace.every((line) => line.over === 0 && !line.springing), 'reduced motion still overscrolls or springs');
}

function profileCases(profile) {
  const name = profile.profile;
  const cases = flickSpeeds.map((speed) => ({ ...flickCase(name, speed), kind: 'flick' }));
  cases.push(...tickRates.map((every) => ({ ...flickCase(name, 2000, { every, jitter: false, releaseAt: releaseMs + rateShiftMs }), kind: 'rate' })));
  if (profile.momentum.model !== 'none') cases.push(...endings.map((each) => ({ ...endingCase(name, each), kind: 'ending' })));
  if (profile.rubberBand) cases.push(...pulls.map((pull) => ({ ...pullCase(name, pull), kind: 'pull' })));
  cases.push({ ...edgeCase(name), kind: 'edge' }, { ...reducedCase(name), kind: 'reduced' });
  if (profile.momentum.model === 'exponential') cases.push({ ...carryCase(name), kind: 'carry' });
  if (profile.speedUp) cases.push({ ...seriesCase(name), kind: 'series' });
  return cases;
}

function judge(profile, outcomes) {
  const report = new Report(profile);
  const curve = reference(profile);
  for (const outcome of outcomes.filter((each) => each.kind === 'flick')) checkFlick(report, curve, outcome, outcome.speed, profile.momentum.flickMax ?? Infinity);
  if (curve) checkRates(report, outcomes.filter((each) => each.kind === 'rate'));
  for (const outcome of outcomes.filter((each) => each.kind === 'pull')) checkPull(report, outcome, view[1], profile.rubberBand, profile.spring);
  for (const outcome of outcomes.filter((each) => each.kind === 'ending')) checkRelease(report, outcome, afterRelease(outcome.trace, outcome.releaseMs).up.velocity, outcome.until);
  checkEdge(report, outcomes.find((each) => each.kind === 'edge'), profile);
  checkReduced(report, outcomes.find((each) => each.kind === 'reduced'));
  const carry = outcomes.find((each) => each.kind === 'carry');
  if (carry) checkCarry(report, carry, profile);
  const series = outcomes.find((each) => each.kind === 'series');
  if (series) checkSeries(report, series, profile.speedUp, profile.slop);
  for (const outcome of outcomes) report.check(`deterministic:${outcome.name}`, outcome.same, 'two runs give other traces');
  report.finish();
  return report;
}

export function physics(context) {
  const files = readdirSync(here).filter((file) => file.endsWith('.json')).sort();
  return files.map((file) => {
    const profile = JSON.parse(readFileSync(join(here, file), 'utf8'));
    const outcomes = profileCases(profile).map((each) => {
      const first = run({ ...context, out: join(context.out, profile.profile) }, each.name, each.lines);
      const second = run({ ...context, out: join(context.out, `${profile.profile}-again`) }, each.name, each.lines);
      return { ...each, trace: first.trace, same: first.text === second.text };
    });
    return judge(profile, outcomes);
  });
}

function main() {
  const runner = process.env.RUNNER;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = process.argv[2] ?? join(root, 'buck-out/physics');
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  const ids = [matrix.themes.findIndex((each) => each.theme === 'ant'), matrix.axes.modes.indexOf('light'), matrix.axes.densities.indexOf('comfortable')];
  const reports = physics({ table, runner, ids, out });
  let failed = 0;
  for (const report of reports) {
    for (const line of report.noted) console.log(`known ${report.profile.profile} ${line}`);
    for (const line of report.failed) console.log(`FAIL ${report.profile.profile} ${line}`);
    console.log(`physics ${report.profile.profile}: ${report.passed} checks pass, ${report.noted.length} known, ${report.failed.length} fail`);
    failed += report.failed.length;
  }
  process.exit(failed ? 1 : 0);
}

if (process.argv[1] === import.meta.filename) main();
