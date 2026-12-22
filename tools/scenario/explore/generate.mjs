import { roles } from '../js/invariants.mjs';
import { withDeviceScale } from '../js/transforms.mjs';

export const generatorVersion = 3;

const frameMicroseconds = 16000;
const longPressMicroseconds = 700000;
const doubleTapMicroseconds = 120000;
const dragMoves = 4;
const flingMoves = 2;
const flingMicroseconds = 8000;
const unsigned = 4294967296;
const none = 4294967295;
const golden = 0x9e3779b9;
const editableRoles = new Set(['textbox']);
const keys = [['Tab'], ['Tab', 'shift'], ['ArrowDown'], ['ArrowUp'], ['ArrowLeft'], ['ArrowRight'], ['Enter'], ['Space'], ['Escape'], ['Home'], ['End'],
  ['PageDown'], ['PageUp'], ['ArrowDown', 'shift'], ['ArrowUp', 'shift'], ['Space', 'shift'], ['ContextMenu']];
const wheel = [-400, -120, -40, 40, 120, 400];
const viewports = [[320, 480], [360, 640], [390, 844], [480, 640], [768, 1024], [1024, 768]];
const pointerKinds = { tap: 4, long_press: 1, double_tap: 1, drag: 1, fling: 1, wheel: 1, hover: 1, right_click: 0.5, shift_tap: 0.5 };
const mouseOnly = new Set(['wheel', 'hover', 'right_click', 'shift_tap']);
const globalKinds = { page: 2, key: 3, text: 1, ime: 0.5, viewport: 0.3, preferences: 0.3 };
const typingBoost = 6;
const pages = [-1500, -600, 600, 1500];

export function seeded(seed) {
  let state = (seed >>> 0) ^ golden;
  return () => {
    state = (state + golden) >>> 0;
    let mixed = state;
    mixed = Math.imul(mixed ^ (mixed >>> 16), 0x85ebca6b) >>> 0;
    mixed = Math.imul(mixed ^ (mixed >>> 13), 0xc2b2ae35) >>> 0;
    return ((mixed ^ (mixed >>> 16)) >>> 0) / unsigned;
  };
}

export function pick(random, list) {
  return list[Math.floor(random() * list.length)];
}

export function weighted(random, choices) {
  const total = choices.reduce((sum, choice) => sum + choice.weight, 0);
  let left = random() * total;
  for (const choice of choices) {
    left -= choice.weight;
    if (left < 0) return choice;
  }
  return choices.at(-1);
}

const grammar = {
  long: (random) => 'The quick brown fox jumps over the lazy dog '.repeat(1 + Math.floor(random() * 3)).trim(),
  word: (random) => 'Supercalifragilisticexpialidocious'.repeat(1 + Math.floor(random() * 2)),
  emoji: () => '😀🎉👍🏽🇧🇬',
  cyrillic: () => 'Здравей, свят',
  greek: () => 'Καλημέρα κόσμε',
  space: () => '   ',
  digits: (random) => String(Math.floor(random() * 1e9)),
  paste: () => 'Lorem ipsum dolor sit amet, '.repeat(20).trim(),
  short: () => 'abc',
};

export function sentence(random) {
  return grammar[pick(random, Object.keys(grammar))](random);
}

function byteLength(text) {
  return Buffer.byteLength(text, 'utf8');
}

function within(place, viewport) {
  const [, , left, top, width, height, hidden] = place;
  const [across, down] = [left + width / 2, top + height / 2];
  return hidden === 0 && width > 0 && height > 0 && across >= 0 && down >= 0 && across < viewport[0] && down < viewport[1];
}

function spot(random, place, viewport) {
  const [, , left, top, width, height] = place;
  const where = pick(random, ['centre', 'centre', 'edge', 'corner', 'inside']);
  const edgeAcross = random() < 0.5;
  const near = (low, size) => (random() < 0.5 ? low + 1 : low + size - 2);
  const along = (low, size, edge) => {
    if (where === 'corner' || (where === 'edge' && edge)) return near(low, size);
    return where === 'inside' ? low + random() * size : low + size / 2;
  };
  const clamp = (value, limit) => Math.min(Math.max(Math.round(value), 0), limit - 1);
  return [clamp(along(left, width, edgeAcross), viewport[0]), clamp(along(top, height, !edgeAcross), viewport[1])];
}

