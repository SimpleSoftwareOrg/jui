// A ux.mjs session (#280): a directory with meta.json (the scenario header, the start, the variant, the charter, the digest of every
// check so far and the findings the opening already shows) and session.jsonl (the scenario lines so far, each input with its "time").
// Every call replays the session in one stepping runner (stepper.mjs), so the tool keeps no process between calls.
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { encodePng, readPpm } from '../js/png.mjs';
import { invariantDetail } from '../js/invariants.mjs';
import { matrixIds, runOf } from './play.mjs';
import { signature } from './explore.mjs';
import { Stepper } from './stepper.mjs';
import { treeOf } from './ux_tree.mjs';

export const root = join(dirname(fileURLToPath(import.meta.url)), '../../..');
const frameMicroseconds = 16000;
const pathCap = 64;
const untimed = ['expect', 'agent', 'version', 'scenario', 'packages', 'burst'];

export function contextOf(matrix, out) {
  const runner = process.env.RUNNER;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  return { table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) }, runner, ids: matrixIds(root, matrix), out };
}

export function readLines(file) {
  return readFileSync(file, 'utf8').split('\n').filter((line) => line.trim() && !line.trimStart().startsWith('//')).map((line) => JSON.parse(line));
}

export function writeLines(file, lines) {
  writeFileSync(file, lines.map((line) => `${JSON.stringify(line)}\n`).join(''));
}

export function lastTime(lines) {
  let time = 0;
  for (const line of lines) {
    time = Math.max(time, line.time ?? 0, ...(line.burst ?? []).map((entry) => entry.time ?? 0));
  }
  return time;
}

export function timed(lines, start) {
  let time = start;
  return lines.map(({ hold, ...line }) => {
    if (untimed.some((key) => line[key] !== undefined)) {
      if (line.burst) return { ...line, burst: line.burst.map((entry) => ({ ...entry, time: entry.time ?? (time += frameMicroseconds) })) };
      return line;
    }
    time = line.time ?? time + (hold ?? frameMicroseconds);
    return { ...line, time };
  });
}

function bindings(value, found) {
  const stack = [value];
  while (stack.length && found.size < pathCap) {
    const next = stack.pop();
    if (!next || typeof next !== 'object') continue;
    for (const key of ['path', '@path']) if (typeof next[key] === 'string' && next[key].startsWith('/')) found.add(next[key]);
    stack.push(...Object.values(next));
  }
}

function leaves(base, value, found, depth) {
  if (found.size >= pathCap) return;
  if (value === null || typeof value !== 'object' || Array.isArray(value) || depth === 0) {
    if (base) found.add(base);
    return;
  }
  for (const [key, inner] of Object.entries(value)) leaves(`${base}/${key}`, inner, found, depth - 1);
}

export function dataPaths(messages) {
  const found = new Set();
  for (const message of messages) {
    const update = message.updateDataModel;
    if (update) leaves(update.path && update.path !== '/' ? update.path : '', update.value, found, 3);
    if (message.updateComponents) bindings(message.updateComponents.components, found);
  }
  return [...found].slice(0, pathCap);
}

export function withPaths(lines, paths) {
  const data = Object.fromEntries(paths.map((path) => [path, null]));
  return lines.map((line) => (line.expect !== undefined ? { expect: { ...line.expect, data } } : line));
}

export class Session {
  constructor(directory) {
    this.directory = directory;
    this.metaFile = join(directory, 'meta.json');
    this.linesFile = join(directory, 'session.jsonl');
    if (!existsSync(this.metaFile)) throw new Error(`${directory}: no session here (ux start makes one)`);
    this.meta = JSON.parse(readFileSync(this.metaFile, 'utf8'));
    this.lines = readLines(this.linesFile);
  }

  static create(directory, meta, lines) {
    mkdirSync(directory, { recursive: true });
    writeFileSync(join(directory, 'meta.json'), `${JSON.stringify(meta, null, 1)}\n`);
    writeLines(join(directory, 'session.jsonl'), lines);
    return new Session(directory);
  }

  save() {
    writeFileSync(this.metaFile, `${JSON.stringify(this.meta, null, 1)}\n`);
    writeLines(this.linesFile, this.lines);
  }

  context() {
    return contextOf(this.meta.matrix, join(this.directory, 'work'));
  }

  shotPath(name) {
    mkdirSync(join(this.directory, 'shots'), { recursive: true });
    return join(this.directory, 'shots', name);
  }
}

export class Replay {
  constructor(session) {
    this.session = session;
    this.context = session.context();
    this.stepper = new Stepper(this.context);
    this.header = session.meta.header;
  }

  plan(lines) {
    this.stepper.compile([{ scenario: this.header }, ...lines]);
    this.paths = dataPaths(this.stepper.messages);
  }

  async advance(lines) {
    const { results, findings } = await this.stepper.advance([{ scenario: this.header }, ...withPaths(lines, this.paths)]);
    const run = runOf(this.context.table, { status: 0, stderr: '', results, findings, names: this.stepper.names, messages: this.stepper.messages });
    const result = results.at(-1);
    return { results, result, run, tree: treeOf(result, run.names, run.types) };
  }

  async close() {
    const closed = await this.stepper.close();
    if (closed.status === 0) return [];
    return [`warning: the runner's replay check of the session failed (${closed.status}): ${closed.stderr.split('\n')[0] || 'a replayed frame differs'}; save refuses this session (a cadence finding: report its lines)`];
  }

  picture(frame) {
    const from = join(this.context.out, `invariant-${frame}.ppm`);
    if (!existsSync(from)) return null;
    const to = this.session.shotPath(`invariant-${frame}.png`);
    writeFileSync(to, encodePng(readPpm(readFileSync(from))));
    return to;
  }
}

export function findingLines(run, background, picture) {
  return run.findings.map((finding) => {
    const instance = finding.item === 0xffffffff ? finding.component : `${finding.component}[${finding.item}]`;
    const handle = finding.component === null ? '(no component)' : `#${instance}`;
    const shown = background.includes(signature(finding)) ? ' (background: the opening shows it)' : '';
    const image = finding.image && picture ? picture(finding.frame) : null;
    return `violation ${finding.rule} ${handle}${finding.type ? `:${finding.type}` : ''} frame ${finding.frame}: ${invariantDetail(finding)}${shown}${image ? `; see ${image}` : ''}`;
  });
}

export function digestList(results) {
  return results.map((result) => result?.digest ?? null);
}

export function hashOf(text) {
  return createHash('sha256').update(text).digest('hex').slice(0, 16);
}
