// tools/scenario/explore/many.mjs, rule many_entries (review 28): an agent sends thirty entries where a scenario's author writes three. Every list that a
// page writes out by hand gets as many entries as `lists` says for it, the page is played again, and the rules of tools/scenario/invariants judge
// it: what they find only then is a finding. A long Select that reaches past the window is one.
//
// RUNNER=... node many.mjs [--jobs N] [--out DIR] [SCENARIO.jsonl ...]     (default: every scenario)
// Known findings stand in `known` below with their issue.
import { mkdirSync, readdirSync } from 'node:fs';
import { join, relative } from 'node:path';
import { fileURLToPath } from 'node:url';
import { invariantDetail } from '../js/invariants.mjs';
import { playBeside } from './play.mjs';
import { pool } from './reach.mjs';
import { tellStale } from './stale.mjs';
import { contextOf, readLines } from './ux_session.mjs';

// A list, by the component that holds it: what its entries are, and how many it gets. Below 40 stands what more would not be a real page.
const lists = {
  Select: { entry: 'SelectOption', many: 40 },
  AutoComplete: { entry: 'SelectOption', many: 40 },
  Menu: { entry: 'MenuItem', many: 40 },
  ContextMenu: { entry: 'MenuItem', many: 40 },
  Tree: { entry: 'TreeItem', many: 40 },
  Timeline: { entry: 'TimelineItem', many: 40 },
  ProductGrid: { entry: 'ProductTile', many: 40 },
  Drawer: { entry: 'NavItem', many: 40 },
  NavBar: { entry: 'NavItem', many: 5 }, // a bar at the bottom of a phone is for three to five places; more go to a Drawer
  NavigationRail: { entry: 'NavItem', many: 7 }, // three to seven places, one below the other on the height of a window
  Descriptions: { entry: 'DescriptionItem', many: 40 },
  Steps: { entry: 'Text', many: 7 }, // a row of numbered steps of one task; a task of more is split
  Breadcrumb: { entry: 'Button', many: 8 }, // the way down to the page: deeper than this no app goes
};
// The lists that are a property of the component, not its children.
const properties = {
  ChoicePicker: { name: 'options', many: 40 },
};

const known = [
  { issue: 1556, rule: 'overlay_inside', type: 'Select' },
  { issue: 1556, rule: 'overlay_inside', type: 'AutoComplete' },
  { issue: 1556, rule: 'overlay_inside', type: 'Menu' },
  { issue: 1556, rule: 'overlay_inside', type: 'ContextMenu' },
  { issue: 1556, rule: 'focus_visible_after_move', type: 'SelectOption' },
  { issue: 1556, rule: 'focus_visible_after_move', type: 'MenuItem' },
  { issue: 1577, rule: 'focus_visible_after_move', type: 'TreeItem' }, // the keys do not scroll the page to the item; a CheckBox's they do
];

// How much a page may hold is nothing_lost's to judge (limits.mjs): every list of a page at its longest at once is not one real page.
const elsewhere = new Set(['nothing_refused']);

const added = /^many_/;

function copies(part, count, identify) {
  return Array.from({ length: Math.max(0, count) }, (unused, index) => {
    const copy = { ...part, ...identify(index) };
    delete copy.open;
    return copy;
  });
}

// The page's lines with every list grown, or only that of the component `only`; `grew` names the components whose list did, `ids` which ones.
export function grown(lines, only = null) {
  const grew = new Set();
  const ids = new Set();
  const next = lines.map((line) => {
    if (!line.updateComponents) return line;
    const components = [...line.updateComponents.components];
    const byId = new Map(components.map((part) => [part.id, part]));
    for (const [at, part] of line.updateComponents.components.entries()) {
      if (only !== null && part.id !== only) continue;
      const property = properties[part.component];
      if (property && Array.isArray(part[property.name]) && part[property.name].length > 0) {
        const entries = part[property.name];
        const more = copies(entries.at(-1), property.many - entries.length, (index) => ({ label: `More ${index}`, value: `more${index}` }));
        components[at] = { ...part, [property.name]: [...entries, ...more] };
        if (more.length > 0) ids.add(part.id) && grew.add(part.component);
        continue;
      }
      const list = lists[part.component];
      if (!list || !Array.isArray(part.children)) continue;
      const last = byId.get(part.children.findLast((id) => byId.get(id)?.component === list.entry));
      if (!last) continue;
      const template = { ...last };
      delete template.children;
      const more = copies(template, list.many - part.children.length, (index) => ({
        id: `many_${part.id}_${index}`,
        ...(template.label === undefined ? {} : { label: `More ${index}` }),
        ...(template.value === undefined ? {} : { value: `more${index}` }),
      }));
      components[at] = { ...part, children: [...part.children, ...more.map((each) => each.id)] };
      components.push(...more);
      if (more.length > 0) ids.add(part.id) && grew.add(part.component);
    }
    return { ...line, updateComponents: { ...line.updateComponents, components } };
  });
  return { next, grew: [...grew], ids: [...ids] };
}

