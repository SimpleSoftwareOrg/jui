import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { decodeRecord, evaluateConstant, loadTable } from './records.mjs';
import { decodePng, diffImage, encodePng, readPpm } from './png.mjs';
import { a11yMismatch, flagNames, flagsMismatch, roles, rowPositions } from './invariants.mjs';

const none = 4294967295;
const unknownSigns = 'Signs no font has: ';
const notes = { notShown: 'Some content is not shown', notSent: 'Not sent: too much text' };
export const keyboards = ['none', 'text', 'number'];
export const cursors = ['default', 'pointer', 'text', 'column_resize'];
export const saysNote = (result, key) => result.draws.some((draw) => drawText(draw).endsWith(` ${JSON.stringify(notes[key])}`));
export const expectKeys = ['actions', 'data', 'refused', 'digest', 'caret', 'edit', 'a11y', 'a11yRows', 'focus', 'cursor', 'keyboard', 'saved', 'opened', 'told', 'golden', 'sameLook', ...Object.keys(notes), 'pageChanged'];
export const rowsKeys = ['count', 'entries'];
export const rowKeys = ['row', 'column', 'level', 'role', 'name', 'position', 'active', 'flags'];
const rowActive = 2 ** flagNames.indexOf('active');
const rowLevel = rowPositions.indexOf('level');

function recordDifference(expectedText, actualText) {
  const expected = expectedText.split('\n');
  const actual = actualText.split('\n');
  const first = expected.findIndex((line, index) => line !== actual[index]);
  const index = first >= 0 ? first : expected.length < actual.length ? expected.length : -1;
  return index < 0 ? null : `record ${index + 1}:\n    expected: ${expected[index] ?? '(end)'}\n    actual:   ${actual[index] ?? '(end)'}`;
}

// UPDATE=1 writes one list for every theme of a family, so two themes that draw other parts would overwrite each other unsaid.
export function keptList(written, path, matrix, list) {
  const first = written.get(path);
  if (!first) {
    written.set(path, { matrix, list });
    return null;
  }
  const difference = recordDifference(first.list, list);
  return difference && `${matrix} draws other parts than ${first.matrix}, and both write ${basename(path)}: ${difference}`;
}

const lists = new Map();

export function parseResult(text) {
  const result = { actions: [], records: [], data: {}, draws: [], a11y: [], a11yRows: [], targets: [], places: [], nodes: [], owners: [], shifts: [], seen: [], cuts: [] };
  for (const line of text.split('\n')) {
    const [word, ...rest] = line.split(' ');
    if (word === 'digest') result.digest = rest[0];
    else if (word === 'applied') result.applied = { count: Number(rest[0]), refused: Number(rest[2]), first: Number(rest[4]), status: Number(rest[6]) };
    else if (word === 'frame') result.frameRefused = Number(rest[1]);
    else if (word === 'changed') result.pageChanged = rest[0] === '1';
    else if (word === 'action') result.actions.push(Buffer.from(rest[0], 'hex'));
    else if (word === 'record') result.records.push(Buffer.from(rest[0], 'hex'));
    else if (word === 'data') result.data[rest[0]] = { kind: rest[1], value: rest[2] };
    else if (word === 'draw') result.draws.push(rest.join(' '));
    else if (word === 'cut') result.cuts.push({ numbers: rest.slice(0, 6).map(Number), text: Buffer.from(rest[6], 'hex').toString() });
    else if (word === 'a11y') result.a11y.push(rest.map(Number));
    else if (word === 'a11y_row') result.a11yRows.push({ numbers: rest.slice(0, 10).map(Number), name: rest[10] === '-' ? '' : Buffer.from(rest[10], 'hex').toString() });
    else if (word === 'target') result.targets.push(rest.map(Number));
    else if (word === 'place') result.places.push(rest.map(Number));
    else if (word === 'node') result.nodes.push({ numbers: rest.slice(0, 7).map(Number), texts: rest.slice(7, 10).map((hex) => (hex === '-' ? '' : Buffer.from(hex, 'hex').toString())) });
    else if (word === 'owners') result.owners = rest.map(Number);
    else if (word === 'shifts' || word === 'seen') result[word] = rest.map((numbers) => numbers.split(',').map(Number));
    else if (word === 'paint') (result.paint ??= []).push(rest);
    else if (word === 'scroll') (result.scrolls ??= []).push(rest.map(Number));
    else if (word === 'clear') result.clear = rest[0];
    else if (word === 'wake') result.wake = rest[0] === 'none' ? null : { after: Number(rest[0]), cause: rest[1] };
    else if (word === 'focus') result.focus = rest.map(Number);
    else if (word === 'saved') result.saved = { ended: rest[0] === '1', name: Buffer.from(rest[1], 'hex').toString(), text: rest[2] === '-' ? '' : Buffer.from(rest[2], 'hex').toString() };
    else if (word === 'cursor') result.cursor = cursors[Number(rest[0])];
    else if (word === 'keyboard') result.keyboard = keyboards[Number(rest[0])];
    else if (word === 'modal') result.modal = Number(rest[0]);
    else if (word === 'pressed') result.pressed = rest.map(Number);
    else if (word === 'caret') result.caret = rest[0] === 'none' ? null : rest.map(Number);
    else if (word === 'edit') result.edit = rest[0] === 'none' ? null : { selection: rest.slice(0, 2).map(Number), compose: rest.slice(2).map(Number) };
  }
  return result;
}

