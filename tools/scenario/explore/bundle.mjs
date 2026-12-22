// node tools/scenario/explore/bundle.mjs OUT [FINDING.jsonl | DIRECTORY]... (RUNNER=the linux runner): the findings bundle that
// site/findings.html reads (#281). For each finding scenario (scenarios/found/ by default, or the explore workflow's found directory) it
// replays the scenario, keeps the frame at the finding (the runner's CPU raster of the failing frame) and the frame before the last input
// (a golden capture of the scenario cut before that input), and writes OUT/findings.json with OUT/<name>.jsonl, <name>.before.png and
// <name>.at.png beside it. Each entry names the rule (the class), the component, the signature the explorer deduplicates on, the issues
// of its known entries, the explorer's charter (seed, generator, start, pointer) and the rule's text from docs/scenarios.md as the
// rationale. A finding of the LLM explorer (ux.mjs, #280: its header has `ux`) keeps its own rationale and proposed check, and the
// frame of its last check. BUILD names the commit (default git HEAD). Exit 1 when a scenario no longer shows any finding.
import { spawnSync } from 'node:child_process';
import { copyFileSync, existsSync, mkdirSync, readdirSync, readFileSync, statSync, writeFileSync } from 'node:fs';
import { basename, dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadTable } from '../js/records.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { encodePng, readPpm } from '../js/png.mjs';
import { matrixIds, play } from './play.mjs';
import { signature } from './explore.mjs';
import { recordOf } from './ux_finding.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '../../..');
const ruleLanes = { one_line: 'render', paint_semantics: 'render', contrast: 'render', clip: 'render' };

function rationales() {
  const text = readFileSync(join(root, 'docs/scenarios.md'), 'utf8');
  const rules = new Map();
  for (const match of text.matchAll(/^\| `([a-z_]+)` \| (.+) \|$/gm)) rules.set(match[1], match[2]);
  return rules;
}

function scenarioFiles(paths) {
  const files = [];
  for (const path of paths) {
    if (statSync(path).isDirectory()) files.push(...readdirSync(path).filter((name) => name.endsWith('.jsonl')).sort().map((name) => join(path, name)));
    else files.push(path);
  }
  return files;
}

function ppmToPng(from, to) {
  if (!existsSync(from)) return false;
  writeFileSync(to, encodePng(readPpm(readFileSync(from))));
  return true;
}

function lastInput(lines) {
  for (let index = lines.length - 1; index > 0; index -= 1) {
    const line = lines[index];
    if (line.expect === undefined && line.scenario === undefined) return index;
  }
  return lines.length;
}

function frameOf(work, lines, golden, file) {
  const run = play(work, [...lines, { expect: { golden } }]);
  return run.status === 0 ? ppmToPng(join(work.out, `check-${run.results.length - 1}.ppm`), file) : false;
}

