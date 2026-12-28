// tools/scenario/explore/limits.mjs, rule nothing_lost (#588): a page that is too large says so. Pages of one kind (limits_pages.mjs: a
// chat, a list of cards, a long answer, a table) grow until something the agent sent is lost: a text that is drawn nowhere while the page is scrolled to its
// end, a text cut or folded into fewer lines than its letters need, a row with fewer cells than the others, a text no screen reader gets, a sort
// that sorts nothing, a refused message or record. A loss is a finding unless the page says it (a drawn note, `noteText`) and the agent is
// told which limit it met (an error, `limitText`). The messages go through the protocol first, as in a host; the core gets what is left.
//
// RUNNER=... node limits.mjs [--night] [--jobs N] [--out DIR] [--table FILE] [PAGE ...]     (default: every page, by phone and by desk)
// tools/scenario/limits.tsv lists where a page loses something today, with its issue. Each listed page is played at the listed size, where
// it must lose what the line says and no more, and at the size before, where it must not; a page that is not listed at its largest size. --night plays every size up to
// the first that loses, also at 200 % text, and then names the exact number. The last line says what was judged; nothing at all fails.
// A run over all pages also plays what the refusals advise (advice_works, limits_advice.mjs) and judges what they say (refusal_says, limits_refusals.mjs).
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { decodeRecord } from '../js/records.mjs';
import { isUndrawn } from '../js/refusals.mjs';
import { adviceOf, listsOf } from './limits_advice.mjs';
import { refusalsOf } from './limits_refusals.mjs';
import { pages } from './limits_pages.mjs';
import { pool } from './reach.mjs';
import { Stepper } from './stepper.mjs';
import { contextOf } from './twins.mjs';
import { tellStale } from './stale.mjs';

export const noteText = /\bnot shown\b|\bearlier lines? dropped\b|\bnot sorted or filtered\b/i;
export const limitText = /\bat most [\d,]+/i;
export const views = {
  phone: { viewport: [390, 844], scale: 100 },
  desk: { viewport: [1400, 1000], scale: 100 },
  phone_200: { viewport: [390, 844], scale: 200, night: true },
  desk_200: { viewport: [1400, 1000], scale: 200, night: true },
};
const letterArea = 40;
const pageShare = 0.8;
const batch = 24;
const batchesCap = 60;
const stepMicroseconds = 600000;
const pressMicroseconds = 100000;
const named = 3;
const drawText = 7;

function drawsOf(result) {
  return result.draws.map((line) => line.split(' ')).filter((words) => words[drawText] !== '-').map((words) => {
    const [, left, top, width, height] = words.map(Number);
    return { left, top, width, height, text: Buffer.from(words[drawText], 'hex').toString() };
  });
}

const listed = (kind, marks, total, what) => (marks.length === 0 ? [] : [{ kind, text: `${marks.length} of ${total} ${what}: ${marks.slice(0, named).join(', ')}${marks.length > named ? ' ...' : ''}` }]);
const countBy = (list, keyOf) => list.reduce((counts, each) => counts.set(keyOf(each), (counts.get(keyOf(each)) ?? 0) + 1), new Map());

function shortRows(page, drawn) {
  if (!page.cells) return [];
  const cells = new Map();
  for (const text of drawn.keys()) {
    const at = text.indexOf(page.cells);
    if (at > 0 && !noteText.test(text)) cells.set(text.slice(0, at), (cells.get(text.slice(0, at)) ?? 0) + 1);
  }
  const most = Math.max(0, ...cells.values());
  return [...cells].filter(([, count]) => count < most).map(([mark]) => mark);
}

// The rows that draw more cells than they tell a screen reader (#1405).
function untoldRows(page, drawn, results) {
  if (!page.cells || !page.spoken) return [];
  const markIn = (text) => text.slice(0, Math.max(0, text.indexOf(page.cells)));
  const told = countBy([...new Set(results.flatMap((result) => result.a11yRows.map(({ name }) => name)))], markIn);
  const painted = countBy([...drawn.keys()].filter((text) => markIn(text) && !noteText.test(text)), markIn);
  return [...painted].filter(([mark, count]) => told.has(mark) && count > told.get(mark)).map(([mark]) => mark);
}