export class Clock {
  constructor(start = frameMicroseconds) {
    this.time = start;
  }

  next(step = frameMicroseconds) {
    this.time += step;
    return this.time;
  }
}

function tap(clock, [across, down]) {
  return [{ pointer: ['down', across, down], time: clock.next() }, { pointer: ['up', across, down], time: clock.next() }];
}

function moves(clock, [across, down], [toward, below], count, step) {
  const lines = [{ pointer: ['down', across, down], time: clock.next() }];
  for (let index = 1; index <= count; index += 1) {
    const share = index / count;
    lines.push({ pointer: ['move', Math.round(across + (toward - across) * share), Math.round(down + (below - down) * share)], time: clock.next(step) });
  }
  lines.push({ pointer: ['up', toward, below], time: clock.next(step) });
  return lines;
}

function pointerAction(random, clock, kind, point, viewport) {
  if (kind === 'tap') return tap(clock, point);
  if (kind === 'long_press') return [{ pointer: ['down', ...point], time: clock.next() }, { pointer: ['up', ...point], time: clock.next(longPressMicroseconds) }];
  if (kind === 'double_tap') {
    return [...tap(clock, point), { pointer: ['down', ...point], time: clock.next(doubleTapMicroseconds) }, { pointer: ['up', ...point], time: clock.next() }];
  }
  if (kind === 'wheel') return [{ scroll: [...point, pick(random, wheel)], time: clock.next() }];
  if (kind === 'hover') return [{ hover: point, time: clock.next() }, { hover: point, time: clock.next(longPressMicroseconds) }];
  if (kind === 'right_click') return [{ pointer: ['down', ...point, 'right'], time: clock.next() }, { pointer: ['up', ...point, 'right'], time: clock.next() }];
  if (kind === 'shift_tap') return [{ pointer: ['down', ...point, 'shift'], time: clock.next() }, { pointer: ['up', ...point, 'shift'], time: clock.next() }];
  const distance = Math.round((20 + random() * 280) * (random() < 0.5 ? -1 : 1));
  const vertical = random() < 0.7;
  const end = [point[0] + (vertical ? 0 : distance), point[1] + (vertical ? distance : 0)].map((value, axis) => Math.min(Math.max(value, 0), viewport[axis] - 1));
  return kind === 'fling' ? moves(clock, point, end, flingMoves, flingMicroseconds) : moves(clock, point, end, dragMoves, frameMicroseconds);
}

function imeLines(random, clock) {
  const word = pick(random, ['привет', 'καλή', 'naïve', 'дом']);
  const points = [...word];
  const lines = points.map((unused, index) => {
    const text = points.slice(0, index + 1).join('');
    return { ime: { phase: 'preedit', text, start: byteLength(text), end: byteLength(text) }, time: clock.next() };
  });
  return [...lines, { ime: { phase: 'preedit', text: '', start: 0, end: 0 }, time: clock.next() }, { type: word, time: clock.time }];
}

function inDevicePixels(lines, scale) {
  return scale === 1 ? lines : withDeviceScale(scale)(lines.map((value) => ({ line: 0, value }))).map((entry) => entry.value);
}

function pageAction(random, clock, variant) {
  const centre = [Math.floor(variant.viewport[0] / 2), Math.floor(variant.viewport[1] / 2)];
  const distance = pick(random, pages);
  if (!variant.touch) return [{ scroll: [...centre, distance], time: clock.next() }];
  const end = [centre[0], Math.min(Math.max(centre[1] - Math.sign(distance) * Math.floor(variant.viewport[1] / 3), 0), variant.viewport[1] - 1)];
  return moves(clock, centre, end, flingMoves, flingMicroseconds);
}