export function actionMessage(table, names, bytes) {
  const record = decodeRecord(table, new Uint8Array(bytes));
  const payload = evaluateConstant(table, record.payload);
  const action = {
    name: payload.name,
    surfaceId: names.surfaces[record.surface] ?? null,
    sourceComponentId: names.components[record.component]?.componentId ?? null,
    timestamp: new Date(record.time).toISOString(),
    context: payload.context ?? {},
  };
  if (payload.userMessage !== undefined) action.userMessage = payload.userMessage;
  return { version: '1.0', action };
}

export function dataValue(entry) {
  if (!entry || entry.kind === 'absent') return '$absent';
  if (entry.kind === 'null') return null;
  if (entry.kind === 'bool') return entry.value === 'true';
  if (entry.kind === 'number') return Number(entry.value);
  if (entry.kind === 'string') return entry.value === '-' ? '' : Buffer.from(entry.value, 'hex').toString('utf8');
  return { $count: Number(entry.value) };
}

function matches(expected, actual) {
  if (expected === null || typeof expected !== 'object') return Object.is(expected, actual) || expected === actual;
  if (actual === null || typeof actual !== 'object') return false;
  if (Array.isArray(expected)) return Array.isArray(actual) && expected.length === actual.length && expected.every((item, index) => matches(item, actual[index]));
  return Object.entries(expected).every(([key, value]) => matches(value, actual[key]));
}

export function drawText(line) {
  const parts = line.split(' ');
  const hex = parts.at(-1);
  const text = hex === '-' ? '' : Buffer.from(hex, 'hex').toString('utf8');
  return `${parts.slice(0, -1).join(' ')} ${JSON.stringify(text)}`;
}

// The mark in front of an overlay that is wholly there says nothing: a list has it only while the overlay is on its way (#1501).
const wayIsOver = (line) => /^10 0 0 0 0 256 /.test(line);

function focusMismatch(names, focus, wanted) {
  const [slot, item] = focus ?? [none, none];
  const actual = slot === none ? null : { id: names.components[slot]?.componentId ?? `slot ${slot}`, item: item === none ? null : item };
  const [id, index] = wanted === null ? [null, null] : Array.isArray(wanted) ? wanted : [wanted, null];
  const shown = (value) => (value === null ? 'nothing' : value.item === null ? value.id : `${value.id}[${value.item}]`);
  if (wanted === null) return actual === null ? null : `expected nothing, got ${shown(actual)}`;
  const good = actual !== null && actual.id === id && (index === null || actual.item === index);
  return good ? null : `expected ${shown({ id, item: index })}, got ${shown(actual)}`;
}

function oneColour({ rgb }) {
  return rgb.every((value, at) => value === rgb[at % 3]);
}

export class Checker {
  constructor(options) {
    Object.assign(this, options);
    this.failures = [];
  }

  fail(check, message) {
    this.failures.push(`${this.name} [${this.matrix}] expect #${check.index} (line ${check.line}): ${message}`);
  }

