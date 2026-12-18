const usages = {
  Enter: 0x28, Escape: 0x29, Backspace: 0x2a, Tab: 0x2b, Space: 0x2c, ' ': 0x2c, Delete: 0x4c, Insert: 0x49,
  Home: 0x4a, PageUp: 0x4b, End: 0x4d, PageDown: 0x4e, ArrowRight: 0x4f, ArrowLeft: 0x50, ArrowDown: 0x51, ArrowUp: 0x52,
};

export function keyCode(name) {
  if (usages[name] !== undefined) return usages[name];
  const lower = name.toLowerCase();
  if (lower.length === 1 && lower >= 'a' && lower <= 'z') return 0x04 + lower.charCodeAt(0) - 'a'.charCodeAt(0);
  if (lower.length === 1 && lower >= '1' && lower <= '9') return 0x1e + lower.charCodeAt(0) - '1'.charCodeAt(0);
  if (lower === '0') return 0x27;
  throw new Error(`unknown key ${name}`);
}

export function modifierBits(table, names) {
  return names.reduce((bits, name) => bits | (table.enums[`modifier_${name}`] ?? 0), 0);
}
