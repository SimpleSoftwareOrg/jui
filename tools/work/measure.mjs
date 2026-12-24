// node tools/work/measure.mjs STAGE RUNNER OUT.json: the work of the web core for one frame, in millions of counted instructions, for what a
// person or an agent does on the pages of pages.mjs. STAGE is the stage of platform/web/tests/run.sh (jui.wasm, catalogs/, fonts/, js/), RUNNER the
// native scenario runner. Every page runs natively first, as a scenario does: no message is refused and the page ends as its `expect` says. That
// run also says when each frame came and what it drew. Then the same records go to the metered core and its packages (meter.mjs), and every
// frame must draw the same.
// The number of an action is its dearest frame, records included. The first step of an action is not counted, as it may bring letters nobody has
// drawn yet; only an action with `first` or `opening` counts them, and means to. OUT is a fragment for the ledger (tools/budget/record.sh), target `work`. Exit 1: a page did not run, or drew something else.
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, dirname, join, resolve } from 'node:path';
import { fileURLToPath, pathToFileURL } from 'node:url';
import { createAgent } from '../../demo/agent/agent.mjs';
import { loadCatalogs } from '../scenario/js/catalogs.mjs';
import { Checker, parseResult } from '../scenario/js/check.mjs';
import { compileScenario, readScenario } from '../scenario/js/compile.mjs';
import { parseSession } from '../scenario/js/from_replay.mjs';
import { loadTable } from '../scenario/js/records.mjs';
import { refusalFailures } from '../scenario/js/refusals.mjs';
import { metered } from './meter.mjs';
import { pages, viewport } from './pages.mjs';

const root = resolve(dirname(fileURLToPath(import.meta.url)), '../..');
const [stage, runner, out] = process.argv.slice(2).map((path) => resolve(path));
const entry = { input: 1, message: 2, frame: 3 };
const recordsStep = 1;
const again = 4;
const million = 1e6;
const matrix = ['ant', 'light', 'comfortable'];

globalThis.self ??= globalThis;
globalThis.document ??= {};
const { createWindows, runCommands } = await import(pathToFileURL(join(stage, 'js/render_host.js')).href);

// A page plays with reduced motion unless it says `motion: 'full'`: full motion sends the time before each input, and the frame of that belongs to
// what came before, such as a scroll bar that fades. The preferences say it to the web core too, which knows nothing of the runner's options.
function opening(page) {
  const { motion = 'reduced' } = page;
  const window = [{ viewport }, { preferences: { motion } }];
  if (!page.open) return [{ scenario: { motion } }, ...window, ...page.messages];
  const lines = readScenario(join(root, page.open)).map(({ value }) => value);
  const { agent } = lines[0].scenario;
  const first = lines.findIndex((line, index) => index > 0 && !line.viewport && line.version === undefined && line.agent === undefined && line.frame === undefined);
  return [{ scenario: { motion, ...(agent ? { agent } : {}) } }, ...window, ...lines.slice(1, first).filter((line) => !line.viewport)];
}

// The lines of a page; `done[line]` is the action that a line belongs to, and nothing for `before`, for a first step and for an opening
// that is not asked for.
// `then` of a step is what the page must hold after it.
function linesOf(page) {
  const lines = opening(page);
  const done = [];
  lines.push({ expect: {} });
  const [opened] = Object.keys(page.actions).filter((action) => page.actions[action].opening);
  if (opened) lines.forEach((_, index) => { done[index + 1] = opened; });
  for (const [action, { before = [], first, steps }] of Object.entries(page.actions)) {
    for (const step of before) lines.push(step, { expect: {} });
    steps.forEach(({ then = {}, ...step }, index) => {
      if (index > 0 || first) done[lines.length + 1] = action;
      lines.push(step, { expect: then });
    });
  }
  lines.push({ expect: page.expect });
  return { entries: lines.map((value, index) => ({ line: index + 1, value })), done };
}

function recordsOf(steps) {
  const view = new DataView(steps.buffer, steps.byteOffset, steps.byteLength);
  const records = new Map();
  for (let offset = 0; offset < steps.length;) {
    const tag = view.getUint32(offset, true);
    const end = offset + 8 + view.getUint32(offset + 4, true);
    for (let at = offset + 8; tag === recordsStep && at < end;) {
      const length = view.getUint32(at, true);
      records.set(view.getUint32(at + 8, true), steps.subarray(at, at + length));
      at += length;
    }
    offset = Math.ceil(end / 8) * 8;
  }
  return records;
}

