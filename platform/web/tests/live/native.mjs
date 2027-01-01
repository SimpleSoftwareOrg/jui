// The native run of a live scenario, and the plan its page plays.
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { createAgent } from '../../../../demo/agent/agent.mjs';
import { compileScenario, readScenario } from '../../../../tools/scenario/js/compile.mjs';
import { parseResult } from '../../../../tools/scenario/js/check.mjs';
import { parseRest } from '../../../../tools/scenario/js/rest.mjs';
import { root, stage, runner, headerBytes, entryBytes, inputEntry, recordHeader, tapSequence, table, webkit, touch, core, ownClock } from './config.mjs';

export function liveTheme(path) {
  const header = readScenario(path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const [theme, mode, density] = (header.matrix?.[0] ?? 'ant-light-comfortable').split('-');
  return { theme, mode, density };
}

export function themeIds({ theme, mode, density }) {
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  return [matrix.themes.findIndex((entry) => entry.theme === theme), matrix.axes.modes.indexOf(mode), matrix.axes.densities.indexOf(density)];
}

function nativeSteps(log) {
  const view = new DataView(log.buffer, log.byteOffset, log.byteLength);
  const presses = [];
  const nodes = [];
  for (let offset = headerBytes; offset + entryBytes <= log.length;) {
    const [type, length] = [view.getUint32(offset, true), view.getUint32(offset + 4, true)];
    for (let at = offset + entryBytes; type === inputEntry && at + recordHeader <= offset + entryBytes + length;) {
      const size = view.getUint32(at, true);
      if (size < recordHeader) break;
      const stepped = view.getUint32(at + 8, true) >= tapSequence;
      if (stepped && view.getUint32(at + 4, true) === table.kinds.a11y_action.value) nodes.push(view.getUint32(at + 24, true));
      else if (stepped && view.getUint32(at + 24, true) === 1) presses.push([view.getInt32(at + 32, true), view.getInt32(at + 36, true)]);
      at += size;
    }
    offset += entryBytes + Math.ceil(length / 8) * 8;
  }
  return { taps: presses, nodes };
}

export function nativeRun(name, path, entries = readScenario(path), whole = true) {
  const compiled = compileScenario(table, entries, createAgent, { finger: touch });
  const out = join(stage, 'live', name, 'native');
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'steps.bin'), compiled.steps);
  const run = spawnSync(runner, [join(out, 'steps.bin'), out, ...themeIds(liveTheme(path)).map(String)], { encoding: 'utf8' });
  if (run.status !== 0) throw new Error(`the native runner stopped (exit ${run.status}): ${run.stderr}`);
  const digests = compiled.checks.map((check, index) => parseResult(readFileSync(join(out, `check-${index}.txt`), 'utf8')).digest);
  const log = readFileSync(join(out, 'replay.log'));
  const found = nativeSteps(log);
  // The replay log is a ring: a long scenario's first presses have left it by the end. Each tap's press is then the last one of a run
  // that stops at its line. Such a run has lost its own first presses too and needs none of them.
  if (whole && found.taps.length < compiled.taps.length) {
    found.taps = compiled.taps.map((line) => nativeRun(`${name}.tap`, path, entries.filter((entry) => entry.line <= line), false).taps.at(-1));
  }
  const pointed = compiled.checks.map((check) => check.expect.cursor); // as the run's pointer leaves it, not only as the line says
  return { digests, pointed, ...found, log, rest: parseRest(readFileSync(join(out, 'rest.txt'), 'utf8')) };
}

// A timer the core starts on the first frame (a Toast's duration) then counts scenario time, not the time a loaded machine takes.
export const timedSteps = (steps) => steps.some((step) => step.frame !== undefined && step.time !== undefined);

export function planOf(name, path) {
  const entries = readScenario(path);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const agent = header.agent ? createAgent(header.agent) : null;
  const steps = [];
  let group = [];
  let lastActions = [];
  const flush = () => {
    if (!group.length) return;
    const file = `group-${steps.length}.jsonl`;
    writeFileSync(join(stage, 'live', name, file), `${group.map((message) => JSON.stringify(message)).join('\n')}\n`);
    steps.push({ messages: file });
    group = [];
  };
  for (const { line, value } of entries) {
    if (value.scenario) continue;
    if (value.version !== undefined) group.push(value);
    else if (value.agent !== undefined) group.push(...(value.agent === 'start' ? agent.start() : (value.actions ?? lastActions).flatMap((action) => agent.act(action))));
    else {
      flush();
      if (value.expect) lastActions = value.expect.actions ?? [];
      steps.push({ line, ...value });
    }
  }
  flush();
  const { theme, density } = liveTheme(path);
  const late = header.packages === 'late';
  const timed = !ownClock && timedSteps(steps); // the page holds no clock of its own when it has the test's
  writeFileSync(join(stage, 'live', name, 'plan.json'), JSON.stringify({ theme, density, page: header.page === true, browser: header.browser === true, late, timed, expectAdapter: webkit ? '' : 'swiftshader', renderIn: webkit ? 'auto' : process.env.LIVE_RENDER_MAIN ? 'main' : 'worker', ...(core === 'recording' && { replay: 'replay-sink', recordingCore: '../../jui.recording.wasm' }), protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl', core: '../../jui.wasm',
    layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  return steps;
}
