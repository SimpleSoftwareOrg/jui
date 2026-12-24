// catalogs/motion.tsv (#1501): what moves when a component changes its state, in the Ant theme and in the Material theme. This file reads
// the table and checks it by itself, without a runner; motion.mjs plays it. The columns are described in docs/scenarios.md, "Motion".
const columns = ['catalog', 'component', 'change', 'ant', 'material', 'mui', 'antd', 'gap', 'probe', 'play', 'reason'];
export const themes = ['ant', 'material'];
export const words = ['place', 'size', 'shape', 'colour', 'opacity', 'text', 'effect'];
const verdictForm = /^(?:none|jumps(?: \([a-z,]+\))?|([a-z,]+) (\d+)(?: \(([a-z,]+)\))?)$/;
const probeForm = /^(\w+)#(\w+)(?:\[(\d+)\])?(?:@(\d+),(\d+))?$/;
const gapForm = /^(?:(ant|material):)?#\d+$/;
const stepForm = /^(hover|leave|down|up|tab|shift_tab|key:\S+?|type:\S+?|log:\S+?|wheel:-?\d+|drag:\d+,\d+|data:\/\S*?=\S+?)(\*?)$/;

export const nameOf = (row) => `${row.component}.${row.change}`;
const list = (text) => (text ? text.split(',') : []);

// "colour,opacity 200 (size)": colour and opacity must move and be done after 200 ms, the size may move with them.
export function verdictOf(text) {
  const match = verdictForm.exec(text);
  if (!match) return null;
  const may = list(match[3] ?? /\((.*)\)/.exec(text)?.[1]);
  return { text, moves: list(match[1]), most: Number(match[2] ?? 0), may, none: text === 'none' };
}

export function probeOf(text) {
  const match = probeForm.exec(text);
  if (!match) return null;
  const [, page, id, item, across, down] = match;
  return { text, page, id, item: item === undefined ? null : Number(item), point: [Number(across ?? 50), Number(down ?? 50)] };
}

function valueOf(text) {
  try {
    return JSON.parse(text);
  } catch {
    return text;
  }
}

export function stepOf(text) {
  const match = stepForm.exec(text);
  if (!match) return null;
  const [word, ...rest] = match[1].split(':');
  const argument = rest.join(':');
  const cut = argument.indexOf('=');
  return { text: match[1], word, judged: match[2] === '*', argument: word === 'data' ? { path: argument.slice(0, cut), value: valueOf(argument.slice(cut + 1)) } : argument };
}

export function readTable(text) {
  const [head, ...lines] = text.split('\n').filter((line) => line.trim());
  if (head !== columns.join('\t')) throw new Error(`motion.tsv: the first line must be the columns ${columns.join(', ')}`);
  return lines.map((line) => {
    const fields = line.split('\t');
    const row = Object.fromEntries(columns.map((name, index) => [name, fields[index] ?? '']));
    const gaps = row.gap === '-' ? [] : row.gap.split(' ');
    return { ...row, width: fields.length, verdicts: Object.fromEntries(themes.map((theme) => [theme, verdictOf(row[theme])])), gaps,
      probed: row.probe === '-' ? null : probeOf(row.probe), steps: row.play === '-' ? [] : row.play.split(' ').map(stepOf) };
  });
}

export const gapOf = (row, theme) => row.gaps.find((gap) => !gap.includes(':') || gap.startsWith(`${theme}:`)) ?? null;

function rowFaults(row) {
  const faults = [];
  const need = (good, message) => (good ? null : faults.push(message));
  need(row.width === columns.length, `it has ${row.width} columns, not ${columns.length}`);
  for (const theme of themes) {
    const verdict = row.verdicts[theme];
    need(verdict && [...verdict.moves, ...verdict.may].every((word) => words.includes(word)), `the ${theme} verdict "${row[theme]}" is not none, jumps or WORDS MS (WORDS), with words of ${words.join(', ')}`);
    need(!verdict || verdict.none === (row.steps.length === 0), 'only a component without a state of its own is none, and only it has nothing to play');
  }
  need(row.gaps.every((gap) => gapForm.test(gap)), `the gap "${row.gap}" is not -, #N, ant:#N or material:#N`);
  need(row.mui !== '' && row.antd !== '', 'it does not say what Material UI and Ant do and where that is written, or - for nothing');
  need(row.reason !== '', 'it gives no reason');
  need(row.probe === '-' || row.probed, `the probe "${row.probe}" is not PAGE#component[item]@x,y`);
  need(row.steps.every(Boolean), `the play "${row.play}" has a step this check does not know`);
  need(row.steps.length === 0 || (row.probed && row.steps.some((step) => step?.judged)), 'it needs a probe, and a step with * that is judged');
  return faults;
}

export function tableFindings(rows, components) {
  const findings = [];
  const seen = new Set();
  const listed = new Set(rows.map((row) => `${row.catalog}.${row.component}`));
  for (const row of rows) {
    const key = `${row.catalog}.${nameOf(row)}`;
    if (seen.has(key)) findings.push(`${nameOf(row)}: two rows for one change`);
    seen.add(key);
    if (row.component !== '*' && !components.has(`${row.catalog}.${row.component}`)) findings.push(`${nameOf(row)}: no component ${row.component} in the ${row.catalog} catalog: remove its row`);
    findings.push(...rowFaults(row).map((fault) => `${nameOf(row)}: ${fault}`));
  }
  for (const each of components) {
    if (!listed.has(each)) findings.push(`${each}: the component has no row: say in catalogs/motion.tsv what moves when its state changes, or none and why`);
  }
  return findings;
}
