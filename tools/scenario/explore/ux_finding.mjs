// Findings of the LLM explorer (#280): the scenario JSONL (every input with its "time"; the header holds the charter, the class, the
// rationale, the proposed check and the variant), the finding record JSON beside it and the PNG of the frame where it shows. A finding
// is written only when its scenario replays three times natively with the same frame digests and the same image of its last frame,
// and with the digests of the session it was found in. Signatures (class, check, component type, catalog) group duplicates.
import { spawnSync } from 'node:child_process';
import { existsSync, mkdirSync, readFileSync, readdirSync, statSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { encodePng, readPpm } from '../js/png.mjs';
import { play } from './play.mjs';
import { contextOf, hashOf, readLines, root, writeLines } from './ux_session.mjs';

export const checkKinds = ['rule', 'predicate', 'relation', 'expect', 'golden', 'visual'];
const replays = 3;

export function classIds() {
  return JSON.parse(readFileSync(join(root, 'tools/scenario/explore/charters/classes.json'), 'utf8')).classes.map((each) => each.id);
}

export function catalogOf(messages, componentId) {
  for (const message of messages) {
    const found = message.updateComponents?.components?.find((component) => component.id === componentId);
    const named = found?.['@catalogId'];
    if (named) return /\.jui\.([a-z]+)\./.exec(named)?.[1] ?? named;
  }
  return 'basic';
}

const expectDepth = 3;
const predicateName = /^([A-Za-z_][\w.]*):\s/;

function expectOf(text) {
  try {
    const parsed = JSON.parse(text);
    const expect = parsed?.expect ?? parsed;
    return expect && typeof expect === 'object' && !Array.isArray(expect) && Object.keys(expect).length ? expect : null;
  } catch {
    return null;
  }
}

function keyPaths(value, prefix, depth) {
  if (depth === expectDepth || !value || typeof value !== 'object' || Array.isArray(value) || !Object.keys(value).length) return [prefix];
  return Object.keys(value).sort().flatMap((key) => keyPaths(value[key], prefix ? `${prefix}.${key}` : key, depth + 1));
}

function checkName(kind, text) {
  if (kind === 'expect') {
    const expect = expectOf(text);
    return expect ? keyPaths(expect, '', 0).join('+') : null;
  }
  if (kind === 'predicate') return predicateName.exec(text)?.[1] ?? /^[A-Za-z_][\w.]*/.exec(text)?.[0];
  return ['rule', 'relation'].includes(kind) ? /^[A-Za-z_][\w.]*/.exec(text)?.[0] : null;
}

export function checkRefusal(kind, text) {
  if (kind === 'predicate' && !predicateName.test(text ?? '')) return 'a predicate check starts with its name: --check "name: what holds"';
  if (kind === 'expect' && !expectOf(text ?? '')) return `an expect check is a scenario line with keys: --check '{"expect": {"a11y": {"id": {"role": "button"}}}}'`;
  return null;
}

export function signatureOf(record) {
  const kind = record.check?.kind ?? 'visual';
  const named = checkName(kind, record.check?.text ?? '');
  return [record.class, named ? `${kind}:${named}` : kind, record.type ?? 'screen', record.catalog ?? 'basic'].join('|');
}

function filled(run, lines) {
  let check = 0;
  return lines.map((line) => {
    if (line.expect === undefined) return line;
    const actions = run.actions(run.results[check]).map(({ name, sourceComponentId }) => ({ name, sourceComponentId }));
    check += 1;
    return { expect: actions.length ? { actions } : {} };
  });
}

function framed(lines) {
  const last = lines.findLastIndex((line) => line.expect !== undefined);
  return lines.map((line, index) => (index === last ? { expect: { ...line.expect, golden: 'finding' } } : line));
}

export function replayThrice(context, lines) {
  const runs = [];
  for (let count = 0; count < replays; count += 1) {
    const run = play(context, framed(lines));
    const last = run.results.length - 1;
    const image = join(context.out, `check-${last}.ppm`);
    const picture = existsSync(image) ? readFileSync(image) : null;
    runs.push({ run, digests: run.results.map((result) => result?.digest ?? null), picture, imageHash: picture ? hashOf(picture) : null });
  }
  const [first] = runs;
  const reason = runs.map((each, index) => {
    if (each.run.status !== 0) return `replay ${index + 1}: the runner failed (${each.run.status}): ${each.run.stderr.split('\n')[0]}`;
    const at = each.digests.findIndex((digest, check) => digest === null || digest !== first.digests[check]);
    if (at >= 0 || each.digests.length !== first.digests.length) return `replay ${index + 1}: frame digest differs at check ${at}`;
    return each.imageHash !== first.imageHash ? `replay ${index + 1}: the image of the last frame differs` : null;
  }).find(Boolean) ?? null;
  return { reason, run: first.run, digests: first.digests, picture: first.picture, imageHash: first.imageHash };
}

function nextName(folder, stem) {
  let number = 1;
  while (existsSync(join(folder, `${stem}-${number}.jsonl`))) number += 1;
  return `${stem}-${number}`;
}

function buildOf() {
  return process.env.BUILD ?? spawnSync('git', ['-C', root, 'rev-parse', 'HEAD'], { encoding: 'utf8' }).stdout.trim();
}

function nodeNamed(tree, messages, handle) {
  const found = tree?.byHandle.get(handle);
  if (found) return found;
  const componentId = handle.replace(/\[\d+\]$/, '');
  for (const message of messages) {
    const component = message.updateComponents?.components?.find((each) => each.id === componentId);
    if (component) return { handle: componentId, componentId, type: component.component };
  }
  return null;
}

export function saveFinding(session, given) {
  const { meta } = session;
  const context = contextOf(meta.matrix, join(session.directory, 'save'));
  const header = { ...meta.header, title: given.title };
  const first = replayThrice(context, [{ scenario: header }, ...session.lines]);
  if (first.reason) return { refused: first.reason };
  const differs = meta.digests.findIndex((digest, check) => digest !== first.digests[check]);
  if (differs >= 0 || meta.digests.length !== first.digests.length) return { refused: `the replay differs from the explored session at check ${Math.max(differs, 0)}` };
  const node = given.node ? nodeNamed(session.tree, given.messages ?? [], given.node.replace(/^#/, '')) : null;
  if (given.node && !node) return { refused: `no node #${given.node.replace(/^#/, '')} in the last frame and no component of that id in the surface (ux tree DIR lists the handles)` };
  const record = {
    class: given.class, check: { kind: given.kind, text: given.check ?? '' }, type: node?.type ?? null, catalog: node ? catalogOf(given.messages ?? [], node.componentId) : null,
  };
  const ux = { ...meta.ux, class: given.class, rationale: given.rationale, check: record.check, node: node?.handle ?? null, frame: first.digests.length - 1 };
  const lines = filled(first.run, session.lines);
  const scenario = [{ scenario: { ...header, ux } }, ...lines];
  const checked = replayThrice(context, scenario);
  if (checked.reason) return { refused: `the written scenario: ${checked.reason}` };
  mkdirSync(given.out, { recursive: true });
  const name = nextName(given.out, `${given.class}-${(record.type ?? 'screen').toLowerCase()}`);
  writeLines(join(given.out, `${name}.jsonl`), scenario);
  writeFileSync(join(given.out, `${name}.png`), encodePng(readPpm(checked.picture)));
  const full = {
    name, title: given.title, ...record, rationale: given.rationale, node: ux.node, frame: ux.frame, charter: meta.ux.charter, variant: meta.ux,
    matrix: meta.matrix, scenario: `${name}.jsonl`, image: `${name}.png`, digests: checked.digests, imageHash: checked.imageHash, build: buildOf(), replays,
  };
  full.signature = signatureOf(full);
  writeFileSync(join(given.out, `${name}.json`), `${JSON.stringify(full, null, 1)}\n`);
  return { name, path: join(given.out, `${name}.jsonl`), record: full };
}

export function recordOf(file) {
  const json = file.replace(/\.jsonl$/, '.json');
  const stored = file.endsWith('.json') ? file : json;
  if (existsSync(stored)) {
    const record = JSON.parse(readFileSync(stored, 'utf8'));
    return { ...record, signature: signatureOf(record) };
  }
  const ux = readLines(file)[0]?.scenario?.ux;
  if (!ux) return null;
  const record = { name: basename(file, '.jsonl'), class: ux.class, check: ux.check, type: null, catalog: null };
  return { ...record, signature: signatureOf(record) };
}

export function verifyFinding(file) {
  const scenarioFile = file.endsWith('.json') ? file.replace(/\.json$/, '.jsonl') : file;
  const lines = readLines(scenarioFile);
  const header = lines[0]?.scenario ?? {};
  const context = contextOf(header.matrix?.[0] ?? 'ant-light-comfortable', join(process.env.OUT ?? join(root, 'buck-out/ux'), 'verify', basename(scenarioFile, '.jsonl')));
  const replayed = replayThrice(context, lines);
  if (replayed.reason) return { file: scenarioFile, reason: replayed.reason };
  const record = existsSync(scenarioFile.replace(/\.jsonl$/, '.json')) ? recordOf(scenarioFile) : null;
  const same = !record?.digests || JSON.stringify(record.digests) === JSON.stringify(replayed.digests);
  const note = same ? 'the frames it was saved with' : record.build === buildOf() ? null : 'other frames than when it was saved (another build)';
  if (!note) return { file: scenarioFile, reason: 'the frames differ from the record of the same build' };
  return { file: scenarioFile, reason: null, checks: replayed.digests.length, note };
}

export function findingFiles(paths) {
  const files = [];
  for (const path of paths) {
    if (statSync(path).isDirectory()) files.push(...readdirSync(path).filter((name) => name.endsWith('.jsonl')).sort().map((name) => join(path, name)));
    else files.push(path);
  }
  return files;
}
