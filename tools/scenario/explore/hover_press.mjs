// The other half of hover_expected's sweep: a part that has no row of catalogs/hover.tsv is found by what a press does there. Every
// swept point where hover shows nothing (no draw changes, the default cursor) is pressed; a press that changes the draws or
// sends an action there acts where the user was told nothing would. One runner plays the presses in turn and a new one follows a press
// that acted, so each press meets the opening as it was. A press that only moves the focus or the
// text caret shows nothing to a mouse user and passes. A component with a row that names a gap for a part a press takes is excused.
export const dead = (opening, { rest, now }) => now.cursor === 'default' && rest.draws.join('\n') === now.draws.join('\n');

function acted(before, after) {
  return [
    before.draws.join('\n') !== after.draws.join('\n') && 'the frame changes',
    after.actions.length > 0 && 'an action is sent',
  ].filter(Boolean);
}

async function press(opening, [across, down]) {
  const [before, after] = await opening.play([
    { hover: [across, down] }, { expect: {} },
    { pointer: ['down', across, down] }, { pointer: ['up', across, down] }, { expect: {} },
  ]);
  return { what: acted(before, after), before };
}

function partAt(opening, frame, [across, down]) {
  const holds = ([, , left, top, width, height, hidden]) => hidden === 0 && across >= left && down >= top && across - left < width && down - top < height;
  const [slot, item] = frame.places.findLast(holds) ?? [];
  if (slot === undefined) return { name: 'no target' };
  const type = opening.tree.get(opening.idOf(slot))?.type;
  return { type, name: `${type ?? 'part'} ${opening.idOf(slot)} item ${item}` };
}

export async function deadPresses(open, { screen, excused }, points) {
  const found = new Map();
  let opening = null;
  for (const point of points) {
    if (!opening) {
      opening = open();
      await opening.rest();
    }
    const { what, before } = await press(opening, point);
    if (what.length === 0) continue;
    const { type, name } = partAt(opening, before, point);
    const key = `${name} ${what.join()}`;
    if (!excused.has(type)) found.set(key, found.get(key) ?? `${screen}: ${name}: a press at ${point.join(',')} acts (${what.join(', ')}), but hover shows nothing there and the default cursor`);
    await opening.close();
    opening = null;
  }
  await opening?.close();
  return [...found.values()];
}
