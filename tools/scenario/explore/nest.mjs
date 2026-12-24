// tools/scenario/explore/nest.mjs, rule finger_leaves (#1329): a finger gets past every component of a page that is longer than the window.
// Each opening becomes a part of a longer page: two texts stand before it and many behind it. From the middle of a component a finger swipes
// up again and again, until the last text is in sight or nothing moves any more. Where it stands still and the wheel goes on from the same
// place, a person cannot leave the part. The openings are shown first, to find out which component stands in which other one; then one of
// each such pair is judged, in the first page that comes to an end within `most` swipes.
//
// RUNNER=... node nest.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [--all] [SCENARIO.jsonl ...]
//   (default: every scenario, one per distinct opening; with --all or with scenarios every component is judged and not one per pair)
// Writes OUT/nest.json and, for each finding, the scenario that shows it (OUT/PAIR.jsonl). Exits 1 on a finding, or when nothing was judged.
// JUI_FINGER_STILL (a finger that lifts where it came down) breaks what is judged, for the self test.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { pool, sdkEnums } from './reach.mjs';
import { argumentsOf, everyOpening, phoneOpening, placesOf, Sweep, viewport } from './swipe.mjs';
import { contextOf } from './twins.mjs';

const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const none = 4294967295;
const [width, height] = viewport;
const most = 80;
// the bounce of the iOS look holds the finger until it is at rest: so more than one swipe must move nothing
const stillSwipes = 2;
const distance = 110;
const leastRoom = 40;
const leastSide = 8;
const wheelStep = 100;
// A screen draws all the time, and a frame takes the glide and the bounce on by 100 ms at most: so these come before each swipe.
const frames = 15;
const frameTime = 100000;
const layouts = ['Column', 'Row', 'Card'];
const before = ['nest_before_0', 'nest_before_1'];
const after = Array.from({ length: 16 }, (unused, index) => `nest_after_${index}`);
const last = after.at(-1);

const text = (id) => ({ id, component: 'Text', '@catalogId': basic, text: 'Behind the part' });
const listOf = (message) => message.createSurface?.components ?? message.updateComponents?.components ?? [];
const namesOf = (children) => (Array.isArray(children) ? children : children?.componentId ? [children.componentId] : []);

// The page of one opening inside a longer one. A Column as the root gives its children, any other root is a child itself; a weight means nothing
// in a page that is as long as it wants to be.
function longer(messages) {
  const top = messages.flatMap(listOf).findLast((each) => each.id === 'root');
  if (!top) return null;
  const open = top.component === 'Column' && Array.isArray(top.children);
  const root = { id: 'root', component: 'Column', '@catalogId': basic, children: [...before, ...(open ? top.children : ['nest_page']), ...after] };
  const change = (list) => list.flatMap(({ weight, ...each }) => {
    if (each.id !== 'root') return [each];
    return [root, ...[...before, ...after].map(text), ...(open ? [] : [{ ...each, id: 'nest_page' }])];
  });
  return messages.map((message) => {
    const [kind] = ['createSurface', 'updateComponents'].filter((name) => message[name]?.components);
    return kind ? { ...message, [kind]: { ...message[kind], components: change(message[kind].components) } } : message;
  });
}

function nestedOpening(file, matrix) {
  const opening = phoneOpening(file, matrix);
  const { agent, ...header } = opening.header;
  const messages = opening.lines.flatMap((line) => (line.agent === 'start' ? createAgent(agent).start() : line.version ? [line] : []));
  const page = longer(messages);
  const rest = opening.lines.filter((line) => !line.version && line.agent === undefined);
  return page && { ...opening, header, lines: [...rest.filter((line) => line.viewport || line.preferences), ...page, ...rest.filter((line) => !line.viewport && !line.preferences)] };
}

// Where everything stands: the components, and the lines of text, as the rows of a grid are no components.
const textKind = '2 ';
const shown = (result) => `${placesOf(result)}\n${result.draws.filter((line) => line.startsWith(textKind)).join('\n')}`;

class Nest extends Sweep {
  constructor(context, enums, opening) {
    super(context, enums, opening);
    const parts = opening.lines.flatMap((line) => (line.version ? listOf(line) : []));
    this.types = new Map(parts.map(({ id, component }) => [id, component]));
    this.holders = new Map(parts.flatMap(({ id, child, content, children, tabs }) => [child, content, ...namesOf(children), ...(tabs ?? []).map((tab) => tab.child)]
      .filter(Boolean).map((held) => [held, id])));
  }

  // The nearest component around this one that is more than a layout, or the page.
  holderOf(id) {
    let holder = this.holders.get(id);
    for (let depth = 0; holder && layouts.includes(this.types.get(holder)) && depth < this.types.size; depth += 1) holder = this.holders.get(holder);
    return holder ? this.types.get(holder) : 'page';
  }

  ended(result) {
    return result.places.some(([slot, , , top, , high, hidden]) => this.idOf(slot) === last && hidden === 0 && high > 0 && top >= 0 && top + high <= height);
  }