const scenarios = (folder) => readdirSync(folder, { withFileTypes: true }).flatMap((entry) => (entry.isDirectory()
  ? (entry.name === 'goldens' ? [] : scenarios(join(folder, entry.name)))
  : (entry.name.endsWith('.jsonl') ? [join(folder, entry.name)] : [])));

// What the page's own expectations would say is not asked: only the rules judge.
const unexpected = (lines) => lines.map((line) => (line.expect ? { expect: {} } : line));
const sign = (finding) => `${finding.rule} ${added.test(finding.component ?? '') ? 'many' : finding.component ?? '-'}`;

const refused = (run) => run.results.reduce((sum, result) => sum + (result.applied?.refused ?? 0), 0);

// The page with every list grown. When it does not fit into the store that way, the runner refuses records and entries lack their words:
// then each list is grown and judged alone. `over`: the lists that do not fit alone either, with how many records of the page were refused.
async function played(lines, context) {
  const all = grown(lines);
  const run = await playBeside(context(''), unexpected(all.next));
  if (run.status !== 0 || refused(run) === 0) return { ...run, over: [] };
  const findings = [];
  const over = [];
  for (const id of all.ids) {
    const alone = await playBeside(context(`-${id}`), unexpected(grown(lines, id).next));
    if (alone.status !== 0) return { ...alone, over };
    findings.push(...alone.findings);
    if (refused(alone) > 0) over.push([id, refused(alone)]);
  }
  return { ...run, findings, over };
}

async function judge(root, out, file) {
  const name = relative(root, file);
  try {
    const lines = readLines(file);
    const { grew } = grown(lines);
    if (grew.length === 0) return null;
    const matrix = lines[0].scenario?.matrix?.[0] ?? 'ant-light-comfortable';
    const folder = join(out, name.replaceAll('/', '_'));
    const after = await played(lines, (which) => contextOf(matrix, `${folder}-many${which}`));
    if (after.status !== 0) return { name, grew, findings: [], error: `the runner ended with ${after.status}: ${after.stderr.slice(0, 200)}` };
    after.findings = after.findings.filter((finding) => !elsewhere.has(finding.rule));
    if (after.findings.length === 0 && after.over.length === 0) return { name, grew, findings: [], error: null };
    // only for a page with findings: what it had as it was written is not this sweep's
    const before = await playBeside(contextOf(matrix, `${folder}-as-is`), unexpected(lines));
    const old = new Set(before.findings.map(sign));
    const fresh = new Map(after.findings.filter((finding) => !old.has(sign(finding))).map((finding) => [sign(finding), finding]));
    const lost = after.over.filter(([, count]) => count > refused(before)).map(([id, count]) => `${count} records refused with a long ${id} alone`);
    return { name, grew, findings: [...fresh.values()], error: lost.join(', ') || null };
  } catch (error) {
    return { name, grew: [], findings: [], error: error.message.slice(0, 200) };
  }
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const args = process.argv.slice(2);
  const option = (name, value) => {
    const at = args.indexOf(`--${name}`);
    return at < 0 ? value : args.splice(at, 2)[1];
  };
  const jobs = Number(option('jobs', 8));
  const out = option('out', process.env.OUT ?? join(root, 'buck-out/many'));
  mkdirSync(out, { recursive: true });
  const whole = args.length === 0;
  const files = whole ? scenarios(join(root, 'scenarios')).sort() : args;
  const started = Date.now();
  const results = (await pool(files, jobs, (file) => judge(root, out, file))).filter(Boolean);
  const used = new Set();
  let bad = 0;
  for (const { name, grew, findings, error } of results) {
    const wrong = findings.filter((finding) => {
      const entry = known.findIndex(({ rule, type }) => rule === finding.rule && type === finding.type);
      if (entry >= 0) used.add(entry);
      return entry < 0;
    });
    for (const finding of wrong) {
      console.log(`${name}: many_entries: with long ${grew.join(', ')}: ${finding.rule}: ${finding.component} (${finding.type}): ${invariantDetail(finding)}`);
    }
    if (error) console.log(`${name}: many_entries: ${error}`);
    bad += wrong.length > 0 || error ? 1 : 0;
  }
  const stale = whole ? known.filter((unused, index) => !used.has(index)) : [];
  const red = tellStale(stale.map(({ issue, rule, type }) => `many_entries: fixed: remove ${rule} of ${type} (#${issue}) from known in tools/scenario/explore/many.mjs`));
  const issues = [...new Set([...used].map((index) => `#${known[index].issue}`))].join(' ');
  console.log(`many_entries: ${results.length} of ${files.length} scenarios have a list; ${bad} fail, known ${issues || 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || red > 0 || (whole && results.length === 0) ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`many: ${error.message}`);
    process.exit(2);
  });
}
