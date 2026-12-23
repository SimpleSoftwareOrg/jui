// catalogs/hover.tsv (#870): what every component does under the mouse. This file reads the table and checks it by itself, without a
// runner: every component of the Basic catalog and of catalogs/*/catalog.json has a row, no row is left without its component, and every
// row is complete. hover.mjs plays the probes. The columns are described in docs/scenarios.md, "Hover".
const verdicts = ['none', 'feedback', 'hint', 'feedback+hint', 'hold'];
const cursors = ['default', 'pointer', 'text', 'column_resize', '-'];
const touchWays = ['tap', 'press', 'long_press', 'drag', '-'];
const keyboardWays = ['focus', 'arrows', 'context_key', 'name', '-'];
const platformKeyboards = ['none', 'text', 'number', '-'];
const columns = ['catalog', 'component', 'part', 'verdict', 'shows', 'cursor', 'touch', 'keyboard', 'platform_keyboard', 'gap', 'probe', 'reason'];
const probeForm = /^([\w/.]+(?::[\w-]+)?)#(\w+)(?:\[(\d+)\])?(!?)@(\d+,\d+(?:;\d+,\d+)*)$/;
const gapForm = /^(touch:)?#\d+$/;

export const saysHint = (row) => row.verdict.includes('hint');
export const quiet = (row) => row.verdict === 'none' || row.verdict === 'hold';
export const nameOf = (row) => `${row.component}.${row.part}`;

export function probeOf(text) {
  const match = probeForm.exec(text);
  if (!match) return null;
  const [, where, id, item, alone, points] = match;
  return { text, where, id, item: item === undefined ? null : Number(item), alone: alone === '!', points: points.split(';').map((pair) => pair.split(',').map(Number)) };
}

export function readTable(text) {
  const [head, ...lines] = text.split('\n').filter((line) => line.trim());
  if (head !== columns.join('\t')) throw new Error(`hover.tsv: the first line must be the columns ${columns.join(', ')}`);
  return lines.map((line) => {
    const fields = line.split('\t');
    const row = Object.fromEntries(columns.map((name, index) => [name, fields[index] ?? '']));
    const probes = row.probe === '-' ? [] : row.probe.split(' ');
    return { ...row, width: fields.length, probes: probes.map(probeOf), whole: gapForm.test(row.gap) && row.gap.startsWith('#') };
  });
}

function rowFaults(row) {
  const faults = [];
  const need = (good, message) => (good ? null : faults.push(message));
  need(row.width === columns.length, `it has ${row.width} columns, not ${columns.length}`);
  need(verdicts.includes(row.verdict), `unknown verdict "${row.verdict}"; one of ${verdicts.join(', ')}`);
  need(cursors.includes(row.cursor), `unknown cursor "${row.cursor}"`);
  need(touchWays.includes(row.touch), `unknown touch way "${row.touch}"`);
  need(keyboardWays.includes(row.keyboard), `unknown keyboard way "${row.keyboard}"`);
  need(platformKeyboards.includes(row.platform_keyboard), `unknown platform keyboard "${row.platform_keyboard}"`);
  need(row.platform_keyboard !== '-' || row.probes.length === 0, 'it has a probe, so it must say which platform keyboard a tap asks for');
  need(row.gap === '-' || gapForm.test(row.gap), `the gap "${row.gap}" is not -, #N or touch:#N`);
  need(row.reason !== '', 'it gives no reason');
  need(row.probes.every(Boolean), `the probe "${row.probe}" is not SCREEN#component[item]!@x,y;x,y`);
  need(row.probes.every((probe) => !probe || probe.points.flat().every((share) => share <= 100)), `the probe "${row.probe}" points outside its component`);
  need(row.probes.length > 0 || row.verdict === 'none', 'it has no probe: only a part that draws nothing and does nothing may have none');
  if (saysHint(row)) {
    need(row.shows !== '', 'a hint must say what it shows');
    need(row.touch !== '-' && row.keyboard !== '-', 'a hint that only a mouse can reach: it needs a touch and a keyboard way');
  }
  return faults;
}

export function componentsOf(catalogs) {
  const names = [...catalogs].flatMap(([id, model]) => {
    const catalog = /\.jui\.(\w+)\.v\d+$/.exec(id)?.[1] ?? 'basic';
    return [...model.types.keys()].map((component) => `${catalog}.${component}`);
  });
  return new Set(names);
}

export function tableFindings(rows, components) {
  const findings = [];
  const seen = new Set();
  const listed = new Set(rows.map((row) => `${row.catalog}.${row.component}`));
  for (const row of rows) {
    const key = `${row.catalog}.${nameOf(row)}`;
    if (seen.has(key)) findings.push(`${nameOf(row)}: two rows for one part`);
    seen.add(key);
    if (row.component !== '*' && !components.has(`${row.catalog}.${row.component}`)) findings.push(`${nameOf(row)}: no component ${row.component} in the ${row.catalog} catalog: remove its row`);
    findings.push(...rowFaults(row).map((fault) => `${nameOf(row)}: ${fault}`));
  }
  for (const each of components) {
    if (!listed.has(each)) findings.push(`${each}: the component has no row: say in catalogs/hover.tsv what it does under the mouse, or none and why`);
  }
  return findings;
}
