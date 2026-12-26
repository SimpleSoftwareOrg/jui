// tools/scenario/explore/large.mjs, rule large_text_floats (#1987): large text on a small phone leaves what floats readable. A Toast, a chart hint,
// a Tooltip, a Popover and a Dialog open in windows 320 and 360 px wide at 150 and 200 % text, each from the opening of a scenario. Every text
// of the component is drawn with at least one whole word, inside the window, and no two of the texts that the opening drew overlap. A chart's
// hint draws at least one row with its series and its number.
//
// RUNNER=... node large.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR]
// Known faults stand in `known` below with their issue; one that no longer happens fails too. The last line says how many openings were
// judged. Exits 1 on a finding.
import { mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { playBeside } from './play.mjs';
import { pool } from './reach.mjs';
import { argumentsOf } from './swipe.mjs';
import { contextOf } from './twins.mjs';
import { tellStale } from './stale.mjs';

const widths = [320, 360];
const scales = [150, 200];
const height = 640;
const bodyLine = 20;
const leastLetter = 0.3;
const overlapSlack = 1;
const known = [{ issue: 1988, covers: ({ name }) => name === 'chart' }];

const components = (lines) => lines.flatMap((line) => line.updateComponents?.components ?? []);
const textsOf = (lines, ids, keys) => components(lines).filter(({ id }) => ids.includes(id)).flatMap((each) => keys.flatMap((key) => (typeof each[key] === 'string' ? [each[key]] : [])));

// Each case: the scenario whose page it takes, what is closed at first, what opens it, and the texts that then float.
export const cases = [
  { name: 'toast', file: 'overlay_toast_large', flag: '/toast', texts: (lines) => textsOf(lines, ['toast'], ['message', 'actionLabel']) },
  { name: 'tooltip', file: 'tooltip_long', press: 'save', pointer: 'move', texts: (lines) => textsOf(lines, ['tip'], ['text']) },
  { name: 'popover', file: 'overlay_popover_press', flag: '/pop', texts: (lines) => textsOf(lines, ['pop_first', 'pop_more'], ['text']) },
  { name: 'dialog', file: 'double_click_dialog', flag: '/open', texts: (lines) => textsOf(lines, ['dialog', 'yes_t'], ['title', 'text']) },
  { name: 'chart', file: 'chart_hover_narrow', press: 'line', pointer: 'tap', rows: true, texts: (lines) => textsOf(lines, ['lBar', 'lKitchen', 'lTickets'], ['label']) },
];

export function drawnTexts(result) {
  return result.draws.map((line) => line.split(' ')).filter(([kind, , , , , , , hex]) => kind === '2' && hex !== '-').map((words) => {
    const [, left, top, width, tall] = words.map(Number);
    return { left: left | 0, top: top | 0, width, tall, text: Buffer.from(words[7], 'hex').toString() };
  });
}

// `whole`: the drawn text is the text, or a beginning of it that holds its first word, in a box that a word of it fits into.
function whole(draw, text, line) {
  const start = draw.text.replace(/\s*…$/, '');
  const words = text.split(' ');
  const shortest = Math.min(...words.map((word) => word.length));
  const enough = start === text || (text.startsWith(start) && start.startsWith(words[0]) && ' '.includes(text[start.length] ?? ''));
  return enough && draw.width >= shortest * leastLetter * line;
}

const sameRow = (one, other) => one.top < other.top + other.tall && other.top < one.top + one.tall;
const across = (one, other) => Math.min(one.left + one.width, other.left + other.width) - Math.max(one.left, other.left);
const down = (one, other) => Math.min(one.top + one.tall, other.top + other.tall) - Math.max(one.top, other.top);

export function judge({ texts, rows = false }, drawn, { width, line }) {
  const inside = drawn.filter((draw) => draw.left >= 0 && draw.left + draw.width <= width);
  const named = (text) => inside.find((draw) => whole(draw, text, line));
  const problems = [];
  if (rows) {
    const numbers = inside.filter((draw) => /^\d[\d., ]*[k%]?$/.test(draw.text));
    if (!texts.some((text) => named(text) && numbers.some((number) => sameRow(number, named(text))))) problems.push('no row with its series and its number');
  } else {
    for (const text of texts) if (!named(text)) problems.push(`"${text}" is not drawn with a whole word inside the window`);
  }
  drawn.forEach((one, index) => drawn.slice(index + 1).forEach((other) => {
    if (across(one, other) > overlapSlack && down(one, other) > overlapSlack) problems.push(`"${one.text}" and "${other.text}" overlap`);
  }));
  return problems;
}

// The lines of the page at this width and scale, closed: the scenario's messages with the flag of the case off.
function page(root, each, width, scale, matrix) {
  const file = readFileSync(join(root, `scenarios/packages/${each.file}.jsonl`), 'utf8');
  const all = file.split('\n').filter((line) => line.startsWith('{')).map((line) => JSON.parse(line));
  const messages = all.filter((line) => line.version);
  const sent = messages.slice(0, messages.findIndex((line) => line.updateComponents) + 1).map((line) => {
    const value = line.updateDataModel?.value;
    return value && each.flag ? { ...line, updateDataModel: { ...line.updateDataModel, value: { ...value, [each.flag.slice(1)]: false } } } : line;
  });
  return [{ scenario: { title: each.name, matrix: [matrix], pointer: 'touch' } }, { viewport: [width, height] }, { preferences: { textScale: scale, motion: 'reduced' } }, ...sent, { expect: {} }];
}

function opening(each, result, names) {
  if (each.flag) return [{ version: '1.0', updateDataModel: { surfaceId: 'main', path: each.flag, value: true } }];
  const slot = names.components.findIndex((component) => component?.componentId === each.press);
  const [, , left, top, width, tall] = result.places.find(([own]) => own === slot);
  const point = [left + Math.floor(width / 2), top + Math.floor(tall / 2)];
  if (each.pointer === 'move') return [{ pointer: ['move', ...point] }, { frame: 1766000002000, time: 2000000 }];
  return [{ pointer: ['down', ...point] }, { pointer: ['up', ...point] }];
}

async function floating(context, each, width, scale, matrix) {
  const closed = page(context.root, each, width, scale, matrix);
  const before = await playBeside(context, closed);
  const after = await playBeside(context, [...closed, ...opening(each, before.results[0], before.names), { expect: {} }]);
  const there = drawnTexts(before.results[0]).map((draw) => JSON.stringify(draw));
  return { drawn: drawnTexts(after.results.at(-1)).filter((draw) => !there.includes(JSON.stringify(draw))), texts: each.texts(closed) };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/large');
  mkdirSync(out, { recursive: true });
  const all = cases.flatMap((each) => widths.flatMap((width) => scales.map((scale) => ({ each, width, scale }))));
  const started = Date.now();
  const results = await pool(all, Number(options.jobs), async ({ each, width, scale }) => {
    const context = contextOf(root, { runner: process.env.RUNNER, out: join(out, `${each.name}-${width}-${scale}`), matrix: options.matrix });
    const { drawn, texts } = await floating(context, each, width, scale, options.matrix);
    const problems = judge({ texts, rows: each.rows }, drawn, { width, line: (bodyLine * scale) / 100 });
    return { name: each.name, place: `${width} px at ${scale} %`, problems };
  });
  const excused = new Set();
  let bad = 0;
  for (const { name, place, problems } of results) {
    const entry = problems.length > 0 && known.find(({ covers }) => covers({ name }));
    if (entry) excused.add(entry);
    else bad += problems.length > 0 ? 1 : 0;
    for (const problem of entry ? [] : problems) console.log(`${name} ${place}: large_text_floats: ${problem}`);
  }
  bad += tellStale(known.filter((entry) => !excused.has(entry)).map((entry) => `large.mjs: the known fault of #${entry.issue} excuses nothing, take it out`));
  console.log(`large_text_floats: ${results.length} openings judged, ${excused.size} known fault(s); ${bad} fail, ${((Date.now() - started) / 1000).toFixed(1)} s`);
  process.exit(bad > 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`large_text_floats: ${error.message}`);
    process.exit(2);
  });
}