function globalAction(random, clock, kind, variant) {
  if (kind === 'key') {
    const [name, ...modifiers] = pick(random, keys);
    return [{ key: modifiers.length ? [name, ...modifiers] : name, time: clock.next() }];
  }
  if (kind === 'page') return inDevicePixels(pageAction(random, clock, variant), variant.scale ?? 1);
  if (kind === 'text') return [{ type: sentence(random), time: clock.next() }];
  if (kind === 'ime') return imeLines(random, clock);
  if (kind === 'viewport') {
    const [width, height] = pick(random, viewports);
    variant.viewport = [width, height];
    return [{ viewport: variant.scale === 1 ? [width, height] : [width, height, variant.scale], time: clock.next() }];
  }
  const preferences = {
    scheme: pick(random, ['light', 'dark']), contrast: pick(random, ['normal', 'high']), motion: pick(random, ['full', 'reduced']),
    textScale: pick(random, [100, 150, 200]), scroll: pick(random, ['android', 'ios', 'desktop']),
  };
  return [{ preferences, time: clock.next() }];
}

export function stateOf(result, types, names) {
  const a11y = new Map();
  for (const [slot, item, role, flags] of result?.a11y ?? []) if (!a11y.has(`${slot} ${item}`)) a11y.set(`${slot} ${item}`, { role: roles[role] ?? role, flags });
  const typeOf = (slot) => types.get(names.components[slot]?.componentId) ?? 'unknown';
  const [focusSlot, focusItem] = result?.focus ?? [none, none];
  const focused = focusSlot === none ? null : a11y.get(`${focusSlot} ${focusItem}`) ?? a11y.get(`${focusSlot} ${none}`) ?? { role: 'none', flags: 0 };
  return {
    places: result?.places ?? [],
    a11y,
    typeOf,
    focus: focused ? { type: typeOf(focusSlot), flags: focused.flags, editable: editableRoles.has(focused.role) } : null,
  };
}

function targetsOf(state, variant, kind) {
  return state.places.filter((each) => within(each, variant.viewport)).map((place) => {
    const [slot, item] = place;
    const flags = state.a11y.get(`${slot} ${item}`)?.flags ?? state.a11y.get(`${slot} 4294967295`)?.flags ?? 0;
    return { kind, place, key: `${state.typeOf(slot)}|${flags}|${kind}` };
  });
}

function novelty(coverage, options) {
  return options.reduce((sum, option) => sum + 1 / (1 + (coverage.get(option.key) ?? 0)), 0) / Math.max(options.length, 1);
}

export function generate(random, clock, state, variant, coverage) {
  const focus = state.focus ?? { type: 'none', flags: 0, editable: false };
  const kinds = [
    ...Object.entries(pointerKinds).filter(([kind]) => !(variant.touch && mouseOnly.has(kind))).map(([kind, base]) => ({ kind, base, options: targetsOf(state, variant, kind) })),
    ...Object.entries(globalKinds).map(([kind, base]) => ({
      kind, base: base * ((kind === 'text' || kind === 'ime') && focus.editable ? typingBoost : 1),
      options: [{ kind, place: null, key: `${focus.type}|${focus.flags}|${kind}` }],
    })),
  ].filter((entry) => entry.options.length);
  const family = weighted(random, kinds.map((entry) => ({ ...entry, weight: entry.base * novelty(coverage, entry.options) })));
  const chosen = weighted(random, family.options.map((option) => ({ ...option, weight: 1 / (1 + (coverage.get(option.key) ?? 0)) })));
  coverage.set(chosen.key, (coverage.get(chosen.key) ?? 0) + 1);
  const lines = chosen.place
    ? inDevicePixels(pointerAction(random, clock, chosen.kind, spot(random, chosen.place, variant.viewport), variant.viewport), variant.scale ?? 1)
    : globalAction(random, clock, chosen.kind, variant);
  return { kind: chosen.kind, key: chosen.key, lines };
}