// What a page of `texts` lost in a play: { refused: the protocol's errors, results: one per scroll position, errors: messages of error records }.
export function lossesOf(page, { refused, results, errors }) {
  const drawn = new Map(results.flatMap(drawsOf).map((draw) => [draw.text, draw]));
  const seen = new Set([...drawn.keys()].map((text) => text.slice(0, page.texts[0].mark.length)));
  // a component's name, and the names of the rows a grid tells
  const spoken = new Set(results.flatMap((result) => [...result.nodes.map(({ texts }) => texts[0].split(' ')[0]), ...result.a11yRows.map(({ name }) => (page.cells ? name.split(page.cells)[0] : name.split(' ')[0]))]));
  const whole = ({ text }) => drawn.has(text) && drawn.get(text).width * drawn.get(text).height >= text.length * letterArea;
  const marks = (list) => list.map(({ mark }) => mark);
  const total = page.texts.length;
  const records = Math.max(0, ...results.map(({ applied }) => applied.refused));
  const dropped = Math.max(0, ...results.map(({ frameRefused }) => frameRefused));
  const top = page.first && drawsOf(results[0]).filter(({ text }) => page.texts.some((each) => each.text === text)).sort((one, other) => one.top - other.top)[0]?.text;
  const losses = [
    ...[...countBy(refused, ({ message, path }) => `${message} (${path ?? 'no path'})`)].map(([text, count]) => ({ kind: 'message', text: `${count} messages refused: ${text}` })),
    ...(records > 0 ? [{ kind: 'record', text: `the core refused ${records} records` }] : []),
    ...(dropped > 0 ? [{ kind: 'frame', text: `the frame dropped ${dropped} items` }] : []),
    ...listed('missing', marks(page.texts.filter(({ mark }) => !seen.has(mark))), total, 'texts are never drawn'),
    ...listed('cut', marks(page.texts.filter((each) => seen.has(each.mark) && !whole(each))), total, 'texts are cut or folded into too few lines'),
    ...listed('cells', shortRows(page, drawn), total, 'rows show fewer cells than the others'),
    ...listed('unread', page.spoken ? marks(page.texts.filter(({ mark }) => !spoken.has(mark))) : [], total, 'texts reach no screen reader'),
    ...listed('untold', untoldRows(page, drawn, results), total, 'rows draw more cells than a screen reader gets'),
    ...(page.first && top !== page.first ? [{ kind: 'order', text: `after the presses "${top}" stands first, not "${page.first}"` }] : []),
  ];
  const note = [...drawn.keys()].some((text) => noteText.test(text));
  const told = [...refused.map(({ message }) => message), ...errors].some((text) => limitText.test(text));
  return { losses, note, told, silent: losses.length > 0 && !(note && told) };
}

