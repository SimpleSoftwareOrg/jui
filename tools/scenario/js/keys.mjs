const namedBase = 0x110000;
const named = ['Enter', 'Backspace', 'Delete', 'Tab', 'Escape', 'ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End',
  'PageUp', 'PageDown', 'Insert', 'CapsLock', 'Shift', 'Control', 'Alt', 'Meta', 'ContextMenu',
  'F1', 'F2', 'F3', 'F4', 'F5', 'F6', 'F7', 'F8', 'F9', 'F10', 'F11', 'F12'];

export function keyCode(name) {
  const position = named.indexOf(name);
  if (position >= 0) return namedBase + position;
  if (name === 'Space') return 0x20;
  const points = [...name];
  if (points.length === 1) return points[0].codePointAt(0);
  throw new Error(`unknown key ${name}`);
}

export function modifierBits(table, names) {
  return names.reduce((bits, name) => bits | (table.enums[`modifier_${name}`] ?? 0), 0);
}