  run(check, result) {
    const expect = check.expect;
    this.checkApplied(check, result);
    this.checkActions(check, result);
    for (const [path, value] of Object.entries(expect.data ?? {})) {
      const actual = dataValue(result.data[path]);
      if (!matches(value, actual)) this.fail(check, `data ${path}: expected ${JSON.stringify(value)}, got ${JSON.stringify(actual)}`);
    }
    if (expect.digest !== undefined && expect.digest !== result.digest) this.fail(check, `digest: expected ${expect.digest}, got ${result.digest}`);
    if (expect.caret !== undefined && !matches(expect.caret, result.caret)) {
      this.fail(check, `caret: expected ${JSON.stringify(expect.caret)}, got ${JSON.stringify(result.caret)}`);
    }
    if (expect.edit !== undefined && !matches(expect.edit, result.edit)) {
      this.fail(check, `edit: expected ${JSON.stringify(expect.edit)}, got ${JSON.stringify(result.edit)}`);
    }
    for (const [componentId, wanted] of Object.entries(expect.a11y ?? {})) {
      const mismatch = a11yMismatch(this.names, result, componentId, wanted);
      if (mismatch) this.fail(check, `a11y ${componentId}: ${mismatch}`);
    }
    for (const [componentId, wanted] of Object.entries(expect.a11yRows ?? {})) {
      const mismatch = rowsMismatch(this.names, result.a11yRows, componentId, wanted);
      if (mismatch) this.fail(check, `a11yRows ${componentId}: ${mismatch}`);
    }
    if (expect.focus !== undefined) {
      const mismatch = focusMismatch(this.names, result.focus, expect.focus);
      if (mismatch) this.fail(check, `focus: ${mismatch}`);
    }
    if (expect.cursor !== undefined && expect.cursor !== result.cursor) this.fail(check, `cursor: expected ${expect.cursor}, got ${result.cursor}`);
    if (expect.keyboard !== undefined && expect.keyboard !== result.keyboard) this.fail(check, `keyboard: expected ${expect.keyboard}, got ${result.keyboard}`);
    if (expect.saved !== undefined && !matches(expect.saved, result.saved ?? null)) {
      this.fail(check, `saved: expected ${JSON.stringify(expect.saved)}, got ${JSON.stringify(result.saved ?? null)}`);
    }
    if (expect.opened !== undefined) {
      const opened = result.records.map((bytes) => decodeRecord(this.table, new Uint8Array(bytes)))
        .filter((record) => record.kind === 'open_url').map((record) => new TextDecoder().decode(record.url));
      if (!matches(expect.opened, opened)) this.fail(check, `opened: expected ${JSON.stringify(expect.opened)}, got ${JSON.stringify(opened)}`);
    }
    this.checkTold(check, result);
    if (expect.golden !== undefined) this.checkGolden(check, result);
  }

  // What the agent is told about the page. A text with signs the picture cannot show is a finding, unless the scenario says so.
  checkTold(check, result) {
    const told = result.records.map((bytes) => decodeRecord(this.table, new Uint8Array(bytes))).filter((record) => record.kind === 'error')
      .map((record) => ({ componentId: this.names.components[record.component]?.componentId ?? null, message: new TextDecoder().decode(record.message) }));
    const signs = told.find((error) => error.message.startsWith(unknownSigns));
    if (check.expect.told !== undefined && !matches(check.expect.told, told)) {
      this.fail(check, `told: expected ${JSON.stringify(check.expect.told)}, got ${JSON.stringify(told)}`);
    } else if (check.expect.told === undefined && signs) {
      this.fail(check, `${signs.componentId}: ${signs.message}. A person sees a replacement sign there: use other signs, or expect it with "told"`);
    }
  }

  checkApplied(check, result) {
    const expected = check.expect.refused ?? 0;
    if ((result.applied?.refused ?? 0) !== expected) {
      this.fail(check, `refused records: expected ${expected}, got ${result.applied?.refused} (first: record ${result.applied?.first}, status ${result.applied?.status})`);
    }
    if (check.expect.notShown === undefined && result.frameRefused !== 0) this.fail(check, `the frame refused ${result.frameRefused} items (a cap was hit)`);
    for (const [key, words] of Object.entries(notes)) this.checkNote(check, result, key, words);
    const refused = check.expect.pageChanged ?? false;
    if (Boolean(result.pageChanged) !== refused) this.fail(check, `pageChanged: a press on what had just changed was ${refused ? 'not ' : ''}refused`);
  }

  // The line that tells the person that something is missing or was not sent: only where the scenario says so.
  checkNote(check, result, key, words) {
    const expected = check.expect[key] ?? false;
    const shown = saysNote(result, key);
    if (shown !== expected) this.fail(check, `${key}: the line "${words}" is ${shown ? 'shown' : 'missing'}`);
  }

  checkActions(check, result) {
    const actual = result.actions.map((bytes) => actionMessage(this.table, this.names, bytes).action);
    const expected = check.expect.actions ?? [];
    if (expected.length !== actual.length || !expected.every((item, index) => matches(item, actual[index]))) {
      this.fail(check, `actions: expected ${JSON.stringify(expected)}, got ${JSON.stringify(actual)}`);
    }
  }

