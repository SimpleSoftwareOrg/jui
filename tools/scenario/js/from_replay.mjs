import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { actionMessage, parseResult } from './check.mjs';
import { compileScenario } from './compile.mjs';
import { decodeRecord, loadTable } from './records.mjs';
import { loadCatalogs } from './catalogs.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';

const magic = 0x5249554a;
const entryBytes = 8;
const fontCap = 8;
const pointerUnit = 64;
const scaleUnit = 1024;
const rightButton = 2;
const kinds = { input: 1, message: 2, frame: 3, snapshot: 4, state: 5, package: 6 };
const frameFlagsAt = 8;
const afterSecret = 4;

function headerBytes(table) {
  return 4 + 4 + 8 + 8 + 8 * table.caps.catalog + 8 * fontCap + 4 + 4;
}

export function parseSession(table, bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const size = headerBytes(table);
  if (bytes.length < size || view.getUint32(0, true) !== magic) throw new Error('not a replay ring: no JUI ring header at the start');
  const header = {
    format: view.getUint32(4, true),
    build: view.getBigUint64(8, true).toString(16).padStart(16, '0'),
    entries: view.getUint32(size - 8, true),
    dropped: view.getUint32(size - 4, true),
  };
  const entries = [];
  let at = size;
  for (let index = 0; index < header.entries; index += 1) {
    if (at + entryBytes > bytes.length) throw new Error(`the ring ends inside entry ${index} of ${header.entries}`);
    const kind = view.getUint32(at, true);
    const length = view.getUint32(at + 4, true);
    const body = bytes.subarray(at + entryBytes, at + entryBytes + length);
    if (body.length !== length) throw new Error(`the ring ends inside entry ${index} of ${header.entries}`);
    entries.push({ kind, body });
    at += entryBytes + length + ((entryBytes - (length % entryBytes)) % entryBytes);
  }
  const rest = Buffer.from(bytes.subarray(at)).toString('utf8').trim();
  return { header, entries, session: rest ? JSON.parse(rest) : {} };
}

function enumName(table, group, value) {
  const found = Object.entries(table.enums).find(([name, number]) => name.startsWith(`${group}_`) && number === value);
  return found ? found[0].slice(group.length + 1) : null;
}

function modifierNames(table, bits) {
  return Object.entries(table.enums).filter(([name, bit]) => name.startsWith('modifier_') && (bits & bit) !== 0).map(([name]) => name.slice(9));
}

function keyName(table, code) {
  const base = table.enums.key_named_base;
  if (code < base) return code === 0x20 ? 'Space' : String.fromCodePoint(code);
  const named = enumName(table, 'named', code - base);
  return named ? named.split('_').map((part) => part[0].toUpperCase() + part.slice(1)).join('') : null;
}

function raw(record, kind) {
  const values = { ...record };
  for (const key of ['kind', 'sequence', 'cause', 'time']) delete values[key];
  if (values.text instanceof Uint8Array) values.text = Buffer.from(values.text).toString('utf8');
  return { record: kind, values };
}

function pointerLine(table, record) {
  const phase = enumName(table, 'pointer', record.phase);
  const x = record.pos_x / pointerUnit;
  const y = record.pos_y / pointerUnit;
  const plain = record.pointer === 0 && (record.buttons === 0 || record.buttons === rightButton);
  if (phase === 'scroll' && plain && record.modifiers === 0) {
    const scroll = [x, y, record.delta_y / pointerUnit];
    if (record.delta_x !== 0) scroll.push(record.delta_x / pointerUnit);
    return { scroll };
  }
  if (!phase || !plain || record.delta_x !== 0 || record.delta_y !== 0) return raw(record, 'pointer');
  const extra = [...(record.buttons === rightButton ? ['right'] : []), ...modifierNames(table, record.modifiers)];
  return { pointer: [phase, x, y, ...extra] };
}

function keyLine(table, record) {
  const name = keyName(table, record.code);
  if (record.phase !== table.enums.key_down || record.flags !== 0 || !name) return raw(record, 'key');
  const modifiers = modifierNames(table, record.modifiers);
  return { key: modifiers.length ? [name, ...modifiers] : name };
}

function textLine(table, record) {
  const text = Buffer.from(record.text ?? []).toString('utf8');
  const phase = enumName(table, 'text', record.phase);
  if (phase === 'commit' && record.cursor_start === 0 && record.cursor_end === 0) return { type: text };
  return phase ? { ime: { phase, text, start: record.cursor_start, end: record.cursor_end } } : raw(record, 'text');
}

