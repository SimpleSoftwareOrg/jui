import { execFile, spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { actionMessage, parseResult } from '../js/check.mjs';
import { compileScenario } from '../js/compile.mjs';
import { notToldYet, readFindings } from '../js/invariants.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';

export function matrixIds(root, entry) {
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  const [theme, mode, density] = entry.split('-');
  const ids = [matrix.themes.findIndex((each) => each.theme === theme), matrix.axes.modes.indexOf(mode), matrix.axes.densities.indexOf(density)];
  if (ids.some((id) => id < 0)) throw new Error(`unknown matrix entry ${entry}`);
  return ids;
}

function componentTypes(messages) {
  const types = new Map();
  for (const message of messages) {
    for (const component of message.updateComponents?.components ?? []) types.set(component.id, component.component);
  }
  return types;
}

function prepared(context, lines) {
  const messages = lines.filter((line) => line.version !== undefined);
  const keep = (list) => {
    messages.push(...list);
    return list;
  };
  const recording = (screen) => {
    const agent = createAgent(screen);
    return { start: () => keep(agent.start()), act: (action) => keep(agent.act(action)) };
  };
  const compiled = compileScenario(context.table, lines.map((value, index) => ({ line: index + 1, value })), recording);
  rmSync(context.out, { recursive: true, force: true });
  mkdirSync(context.out, { recursive: true });
  writeFileSync(join(context.out, 'steps.bin'), compiled.steps);
  return { compiled, messages, command: [join(context.out, 'steps.bin'), context.out, ...context.ids.map(String)] };
}

function collected(context, { compiled, messages }, { status, stderr }) {
  const results = compiled.checks.map((check, index) => {
    const file = join(context.out, `check-${index}.txt`);
    return existsSync(file) ? parseResult(readFileSync(file, 'utf8')) : null;
  });
  return runOf(context.table, { status, stderr: stderr.trim(), results, findings: readFindings(context.out), names: compiled.names, messages });
}

function timedOutRun(names = null) {
  return { status: null, stderr: 'timed out', results: [], findings: [], names, types: new Map(), actions: () => [], timedOut: true };
}

export function play(context, lines, timeout) {
  if (timeout !== undefined && timeout <= 0) return timedOutRun();
  const ready = prepared(context, lines);
  const run = spawnSync(context.runner, ready.command, { encoding: 'utf8', ...(timeout !== undefined ? { timeout: Math.ceil(timeout) } : {}) });
  if (run.error?.code === 'ETIMEDOUT') return timedOutRun(ready.compiled.names);
  if (run.error) throw new Error(`the runner did not start: ${run.error.message}`);
  return collected(context, ready, run);
}

// As play, with the runner beside others: for a sweep that plays many pages at once.
export function playBeside(context, lines) {
  const ready = prepared(context, lines);
  return new Promise((done, failed) => {
    execFile(context.runner, ready.command, { encoding: 'utf8', maxBuffer: 1 << 26 }, (error, stdout, stderr) => {
      if (error && typeof error.code !== 'number' && !error.signal) return failed(new Error(`the runner did not start: ${error.message}`));
      try {
        done(collected(context, ready, { status: error ? error.code ?? error.signal : 0, stderr }));
      } catch (caught) {
        failed(caught);
      }
    });
  });
}

export function runOf(table, { status, stderr, results, findings, names, messages }) {
  const types = componentTypes(messages);
  const typed = findings.filter((finding) => !notToldYet(finding, names, messages)).map((finding) => {
    const component = names.components[finding.slot]?.componentId ?? null;
    return { ...finding, component, type: types.get(component) ?? null };
  });
  const actions = (result) => (result?.actions ?? []).map((bytes) => {
    const { name, surfaceId, sourceComponentId, context: given } = actionMessage(table, names, bytes).action;
    return { name, surfaceId, sourceComponentId, context: given };
  });
  return { status, stderr, results, findings: typed, names, types, actions };
}
