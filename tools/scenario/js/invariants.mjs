import { existsSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { encodePng, readPpm } from './png.mjs';

const tapBase = 2147483647;
const none = 4294967295;
export const roles = ['none', 'text', 'button', 'group', 'image', 'checkbox', 'textbox', 'list', 'listitem', 'separator', 'status', 'alert',
  'dialog', 'tablist', 'tab', 'tabpanel', 'menu', 'menuitem', 'navigation', 'heading', 'link', 'radio', 'switch', 'slider', 'progressbar',
  'tooltip', 'date_time', 'grid', 'row', 'cell', 'columnheader', 'combobox', 'listbox', 'option', 'tree', 'treeitem', 'radiogroup', 'log'];
export const flagNames = ['disabled', 'checked', 'mixed', 'expanded', 'hasExpanded', 'selected', 'hasSelected', 'focused', 'focusable', 'readOnly',
  'required', 'invalid', 'busy', 'hidden', 'removed', 'hasChecked', 'livePolite', 'liveAssertive', 'current', 'multiline', 'active', 'positioned', 'protected', 'drawnOrder', 'shortened', 'readsOn', 'readsBack'];
export const rowPositions = ['rowIndex', 'rowCount', 'columnIndex', 'columnCount', 'level'];

import { untold } from '../invariants/rules/told.mjs';

const folder = new URL('../invariants/rules/', import.meta.url);
export const invariantRules = readdirSync(folder).filter((name) => name.endsWith('.mjs')).map((name) => name.slice(0, -4)).sort();
const loaded = await Promise.all(invariantRules.map((name) => import(new URL(`${name}.mjs`, folder))));
const details = new Map(invariantRules.map((name, at) => [name, loaded[at].default]));

export function invariantDetail(finding) {
  const detail = details.get(finding.rule);
  if (!detail) throw new Error(`the runner reports the rule ${finding.rule}, which has no file in tools/scenario/invariants/rules`);
  return detail(finding.detail, { roles });
}

export function readFindings(out) {
  const path = join(out, 'invariants.txt');
  if (!existsSync(path)) return [];
  return readFileSync(path, 'utf8').split('\n').filter((line) => line.startsWith('found ')).map((line) => {
    const [, rule, slot, item, frame, cause, detail, image] = line.split(' ');
    return { rule, slot: Number(slot), item: Number(item), frame: Number(frame), cause: Number(cause), detail: Number(detail), image: image === '1' };
  });
}

export function savePictures(out) {
  for (const name of readdirSync(out)) {
    if (!/^invariant-\d+\.ppm$/.test(name)) continue;
    writeFileSync(join(out, name.replace(/\.ppm$/, '.png')), encodePng(readPpm(readFileSync(join(out, name)))));
  }
}

function parseKnown(entry) {
  const match = /^([a-z_]+)(?::([^#]+))?#(\d+)$/.exec(entry);
  if (!match || !details.has(match[1])) throw new Error(`known: "${entry}" is not "rule#issue" or "rule:componentId#issue" with a rule of ${invariantRules.join(', ')}`);
  return { entry, rule: match[1], component: match[2] ?? null, used: false };
}

export class KnownViolations {
  constructor(header, { variants = false, opening = false } = {}) {
    const listed = (key) => (header[key] ?? []).map((entry) => ({ ...parseKnown(entry), list: key }));
    this.entries = [...listed('known'), ...(variants ? listed('knownInVariants') : []), ...(opening ? listed('knownAtOpening') : [])];
  }

  excuse(finding, componentId) {
    const hit = this.entries.find((known) => known.rule === finding.rule && (known.component === null || known.component === componentId));
    if (hit) hit.used = true;
    return Boolean(hit);
  }

  stale(list = 'known') {
    return this.entries.filter((known) => !known.used && known.list === list).map((known) => `fixed: remove ${known.entry} from ${list}`);
  }
}

function lineOf(compiled, cause) {
  if (cause >= tapBase) return compiled.taps[Math.floor((cause - tapBase) / 2)];
  return compiled.lines[cause];
}

function instance(compiled, finding) {
  const id = compiled.names.components[finding.slot]?.componentId ?? (finding.slot === none ? '(no component)' : `slot ${finding.slot}`);
  return { id, text: finding.item === none ? id : `${id} item ${finding.item}` };
}

// A finding of `told` that stands already: an author's own accessibility label replaces the drawn words, and the types of the table are
// the known gaps. Every version of the component counts, since a later message may give its id another type. `messages` are the agent's.
export function notToldYet(finding, names, messages) {
  const own = finding.rule === 'told' ? names.components[finding.slot] : undefined;
  if (!own) return false;
  return messages.flatMap((message) => message.updateComponents?.surfaceId === own.surfaceId ? message.updateComponents.components : [])
    .filter((written) => written.id === own.componentId)
    .some((written) => (written.accessibility ?? written['@accessibility'])?.label !== undefined || Object.hasOwn(untold, written.component));
}

export function invariantFailures({ compiled, known, out, label, findings }) {
  const failures = [];
  for (const finding of findings) {
    const { id, text } = instance(compiled, finding);
    if (known.excuse(finding, id)) continue;
    if (notToldYet(finding, compiled.names, compiled.messages.map((each) => each.message))) continue;
    const line = lineOf(compiled, finding.cause);
    const picture = finding.image ? `; see ${join(out, `invariant-${finding.frame}.png`)}` : '';
    failures.push(`${label} frame ${finding.frame}${line ? ` (after line ${line})` : ''}: ${finding.rule}: ${text}: ${invariantDetail(finding)}${picture}`);
  }
  return failures;
}

const a11yTexts = ['name', 'value', 'description'];

function textMismatch(texts, wanted) {
  const key = a11yTexts.find((each, at) => wanted[each] !== undefined && (texts[at] ?? '') !== wanted[each]);
  return key ? `${key} ${JSON.stringify(texts[a11yTexts.indexOf(key)] ?? '')}, expected ${JSON.stringify(wanted[key])}` : null;
}

function readingOrder(result, index) {
  const parent = result.nodes[index]?.numbers[1];
  const drawn = Boolean((result.a11y[parent]?.[3] ?? 0) & (2 ** flagNames.indexOf('drawnOrder')));
  const place = (at) => [drawn ? result.nodes[at].numbers[3] : 0, drawn ? result.nodes[at].numbers[2] : 0, at];
  const before = (one, two) => {
    const first = one.findIndex((value, at) => value !== two[at]);
    return first >= 0 && one[first] < two[first];
  };
  return result.nodes.filter((node, at) => at !== index && node.numbers[1] === parent && before(place(at), place(index))).length;
}

export const a11yKeys = ['role', 'flags', 'nth', 'order', 'box', 'name', 'value', 'description'];

export function a11yMismatch(names, result, componentId, wanted) {
  const own = result.a11y.flatMap(([slot], index) => (names.components[slot]?.componentId === componentId ? [index] : []));
  const index = own[(wanted.nth ?? 1) - 1];
  if (index === undefined) return wanted.nth > 1 ? `it has ${own.length} a11y nodes, expected a number ${wanted.nth}` : 'no a11y node';
  const [, , role, flags] = result.a11y[index];
  if (wanted.role !== undefined && roles[role] !== wanted.role) return `role ${roles[role] ?? role}, expected ${wanted.role}`;
  const order = wanted.order === undefined ? null : readingOrder(result, index);
  const orderMismatch = order !== null && order !== wanted.order ? `reading order ${order}, expected ${wanted.order}` : null;
  return flagsMismatch(flags, wanted.flags) ?? orderMismatch ?? boxMismatch(result.seen[index] ?? [], wanted.box)
    ?? textMismatch(result.nodes[index]?.texts ?? [], wanted);
}

function boxMismatch(box, wanted) {
  return wanted && wanted.some((value, at) => box[at] !== value) ? `box ${JSON.stringify(box)}, expected ${JSON.stringify(wanted)}` : null;
}

export function flagsMismatch(flags, wanted) {
  if (typeof (wanted ?? {}) !== 'object') return `flags ${wanted}: expected named flags, as {"hidden": true}`;
  for (const [name, on] of Object.entries(wanted ?? {})) {
    const bit = flagNames.indexOf(name);
    if (bit < 0) return `unknown flag ${name}`;
    if (Boolean(flags & (2 ** bit)) !== on) return `flag ${name} is ${!on}, expected ${on}`;
  }
  return null;
}
