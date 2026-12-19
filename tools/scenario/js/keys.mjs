function snakeCase(name) {
  return name.replace(/([a-z0-9])([A-Z])/g, '$1_$2').toLowerCase();
}

export function keyCode(table, name) {
  if (name === 'Space') return 0x20;
  const points = [...name];
  if (points.length === 1) return points[0].codePointAt(0);
  const index = table.enums[`named_${snakeCase(name)}`];
  if (index === undefined) throw new Error(`unknown key ${name}`);
  return table.enums.key_named_base + index;
}

export function modifierBits(table, names) {
  return names.reduce((bits, name) => bits | (table.enums[`modifier_${name}`] ?? 0), 0);
}
