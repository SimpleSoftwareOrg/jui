import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { compileScenario, readScenario } from './compile.mjs';
import { inputLine, parseSession } from './from_replay.mjs';
import { KnownViolations, invariantDetail, readFindings, savePictures } from './invariants.mjs';
import { loadTable } from './records.mjs';
import { loadCatalogs } from './catalogs.mjs';
import { createAgent } from '../../../demo/agent/agent.mjs';

const none = 4294967295;
const kinds = { input: 1, message: 2 };
export const ringOptions = { touch: 1, phone: 2 };
const actionSent = 2;
const cadenceKnown = [{ rule: 'input_reflected', detail: actionSent, issue: 371 }];

function inputBefore(table, entries, index) {
  for (let at = index; at >= 0; at -= 1) {
    const entry = entries[at];
    if (entry?.kind === kinds.message) return 'an agent message';
    if (entry?.kind !== kinds.input) continue;
    const { time, ...line } = inputLine(table, entry.body);
    if (line.frame === undefined && line.record !== 'frame') return `${JSON.stringify(line)} at ${time} µs`;
  }
  return 'the start';
}

function sameInstance(one, other) {
  return one.rule === other.rule && one.slot === other.slot && one.item === other.item;
}

function gapsOf(out) {
  const path = join(out, 'ring.txt');
  if (!existsSync(path)) return [];
  return readFileSync(path, 'utf8').split('\n').filter((line) => line.startsWith('gap ')).map((line) => {
    const [, frame, entry, actual, recorded] = line.split(' ');
    return `frame ${frame} (ring entry ${entry}): digest ${actual}, the ring ${recorded}`;
  });
}

// Replays a ring (or a saved session) natively with ring_check and judges every invariant finding on the browser's frames: the scenario's
// `known` entries excuse one, and so do its `knownLive` entries (violations only a browser's cadence shows, which a native run never
// meets, so they are kept apart from `known`, whose stale entries fail natively); each other one says whether the native run of the
// scenario (nativeFindings) shows it too or only the browser's cadence does. cadenceKnown excuses a class in every scenario: a tap whose
// press and release reach the core before one frame sends its action with no frame between (#371), which any tap meets on a slow runner.
// Returns { status, gaps, failures, findings }.
export function checkRing({ table, ringCheck, session, compiled, header, out, ids, options = 0, nativeFindings = [] }) {
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'steps.bin'), compiled.steps);
  const run = spawnSync(ringCheck, [session, join(out, 'steps.bin'), out, ...ids.map(String), String(options)], { encoding: 'utf8' });
  const gaps = gapsOf(out);
  if (run.status !== 0 && run.status !== 3) return { status: run.status, gaps, findings: [], failures: [`ring_check stopped (exit ${run.status}): ${run.stderr.trim()}`] };
  const { entries } = parseSession(table, new Uint8Array(readFileSync(session)));
  const known = new KnownViolations({ known: [...(header.known ?? []), ...(header.knownLive ?? [])] });
  const findings = readFindings(out);
  if (findings.length) savePictures(out);
  const failures = gaps.length ? [`replay gap at ${gaps[0]}; ${gaps.length} frames differ`] : [];
  for (const finding of findings) {
    const id = compiled.names.components[finding.slot]?.componentId ?? (finding.slot === none ? '(no component)' : `slot ${finding.slot}`);
    if (known.excuse(finding, id) || cadenceKnown.some((each) => each.rule === finding.rule && each.detail === finding.detail)) continue;
    const text = finding.item === none ? id : `${id} item ${finding.item}`;
    const where = nativeFindings.some((native) => sameInstance(native, finding)) ? 'natively too' : 'only at browser cadence';
    const picture = finding.image ? `; see ${join(out, `invariant-${finding.frame}.png`)}` : '';
    failures.push(`browser frame ${finding.frame} (after ${inputBefore(table, entries, finding.cause)}): ${finding.rule}: ${text}: `
      + `${invariantDetail(finding)} (${where})${picture}`);
  }
  return { status: run.status, gaps, findings, failures };
}

function main() {
  const root = join(dirname(fileURLToPath(import.meta.url)), '../../..');
  const [session, scenario, ...flags] = process.argv.slice(2);
  if (!session || !scenario) throw new Error('usage: ring_check.mjs SESSION SCENARIO.jsonl [--matrix ENTRY] [--touch] [--native OUT]');
  const flag = (name) => (flags.includes(name) ? flags[flags.indexOf(name) + 1] : null);
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  const entries = readScenario(scenario);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  const [theme, mode, density] = (flag('--matrix') ?? header.matrix?.[0] ?? 'ant-light-comfortable').split('-');
  const ids = [matrix.themes.findIndex((each) => each.theme === theme), matrix.axes.modes.indexOf(mode), matrix.axes.densities.indexOf(density)];
  const out = process.env.OUT ?? join(root, 'buck-out/ring_check');
  const compiled = compileScenario(table, entries, createAgent);
  const native = flag('--native');
  const nativeFindings = native ? readFindings(native) : [];
  const ringCheck = process.env.RING_CHECK;
  if (!ringCheck) throw new Error('RING_CHECK: the ring_check binary (//tools/scenario:ring_check)');
  const options = flags.includes('--touch') ? ringOptions.touch : 0;
  const result = checkRing({ table, ringCheck, session, compiled, header, out, ids, options, nativeFindings });
  for (const failure of result.failures) console.log(failure);
  const frames = /frames (\d+)/.exec(existsSync(join(out, 'ring.txt')) ? readFileSync(join(out, 'ring.txt'), 'utf8') : '')?.[1] ?? 0;
  console.error(`ring_check: ${frames} frames, ${result.gaps.length} differ, ${result.findings.length} invariant findings, ${result.failures.length} failures`);
  process.exit(result.status === 0 || result.status === 3 ? (result.gaps.length ? 3 : result.failures.length ? 1 : 0) : 2);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  try {
    main();
  } catch (error) {
    console.error(`ring_check: ${error.message}`);
    process.exit(2);
  }
}