// What the native run did, in order: records as they came to the core, and frames with the digest of what they drew.
function nativeRun(table, name, page, work) {
  const { entries, done } = linesOf(page);
  const compiled = compileScenario(table, entries, createAgent);
  const theme = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  const place = [theme.themes.findIndex((one) => one.theme === matrix[0]), theme.axes.modes.indexOf(matrix[1]), theme.axes.densities.indexOf(matrix[2])];
  const folder = join(work, name);
  mkdirSync(folder);
  writeFileSync(join(folder, 'steps.bin'), compiled.steps);
  const run = spawnSync(runner, [join(folder, 'steps.bin'), folder, ...place.map(String)], { encoding: 'utf8' });
  if (run.status !== 0) throw new Error(`${name}: the runner ended with ${run.status}: ${run.stderr.slice(0, 400)}`);
  const checker = new Checker({ table, names: compiled.names, out: folder, matrix: matrix.join('-'), name, goldens: folder, density: '', update: false, tolerance: 0 });
  compiled.checks.forEach((check, index) => checker.run({ ...check, index }, parseResult(readFileSync(join(folder, `check-${index}.txt`), 'utf8'))));
  const failures = [...refusalFailures(runner, compiled.messages), ...checker.failures];
  if (failures.length) throw new Error(`${name}: ${failures.join('\n')}`);
  const records = recordsOf(compiled.steps);
  const actionOf = (sequence) => done[compiled.lines[sequence]];
  return parseSession(table, readFileSync(join(folder, 'replay.log'))).entries.flatMap(({ kind, body }) => {
    const view = new DataView(body.buffer, body.byteOffset, body.byteLength);
    if (kind === entry.input) return [{ records: [body], action: actionOf(view.getUint32(8, true)) }];
    if (kind === entry.frame) return [{ digest: view.getBigUint64(0, true) }];
    if (kind !== entry.message) return [];
    const first = view.getUint32(4, true);
    const sequences = Array.from({ length: view.getUint32(8, true) }, (_, index) => first + index);
    return [{ records: sequences.map((sequence) => records.get(sequence)), action: actionOf(first) }];
  });
}

const noop = () => {};
const driver = { createPipeline: noop, writeAtlas: noop, writeViewport: noop, draw: noop, writeAtlasTile: noop, writePicture: noop, forgetPicture: noop };

function loadStage() {
  const read = (...path) => readFileSync(join(stage, ...path));
  const compile = (bytes) => new WebAssembly.Module(metered(new Uint8Array(bytes)));
  const manifest = JSON.parse(read('catalogs', 'manifest.json'));
  const fonts = JSON.parse(read('fonts', 'fonts.json'));
  return {
    manifest,
    core: compile(read('jui.wasm')),
    packages: new Map(Object.entries(manifest.packages).map(([name, path]) => [name, compile(read('catalogs', basename(path)))])),
    fonts: fonts.families.noto.map((file) => [file, read('fonts', fonts.files[file])]),
  };
}

function startCore({ manifest, core, packages, fonts }) {
  const windows = createWindows(manifest.layout);
  const instance = new WebAssembly.Instance(core, windows.imports).exports;
  const counts = [instance.work_done];
  const state = { exports: instance, memory: windows.memory, gpu: {}, driver, post: noop, raf: noop };
  state.packages = { load(catalog) {
    const wanted = manifest.catalogs[catalog];
    const loaded = new WebAssembly.Instance(packages.get(wanted.package), { env: { ...instance, ...windows.imports.env } }).exports;
    const refused = instance.jui_web_package_register(wanted.slot, loaded[`${wanted.package}_package`]());
    if (refused !== 0) throw new Error(`package ${wanted.package} is refused: ${refused}; are the core and the packages of one build?`);
    counts.push(loaded.work_done);
    return { then: noop };
  } };
  instance.jui_web_start();
  runCommands(state);
  for (const [file, bytes] of fonts) {
    new Uint8Array(windows.memory.buffer, instance.jui_web_font_reserve(file, bytes.length), bytes.length).set(bytes);
    instance.jui_web_font_commit(file);
  }
  return { instance, state, memory: windows.memory, done: () => counts.map(({ value }) => value) };
}

function accept({ instance, state, memory }, records) {
  const room = instance.jui_web_inbox_capacity();
  let filled = 0;
  const send = () => {
    if (filled > 0) instance.jui_web_accept(filled);
    filled = 0;
    runCommands(state);
  };
  for (const record of records) {
    if (filled + record.length > room) send();
    new Uint8Array(memory.buffer, instance.jui_web_inbox() + filled, record.length).set(record);
    filled += record.length;
  }
  send();
}

function drawFrame({ instance, state }) {
  let answer;
  do {
    answer = instance.jui_web_frame();
    runCommands(state);
  } while (answer & again);
  return (BigInt(instance.jui_web_digest(1) >>> 0) << 32n) | BigInt(instance.jui_web_digest(0) >>> 0);
}

function workOf(name, ops, loaded) {
  const core = startCore(loaded);
  const dearest = new Map();
  let action;
  let before = core.done();
  ops.forEach((op, index) => {
    if (op.records) {
      action = op.action;
      accept(core, op.records);
      return;
    }
    if (drawFrame(core) !== op.digest) throw new Error(`${name}: frame ${index} is not the frame of the native run`);
    const now = core.done();
    const work = now.reduce((sum, count, at) => sum + ((count - (before[at] ?? 0)) >>> 0), 0);
    before = now;
    if (action) dearest.set(action, Math.max(dearest.get(action) ?? 0, work));
  });
  return dearest;
}

const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const loaded = loadStage();
const work = mkdtempSync(join(tmpdir(), 'jui-work-'));
const numbers = {};
try {
  for (const [name, page] of Object.entries(pages)) {
    const dearest = workOf(name, nativeRun(table, name, page, work), loaded);
    for (const action of Object.keys(page.actions)) {
      if (!dearest.has(action)) throw new Error(`${name}: no frame shows ${action}`);
      numbers[`work_${name}_${action}`] = Math.round(dearest.get(action) / million * 1000) / 1000;
    }
  }
} finally {
  rmSync(work, { recursive: true });
}
writeFileSync(out, `${JSON.stringify({ target: 'work', ...numbers }, null, 2)}\n`);
console.log(readFileSync(out, 'utf8'));