function fixedOne(work, { file, name, header, lines, cut, out, rules }) {
  const rule = name.split('-')[0];
  const nowImage = frameOf(work, lines.slice(0, cut + 1), 'now', join(out, `${name}.at.png`));
  const beforeImage = frameOf(work, lines.slice(0, cut), 'before', join(out, `${name}.before.png`));
  copyFileSync(file, join(out, `${name}.jsonl`));
  const issues = [...(header.title ?? '').matchAll(/#(\d+)/g)].map((match) => Number(match[1]));
  return {
    name, status: 'fixed', title: header.title ?? '', rule, component: null, type: null, frame: null, detail: null, signature: null,
    lane: ruleLanes[rule] ?? 'core', issues, charter: header.explore ?? null, matrix: header.matrix?.[0] ?? 'ant-light-comfortable',
    rationale: rules.get(rule) ?? '', lastInput: lines[cut] ?? null, scenario: `${name}.jsonl`, before: beforeImage ? `${name}.before.png` : null,
    at: nowImage ? `${name}.at.png` : null,
  };
}

function llmOne(work, { file, name, header, lines, cut, out }) {
  const { ux } = header;
  const atImage = frameOf(work, lines, 'at', join(out, `${name}.at.png`));
  const beforeImage = frameOf(work, lines.slice(0, cut), 'before', join(out, `${name}.before.png`));
  copyFileSync(file, join(out, `${name}.jsonl`));
  const record = recordOf(file);
  return {
    name, status: 'open', source: 'llm', title: header.title ?? '', rule: ux.class, component: ux.node, type: record?.type ?? null, frame: ux.frame,
    detail: null, signature: record?.signature ?? null, lane: 'core', issues: (header.known ?? []).map((entry) => Number(entry.split('#')[1])).filter(Boolean),
    charter: ux, matrix: header.matrix?.[0] ?? 'ant-light-comfortable', rationale: ux.rationale ?? '', proposedCheck: `${ux.check?.kind ?? 'visual'}: ${ux.check?.text || 'visual review'}`,
    lastInput: lines[cut] ?? null, scenario: `${name}.jsonl`, before: beforeImage ? `${name}.before.png` : null, at: atImage ? `${name}.at.png` : null,
  };
}

function bundleOne(context, file, out, rules) {
  const lines = readFileSync(file, 'utf8').split('\n').filter((line) => line.trim()).map((line) => JSON.parse(line));
  const header = lines[0].scenario;
  const name = basename(file, '.jsonl');
  const ids = matrixIds(root, header.matrix?.[0] ?? 'ant-light-comfortable');
  const work = { ...context, ids, out: join(context.work, name) };
  if (header.ux) return llmOne(work, { file, name, header, lines, cut: lastInput(lines), out });
  const at = play(work, lines);
  const finding = at.findings.find((each) => each.image) ?? at.findings[0];
  const cut = lastInput(lines);
  if (!finding) return fixedOne(work, { file, name, header, lines, cut, out, rules });
  const atImage = ppmToPng(join(work.out, `invariant-${finding.frame}.ppm`), join(out, `${name}.at.png`));
  const before = play(work, [...lines.slice(0, cut), { expect: { golden: 'before' } }]);
  const check = before.results.length - 1;
  const beforeImage = ppmToPng(join(work.out, `check-${check}.ppm`), join(out, `${name}.before.png`));
  copyFileSync(file, join(out, `${name}.jsonl`));
  const issues = (header.known ?? []).map((entry) => Number(entry.split('#')[1])).filter(Boolean);
  return {
    name, status: 'open', title: header.title ?? '', rule: finding.rule, component: finding.component, type: finding.type, frame: finding.frame,
    detail: finding.detail, signature: signature(finding), lane: ruleLanes[finding.rule] ?? 'core', issues, charter: header.explore ?? null,
    matrix: header.matrix?.[0] ?? 'ant-light-comfortable', rationale: rules.get(finding.rule) ?? '', lastInput: lines[cut] ?? null,
    scenario: `${name}.jsonl`, before: beforeImage ? `${name}.before.png` : null, at: atImage ? `${name}.at.png` : null,
  };
}

function main() {
  const [out, ...given] = process.argv.slice(2);
  const runner = process.env.RUNNER;
  if (!out || !runner) {
    console.error('usage: RUNNER=runner node tools/scenario/explore/bundle.mjs OUT [FINDING.jsonl | DIRECTORY]...');
    process.exit(2);
  }
  mkdirSync(out, { recursive: true });
  const work = process.env.WORK ?? join(out, '.work');
  const context = { table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) }, runner, work };
  const rules = rationales();
  const findings = scenarioFiles(given.length ? given : [join(root, 'scenarios/found')]).map((file) => bundleOne(context, file, out, rules));
  const build = process.env.BUILD ?? spawnSync('git', ['-C', root, 'rev-parse', 'HEAD'], { encoding: 'utf8' }).stdout.trim();
  writeFileSync(join(out, 'findings.json'), `${JSON.stringify({ build, made: 'tools/scenario/explore/bundle.mjs', findings }, null, 1)}\n`);
  const broken = findings.filter((each) => each.error);
  for (const each of broken) console.error(`bundle: ${each.name}: ${each.error}`);
  console.log(`bundle: ${findings.length - broken.length} findings in ${out}`);
  process.exit(broken.length ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) main();
