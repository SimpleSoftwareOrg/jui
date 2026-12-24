// tools/scenario/explore/reach.mjs (#472): the control_reachable sweep. Every interactive control of a scenario's opening screen must be
// reachable by keyboard (Tab, Shift+Tab, and arrow keys inside a composite: a component whose items are controls) and by touch (it has
// a pointer target), in every matrix entry and text scale asked for. One stepping runner per pass (stepper.mjs) plays the opening, then
// the keys, one check per key. The opening is the scenario up to its first input; its expectations are dropped.
//
// RUNNER=... node reach.mjs [--themes ant,material] [--modes light] [--densities touch,comfortable,compact] [--scales 100,200]
//   [--arrows on|off] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]       (default: the gallery and every package scenario, one per distinct opening)
// A finding names the component, what fails (keyboard, touch, shift_tab, or trap: a Tab or Shift+Tab walk never comes back to its first
// stop, named by the first stop of the cycle it falls into) and the entries where it fails. Known findings go in the
// scenario's header as "knownReach": ["control_reachable:componentId#issue"]; an entry that excuses nothing is stale when the run
// covered the whole default matrix. Writes OUT/reach.json (counts per scenario) and exits 1 on an unexcused finding or a stale entry.
import { createHash } from 'node:crypto';
import { mkdirSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { readScenario } from '../js/compile.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { isOpening } from '../js/transforms.mjs';
import { matrixIds } from './play.mjs';
import { Stepper, wallClock } from './stepper.mjs';
import { tellStale } from './stale.mjs';

const none = 4294967295;
const stepMicroseconds = 16000;
const walkCap = 64;
const walkLimit = 640;
const walkBatch = 32;
const arrowCap = 40;
const interactiveNames = ['button', 'checkbox', 'textbox', 'tab', 'menuitem', 'link', 'radio', 'switch', 'slider', 'date_time', 'combobox',
  'columnheader', 'option', 'treeitem'];
// An open Menu whose anchor is a Button (#1483) is no stop itself: its first item is.
const compositeNames = ['tablist', 'menu', 'menuitem', 'list', 'listbox', 'tree', 'grid', 'radiogroup'];
const arrows = ['ArrowRight', 'ArrowLeft', 'ArrowDown', 'ArrowUp'];
const kinds = {
  keyboard: 'no Tab, Shift+Tab or arrow key reaches it',
  touch: 'it has no pointer target',
  shift_tab: 'Tab reaches it but Shift+Tab does not, or the other way round',
  behind: 'the page behind the open dialog moves when the focus moves in it',
  trap: 'a Tab or Shift+Tab walk falls into a cycle from here that never comes back to its first stop (keyboard trap, WCAG 2.1.2)',
};
const defaults = { themes: 'ant,material', modes: 'light', densities: 'touch,comfortable,compact', scales: '100,200', arrows: 'on' };

export function sdkEnums(root) {
  const enums = { roles: new Map(), flags: new Map() };
  for (const line of readFileSync(join(root, 'core/sdk/sdk.tsv'), 'utf8').split('\n')) {
    const [word, family, name, value] = line.split('\t');
    if (word === 'enum' && family === 'sdk_role') enums.roles.set(name, Number(value));
    if (word === 'enum' && family === 'sdk_a11y') enums.flags.set(name, Number(value));
  }
  return {
    interactive: new Set(interactiveNames.filter((name) => enums.roles.has(name)).map((name) => enums.roles.get(name))),
    composite: new Set(compositeNames.filter((name) => enums.roles.has(name)).map((name) => enums.roles.get(name))),
    away: (enums.flags.get('disabled') ?? 0) | (enums.flags.get('hidden') ?? 0) | (enums.flags.get('removed') ?? 0),
  };
}

export function schemeOf(matrix) {
  return matrix?.includes('-dark-') ? { scheme: 'dark' } : {};
}

export function openingOf(file, scale, entryMatrix) {
  const entries = readScenario(file).map((entry) => entry.value);
  const header = entries.find((entry) => entry.scenario)?.scenario ?? {};
  const lines = entries.filter((entry) => !entry.scenario);
  const cut = lines.findIndex((line) => !isOpening(line));
  const kept = lines.slice(0, cut < 0 ? lines.length : cut).filter((line) => line.expect === undefined);
  const time = Math.max(stepMicroseconds, ...kept.map((line) => line.time ?? 0));
  const given = { ...schemeOf(entryMatrix), ...kept.findLast((line) => line.preferences)?.preferences };
  const scaled = scale === 100 ? [] : [{ preferences: { ...given, textScale: scale }, time: time + stepMicroseconds }];
  const { known, knownInVariants, knownAtOpening, variants, matrix, title, ...headerKept } = header;
  // A page without a frame line stands in 1970 until a sweep plays its first one, and a Calendar without a value then shows another month.
  const clock = kept.some((line) => typeof line.frame === 'number') ? [] : [{ frame: wallClock }];
  const window = kept[0]?.viewport ? 1 : 0;
  return { header: { ...headerKept, pointer: undefined }, lines: [...kept.slice(0, window), ...clock, ...kept.slice(window), ...scaled], time: time + 2 * stepMicroseconds, knownReach: header.knownReach ?? [] };
}

class Pass {
  constructor(context, enums, opening) {
    Object.assign(this, { context, enums, opening, stepper: new Stepper(context), time: opening.time, controls: new Map(), roles: new Map(), behind: new Set() });
    this.lines = [{ scenario: opening.header }, ...opening.lines];
  }

  async check(extra) {
    this.lines.push(...extra, { expect: {} });
    const { result } = await this.stepper.advance(this.lines);
    this.names = this.stepper.names;
    return result;
  }

  async batch(key, count) {
    for (let index = 0; index < count; index += 1) {
      this.time += stepMicroseconds;
      this.lines.push({ key, time: this.time }, { expect: {} });
    }
    const { results } = await this.stepper.advance(this.lines);
    this.names = this.stepper.names;
    for (const result of results) {
      this.note(result);
      this.watchBehind(result);
    }
    this.shown = results.map(({ places }) => new Set(places.filter(([, , , , width, height, hidden]) => hidden === 0 && width > 0 && height > 0)
      .map(([slot, item]) => `${slot} ${item}`)));
    return results.map((result) => this.focusOf(result));
  }

  targetsOf(result) {
    const targets = new Map();
    result.places.forEach(([slot, item, , , width, height, hidden], index) => {
      const live = hidden === 0 && width > 0 && height > 0 && (result.modal === none || index >= result.modal);
      for (const key of [`${slot} ${item}`, `${slot} ${none}`]) targets.set(key, (targets.get(key) ?? false) || live);
    });
    return targets;
  }

  note(result) {
    const targets = this.targetsOf(result);
    for (const [slot, item, role, flags] of result.a11y) {
      const key = `${slot} ${item}`;
      this.roles.set(key, role);
      if (slot === none || (flags & this.enums.away) !== 0 || !this.enums.interactive.has(role)) continue;
      const own = targets.has(key) ? targets.get(key) : targets.get(`${slot} ${none}`);
      if (own === false) continue;
      const control = this.controls.get(key) ?? { slot, item, touch: false };
      control.touch ||= own === true;
      this.controls.set(key, control);
    }
  }

  // The controls in front of the first one of an open modal are the page behind it: no key moves them while it is open (#1508).
  watchBehind({ modal, places }) {
    const now = new Map(modal === none ? [] : places.slice(0, modal).map(([slot, item, left, top]) => [`${slot} ${item}`, `${left} ${top}`]));
    for (const [key, place] of now) if ((this.placesBehind?.get(key) ?? place) !== place) this.behind.add(Number(key.split(' ')[0]));
    this.placesBehind = now;
  }

  focusOf(result) {
    const [slot, item] = result.focus ?? [none, none];
    return slot === none ? null : `${slot} ${item}`;
  }

  async press(key) {
    return (await this.batch(key, 1))[0];
  }

  // An item of an open Menu that closes when Tab leaves it (#1473) is no place to come back to: the first stop is the first still
  // shown. An open dialog without a control has the focus itself.
  async walk(key) {
    const stops = [];
    while (stops.length < walkCap + 2 * this.controls.size && stops.length < walkLimit) {
      for (const [index, focus] of (await this.batch(key, walkBatch)).entries()) {
        const first = stops.find((stop) => stop !== null && (stop === focus || this.shown[index].has(stop)));
        if (focus !== null && focus === first) return { stops: stops.filter((stop) => stop !== null), closed: true, shown: this.shown[index] };
        stops.push(focus);
      }
    }
    return { stops: stops.filter((stop) => stop !== null), closed: false, shown: this.shown.at(-1) };
  }

  async close() {
    await this.stepper.close();
  }
}

async function tabCycles(context, enums, opening) {
  const pass = new Pass(context, enums, opening);
  pass.note(await pass.check([]));
  const ahead = await pass.walk('Tab');
  for (const key of pass.placesBehind.size > 0 ? ['ArrowDown', 'PageDown'] : []) await pass.press(key);
  await pass.close();
  const back = new Pass(context, enums, opening);
  back.note(await back.check([]));
  const behind = await back.walk(['Tab', 'shift']);
  await back.close();
  for (const [key, control] of back.controls) if (!pass.controls.has(key)) pass.controls.set(key, control);
  const closed = ahead.closed && behind.closed;
  const traps = [ahead, behind].filter((walk) => !walk.closed).map((walk) => cycleStart(walk.stops)).filter((stop) => stop !== null);
  // What closed on the way, a Menu left by Tab, was passed once: the two ways enter it at its two ends, and the arrows reach all of it.
  const passed = (key) => [ahead, behind].some(({ stops, shown }) => stops.includes(key) && !shown.has(key));
  return { forward: ahead.stops, backward: behind.stops, passed, closed, traps, controls: pass.controls, roles: pass.roles, names: pass.names,
    behind: new Set([...pass.behind, ...back.behind]) };
}

function cycleStart(stops) {
  const last = stops.at(-1);
  if (last === undefined) return null;
  const earlier = stops.lastIndexOf(last, stops.length - 2);
  return earlier < 0 ? last : stops.slice(earlier + 1).reduce((low, stop) => (stops.indexOf(stop) < stops.indexOf(low) ? stop : low));
}

async function arrowsFrom(context, enums, { opening, behind }, tabs, budget) {
  const pass = new Pass(context, enums, opening);
  pass.note(await pass.check([]));
  if (tabs > 0) await pass.batch('Tab', tabs);
  const reached = new Set();
  for (const arrow of arrows) {
    const seen = new Set();
    for (let count = 0; count < budget; count += 1) {
      const focus = await pass.press(arrow);
      if (focus === null || seen.has(focus)) break;
      seen.add(focus);
      reached.add(focus);
    }
  }
  await pass.close();
  for (const slot of pass.behind) behind.add(slot);
  return reached;
}

function arrowStarts(cycles, enums, reached) {
  const members = new Map();
  for (const control of cycles.controls.values()) {
    if (control.item !== none && !reached.has(`${control.slot} ${control.item}`)) members.set(control.slot, true);
  }
  const starts = [];
  cycles.forward.forEach((key, index) => {
    const slot = Number(key.split(' ')[0]);
    if (enums.composite.has(cycles.roles.get(key)) || members.has(slot)) starts.push(index + 1);
  });
  return starts;
}

async function sweepEntry(context, enums, opening) {
  const cycles = await tabCycles(context, enums, opening);
  const { forward, backward, passed, closed, traps, controls, names } = cycles;
  const reached = new Set([...forward, ...backward]);
  const budget = Math.min(controls.size + 1, arrowCap);
  for (const tabs of context.arrows ? arrowStarts(cycles, enums, reached) : []) {
    if ([...controls.keys()].every((key) => reached.has(key))) break;
    for (const key of await arrowsFrom(context, enums, { opening, behind: cycles.behind }, tabs, budget)) reached.add(key);
  }
  const ahead = new Set(forward);
  const behind = new Set(backward);
  const findings = [];
  for (const [key, control] of controls) {
    const id = names?.components[control.slot]?.componentId ?? `slot ${control.slot}`;
    if (!reached.has(key)) findings.push({ id, kind: 'keyboard' });
    if (!control.touch) findings.push({ id, kind: 'touch' });
    if (closed && !passed(key) && ahead.has(key) !== behind.has(key)) findings.push({ id, kind: 'shift_tab' });
  }
  for (const slot of cycles.behind) findings.push({ id: names?.components[slot]?.componentId ?? `slot ${slot}`, kind: 'behind' });
  for (const stop of traps) {
    const slot = Number(stop.split(' ')[0]);
    findings.push({ id: names?.components[slot]?.componentId ?? `slot ${slot}`, kind: 'trap' });
  }
  return { findings, controls: controls.size, stops: forward.length };
}

function entriesOf(options) {
  const list = (text) => text.split(',').filter(Boolean);
  const entries = [];
  for (const theme of list(options.themes)) {
    for (const mode of list(options.modes)) {
      for (const density of list(options.densities)) for (const scale of list(options.scales)) entries.push({ matrix: `${theme}-${mode}-${density}`, scale: Number(scale) });
    }
  }
  return entries;
}

function knownOf(entries) {
  return entries.map((entry) => {
    const match = /^control_reachable:([^#]+)#(\d+)$/.exec(entry);
    if (!match) throw new Error(`knownReach: "${entry}" is not "control_reachable:componentId#issue"`);
    return { entry, id: match[1], used: false };
  });
}

async function sweepScenario(context, enums, file, entries) {
  const grouped = new Map();
  let controls = 0;
  let stops = 0;
  let known = [];
  for (const entry of entries) {
    const opening = openingOf(file, entry.scale, entry.matrix);
    known = knownOf(opening.knownReach);
    const label = `${entry.matrix}@${entry.scale}`;
    const out = join(context.out, createHash('sha256').update(`${file} ${label}`).digest('hex').slice(0, 12));
    const result = await sweepEntry({ ...context, out, ids: matrixIds(context.root, entry.matrix) }, enums, opening);
    controls = Math.max(controls, result.controls);
    stops = Math.max(stops, result.stops);
    for (const finding of result.findings) {
      const key = `${finding.id}|${finding.kind}`;
      grouped.set(key, (grouped.get(key) ?? new Set()).add(label));
    }
  }
  return { grouped, controls, stops, known };
}

function report(file, swept, whole) {
  const failures = [];
  let excused = 0;
  for (const [key, set] of swept.grouped) {
    const labels = [...set];
    const [id, kind] = key.split('|');
    const hit = swept.known.find((entry) => entry.id === id);
    if (hit) {
      hit.used = true;
      excused += 1;
      continue;
    }
    failures.push(`${file}: control_reachable: ${id}: ${kinds[kind]} (${labels.length === swept.entries ? 'every entry' : labels.join(', ')})`);
  }
  const cured = whole ? swept.known.filter((entry) => !entry.used).map((entry) => `${file}: fixed: remove ${entry.entry} from knownReach`) : [];
  return { failures, excused, cured };
}

export function defaultScenarios(root) {
  const packages = readdirSync(join(root, 'scenarios/packages')).filter((name) => name.endsWith('.jsonl')).sort();
  const hosts = ['hosts', 'hosts/club'].flatMap((folder) => readdirSync(join(root, 'scenarios', folder)).filter((name) => name.endsWith('.jsonl')).sort()
    .map((name) => join(root, 'scenarios', folder, name)));
  const files = [join(root, 'scenarios/demo/gallery.jsonl'), ...packages.map((name) => join(root, 'scenarios/packages', name)), ...hosts];
  const seen = new Set();
  return files.filter((file) => {
    const { header, lines } = openingOf(file, 100);
    const key = JSON.stringify([header, lines]);
    if (seen.has(key)) return false;
    seen.add(key);
    return true;
  });
}

function argumentsOf(list) {
  const options = { ...defaults, jobs: 4, out: null, files: [] };
  for (let index = 0; index < list.length; index += 1) {
    const word = list[index];
    if (!word.startsWith('--')) options.files.push(word);
    else if (word.slice(2) in options) options[word.slice(2)] = list[++index];
    else throw new Error(`${word}: unknown option`);
  }
  return options;
}

export async function pool(items, jobs, work) {
  const results = new Array(items.length);
  let next = 0;
  const lane = async () => {
    while (next < items.length) {
      const index = next++;
      results[index] = await work(items[index]);
    }
  };
  await Promise.all(Array.from({ length: Math.max(1, Number(jobs)) }, lane));
  return results;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/reach');
  mkdirSync(out, { recursive: true });
  const context = { root, runner: process.env.RUNNER, out, arrows: options.arrows !== 'off', table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) } };
  const enums = sdkEnums(root);
  const entries = entriesOf(options);
  const whole = Object.entries(defaults).every(([key, value]) => value.split(',').every((each) => options[key].split(',').includes(each)));
  const files = options.files.length ? options.files : defaultScenarios(root);
  const started = Date.now();
  const swept = await pool(files, options.jobs, (file) => sweepScenario(context, enums, file, entries));
  const summary = { rule: 'control_reachable', entries: entries.length, seconds: Math.round((Date.now() - started) / 100) / 10, scenarios: [] };
  const failures = [];
  const cured = [];
  files.forEach((file, index) => {
    const result = report(file.replace(`${root}/`, ''), { ...swept[index], entries: entries.length }, whole);
    failures.push(...result.failures);
    cured.push(...result.cured);
    const { controls, stops } = swept[index];
    summary.scenarios.push({ file: file.replace(`${root}/`, ''), controls, stops, failures: result.failures.length, known: result.excused });
  });
  writeFileSync(join(out, 'reach.json'), `${JSON.stringify(summary, null, 1)}\n`);
  for (const failure of failures) console.log(failure);
  const red = tellStale(cured);
  console.log(`control_reachable: ${files.length} scenarios x ${entries.length} entries, ${failures.length} failures, ${summary.seconds} s`);
  process.exit(failures.length + red > 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`reach: ${error.message}`);
    process.exit(2);
  });
}