function viewportLine(record) {
  const scale = record.scale / scaleUnit;
  const width = record.width / scale;
  const height = record.height / scale;
  const exact = Number.isInteger(width) && Number.isInteger(height) && Math.round(scale * scaleUnit) === record.scale;
  return exact ? { viewport: scale === 1 ? [width, height] : [width, height, scale] } : raw(record, 'viewport');
}

function preferencesLine(table, record) {
  const named = {
    scheme: enumName(table, 'scheme', record.scheme), contrast: enumName(table, 'contrast', record.contrast),
    motion: enumName(table, 'motion', record.motion), scroll: enumName(table, 'scroll', record.scroll),
  };
  if (Object.values(named).some((value) => value === null)) return raw(record, 'preferences');
  return { preferences: { ...named, textScale: record.text_scale } };
}

export function inputLine(table, bytes) {
  const record = decodeRecord(table, bytes);
  const line = (() => {
    if (record.kind === 'pointer') return pointerLine(table, record);
    if (record.kind === 'key') return keyLine(table, record);
    if (record.kind === 'text') return textLine(table, record);
    if (record.kind === 'viewport') return viewportLine(record);
    if (record.kind === 'preferences') return preferencesLine(table, record);
    if (record.kind === 'frame' && record.frame === 0) return { frame: record.wall };
    return raw(record, record.kind);
  })();
  return { ...line, time: record.time };
}

function frameDigest(body) {
  return new DataView(body.buffer, body.byteOffset, body.byteLength).getBigUint64(0, true).toString(16).padStart(16, '0');
}

function ofDevice(table, parsed, bit) {
  return parsed.entries.some(({ kind, body }) => {
    if (kind !== kinds.input) return false;
    const record = decodeRecord(table, body);
    return record.kind === 'viewport' && (record.device & bit) !== 0;
  });
}

export function sessionLines(table, parsed, options) {
  const lines = [];
  let turns = 0;
  let previous = null;
  for (const { kind, body } of parsed.entries) {
    if (kind === kinds.input) lines.push(inputLine(table, body));
    else if (kind === kinds.frame) lines.push({ expect: { digest: frameDigest(body) } });
    else if (kind === kinds.package) lines.push({ packages: 'load', bound: new DataView(body.buffer, body.byteOffset, body.byteLength).getUint32(0, true) });
    else if (kind === kinds.message && options.messages) lines.push(options.messages.shift() ?? { missing: 'message' });
    else if (kind === kinds.message && previous !== kinds.message) {
      lines.push(turns === 0 ? { agent: 'start' } : { agent: 'respond', actions: [] });
      turns += 1;
    }
    previous = kind === kinds.snapshot || kind === kinds.state || kind === kinds.package ? previous : kind;
  }
  return lines;
}

function matrixIds(root, entry) {
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  const [theme, mode, density] = entry.split('-');
  const ids = [matrix.themes.findIndex((each) => each.theme === theme), matrix.axes.modes.indexOf(mode), matrix.axes.densities.indexOf(density)];
  if (ids.some((id) => id < 0)) throw new Error(`unknown matrix entry ${entry}`);
  return ids;
}

function play(context, lines) {
  const entries = lines.map((value, index) => ({ line: index + 1, value }));
  const compiled = compileScenario(context.table, entries, createAgent);
  rmSync(context.out, { recursive: true, force: true });
  mkdirSync(context.out, { recursive: true });
  writeFileSync(join(context.out, 'steps.bin'), compiled.steps);
  const run = spawnSync(context.runner, [join(context.out, 'steps.bin'), context.out, ...context.ids.map(String)], { encoding: 'utf8' });
  const results = compiled.checks.map((check, index) => {
    const file = join(context.out, `check-${index}.txt`);
    return existsSync(file) ? parseResult(readFileSync(file, 'utf8')) : null;
  });
  const actions = (result) => (result?.actions ?? []).map((bytes) => {
    const { name, surfaceId, sourceComponentId, context: given } = actionMessage(context.table, compiled.names, bytes).action;
    return { name, surfaceId, sourceComponentId, context: given };
  });
  return { status: run.status, stderr: run.stderr.trim(), results, actions };
}

function fillActions(context, lines) {
  const expects = lines.map((line, index) => (line.expect ? index : -1)).filter((index) => index >= 0);
  const responds = lines.map((line, index) => (line.agent === 'respond' ? index : -1)).filter((index) => index >= 0);
  let done = 0;
  for (const stop of [...responds, lines.length]) {
    const played = play(context, lines.slice(0, stop));
    const sent = [];
    expects.forEach((at, index) => {
      if (at >= stop || index >= played.results.length) return;
      const actions = played.actions(played.results[index]);
      if (at >= done) sent.push(...actions);
      lines[at].expect.actions = actions;
    });
    if (stop < lines.length) lines[stop].actions = sent;
    done = stop;
  }
  return play(context, lines);
}

