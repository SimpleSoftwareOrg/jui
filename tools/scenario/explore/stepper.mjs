// The runner's stepping mode (#279, shared with #280): `runner - OUT THEME MODE DENSITY` reads steps on stdin and, at each check step,
// writes the facts on stdout: the invariant findings of the frames since the last check (`found` lines, as in invariants.txt), the check
// dump (as check-N.txt) and `checked N`. One runner process plays a whole exploration, so a choice can follow the state the last input
// left, without replaying the opening for every step.
//
// const stepper = new Stepper(context); const { result, findings } = await stepper.advance(lines); ... await stepper.close();
// advance() takes the scenario so far, ending in an `expect` line; it compiles it, sends the steps after the last check already sent and
// waits for the facts of the new last check. Steps before a check never change when lines are added after it, so only the tail is sent.
// When the new lines hold more than one check, the findings are those of all their frames, the result is the last check's and results
// holds every new check's, in order.
// `messages` holds the agent's messages of the last compile, for the component types of the findings.
import { spawn } from 'node:child_process';
import { mkdirSync, rmSync } from 'node:fs';
import { parseResult } from '../js/check.mjs';
import { compileScenario } from '../js/compile.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { notToldYet } from '../js/invariants.mjs';

function parseFinding(line) {
  const [, rule, slot, item, frame, cause, detail, image] = line.split(' ');
  return { rule, slot: Number(slot), item: Number(item), frame: Number(frame), cause: Number(cause), detail: Number(detail), image: image === '1' };
}

// The clock of a page that sets none.
export const wallClock = 1766000000000;
// The clock the page stands at: a jump from there would show another month in a Calendar (#1418).
export const wallOf = (lines) => lines.findLast((line) => typeof line.frame === 'number')?.frame ?? wallClock;

const day = 86400000;

// A frame line away from the page's clock would let a sweep judge another day than the page shows (#1418): going back, or more than a
// day on, has to say `"jump": true`.
export function checkClock(lines) {
  let clock = null;
  for (const { frame, jump } of lines) {
    if (typeof frame !== 'number') continue;
    if (clock !== null && !jump && (frame < clock || frame - clock > day)) throw new Error(`frame ${frame}: the page's clock stands at ${clock}; "jump": true if that is meant`);
    clock = frame;
  }
}

export class Stepper {
  constructor(context) {
    rmSync(context.out, { recursive: true, force: true });
    mkdirSync(context.out, { recursive: true });
    this.context = context;
    this.sent = null;
    this.text = '';
    this.errors = '';
    this.waiting = null;
    this.child = spawn(context.runner, ['-', context.out, ...context.ids.map(String)], { stdio: ['pipe', 'pipe', 'pipe'] });
    this.child.stdin.on('error', () => {});
    this.child.stdout.setEncoding('utf8');
    this.child.stdout.on('data', (chunk) => {
      this.text += chunk;
      this.settle();
    });
    this.child.stderr.on('data', (chunk) => {
      this.errors += chunk;
    });
    this.exited = new Promise((resolve) => this.child.on('close', (status) => {
      this.status = status;
      this.settle();
      resolve(status);
    }));
  }

  settle() {
    if (!this.waiting) return;
    const { index, resolve, reject } = this.waiting;
    const mark = `checked ${index}\n`;
    const end = this.text.indexOf(mark);
    if (end < 0) {
      if (this.status !== undefined) reject(new Error(`the runner stopped (${this.status}) before check ${index}: ${this.errors.trim()}`));
      return;
    }
    const facts = this.text.slice(0, end);
    this.text = this.text.slice(end + mark.length);
    this.waiting = null;
    const lines = facts.split('\n');
    const findings = lines.filter((line) => line.startsWith('found ')).map(parseFinding).filter((finding) => !notToldYet(finding, this.names, this.messages));
    const results = [[]];
    for (const line of lines) {
      if (line.startsWith('checked ')) results.push([]);
      else if (!line.startsWith('found ')) results.at(-1).push(line);
    }
    const parsed = results.map((each) => parseResult(each.join('\n')));
    resolve({ result: parsed.at(-1), results: parsed, findings });
  }

  compile(lines) {
    const agents = new Map();
    const messages = lines.filter((line) => line.version !== undefined);
    const keep = (list) => {
      messages.push(...list);
      return list;
    };
    const recording = (screen) => {
      if (!agents.has(screen)) agents.set(screen, createAgent(screen));
      const agent = agents.get(screen);
      return { start: () => keep(agent.start()), act: (action) => keep(agent.act(action)) };
    };
    const compiled = compileScenario(this.context.table, lines.map((value, index) => ({ line: index + 1, value })), recording);
    this.messages = messages;
    return compiled;
  }

  advance(lines) {
    if (lines.at(-1)?.expect === undefined) throw new Error('advance() needs the scenario to end in an expect line');
    checkClock(lines);
    const compiled = this.compile(lines);
    const steps = Buffer.from(compiled.steps);
    if (this.sent && !steps.subarray(0, this.sent.length).equals(this.sent)) throw new Error('the steps before the last check changed');
    this.child.stdin.write(steps.subarray(this.sent?.length ?? 0));
    this.sent = steps;
    this.names = compiled.names;
    return new Promise((resolve, reject) => {
      this.waiting = { index: compiled.checks.length - 1, resolve, reject };
      this.settle();
    });
  }

  async close() {
    this.child.stdin.end();
    const status = await this.exited;
    return { status, stderr: this.errors.trim() };
  }
}
