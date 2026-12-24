// tools/scenario/explore/ux.mjs (#280): the tool surface an LLM agent explores JUI with, over the runner's stepping mode (#279). It keeps no
// process between calls: a session is a directory (ux_session.mjs) and every call replays it, in about a second. The agent finds, code
// checks: a finding is saved only as a scenario that replays three times natively, with a class and a proposed check (ux_finding.mjs),
// and nothing it says fails CI. AGENT.md is the agent's guide; docs/scenarios.md ("LLM exploration") the reference.
//
// RUNNER=... node tools/scenario/explore/ux.mjs COMMAND ...      (run with no arguments for the usage)
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { isAbsolute, join, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import { encodePng, readPpm } from '../js/png.mjs';
import { NONE } from '../js/records.mjs';
import { opening, signature } from './explore.mjs';
import { wallOf } from './stepper.mjs';
import { hoverLines, hoverReport } from './ux_hover.mjs';
import { checkKinds, checkRefusal, classIds, findingFiles, recordOf, saveFinding, verifyFinding } from './ux_finding.mjs';
import { Replay, Session, digestList, findingLines, lastTime, root, timed } from './ux_session.mjs';
import { diffTrees, drawLine, nodeLine, renderTree, subtreeOf } from './ux_tree.mjs';

const usage = `usage: RUNNER=runner node tools/scenario/explore/ux.mjs COMMAND
  start DIR --start SCREEN|AREA|SCENARIO.jsonl [--charter FILE] [--viewport 390x844] [--scale 2] [--text-scale 150]
        [--pointer touch] [--device phone] [--matrix ENTRY]      a new session: the tree and the opening's violations
  step DIR 'LINE' ['LINE' ...]        scenario lines (time added); {"tap": "HANDLE"} taps a node of the tree, "hold": ms makes it long;
                                      {"hover": "HANDLE", "at": [x%, y%]} rests the mouse on it, {"leave": true} takes it away
  tree DIR [--depth N] [--width N] [--all]      the semantics tree now
  shot DIR [--region x,y,w,h] [--out FILE.png]  the CPU raster of the frame now
  facts DIR HANDLE                    rect, hit area, draws, colours and a11y entry of one node
  save DIR --title T --class C --rationale R [--check TEXT --kind ${checkKinds.join('|')}] [--node HANDLE] [--out DIR]
  verify FILE...                      replays each saved finding three times
  signature FILE...  |  dedupe FILE|DIR...      the signatures, and the findings grouped by them
  charter FILE                        the charter as the agent reads it`;
const valueOptions = ['start', 'charter', 'viewport', 'scale', 'text-scale', 'pointer', 'device', 'matrix', 'depth', 'width', 'region', 'out', 'title',
  'class', 'rationale', 'check', 'kind', 'node'];
const flagOptions = ['all'];
const holdMicroseconds = 16000;

function parse(list) {
  const options = { positional: [] };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index];
    const key = word.startsWith('--') ? word.slice(2) : null;
    if (key && flagOptions.includes(key)) options[key] = true;
    else if (key && valueOptions.includes(key)) options[key] = list[++index];
    else if (key) throw new Error(`${word}: unknown option\n${usage}`);
    else options.positional.push(word);
  }
  return options;
}

function readCharter(file) {
  const path = isAbsolute(file) || existsSync(file) ? file : join(root, file);
  return { ...JSON.parse(readFileSync(path, 'utf8')), file: path };
}

function charterLines(charter) {
  const classes = JSON.parse(readFileSync(join(root, 'tools/scenario/explore/charters/classes.json'), 'utf8')).classes;
  const lines = [`charter ${charter.id}: ${charter.title}`, `persona: ${charter.persona}`, `focus: ${charter.focus}`, `start: ${charter.start.join(', ')}`];
  lines.push(`variant: ${Object.entries(charter.variant ?? {}).map(([key, value]) => `${key} ${value}`).join(', ') || 'default'}`);
  lines.push('look for (class: examples):');
  for (const id of charter.checklist) {
    const each = classes.find((entry) => entry.id === id);
    lines.push(`  ${id}: ${each ? `${each.name}; ${each.examples}` : '(unknown class)'}`);
  }
  lines.push('already checked by code, do not report:');
  for (const each of classes.filter((entry) => entry.covered.length)) lines.push(`  ${each.id}: ${each.covered.join(', ')}`);
  lines.push(`not a bug: ${charter.notABug.length ? '' : 'nothing yet'}`);
  for (const entry of charter.notABug) lines.push(`  ${entry.signature ?? ''} ${entry.what}: ${entry.reason}`);
  return lines;
}

