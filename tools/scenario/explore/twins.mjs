// tools/scenario/explore/twins.mjs, rule twins (#999): a component does the same whether it is on the page once or twice. The opening of
// every scenario stands twice on one page, in two Lists of one item. On one page both Lists name the same template, on the other each
// has its own copy of the components (twin_page.mjs). The two pages look the same, so every input must give the same frame, actions,
// data and semantics on both: focus, press, hover, an open menu or typed text of one copy that shows in the other fails.
//
// Each control is hovered, tapped, typed into and left with Escape, in the second copy and in the first; then Tab walks over the page.
//
// RUNNER=... node twins.mjs [--matrix ant-light-comfortable] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]   (default: as reach.mjs)
// Known findings go in the scenario's header as "knownTwins": ["componentId#issue"] ("opening" for the page as it opens). An opening that
// does not fit twice into the core's stores says so there: "noTwins": "reason". An entry that excuses nothing is stale. The last line says how many
// cases were judged; an opening that judged nothing fails. Writes OUT/twins.json and exits 1 on a finding.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { actionMessage } from '../js/check.mjs';
import { loadTable } from '../js/records.mjs';
import { matrixIds } from './play.mjs';
import { defaultScenarios, openingOf, pool } from './reach.mjs';
import { Stepper } from './stepper.mjs';
import { dataOf, isCopy, lists, pageHeight, plainId, twinPage } from './twin_page.mjs';
import { tellStale } from './stale.mjs';

const none = 4294967295;
const stepMicroseconds = 16000;
const walkKeys = 24;
const findingCap = 3;
const steps = ['hover', 'tap', 'typing', 'Escape'];

class Page {
  constructor(context, opening, shared, pageOf) {
    const name = shared ? 'shared' : 'own';
    this.stepper = new Stepper({ ...context, out: join(context.out, name) });
    this.lines = pageOf(context.table, opening, shared);
    this.time = opening.time;
    this.table = context.table;
  }

  async play(inputs) {
    for (const input of inputs) this.lines.push(input.expect ? this.check : { ...input, time: (this.time += stepMicroseconds) });
    const { results } = await this.stepper.advance(this.lines);
    this.now = results.at(-1);
    this.refused = (this.refused ?? 0) + results.reduce((sum, each) => sum + each.applied.refused + each.frameRefused, 0);
    return results.map((result) => this.facts(result));
  }

  idOf(slot) {
    return slot === none ? null : this.stepper.names.components[slot]?.componentId ?? `slot ${slot}`;
  }

  action(bytes) {
    const { action } = actionMessage(this.table, this.stepper.names, bytes);
    return { ...action, timestamp: null, sourceComponentId: plainId(action.sourceComponentId) };
  }

  facts(result) {
    const named = ([slot, ...rest]) => [plainId(this.idOf(slot)), ...rest].join(' ');
    return {
      actions: JSON.stringify(result.actions.map((bytes) => this.action(bytes))),
      data: Object.entries(result.data).map(([path, { kind, value }]) => `${path} ${kind} ${value}`).join('\n'),
      focus: named(result.focus),
      picture: result.digest,
      semantics: [...result.a11y.map(named), ...result.a11yRows.map(({ numbers, name }) => `${named(numbers)} ${name}`), ...result.nodes.map((node) => node.texts.join(' '))].join('\n'),
      cursor: result.cursor,
    };
  }

  shows(id) {
    return this.now.a11y.some(([slot]) => this.idOf(slot) === id);
  }

  places() {
    const counts = new Map();
    return this.now.places.map(([slot, item, left, top, width, height, hidden], index) => {
      const id = this.idOf(slot);
      const nth = counts.get(`${id} ${item}`) ?? 0;
      counts.set(`${id} ${item}`, nth + 1);
      const point = [left + Math.floor(width / 2), top + Math.floor(height / 2)];
      const open = this.now.modal === none || index >= this.now.modal;
      return { key: `${id} ${item} ${nth}`, id, item, point, live: open && hidden === 0 && width > 0 && height > 0 && point[0] >= 0 && point[1] >= 0 && point[1] < pageHeight };
    });
  }

  close() {
    return this.stepper.close();
  }
}

function difference(shared, own) {
  const word = Object.keys(own).find((each) => shared[each] !== own[each]);
  if (word === undefined) return null;
  if (word === 'data') {
    const others = own.data.split('\n');
    return `data differ: ${shared.data.split('\n').filter((line) => !others.includes(line)).slice(0, findingCap).join(', ')}`;
  }
  return `${word} differ${word === 'actions' || word === 'focus' ? `: ${shared[word]}, with its own components ${own[word]}` : ''}`;
}