  checkGolden(check, result) {
    const stem = `${this.name}.${check.expect.golden}`;
    const listPath = join(this.goldens, `${stem}.${this.density}.list`);
    const imagePath = join(this.goldens, `${stem}.${this.matrix}.png`);
    const drawn = join(this.out, `check-${check.index}.ppm`);
    if (!existsSync(drawn)) {
      this.fail(check, 'the runner drew no picture for this check');
      return;
    }
    const actualImage = readPpm(readFileSync(drawn));
    const actualList = result.draws.filter((line) => !wayIsOver(line)).map(drawText).join('\n') + '\n';
    if (!result.draws.length || oneColour(actualImage)) {
      this.fail(check, `golden ${check.expect.golden}: the page is blank, so the golden would compare nothing`);
      return;
    }
    if (this.update) {
      mkdirSync(this.goldens, { recursive: true });
      const other = keptList(lists, listPath, this.matrix, actualList);
      if (other) this.fail(check, other);
      else writeFileSync(listPath, actualList);
      writeFileSync(imagePath, encodePng(actualImage));
      return;
    }
    this.compareList(check, listPath, actualList);
    this.compareImage(check, imagePath, actualImage, stem);
  }

  compareList(check, listPath, actualList) {
    if (!existsSync(listPath)) {
      this.fail(check, `no golden ${listPath} (run with UPDATE=1 to write it)`);
      return;
    }
    const difference = recordDifference(readFileSync(listPath, 'utf8'), actualList);
    if (difference) this.fail(check, `display list differs at ${difference}`);
  }

  compareImage(check, imagePath, actualImage, stem) {
    if (!existsSync(imagePath)) {
      this.fail(check, `no golden ${imagePath} (run with UPDATE=1 to write it)`);
      return;
    }
    const expectedImage = decodePng(readFileSync(imagePath));
    const diff = diffImage(expectedImage, actualImage);
    const sized = expectedImage.width === actualImage.width && expectedImage.height === actualImage.height;
    if (sized && diff.largest <= this.tolerance) return;
    const base = join(this.out, `${stem}.${this.matrix}`);
    writeFileSync(`${base}.expected.png`, encodePng(expectedImage));
    writeFileSync(`${base}.actual.png`, encodePng(actualImage));
    writeFileSync(`${base}.diff.png`, encodePng(diff.image));
    this.fail(check, `image differs in ${diff.differing} pixels (largest channel difference ${diff.largest}); see ${base}.{expected,actual,diff}.png`);
  }
}


// A part of a control has the hash of its value as its row, as sdk_text_hash gives it.
export function rowNumber(row) {
  if (typeof row !== 'string') return row;
  let hash = 2166136261;
  for (const byte of Buffer.from(row)) hash = Math.imul(hash ^ byte, 16777619) >>> 0;
  return row === 'header' ? none : (hash | 1) >>> 0;
}

function rowMismatch(found, wanted) {
  const row = rowNumber(wanted.row);
  const entry = found.find(({ numbers }) => numbers[1] === row && numbers[2] === (wanted.column ?? 0));
  if (!entry) return `no entry for row ${wanted.row} column ${wanted.column ?? 0}`;
  const [, , , role, flags, ...rest] = entry.numbers;
  const position = rest.slice(0, 4);
  if (wanted.level !== undefined && rest[rowLevel] !== wanted.level) return `row ${wanted.row}: level ${rest[rowLevel]}, expected ${wanted.level}`;
  if (wanted.role !== undefined && roles[role] !== wanted.role) return `row ${wanted.row}: role ${roles[role] ?? role}, expected ${wanted.role}`;
  if (wanted.name !== undefined && entry.name !== wanted.name) return `row ${wanted.row}: name ${JSON.stringify(entry.name)}, expected ${JSON.stringify(wanted.name)}`;
  if (wanted.position !== undefined && position.join() !== wanted.position.join()) return `row ${wanted.row}: position ${position}, expected ${wanted.position}`;
  if (wanted.active !== undefined && Boolean(flags & rowActive) !== wanted.active) return `row ${wanted.row}: active is ${!wanted.active}`;
  const flagged = flagsMismatch(flags, wanted.flags);
  return flagged ? `row ${wanted.row}: ${flagged}` : null;
}

function rowsMismatch(names, rows, componentId, wanted) {
  const found = rows.filter(({ numbers }) => names.components[numbers[0]]?.componentId === componentId);
  if (wanted.count !== undefined && found.length !== wanted.count) return `${found.length} row entries, expected ${wanted.count}`;
  for (const entry of wanted.entries ?? []) {
    const mismatch = rowMismatch(found, entry);
    if (mismatch) return mismatch;
  }
  return null;
}