function viewportOf(lines, fallback) {
  return lines.findLast((line) => line.viewport)?.viewport?.slice(0, 2) ?? fallback;
}

function textScaleOf(lines) {
  return lines.findLast((line) => line.preferences?.textScale !== undefined)?.preferences.textScale;
}

function deviceScaleOf(lines) {
  return lines.findLast((line) => line.viewport)?.viewport?.[2] ?? 1;
}

async function start(directory, options) {
  if (existsSync(join(directory, 'meta.json'))) throw new Error(`${directory}: a session is already here; start in a new directory`);
  const charter = options.charter ? readCharter(options.charter) : null;
  const preset = charter?.variant ?? {};
  const variant = {
    viewport: options.viewport ?? preset.viewport ?? '390x844', scale: Number(options.scale ?? preset.scale ?? 1), textScale: Number(options['text-scale'] ?? preset.textScale ?? 100),
    pointer: options.pointer ?? preset.pointer ?? 'mouse', device: options.device ?? preset.device ?? null, matrix: options.matrix ?? preset.matrix ?? 'ant-light-comfortable',
  };
  const startAt = options.start ?? charter?.start?.[0];
  if (!startAt) throw new Error(`start: --start or a charter with a start is needed\n${usage}`);
  const startName = startAt.endsWith('.jsonl') && !existsSync(startAt) ? join(root, startAt) : startAt;
  const open = opening({ ...variant, start: startName, seed: 0, given: { viewport: Boolean(options.viewport), scale: options.scale !== undefined } });
  Object.assign(variant, { viewport: open.variant.viewport.join('x'), scale: open.variant.scale ?? variant.scale, textScale: textScaleOf(open.lines) ?? variant.textScale });
  const { explore, motion, ...kept } = open.header; // reduced motion: whoever judges one picture sees where the page ends up, not a colour on its way
  const ux = { charter: charter?.id ?? null, start: startAt, viewport: variant.viewport, scale: variant.scale, textScale: variant.textScale, pointer: variant.pointer, device: variant.device };
  const header = { ...kept, title: '', matrix: [variant.matrix], ...(variant.device ? { device: variant.device } : {}) };
  const lines = timed(open.lines, 0);
  const meta = { header, ux, matrix: variant.matrix, viewport: open.variant.viewport, digests: [], background: [], steps: 0 };
  const session = Session.create(directory, meta, lines);
  const replay = new Replay(session);
  replay.plan(lines);
  const at = await replay.advance(lines);
  const warnings = await replay.close();
  Object.assign(session.meta, { digests: digestList(at.results), background: at.run.findings.map(signature) });
  session.save();
  const out = charter ? [...charterLines(charter), ''] : [];
  out.push(`session ${directory}: ${startAt}, ${variant.matrix}, viewport ${meta.viewport.join('x')}, scale ${variant.scale}, text ${variant.textScale} %, ${variant.pointer}${variant.device ? `, ${variant.device}` : ''}`);
  out.push(...treeLines(at.tree, meta.viewport, {}), ...violationLines(at.run, [], replay), ...warnings);
  return out;
}

function treeLines(tree, viewport, options) {
  const lines = renderTree(tree, viewport, { depth: Number(options.depth ?? 12), width: Number(options.width ?? 30), all: Boolean(options.all) });
  const focus = tree.focusHandle ? `focus: #${tree.focusHandle}` : 'focus: none';
  const caret = tree.result?.caret ? `, editing, caret ${tree.result.caret.join(',')}, selection ${tree.result.edit?.selection?.join('-')}` : '';
  return [...lines, `${focus}${caret}`];
}

function violationLines(run, background, replay) {
  const lines = findingLines(run, background, (frame) => replay.picture(frame));
  return lines.length ? lines : ['violations: none'];
}

function placeOf(result, node) {
  const place = (result?.places ?? []).find(([slot, item, , , width, height, hidden]) => slot === node.slot && item === node.item && !hidden && width > 0 && height > 0);
  return place ? place.slice(2, 6) : node.rect;
}

