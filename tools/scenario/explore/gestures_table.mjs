// tools/scenario/gestures.tsv (#1624): what a person's gesture does with every component. This file reads the table and checks it by itself,
// without a runner; gestures.mjs plays it. The columns are described in docs/gestures.md.
import { existsSync } from 'node:fs';
import { join } from 'node:path';

export const gestures = ['slide', 'swipe_away', 'hold', 'double_tap', 'enter'];
const columns = ['component', 'part', 'gesture', 'promise', 'ant', 'material', 'android', 'ios', 'gap', 'probe', 'play', 'expect', 'source', 'reason'];
const probeForm = /^(\w+)#(\w+)(?:\[(\d+)\])?(?:@(\d+),(\d+))?$/;
const stepForm = /^(tap|double|lift|mouse|hold:\d+|slide:-?\d+,-?\d+|drag:-?\d+,-?\d+|key:\S+?|type:\S+?|compose:\S+?|data:\/\S*?=\S+?)(\*?)$/;
const expectForm = /^(nothing|tap_acts|selects|words!|action:\d+|(?:seen|gone|moved):\w+|words:\S+|data:\/[^\s=<>!]+(?:!|[=<>]\S+))$/;
const gapForm = /^#\d+$/;
const judge = /^by:(\S+)$/;

export const nameOf = (row) => `${row.component.split(' ').length > 3 ? `${row.component.split(' ').slice(0, 2).join(' ')} and others` : row.component} (${row.part}) ${row.gesture}`;
export const judgedBy = (row) => judge.exec(row.play)?.[1] ?? null;
export const played = (row) => row.play !== '-' && !judgedBy(row);

function probeOf(text) {
  const match = probeForm.exec(text);
  if (!match) return null;
  const [, page, id, item, across, down] = match;
  return { text, page, id, item: item === undefined ? null : Number(item), point: [Number(across ?? 50), Number(down ?? 50)] };
}

function stepOf(text) {
  const match = stepForm.exec(text);
  if (!match) return null;
  const at = match[1].indexOf(':');
  const [word, argument] = at < 0 ? [match[1], ''] : [match[1].slice(0, at), match[1].slice(at + 1)];
  return { text: match[1], word, argument, judged: match[2] === '*' };
}

export function readTable(text) {
  const [head, ...lines] = text.split('\n').filter((line) => line.trim());
  if (head !== columns.join('\t')) throw new Error(`gestures.tsv: the first line must be the columns ${columns.join(', ')}`);
  return lines.map((line) => {
    const fields = line.split('\t');
    const row = Object.fromEntries(columns.map((name, index) => [name, fields[index] ?? '']));
    const own = played(row);
    return { ...row, width: fields.length, probed: own ? probeOf(row.probe) : null, steps: own ? row.play.split(' ').map(stepOf) : [], expects: own ? row.expect.split(' ') : [] };
  });
}

function rowFaults(row, root, sources) {
  const faults = [];
  const need = (good, message) => (good ? null : faults.push(message));
  need(row.width === columns.length, `it has ${row.width} columns, not ${columns.length}`);
  need(gestures.includes(row.gesture), `unknown gesture "${row.gesture}"; one of ${gestures.join(', ')}`);
  need(columns.every((name) => row[name] !== ''), 'a column is empty: write - for nothing and ? for not found');
  need(row.gap === '-' || gapForm.test(row.gap), `the gap "${row.gap}" is not - or #N`);
  need(row.source === '-' || row.source.split(' ').every((key) => sources.has(key)), `a source of "${row.source}" does not stand in docs/gestures.md`);
  const other = judgedBy(row);
  need(!other || [join(root, 'tools/scenario/explore', other), join(root, 'scenarios', other)].some(existsSync), `it is judged by ${other}, which does not exist`);
  if (!played(row)) return faults;
  need(row.probed, `the probe "${row.probe}" is not PAGE#component[item]@x,y`);
  need(row.steps.every(Boolean), `the play "${row.play}" has a step this check does not know`);
  need(row.steps.filter((step) => step?.judged).length === 1 && row.steps.at(-1)?.judged, 'the last step, and only that one, is judged: mark it with *');
  need(row.expects.every((word) => expectForm.test(word)), `"${row.expect}" has an expectation this check does not know`);
  return faults;
}

export const sourcesOf = (doc) => new Set([...doc.matchAll(/^\| ([A-Z]\d+) \|/gm)].map(([, key]) => key));

export function tableFindings(rows, components, root, sources) {
  const findings = [];
  const seen = new Set();
  for (const row of rows) {
    findings.push(...rowFaults(row, root, sources).map((fault) => `${nameOf(row)}: ${fault}`));
    for (const component of row.component.split(' ')) {
      if (!components.has(component)) findings.push(`${nameOf(row)}: no catalog has a component ${component}: take it out`);
      const key = `${component} ${row.part} ${row.gesture}`;
      if (seen.has(key)) findings.push(`${key}: two rows`);
      seen.add(key);
      seen.add(`${component} ${row.gesture}`);
    }
  }
  for (const component of components) {
    const missing = gestures.filter((gesture) => !seen.has(`${component} ${gesture}`));
    if (missing.length > 0) findings.push(`${component}: no row says what ${missing.join(', ')} does: tools/scenario/gestures.tsv`);
  }
  return findings;
}
