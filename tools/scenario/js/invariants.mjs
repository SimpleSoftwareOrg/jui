import { existsSync, readFileSync, readdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { encodePng, readPpm } from './png.mjs';

const tapBase = 2147483647;
const none = 4294967295;
export const roles = ['none', 'text', 'button', 'group', 'image', 'checkbox', 'textbox', 'list', 'listitem', 'separator', 'status', 'alert',
  'dialog', 'tablist', 'tab', 'tabpanel', 'menu', 'menuitem', 'navigation', 'heading', 'link', 'radio', 'switch', 'slider', 'progressbar',
  'tooltip', 'date_time', 'grid', 'row', 'cell', 'columnheader', 'combobox', 'listbox', 'option', 'tree', 'treeitem', 'radiogroup', 'log'];
export const flagNames = ['disabled', 'checked', 'mixed', 'expanded', 'hasExpanded', 'selected', 'hasSelected', 'focused', 'focusable', 'readOnly',
  'required', 'invalid', 'busy', 'hidden', 'removed', 'hasChecked', 'livePolite', 'liveAssertive', 'current', 'multiline', 'active', 'positioned', 'protected', 'drawnOrder'];
export const rowPositions = ['rowIndex', 'rowCount', 'columnIndex', 'columnCount', 'level'];
const oneLine = ['', 'text takes more than one line or leaves the field', 'caret outside the field', 'caret outside the clip',
  'caret outside the viewport', 'IME caret differs from the drawn caret'];
const states = ['', 'selected', 'pressed', 'checked', 'expanded'];
const reflected = ['', 'the data model changed', 'an action was sent'];
const textStyles = ['body', 'caption', 'strong', 'inverse', 'placeholder', 'link', 'error', 'borderless', 'code'];
const contrast = (detail) => {
  const kind = Math.floor(detail / 1000);
  const ratio = detail % 1000;
  return `${textStyles[kind >> 1] ?? kind >> 1} text at ${Math.floor(ratio / 10)}.${ratio % 10}:1 on the background under it, under ${kind & 1 ? '3' : '4.5'}:1`;
};
const reach = ['', 'focused node is hidden', 'focused node is off the viewport', 'focused node is outside its scroll container'];

const details = {
  pressed_exclusive: (detail) => `${detail} instances draw pressed`,
  focused_exclusive: (detail) => `${detail} instances draw or hold focus`,
  hover_exclusive: (detail) => (detail > 1 ? `${detail} instances of one row draw hover` : 'draws hover in a touch run'),
  single_select: (detail) => `${detail} items selected in a single-selection group`,
  one_line: (detail) => oneLine[detail] ?? `detail ${detail}`,
  paint_semantics: (detail) => (detail ? 'selected but drawn without the selection box' : 'drawn selected but not selected'),
  focus_visible_after_move: (detail) => reach[detail] ?? `detail ${detail}`,
  accessible_name: (detail) => `${roles[detail] ?? detail} without an accessible name`,
  target_size: (detail) => `hit area ${detail} CSS px on its short side`,
  thumb_under_pointer: (detail) => `the dragged scrollbar thumb is ${detail} px away from where the pointer holds it`,
  gesture_monotone: (detail) => `${states[detail] ?? detail} turned on or off twice within one gesture or agent round trip`,
  no_ghost_frame: () => 'the frame changed with no input, no agent message and no animation since the last one',
  input_reflected: (detail) => `${reflected[detail] ?? detail}, but the next frame looks the same`,
  settles: (detail) => `still animating ${detail} s after the last input`,
  focus_return: () => 'an overlay closed with focus inside it, and focus did not return to its opener',
  text_contrast: contrast,
  focus_in_tree: () => 'the focused target has no a11y node that is not hidden',
  text_overlap: (detail) => `two text draws of one component overlap by ${Math.floor(detail / 65536)}×${detail % 65536} px`,
  text_inside_card: (detail) => `a text draw reaches ${detail} px outside the card its component draws`,
  overlay_inside: (detail) => `an anchored overlay panel or its focus ring reaches ${detail} px past the viewport`,
  overlay_separated: (detail) => `an anchored overlay panel drawn in box look ${detail}, not the popup look (elevated fill and the theme's shadow)`,
  same_picture: () => 'two frames with one picture digest (jui_draw_digest) draw different pictures: a pointer move between them would draw nothing',
  icon_readable: (detail) => `an icon drawn ${Math.floor(detail / 65536)}×${detail % 65536} px, under 12 px`,
  target_reachable: (detail) => `${detail === 1 ? 'partly' : 'wholly'} outside the viewport, and no scroll container holds it`,
};

export const invariantRules = Object.keys(details);

export function invariantDetail(finding) {
  return details[finding.rule](finding.detail);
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
  if (!match || !details[match[1]]) throw new Error(`known: "${entry}" is not "rule#issue" or "rule:componentId#issue" with a rule of ${invariantRules.join(', ')}`);
  return { entry, rule: match[1], component: match[2] ?? null, used: false };
}

export class KnownViolations {
  constructor(header, { variants = false } = {}) {
    const inVariants = variants ? (header.knownInVariants ?? []).map((entry) => ({ ...parseKnown(entry), inVariants: true })) : [];
    this.entries = [...(header.known ?? []).map(parseKnown), ...inVariants];
  }

  excuse(finding, componentId) {
    const hit = this.entries.find((known) => known.rule === finding.rule && (known.component === null || known.component === componentId));
    if (hit) hit.used = true;
    return Boolean(hit);
  }

  stale() {
    return this.entries.filter((known) => !known.used && !known.inVariants).map((known) => `fixed: remove ${known.entry} from known`);
  }

  staleInVariants() {
    return this.entries.filter((known) => !known.used && known.inVariants).map((known) => `fixed: remove ${known.entry} from knownInVariants`);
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

export function invariantFailures({ compiled, known, out, label, findings }) {
  const failures = [];
  for (const finding of findings) {
    const { id, text } = instance(compiled, finding);
    if (known.excuse(finding, id)) continue;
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

export function a11yMismatch(names, result, componentId, wanted) {
  const index = result.a11y.findIndex(([slot]) => names.components[slot]?.componentId === componentId);
  if (index < 0) return 'no a11y node';
  const [, , role, flags] = result.a11y[index];
  if (wanted.role !== undefined && roles[role] !== wanted.role) return `role ${roles[role] ?? role}, expected ${wanted.role}`;
  const order = wanted.order === undefined ? null : readingOrder(result, index);
  const orderMismatch = order !== null && order !== wanted.order ? `reading order ${order}, expected ${wanted.order}` : null;
  return flagsMismatch(flags, wanted.flags) ?? orderMismatch ?? boxMismatch(result.nodes[index]?.numbers.slice(2, 6) ?? [], wanted.box)
    ?? textMismatch(result.nodes[index]?.texts ?? [], wanted);
}

function boxMismatch(box, wanted) {
  return wanted && wanted.some((value, at) => box[at] !== value) ? `box ${JSON.stringify(box)}, expected ${JSON.stringify(wanted)}` : null;
}

export function flagsMismatch(flags, wanted) {
  for (const [name, on] of Object.entries(wanted ?? {})) {
    const bit = flagNames.indexOf(name);
    if (bit < 0) return `unknown flag ${name}`;
    if (Boolean(flags & (2 ** bit)) !== on) return `flag ${name} is ${!on}, expected ${on}`;
  }
  return null;
}
