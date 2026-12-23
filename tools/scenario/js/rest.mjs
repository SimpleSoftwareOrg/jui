// At rest nothing runs (#1089): the runner lets 20 s pass on the engine's clock after a scenario's last line and calls the core as a
// driver does, at its wake-up and at most once in a display frame. The first 10 s are there to come to rest, in the second 10 s the core
// is not called and no wake-up is left. What goes on by itself stands in rest.tsv with its rate and its end, at most one frame a second.
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { screens } from '../../../demo/agent/agent.mjs';

const file = 'tools/scenario/rest.tsv';
const windowMs = 10000;
const leastEveryMs = 1000;
const seconds = (micros) => `${(micros / 1e6).toFixed(1)} s`;

export function readRestTable(root) {
  const rows = readFileSync(join(root, file), 'utf8').split('\n').filter((line) => line && !line.startsWith('#')).map((line) => line.split('\t'));
  return new Map(rows.map(([scenario, every, ends, what]) => {
    if (!what || !(Number(every) >= leastEveryMs)) throw new Error(`${file}: ${scenario} needs a rate of at least ${leastEveryMs} ms, its end and what runs`);
    return [scenario, { every: Number(every) }];
  }));
}

export function parseRest(text) {
  const lines = text.trim().split('\n').map((line) => line.split(' '));
  const windows = lines.filter(([word]) => word === 'window').map(([, turns, drawn, most]) => ({ turns: Number(turns), drawn: Number(drawn), most: Number(most) }));
  const still = lines.find(([word]) => word === 'still');
  const next = lines.find(([word]) => word === 'next');
  return { settling: windows[0], resting: windows[1], cause: still[2], next: next ? Number(next[1]) : null };
}

export function restFailures({ resting, cause, next }, listed) {
  if (!listed) {
    if (resting.turns) return [`it does not come to rest: ${resting.turns} calls of the core and ${resting.drawn} frames drawn between 10 and 20 s after the last line (${cause})`];
    return next === null ? [] : [`a wake-up is left, ${seconds(next)} after the last line`];
  }
  if (!resting.turns && next === null) return [`fixed: remove it from ${file}, it comes to rest`];
  const most = Math.ceil(windowMs / listed.every);
  if (resting.turns <= most && resting.most <= 1) return [];
  return [`it runs faster than ${file} allows: ${resting.turns} calls of the core in 10 s, up to ${resting.most} in one second; allowed are ${most}, one each ${listed.every} ms`];
}

// Counts what was judged, so that a run which judged nothing shows it.
export class Rest {
  constructor(root) {
    this.table = readRestTable(root);
    this.runs = 0;
    this.scenarios = new Set();
    this.running = new Set();
  }

  judge(scenario, out) {
    const path = join(out, 'rest.txt');
    if (!existsSync(path)) return ['rest: not judged, the runner wrote no rest.txt'];
    this.runs += 1;
    this.scenarios.add(scenario);
    const listed = this.table.get(scenario);
    if (listed) this.running.add(scenario);
    return restFailures(parseRest(readFileSync(path, 'utf8')), listed).map((text) => `rest: ${text}`);
  }

  // What another count judged: a worker's, for one scenario.
  add({ runs, scenarios, running }) {
    this.runs += runs;
    for (const scenario of scenarios) this.scenarios.add(scenario);
    for (const scenario of running) this.running.add(scenario);
  }

  // After a run of the whole set: what the table lists and nothing ran.
  missing() {
    return [...this.table.keys()].filter((scenario) => !this.scenarios.has(scenario)).map((scenario) => `rest: ${file} lists ${scenario}, which did not run`);
  }

  line() {
    return `rest: judged ${this.scenarios.size} scenarios and demo screens in ${this.runs} runs; ${this.running.size} go on or wait for a wake-up (${file})`;
  }
}

// Every screen of the demo as it opens on a phone, as scenarios of their own.
export function screenScenarios(out) {
  const folder = join(out, 'screens');
  mkdirSync(folder, { recursive: true });
  return Object.keys(screens).map((agent) => {
    const path = join(folder, `${agent}.jsonl`);
    const lines = [{ scenario: { title: `The demo screen ${agent} as it opens`, matrix: ['ant-light-comfortable'], agent, device: 'phone' } },
      { viewport: [390, 844], time: 16000 }, { frame: 1766000000000, time: 32000 }, { preferences: { scroll: 'ios' }, time: 48000 },
      { agent: 'start' }, { expect: {} }];
    writeFileSync(path, `${lines.map((line) => JSON.stringify(line)).join('\n')}\n`);
    return path;
  });
}
