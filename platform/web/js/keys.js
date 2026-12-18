const namedBase = 0x110000;
const named = ['Enter', 'Backspace', 'Delete', 'Tab', 'Escape', 'ArrowLeft', 'ArrowRight', 'ArrowUp', 'ArrowDown', 'Home', 'End',
  'PageUp', 'PageDown', 'Insert', 'CapsLock', 'Shift', 'Control', 'Alt', 'Meta', 'ContextMenu',
  'F1', 'F2', 'F3', 'F4', 'F5', 'F6', 'F7', 'F8', 'F9', 'F10', 'F11', 'F12'];

export const unidentified = 0;

export function keyCode(key) {
  const position = named.indexOf(key);
  if (position >= 0) return namedBase + position;
  const points = [...key];
  return points.length === 1 ? points[0].codePointAt(0) : unidentified;
}

export function keyName(code) {
  return code >= namedBase && code - namedBase < named.length ? named[code - namedBase] : String.fromCodePoint(code);
}