// The agent is told that a Dock's children and tabs do not match (protocol/src/composition.c, #1770); the message is taken all the same.
const isMismatch = (error) => /^\S+ \(Dock\): (?:"children" has \d+, "tabs" has \d+ \(expected \d+\)$|"tabs" has duplicate value ")/.test(error?.message ?? '');

// The replies of the runner to its messages. It names the message once: a line without a number is one more answer to the message before.
export function repliesOf(lines) {
  let index = 0;
  return lines.map((line) => {
    const at = line.startsWith('{') ? 0 : line.indexOf(' ');
    if (at > 0) index = Number(line.slice(0, at));
    return { index, ...JSON.parse(line.slice(at)) };
  });
}

// What refuses a message, and what the page hears: the notes to a message that is taken are left out.
export const refusalsIn = (replies) => replies.filter(({ error }) => !isUndrawn(error) && !isMismatch(error));

// What the protocol answers: { index: the message, error: what the agent hears } or { index, page: the code the page hears }.
function answersOf(runner, messages) {
  const run = spawnSync(runner, ['messages'], { input: messages.map((each) => `${JSON.stringify(each)}\n`).join(''), encoding: 'utf8', maxBuffer: 2 ** 28 });
  if (run.status !== 0) throw new Error(`the runner did not check the messages (exit ${run.status}) ${run.stderr.trim()}`);
  return refusalsIn(repliesOf(run.stdout.split('\n').filter(Boolean)));
}

class Play {
  constructor(context, page, view) {
    const answers = answersOf(context.runner, page.messages);
    Object.assign(this, { page, view, time: stepMicroseconds, refused: answers.filter(({ error }) => error).map(({ error }) => error), stepper: new Stepper(context) });
    const kept = page.messages.flatMap((message, index) => {
      const own = answers.filter((each) => each.index === index);
      return [...(own.some(({ error }) => error) ? [] : [message]), ...own.filter((each) => each.page !== undefined).map((each) => ({ refused: each.page }))];
    });
    const scaled = view.scale === 100 ? [] : [{ preferences: { textScale: view.scale } }];
    this.lines = [{ scenario: { cadence: 'checks' } }, { viewport: view.viewport }, ...scaled, ...kept];
  }

  async advance(lines) {
    this.lines.push(...lines.flatMap((line) => [...line, { expect: {} }]));
    return (await this.stepper.advance(this.lines)).results;
  }

  at(line, wait) {
    this.time += wait;
    return { ...line, time: this.time };
  }

  slotOf(id) {
    return Object.values(this.stepper.names.components).findIndex((each) => each?.componentId === id);
  }

  async press(start) {
    const place = start.places.find(([slot]) => slot === this.slotOf(this.page.press));
    if (!place) return start;
    const [, , left, top, width, height] = place;
    const point = [left + Math.floor(width / 4), top + Math.floor(height / 2)];
    const presses = Array.from({ length: this.page.presses }, () => [this.at({ pointer: ['down', ...point] }, stepMicroseconds), this.at({ pointer: ['up', ...point] }, pressMicroseconds)]);
    return (await this.advance(presses)).at(-1);
  }

  async scrolled(start) {
    const results = [start];
    const [width, height] = this.view.viewport;
    for (let count = 0; count < batchesCap; count += 1) {
      const next = await this.advance(Array.from({ length: batch }, () => [this.at({ scroll: [width / 2, height / 2, Math.floor(height * pageShare)] }, stepMicroseconds)]));
      const end = next.findIndex((result, index) => result.digest === (next[index - 1] ?? results.at(-1)).digest);
      results.push(...(end < 0 ? next : next.slice(0, end)));
      if (end >= 0) return results;
    }
    throw new Error(`the page did not end after ${batch * batchesCap} turns of the wheel`);
  }

  async run() {
    const [opened] = await this.advance([[]]);
    const start = this.page.press ? await this.press(opened) : opened;
    const results = await this.scrolled(start);
    const records = results.flatMap((result) => result.records).map((bytes) => decodeRecord(this.stepper.context.table, new Uint8Array(bytes)));
    return { refused: this.refused, results, errors: records.filter(({ kind }) => kind === 'error').map(({ message }) => Buffer.from(message).toString()) };
  }
}

export async function lossesOn(context, label, page, viewName) {
  const play = new Play({ ...context, out: join(context.out, `${label}-${viewName}`) }, page, views[viewName]);
  try {
    return lossesOf(page, await play.run());
  } finally {
    await play.stepper.close();
  }
}

async function lossesAt(context, name, view, size) {
  const page = pages[name].build(size);
  return { ...await lossesOn(context, `${name}-${size}`, page, view), size, texts: page.texts.length };
}

const kinds = ['message', 'record', 'frame', 'missing', 'cut', 'cells', 'unread', 'untold', 'order'];

export function readTable(path) {
  return readFileSync(path, 'utf8').split('\n').filter((line) => line && !line.startsWith('#')).flatMap((line) => {
    const [name, shown = '', size, issue = '', lost = ''] = line.split('\t');
    const [seen, losses] = [shown.split(','), lost.split(',')];
    const right = pages[name]?.sizes.includes(Number(size)) && seen.every((view) => views[view]) && /^#\d+( #\d+)*$/.test(issue) && losses.every((kind) => kinds.includes(kind));
    if (!right) throw new Error(`limits.tsv: "${line}" is not page, views, one of the page's sizes, #issue, kinds of loss (${kinds.join(', ')})`);
    return seen.map((view) => ({ name, view, size: Number(size), issue, losses }));
  });
}

const spelled = ({ losses, note, told }) => `${losses.map(({ text }) => text).join('; ')}${note || told ? ` (${note ? 'the page says it, the agent is not told the limit' : 'the agent is told the limit, the page says nothing'})` : ''}`;

export function verdictOf({ name, view, entry, plays }) {
  const at = (size) => `${name} ${view}: ${size} ${pages[name].of}`;
  const first = plays.find(({ silent }) => silent);
  if (!entry) return first ? [`${at(first.size)}: ${spelled(first)}`] : [];
  if (first && first.size < entry.size) return [`${at(first.size)}: lost already here, limits.tsv says from ${entry.size} on (${entry.issue}): ${spelled(first)}`];
  if (!first) return [`${at(entry.size)}: nothing is lost any more: remove the line of ${entry.issue} from tools/scenario/limits.tsv, or list the next size that loses`];
  const other = first.losses.filter(({ kind }) => !entry.losses.includes(kind));
  return other.length > 0 ? [`${at(first.size)}: more is lost than ${entry.issue} says: ${other.map(({ text }) => text).join('; ')}`] : [];
}

async function growth(context, { name, view, entry }, night) {
  const { sizes } = pages[name];
  const from = entry ? sizes.indexOf(entry.size) : sizes.length - 1;
  const chosen = night ? sizes : sizes.slice(entry ? Math.max(0, from - 1) : from, from + 1);
  const plays = [];
  for (const size of chosen) {
    plays.push(await lossesAt(context, name, view, size));
    if (plays.at(-1).silent) break;
  }
  return plays;
}

async function exact(context, { name, view, plays }) {
  const end = plays.findIndex(({ silent }) => silent);
  let [good, bad] = [plays[end - 1]?.size ?? 0, plays[end].size];
  while (bad - good > 1) {
    const size = Math.floor((good + bad) / 2);
    if ((await lossesAt(context, name, view, size)).silent) bad = size;
    else good = size;
  }
  return bad;
}

export async function sweep(context, table, { night = false, jobs = 4, only = [] }) {
  const chosen = Object.keys(pages).filter((name) => only.length === 0 || only.includes(name));
  const runs = chosen.flatMap((name) => Object.keys(views).filter((view) => night || !views[view].night).map((view) => ({ name, view, entry: table.find((each) => each.name === name && each.view === view) })));
  return pool(runs, jobs, async (run) => {
    const plays = await growth(context, run, night);
    const first = night && plays.some(({ silent }) => silent) ? await exact(context, { ...run, plays }) : null;
    return { ...run, plays, first, findings: verdictOf({ ...run, plays }) };
  });
}

function advised(context) {
  const { all, lists } = listsOf(context.table.catalogs, context.root);
  return { lists, faults: lists.length === 0 ? ['no component has a list'] : lists.flatMap((list) => adviceOf((messages) => answersOf(context.runner, messages), all, list)) };
}

function argumentsOf(list) {
  const options = { night: false, jobs: 4, out: null, table: null, only: [] };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index];
    if (word === '--night') options.night = true;
    else if (['--jobs', '--out', '--table'].includes(word)) options[word.slice(2)] = list[++index];
    else if (pages[word]) options.only.push(word);
    else throw new Error(`${word}: neither an option nor a page (${Object.keys(pages).join(', ')})`);
  }
  return options;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/limits');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: 'ant-light-comfortable' });
  const table = readTable(options.table ?? join(root, 'tools/scenario/limits.tsv'));
  const started = Date.now();
  const runs = await sweep(context, table, options);
  writeFileSync(join(out, 'limits.json'), `${JSON.stringify(runs, null, 1)}\n`);
  for (const { name, view, first, plays } of runs) if (first) console.log(`${name} ${view}: loses from ${first} ${pages[name].of} on: ${spelled(plays.find(({ silent }) => silent))}`);
  const findings = runs.flatMap((run) => run.findings);
  const cured = findings.filter((finding) => finding.includes(': nothing is lost any more: '));
  const wrong = findings.filter((finding) => !cured.includes(finding));
  for (const finding of wrong) console.log(`nothing_lost: ${finding}`);
  const red = wrong.length + tellStale(cured.map((finding) => `nothing_lost: ${finding}`));
  const plays = runs.flatMap((run) => run.plays);
  const texts = plays.reduce((sum, play) => sum + play.texts, 0);
  const known = [...new Set(runs.filter(({ entry }) => entry).flatMap(({ entry }) => entry.issue.split(' ')))];
  console.log(`nothing_lost: judged ${texts} texts on ${plays.length} pages of ${new Set(runs.map(({ name }) => name)).size} kinds; ${red} fail, known ${known.join(' ') || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  const advice = options.only.length > 0 ? { lists: [], faults: [] } : advised(context);
  for (const fault of advice.faults) console.log(`advice_works: ${fault}`);
  if (options.only.length === 0) console.log(`advice_works: judged ${advice.lists.length} lists of the catalogs; ${advice.faults.length} fail`);
  const says = options.only.length > 0 ? { faults: [] } : refusalsOf((messages) => answersOf(context.runner, messages), listsOf(context.table.catalogs, context.root).all);
  for (const fault of says.faults) console.log(`refusal_says: ${fault}`);
  if (options.only.length === 0) console.log(`refusal_says: judged ${says.refusals} refusals of ${says.properties} properties, played ${says.played} values they say are taken; ${says.faults.length} fail`);
  process.exit(red > 0 || texts === 0 || advice.faults.length > 0 || says.faults.length > 0 || (options.only.length === 0 && says.refusals === 0) ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`limits: ${error.message}`);
    process.exit(2);
  });
}