  // One place for each pair of a component and what holds it, where a swipe up has room.
  async cases() {
    const result = await this.start();
    if (this.ended(result) || result.modal !== none) return [];
    const found = new Map();
    for (const [slot, , left, top, across, down, hidden] of result.places) {
      const id = this.idOf(slot);
      const [from, to] = [Math.max(left, 0), Math.min(left + across, width)];
      const [low, high] = [Math.max(top, 0), Math.min(top + down, height)];
      const point = [(from + to) >> 1, (low + high) >> 1];
      const pair = `${this.types.get(id)} in ${this.holderOf(id)}`;
      if (!this.types.has(id) || id === 'root' || id.startsWith('nest_before') || id.startsWith('nest_after') || hidden !== 0) continue;
      if (to - from >= leastSide && high - low >= leastSide && point[1] >= leastRoom && !found.has(pair)) found.set(pair, { id, pair, point });
    }
    return [...found.values()];
  }

  // The component on top at a point, by its last place in the list.
  under([x, y]) {
    const hit = this.result.places.findLast(([, , left, top, across, down, hidden]) => hidden === 0 && x >= left && x < left + across && y >= top && y < top + down);
    return hit ? this.idOf(hit[0]) : 'the page';
  }

  settled() {
    return Array.from({ length: frames }, () => this.at({ frame: true }, frameTime));
  }

  async goesOn(lines) {
    const old = shown(this.result);
    this.result = (await this.play(lines)).at(-1);
    return shown(this.result) !== old;
  }

  // null: the end came; undefined: it did not come within `most` swipes; else what holds the finger.
  async leaves(point) {
    this.result = await this.start();
    const up = process.env.JUI_FINGER_STILL ? 0 : -Math.min(distance, point[1] - 4);
    let still = 0;
    for (let count = 0; count < most && still < stillSwipes; count += 1) {
      still = (await this.goesOn([...this.settled(), ...this.swipe(point, [0, up])])) ? 0 : still + 1;
      if (this.ended(this.result)) return null;
    }
    if (still < stillSwipes) return undefined;
    const holder = this.under(point);
    return (await this.goesOn(this.wheel({ point }, wheelStep))) ? holder : null;
  }
}

async function opened(context, enums, file, options, work) {
  const name = file.replace(`${context.root}/`, '');
  const opening = nestedOpening(file, options.matrix);
  if (!opening) return [];
  const nest = new Nest({ ...context, out: join(context.out, name.replaceAll('/', '_')) }, enums, opening);
  try {
    return (await work(nest)).map((each) => ({ ...each, file, name }));
  } catch (error) {
    return [{ file, name, pair: 'the page', error: error.message.slice(0, 200) }];
  } finally {
    await nest.close();
  }
}

// One component of each pair, in the first page that ends; the pages of a pair are tried one after the other.
async function judged(context, enums, tries, options) {
  let result = null;
  for (const each of tries) {
    [result] = await opened({ ...context, out: join(context.out, each.pair.replaceAll(' ', '_')) }, enums, each.file, options, async (nest) => {
      const holds = await nest.leaves(each.point);
      if (holds) writeFileSync(join(context.out, `${each.pair.replaceAll(' ', '_')}.jsonl`), `${nest.lines.map((line) => JSON.stringify(line)).join('\n')}\n`);
      return [{ ...each, holds }];
    });
    if (result.error || result.holds !== undefined) return result;
  }
  return { ...result, long: true };
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const list = process.argv.slice(2);
  const all = list.includes('--all');
  const options = argumentsOf(list.filter((each) => each !== '--all'));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/nest');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const enums = sdkEnums(root);
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const found = (await pool(files, options.jobs, (file) => opened(context, enums, file, options, (nest) => nest.cases()))).flat();
  const broken = found.filter((each) => each.error);
  const every = all || options.files.length > 0;
  const groups = Map.groupBy(found.filter((each) => !each.error), (each) => (every ? `${each.name} ${each.pair}` : each.pair));
  const results = [...broken, ...await pool([...groups.values()], options.jobs, (tries) => judged(context, enums, tries.slice(0, 3), options))];
  writeFileSync(join(out, 'nest.json'), `${JSON.stringify(results, null, 1)}\n`);
  const bad = results.filter((each) => each.error || each.holds);
  for (const { name, pair, id, point, holds, error } of bad) {
    console.log(`${name}: finger_leaves: ${error ? `not judged: ${error}` : `${id} (${pair}): swipes from ${point.join(',')} stop at ${holds}, and the wheel goes on from there`}`);
  }
  const long = results.filter((each) => each.long);
  console.log(`finger_leaves: ${results.length - long.length - broken.length} components, each in what holds it, of ${files.length} openings; ${bad.length} fail, ${Math.round((Date.now() - started) / 100) / 10} s`);
  if (long.length > 0) console.log(`finger_leaves: longer than ${most} swipes, not judged: ${long.map((each) => each.pair).join(', ')}`);
  process.exit(bad.length > 0 || results.length === long.length ? 1 : 0);
}

main().catch((error) => {
  console.error(`nest: ${error.message}`);
  process.exit(2);
});