function knownOf(entries) {
  return entries.map((entry) => {
    const match = /^([^#]+)#(\d+)$/.exec(entry);
    if (!match) throw new Error(`knownTwins: "${entry}" is not "componentId#issue"`);
    return { entry, id: match[1], used: false };
  });
}

class Twins {
  constructor(context, opening, pageOf) {
    Object.assign(this, { context, opening, pageOf, judged: 0, findings: [], refused: false, known: knownOf(opening.header.knownTwins ?? []) });
  }

  async start() {
    await this.close();
    this.pages = [new Page(this.context, this.opening, true, this.pageOf), new Page(this.context, this.opening, false, this.pageOf)];
    const { data, cut } = dataOf(this.pages.flatMap((page) => page.lines));
    this.cut = cut;
    for (const page of this.pages) page.check = { expect: { data } };
    return this.play([{ expect: {} }]);
  }

  async play(inputs) {
    const [shared, own] = await Promise.all(this.pages.map((page) => page.play(inputs)));
    for (const [index, facts] of own.entries()) {
      const different = difference(shared[index], facts);
      if (different) return { index, different };
    }
    return null;
  }

  get own() {
    return this.pages[1];
  }

  found(id, text) {
    const known = this.known.find((entry) => entry.id === id);
    if (known) known.used = true;
    else this.findings.push(text);
  }

  async control({ key, id, item }) {
    let place = this.own.places().find((each) => each.key === key);
    if (!place?.live) {
      await this.start();
      place = this.own.places().find((each) => each.key === key);
    }
    const at = (phase) => ({ pointer: [phase, ...place.point] });
    const wrong = await this.play([{ hover: place.point }, { expect: {} }, at('down'), at('up'), { expect: {} }, { type: 'x' }, { expect: {} }, { key: 'Escape' }, { expect: {} }]);
    this.judged += steps.length;
    if (!wrong) return;
    const name = `${plainId(id)}${item === none ? '' : `[${item}]`}`;
    this.found(plainId(id), `${name} in the ${isCopy(id) ? 'second' : 'first'} List, ${steps[wrong.index]}: ${wrong.different}`);
    await this.start();
  }

  async walk() {
    await this.start();
    const wrong = await this.play(Array.from({ length: walkKeys }, () => [{ key: 'Tab' }, { expect: {} }]).flat());
    this.judged += walkKeys;
    if (wrong) this.found('opening', `Tab ${wrong.index + 1} from the start: ${wrong.different}`);
  }

  stale() {
    const { noTwins } = this.opening.header;
    if (noTwins && !this.refused) this.findings.push('fixed: remove noTwins, the page has room for both copies');
    if (!this.refused) this.findings.push(...this.known.filter((entry) => !entry.used).map(({ entry }) => `fixed: remove ${entry} from knownTwins`));
  }

  async run() {
    const wrong = await this.start();
    this.refused = wrong !== null && this.pages.some((page) => page.refused > 0);
    if (this.refused) {
      if (!this.opening.header.noTwins) this.findings.push('not judged: the core refused a part of the page with two copies; say why in the header, "noTwins": "reason"');
      return;
    }
    if (!lists.every((id) => this.pages.every((page) => page.shows(id)))) throw new Error('the two copies are not on the page');
    this.judged += 1;
    if (wrong) this.found('opening', `the page as it opens: ${wrong.different}`);
    if (this.findings.length > 0) return;
    const live = this.own.places().filter((place) => place.live);
    for (const place of [...live.filter(({ id }) => isCopy(id)), ...live.filter(({ id }) => !isCopy(id))]) {
      if (this.findings.length < findingCap) await this.control(place);
    }
    if (this.findings.length < findingCap) await this.walk();
  }

  async close() {
    for (const page of this.pages ?? []) await page.close();
    this.pages = null;
  }
}

function argumentsOf(list) {
  const options = { matrix: 'ant-light-comfortable', jobs: 4, out: null, files: [] };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index];
    if (!word.startsWith('--')) options.files.push(word);
    else if (word.slice(2) in options) options[word.slice(2)] = list[++index];
    else throw new Error(`${word}: unknown option`);
  }
  return options;
}

export function contextOf(root, options) {
  return { root, runner: options.runner, out: options.out, ids: matrixIds(root, options.matrix), table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) } };
}

export async function judge(context, name, opening, pageOf = twinPage) {
  const twins = new Twins({ ...context, out: join(context.out, name.replaceAll('/', '_')) }, opening, pageOf);
  let error = null;
  try {
    await twins.run();
    twins.stale();
  } catch (caught) {
    error = caught.message;
  }
  await twins.close();
  return { name, judged: twins.judged, findings: twins.findings, error, left: twins.refused, cut: twins.cut };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/twins');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const files = options.files.length ? options.files : defaultScenarios(root);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => judge(context, file.replace(`${root}/`, ''), openingOf(file, 100, options.matrix)));
  writeFileSync(join(out, 'twins.json'), `${JSON.stringify(results, null, 1)}\n`);
  let red = 0;
  for (const result of results) {
    const { name, findings, error, judged, left } = result;
    const cured = findings.filter((finding) => finding.startsWith('fixed: remove '));
    result.findings = findings.filter((finding) => !cured.includes(finding));
    for (const finding of result.findings) console.log(`${name}: twins: ${finding}`);
    red += tellStale(cured.map((finding) => `${name}: twins: ${finding}`));
    if (error) console.log(`${name}: twins: not judged: ${error}`);
    else if (judged === 0 && findings.length === 0 && !left) console.log(`${name}: twins: judged nothing`);
  }
  const judged = results.reduce((sum, each) => sum + each.judged, 0);
  const left = results.filter((each) => each.left).map((each) => each.name);
  const cut = results.filter((each) => each.cut > 0).map((each) => `${each.name} ${each.cut}`);
  const bad = results.filter((each) => each.findings.length > 0 || each.error || (each.judged === 0 && !each.left)).length;
  console.log(`twins: ${judged} cases judged in ${files.length} openings, ${left.length} without room for two copies (${left.join(', ') || 'none'}), ${cut.length} with data places not compared (${cut.join(', ') || 'none'}), ${bad} fail, ${Math.round((Date.now() - started) / 100) / 10} s`);
  // Named pages may all be without room for two copies: then there is nothing to judge. A run over every page that judged nothing is broken.
  const empty = judged === 0 && !options.files.length;
  if (judged === 0 && bad === 0 && !empty) console.log('twins: nothing to judge in the named pages');
  process.exit(bad > 0 || red > 0 || empty ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`twins: ${error.message}`);
    process.exit(2);
  });
}