function expandTaps(lines, tree, scale, clock) {
  let now = clock;
  return lines.flatMap((line) => {
    if (typeof line.tap !== 'string') return [line];
    const node = tree.byHandle.get(line.tap.replace(/^#/, ''));
    if (!node) {
      if (line.tap.startsWith('#') || /[[~@]/.test(line.tap)) throw new Error(`tap: no node #${line.tap.replace(/^#/, '')} in the tree now`);
      return [line];
    }
    const [left, top, width, height] = placeOf(tree.result, node);
    const point = [Math.round((left + width / 2) * scale), Math.round((top + height / 2) * scale)];
    const down = { pointer: ['down', ...point], ...(line.time ? { time: line.time } : {}) };
    const up = { pointer: ['up', ...point] };
    if (!line.hold) return [down, { ...up, hold: holdMicroseconds }];
    return [down, { frame: now += line.hold, hold: Math.round(line.hold * 1000) }, up];
  });
}

function stepLines(given, before, session) {
  const parsed = given.flatMap((text) => text.split('\n').filter((line) => line.trim())).map((text) => {
    try {
      return JSON.parse(text);
    } catch (error) {
      throw new Error(`not a JSON line: ${text}: ${error.message}`);
    }
  });
  if (!parsed.length) throw new Error(`step: no lines\n${usage}`);
  const scale = deviceScaleOf(session.lines);
  const tapped = expandTaps(parsed.filter((line) => line.expect === undefined), before.tree, scale, wallOf(session.lines));
  const place = { placeOf, viewport: viewportOf(session.lines, session.meta.viewport) };
  return timed(tapped.flatMap((line) => hoverLines(line, before.tree, scale, place)), lastTime(session.lines));
}

function dataText(entry) {
  if (!entry || entry.kind === 'absent') return 'absent';
  if (entry.kind === 'string') return JSON.stringify(entry.value === '-' ? '' : Buffer.from(entry.value, 'hex').toString('utf8'));
  if (entry.kind === 'object') return `{${entry.value} keys}`;
  if (entry.kind === 'array') return `[${entry.value} items]`;
  return entry.value ?? entry.kind;
}

function dataLines(before, after) {
  const changes = Object.keys(after.data).filter((path) => dataText(before.data[path]) !== dataText(after.data[path]));
  return changes.length ? [`data: ${changes.map((path) => `${path} ${dataText(before.data[path])} → ${dataText(after.data[path])}`).join('; ')}`] : ['data: no change'];
}

function actionLines(actions) {
  if (!actions.length) return ['actions: none'];
  return actions.map((action) => `action ${action.name} from #${action.sourceComponentId}${Object.keys(action.context ?? {}).length ? ` context ${JSON.stringify(action.context)}` : ''}`);
}

async function step(directory, options) {
  const session = new Session(directory);
  const replay = new Replay(session);
  replay.plan(session.lines);
  const before = await replay.advance(session.lines);
  const drift = JSON.stringify(digestList(before.results)) !== JSON.stringify(session.meta.digests);
  const added = stepLines(options.positional, before, session);
  const next = [...session.lines, ...added, { expect: {} }];
  let after = await replay.advance(next);
  const findings = [...after.run.findings];
  const hovers = hoverReport([...added, { expect: {} }], after.results, replay.stepper);
  const actions = after.run.actions(after.result);
  const digests = digestList(after.results);
  if (actions.length && session.meta.header.agent) {
    next.push({ agent: 'respond', actions }, { expect: {} });
    after = await replay.advance(next);
    findings.push(...after.run.findings);
    digests.push(...digestList(after.results));
  }
  const warnings = await replay.close();
  session.lines = next;
  session.meta.digests.push(...digests);
  session.meta.steps += 1;
  session.save();
  const viewport = viewportOf(next, session.meta.viewport);
  const out = [`step ${session.meta.steps}: ${added.length} input line${added.length === 1 ? '' : 's'}${actions.length && session.meta.header.agent ? ', then the agent answered' : ''}`];
  if (drift) out.push('warning: the session no longer replays with the digests it was explored with (the runner changed?)');
  out.push(...hovers, ...actionLines(actions), ...dataLines(before.result, after.result));
  if (before.tree.focusHandle !== after.tree.focusHandle) out.push(`focus: ${before.tree.focusHandle ? `#${before.tree.focusHandle}` : 'none'} → ${after.tree.focusHandle ? `#${after.tree.focusHandle}` : 'none'}`);
  if (after.result.caret) out.push(`editing: caret ${after.result.caret.join(',')}, selection ${after.result.edit?.selection?.join('-')}`);
  out.push(...diffTrees(before.tree, after.tree, viewport), ...violationLines({ ...after.run, findings }, session.meta.background, replay), ...warnings);
  return out;
}

async function current(directory, golden) {
  const session = new Session(directory);
  const replay = new Replay(session);
  const lines = golden ? session.lines.map((line, index) => (index === session.lines.length - 1 ? { expect: { ...line.expect, golden: 'ux' } } : line)) : session.lines;
  replay.plan(lines);
  const at = await replay.advance(lines);
  const warnings = await replay.close();
  for (const warning of warnings) console.error(warning);
  const image = golden ? join(replay.context.out, `check-${at.results.length - 1}.ppm`) : null;
  return { session, replay, at, image: image && existsSync(image) ? readPpm(readFileSync(image)) : null, viewport: viewportOf(session.lines, session.meta.viewport) };
}

function crop(image, region, factor) {
  const [left, top, width, height] = region.map((value) => Math.round(value * factor));
  const right = Math.min(image.width, left + width);
  const bottom = Math.min(image.height, top + height);
  const [across, down] = [Math.max(0, right - Math.max(0, left)), Math.max(0, bottom - Math.max(0, top))];
  const rgb = Buffer.alloc(across * down * 3);
  for (let row = 0; row < down; row += 1) {
    const from = ((Math.max(0, top) + row) * image.width + Math.max(0, left)) * 3;
    image.rgb.copy(rgb, row * across * 3, from, from + across * 3);
  }
  return { width: across, height: down, rgb };
}

async function shot(directory, options) {
  const { session, image, viewport } = await current(directory, true);
  if (!image) throw new Error('shot: the runner wrote no image');
  const factor = image.width / viewport[0];
  const region = options.region ? options.region.split(',').map(Number) : null;
  const picture = region ? crop(image, region, factor) : image;
  const out = options.out ?? session.shotPath(`step-${session.meta.steps}${region ? `-${region.join('_')}` : ''}.png`);
  writeFileSync(out, encodePng(picture));
  return [`shot ${resolve(out)}: ${picture.width}x${picture.height} device px (${factor} per CSS px)${region ? `, region ${region.join(',')}` : ''}`];
}

function colours(image, rect, factor) {
  if (!image) return 'no image';
  const counts = new Map();
  const [left, top, width, height] = rect.map((value) => Math.round(value * factor));
  for (let down = Math.max(0, top); down < Math.min(image.height, top + height); down += 1) {
    for (let across = Math.max(0, left); across < Math.min(image.width, left + width); across += 1) {
      const at = (down * image.width + across) * 3;
      const key = image.rgb.subarray(at, at + 3).toString('hex');
      counts.set(key, (counts.get(key) ?? 0) + 1);
    }
  }
  const total = [...counts.values()].reduce((sum, count) => sum + count, 0);
  return [...counts.entries()].sort((one, two) => two[1] - one[1]).slice(0, 3).map(([key, count]) => `#${key} ${Math.round((100 * count) / total)} %`).join(', ') || 'none';
}

async function facts(directory, options) {
  const handle = options.positional[0]?.replace(/^#/, '');
  if (!handle) throw new Error(`facts: a HANDLE from the tree\n${usage}`);
  const { at, image, viewport } = await current(directory, true);
  const { tree, result } = at;
  const node = tree.byHandle.get(handle);
  if (!node) throw new Error(`facts: no node #${handle} in the tree now`);
  const factor = image ? image.width / viewport[0] : 1;
  const out = [nodeLine(node, tree, viewport)];
  out.push(`component ${node.componentId ?? '-'} type ${node.type ?? '-'} item ${node.item === NONE ? '-' : node.item} a11y node ${node.index}`);
  out.push(`flags: ${[...node.flags].join(' ') || 'none'}; name ${JSON.stringify(node.own)}${node.fromContent ? ` (from content ${JSON.stringify(node.name)})` : ''}; value ${JSON.stringify(node.value)}; description ${JSON.stringify(node.description)}`);
  const places = result.places.filter(([slot, item]) => slot === node.slot && item === node.item);
  out.push(`hit areas: ${places.map(([, , left, top, width, height, hidden]) => `${left},${top} ${width}x${height}${hidden ? ' hidden' : ''}`).join('; ') || 'none'}`);
  out.push(`colours in its rect: ${colours(image, node.rect, factor)}`);
  const owned = subtreeOf(node);
  const draws = result.draws.map((draw, index) => ({ ...drawLine(draw, result.shifts[index] ?? [0, 0]), owner: result.owners[index] })).filter((draw) => owned.has(draw.owner));
  out.push(`draws (${draws.length}):`);
  for (const draw of draws.slice(0, 40)) out.push(`  ${draw.line}${draw.kind === 2 ? `; colours ${colours(image, draw.rect, factor)}` : ''}`);
  if (draws.length > 40) out.push(`  … ${draws.length - 40} more`);
  const rows = tree.rows.filter((row) => row.slot === node.slot);
  if (rows.length) out.push(`a11y rows: ${rows.length} (ux tree lists them)`);
  return out;
}

async function save(directory, options) {
  for (const key of ['title', 'class', 'rationale']) if (!options[key]) throw new Error(`save: --${key} is needed\n${usage}`);
  if (!classIds().includes(options.class)) throw new Error(`save: --class must be one of ${classIds().join(', ')}`);
  const kind = options.kind ?? (options.check ? 'predicate' : 'visual');
  if (!checkKinds.includes(kind)) throw new Error(`save: --kind must be one of ${checkKinds.join(', ')}`);
  const refusal = checkRefusal(kind, options.check);
  if (refusal) {
    process.exitCode = 1;
    return [`refused: ${refusal}; nothing written`];
  }
  const out = options.out ?? process.env.UX_OUT;
  if (!out) throw new Error('save: --out DIR or UX_OUT names the findings directory');
  const { session, replay, at } = await current(directory, false);
  session.tree = at.tree;
  const saved = saveFinding(session, { ...options, kind, out, messages: replay.stepper.messages });
  if (saved.refused) {
    process.exitCode = 1;
    return [`refused: ${saved.refused}; nothing written`];
  }
  return [`saved ${saved.path} (+ .json, .png): replays 3 times with the session's frames`, `signature ${saved.record.signature}`];
}

function verify(options) {
  const results = options.positional.map((file) => verifyFinding(file));
  const failed = results.filter((each) => each.reason);
  if (failed.length) process.exitCode = 1;
  return results.map((each) => (each.reason ? `refused ${each.file}: ${each.reason}` : `ok ${each.file}: replays 3 times, ${each.checks} checks, ${each.note}`));
}

function groups(options) {
  const records = findingFiles(options.positional).map((file) => ({ file, record: recordOf(file) })).filter((each) => each.record);
  const bySignature = new Map();
  for (const each of records) bySignature.set(each.record.signature, [...(bySignature.get(each.record.signature) ?? []), each.file]);
  return [...bySignature.entries()].map(([key, files]) => `${key}  ${files.length}: ${files.join(' ')}`);
}

async function main() {
  const [command, ...rest] = process.argv.slice(2);
  const options = parse(rest);
  const directory = options.positional.shift();
  const commands = {
    start: () => start(directory, options),
    step: () => step(directory, options),
    tree: async () => {
      const { at, viewport } = await current(directory, false);
      return treeLines(at.tree, viewport, options);
    },
    shot: () => shot(directory, options),
    facts: () => facts(directory, options),
    save: () => save(directory, options),
    verify: () => verify({ positional: [directory, ...options.positional] }),
    signature: () => [directory, ...options.positional].map((file) => `${recordOf(file)?.signature ?? '(not a finding)'}  ${file}`),
    dedupe: () => groups({ positional: [directory, ...options.positional] }),
    charter: () => charterLines(readCharter(directory)),
  };
  if (!commands[command] || !directory) throw new Error(usage);
  console.log((await commands[command]()).join('\n'));
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`ux: ${error.message}`);
    process.exit(2);
  });
}
