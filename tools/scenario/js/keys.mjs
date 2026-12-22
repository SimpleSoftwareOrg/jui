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

// The value of a word a scenario writes, such as a pointer phase: a misspelled one would silently be the first of its kind.
export function named(table, kind, name) {
  const value = table.enums[`${kind}_${name}`];
  if (value === undefined) throw new Error(`unknown ${kind} ${name}`);
  return value;
}

export function modifierBits(table, names) {
  return names.reduce((bits, name) => bits | named(table, 'modifier', name), 0);
}