export function replayGaps(lines, played) {
  const gaps = [];
  let index = 0;
  lines.forEach((line, at) => {
    if (!line.expect) return;
    const result = played.results[index];
    if (!result) gaps.push(`frame ${index + 1} (line ${at + 1}): the runner wrote no result`);
    else if (result.digest !== line.expect.digest) gaps.push(`frame ${index + 1} (line ${at + 1}): digest ${result.digest}, the session ${line.expect.digest}`);
    index += 1;
  });
  return gaps;
}

// The first frame after something was typed into an obscured field: the ring has stand-ins for it (#1072), so frames from there on may differ.
export function firstAfterSecret(entries) {
  const frames = entries.filter(({ kind }) => kind === kinds.frame);
  return frames.findIndex(({ body }) => (new DataView(body.buffer, body.byteOffset).getUint32(frameFlagsAt, true) & afterSecret) !== 0) + 1;
}

function argumentsOf(list) {
  const options = { matrix: null, agent: null, messages: null, title: null, file: null };
  for (let index = 0; index < list.length; index += 1) {
    const flag = list[index];
    if (flag === '--matrix' || flag === '--agent' || flag === '--messages' || flag === '--title') options[flag.slice(2)] = list[++index];
    else options.file = flag;
  }
  if (!options.file) throw new Error('usage: from_replay.mjs SESSION [--agent SCREEN | --messages FILE.jsonl] [--matrix ENTRY] [--title TEXT]');
  return options;
}

export function convertSession(table, bytes, options) {
  const parsed = parseSession(table, bytes);
  if (parsed.header.dropped > 0) {
    throw new Error(`the ring dropped its ${parsed.header.dropped} oldest entries; a scenario needs the session from its start (save it earlier)`);
  }
  const session = parsed.session;
  const messages = options.messages ? [...options.messages] : null;
  const header = {
    title: options.title ?? `Session ${session.version ?? parsed.header.build} (${session.device ?? 'unknown device'}), replayed from its ring`,
    matrix: [options.matrix], cadence: 'checks', ...(ofDevice(table, parsed, table.enums.device_phone) ? { device: 'phone' } : {}),
    ...(ofDevice(table, parsed, table.enums.device_window) ? { page: true } : {}),
    ...(ofDevice(table, parsed, table.enums.device_browser) ? { browser: true } : {}),
    ...(parsed.entries.some(({ kind }) => kind === kinds.package) ? { packages: 'late' } : {}),
    ...(messages ? {} : { agent: options.agent ?? session.screen ?? null }),
    session: { build: parsed.header.build, ...session },
  };
  const lines = [{ scenario: header }, ...sessionLines(table, parsed, { messages })];
  const played = fillActions({ table, runner: options.runner, ids: options.ids, out: options.out }, lines);
  if (played.status !== 0) throw new Error(`the scenario runner stopped (exit ${played.status}): ${played.stderr}`);
  return { lines, gaps: replayGaps(lines, played), frames: played.results.length, secretFrom: firstAfterSecret(parsed.entries) };
}

function main() {
  const root = join(dirname(fileURLToPath(import.meta.url)), '../../..');
  const options = argumentsOf(process.argv.slice(2));
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  const bytes = new Uint8Array(readFileSync(options.file));
  const matrix = options.matrix ?? parseSession(table, bytes).session.matrix ?? 'ant-light-comfortable';
  const messages = options.messages
    ? readFileSync(options.messages, 'utf8').split('\n').filter((line) => line.trim()).map((line) => JSON.parse(line)).filter((line) => line.version !== undefined)
    : null;
  const runner = process.env.RUNNER;
  if (!runner) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = process.env.OUT ?? join(root, 'buck-out/from_replay');
  const { lines, gaps, frames, secretFrom } = convertSession(table, bytes, { ...options, matrix, messages, runner, out, ids: matrixIds(root, matrix) });
  process.stdout.write(`${lines.map((line) => JSON.stringify(line)).join('\n')}\n`);
  if (gaps.length) console.error(`from_replay: replay gap at ${gaps[0]}\nfrom_replay: ${gaps.length} of ${frames} frames differ from the session`);
  else console.error(`from_replay: ${frames} frames replay with the session's digests`);
  if (secretFrom) console.error(`from_replay: from frame ${secretFrom} on stand-ins are played for what was typed into an obscured field; frames may differ for that reason`);
  process.exit(gaps.length ? 3 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  try {
    main();
  } catch (error) {
    console.error(`from_replay: ${error.message}`);
    process.exit(2);
  }
}
