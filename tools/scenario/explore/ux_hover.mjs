// The explorer's hover step (#874): {"hover": "HANDLE"} rests the mouse on a node of the tree, at the centre of its hit area or at
// "at": [x, y] percent of it. The pointer leaves first, so the line that step prints compares the frame with the pointer on the node
// against the frame without a pointer, and the rows of catalogs/hover.tsv for that component follow it.
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { drawsBySlot, inside, reaction, sdkValues } from './hover.mjs';
import { nameOf, readTable } from './hover_table.mjs';
import { catalogOf } from './ux_finding.mjs';
import { root } from './ux_session.mjs';

// The pointer cannot rest on what is outside the viewport: a hover there would only print "nothing".
function pointOn(tree, handle, at, { placeOf, viewport }) {
  const id = handle.replace(/^#/, '');
  const node = tree.byHandle.get(id);
  if (!node) throw new Error(`hover: no node #${id} in the tree now`);
  const [across, down] = inside(placeOf(tree.result, node), at);
  const [width, height] = viewport;
  if (across >= 0 && down >= 0 && across < width && down < height) return [across, down];
  throw new Error(`hover: #${id} is at ${across},${down}, outside the viewport ${width}x${height}: scroll to it first, {"scroll": [x, y, dy]} with x,y on the list and dy of about ${down - Math.round(height / 2)}`);
}

export function hoverLines(line, tree, scale, place) {
  if (line.hover === undefined) return [line];
  const { hover, at = [50, 50], ...rest } = line;
  let point = hover;
  if (typeof hover === 'string') {
    point = pointOn(tree, hover, at, place).map((each) => Math.round(each * scale));
  }
  return [{ leave: true }, { expect: {} }, { ...rest, hover: point, ...(typeof hover === 'string' ? { on: hover.replace(/^#/, '') } : {}) }, { expect: {} }];
}

function lit(sdk, rest, now, names) {
  const before = drawsBySlot(rest);
  const after = drawsBySlot(now);
  const slots = [...new Set([...before.keys(), ...after.keys()])];
  const changed = slots.filter((slot) => names[slot]?.componentId && reaction(sdk, before.get(slot) ?? [], after.get(slot) ?? []).what.includes('feedback'));
  return changed.map((slot) => names[slot].componentId);
}

function told(sdk, rest, now, names) {
  const { what, texts } = reaction(sdk, [...drawsBySlot(rest).values()].flat(), [...drawsBySlot(now).values()].flat());
  const on = lit(sdk, rest, now, names);
  const parts = [what.includes('feedback') ? `feedback on ${on.join(', ') || 'the surface'}` : null, texts.length ? `hint ${texts.map((text) => `"${text}"`).join(', ')}` : null];
  return { line: `hover: ${parts.filter(Boolean).join(', ') || 'nothing'}; cursor ${now.cursor}`, on };
}

const rowLine = (row) => `  hover_row: ${row.catalog} ${row.component} ${row.part} ${row.verdict} ${row.shows || '-'} ${row.touch} ${row.keyboard}: ${row.reason}${row.gap === '-' ? '' : ` (gap ${row.gap})`}`;

// A node that opens a Popover or a Menu answers for it too: the anchor row is the panel's, not the node's.
function anchorRows(table, components, componentId) {
  const opens = (each) => each.child === componentId || each.trigger === componentId || each.children?.[0] === componentId;
  const opened = components.filter(opens).map((each) => each.component);
  return table.filter((row) => row.part === 'anchor' && opened.includes(row.component)).map(rowLine);
}

function rowsOf(table, messages, componentId) {
  const components = messages.flatMap((message) => message.updateComponents?.components ?? []);
  const type = components.find((component) => component.id === componentId)?.component;
  const catalog = catalogOf(messages, componentId);
  const rows = table.filter((row) => row.catalog === catalog && row.component === type);
  const anchored = anchorRows(table, components, componentId);
  return rows.length + anchored.length ? [...rows.map(rowLine), ...anchored] : [`  no row for ${nameOf({ component: type ?? componentId, part: '*' })} of the ${catalog} catalog in catalogs/hover.tsv`];
}

export function hoverReport(added, results, stepper) {
  const sdk = sdkValues(root);
  const table = readTable(readFileSync(join(root, 'catalogs/hover.tsv'), 'utf8'));
  const out = [];
  let checks = 0;
  for (const line of added) {
    if (line.hover !== undefined) {
      const { line: text, on } = told(sdk, results[checks - 1], results[checks], stepper.names.components);
      const ids = line.on ? [line.on.replace(/\[\d+\]$/, '')] : on;
      out.push(text, ...ids.flatMap((id) => rowsOf(table, stepper.messages, id)));
    }
    checks += line.expect === undefined ? 0 : 1;
  }
  return out;
}
