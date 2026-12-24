const step = 16000;
const movePieces = 4;
const openingWords = ['version', 'viewport', 'frame', 'preferences', 'expect'];
const inputKeys = ['viewport', 'frame', 'hover', 'leave', 'pointer', 'scroll', 'key', 'preferences', 'type', 'ime'];

function isInput(value) {
  return inputKeys.some((key) => value[key] !== undefined);
}

function advance(time, value) {
  if (Array.isArray(value.burst)) return value.burst.reduce((now, inner) => inner.time ?? now + step, time);
  return isInput(value) ? value.time ?? time + step : time;
}

function headerIndex(entries) {
  const index = entries.findIndex((entry) => entry.value.scenario !== undefined);
  return index < 0 ? -1 : index;
}

export function withPreferences(wanted) {
  return (entries) => {
    const out = entries.map((entry) => (entry.value.preferences === undefined ? entry
      : { line: entry.line, value: { ...entry.value, preferences: { ...wanted, ...entry.value.preferences } } }));
    const at = headerIndex(entries) + 1;
    const first = entries[at]?.line ?? 1;
    out.splice(at, 0, { line: first, value: { preferences: { ...wanted }, time: 0 } });
    return out;
  };
}

const written = (value) => ['string', 'number', 'boolean'].includes(typeof value) || Array.isArray(value) && value.every((each) => typeof each === 'string');
const rootPath = (path) => path === undefined || path === '' || path === '/';

// Every setting written in the page that the catalog lets be bound (`bindable`: component name to property names) comes from the data model
// instead (#1171): a bound setting draws and reads as a written one. Not the property an input writes (`needsPath`, component name to property names):
// without a path the input is read-only by design (#1500).
export function boundSettings(bindable, needsPath) {
  return (entries) => {
    const held = new Map();
    let count = 0;
    const out = [];
    for (const { line, value } of entries) {
      const update = value.updateComponents;
      const data = value.updateDataModel;
      if (update) {
        const values = held.get(update.surfaceId) ?? {};
        const added = [];
        const components = update.components.map((component) => Object.fromEntries(Object.entries(component).map(([name, given]) => {
          if (!bindable.get(component.component)?.has(name) || needsPath[component.component]?.includes(name) || !written(given)) return [name, given];
          const key = `b${count++}`;
          values[key] = given;
          added.push(key);
          return [name, { '@path': `/__bound/${key}` }];
        })));
        held.set(update.surfaceId, values);
        if (added.length) out.push({ line, value: { version: value.version, updateDataModel: { surfaceId: update.surfaceId, path: '/__bound', value: { ...values } } } });
        out.push({ line, value: { ...value, updateComponents: { ...update, components } } });
      } else if (data && rootPath(data.path) && held.has(data.surfaceId) && typeof data.value === 'object' && data.value !== null) {
        out.push({ line, value: { ...value, updateDataModel: { ...data, value: { ...data.value, __bound: held.get(data.surfaceId) } } } });
      } else {
        out.push({ line, value });
      }
    }
    return out;
  };
}

function deviceScaled(value, ratio) {
  const scaled = (part) => Math.round(part * ratio);
  if (value.burst) return { ...value, burst: value.burst.map((inner) => deviceScaled(inner, ratio)) };
  // A raw record: positions and deltas are in device pixels (docs/records.md).
  if (value.record === 'pointer') {
    const moved = ['pos_x', 'pos_y', 'delta_x', 'delta_y'].filter((name) => name in value.values);
    return { ...value, values: { ...value.values, ...Object.fromEntries(moved.map((name) => [name, scaled(value.values[name])])) } };
  }
  if (value.viewport) {
    const [width, height, scale = 1] = value.viewport;
    return { ...value, viewport: [width, height, scale * ratio] };
  }
  if (value.pointer) {
    const [phase, x, y, ...rest] = value.pointer;
    return { ...value, pointer: [phase, scaled(x), scaled(y), ...rest] };
  }
  if (value.hover) return { ...value, hover: value.hover.map(scaled) };
  if (value.scroll) {
    const [x, y, delta, across = 0] = value.scroll;
    return { ...value, scroll: [scaled(x), scaled(y), scaled(delta), scaled(across)] };
  }
  return value;
}

export function withDeviceScale(ratio) {
  return (entries) => entries.map(({ line, value }) => ({ line, value: deviceScaled(value, ratio) }));
}

function splitMove(line, value, from, time, previous) {
  const [, x, y, ...rest] = value.pointer;
  const pieces = [];
  for (let piece = 1; piece <= movePieces; piece += 1) {
    const at = (start, end) => Math.round(start + ((end - start) * piece) / movePieces);
    pieces.push({ line, value: { ...value, pointer: ['move', at(from[0], x), at(from[1], y), ...rest], time: at(previous, time) } });
  }
  return pieces;
}

export function splitMoves(entries) {
  const out = [];
  let time = 0;
  let position = null;
  let pressed = false;
  for (const { line, value } of entries) {
    const previous = time;
    time = advance(time, value);
    if (value.pointer) {
      const [phase, x, y] = value.pointer;
      if (phase === 'move' && pressed && position) out.push(...splitMove(line, value, position, time, previous));
      else out.push({ line, value });
      pressed = phase === 'down' ? true : phase === 'up' ? false : pressed;
      position = [x, y];
    } else {
      out.push({ line, value });
      pressed = value.leave || value.burst ? false : pressed;
    }
  }
  return out;
}

// A text of up to 1,000 characters comes one by one. A longer one is a paste: it comes in 1,000 pieces, or the 4,500 letters of a full field
// take a runner four minutes.
const mostPieces = 1000;
const pieces = (text) => {
  const characters = [...text];
  const size = Math.ceil(characters.length / mostPieces);
  return size < 2 ? characters : Array.from({ length: Math.ceil(characters.length / size) }, (_, at) => characters.slice(at * size, (at + 1) * size).join(''));
};

// The text that ends a composition is one commit, never keys typed one by one, so it stays whole.
export function typeByCharacter(entries) {
  const out = [];
  let time = 0;
  let composing = false;
  for (const { line, value } of entries) {
    time = advance(time, value);
    const whole = composing;
    composing = value.ime ? Boolean(value.ime.text) : composing && value.type === undefined;
    if (typeof value.type !== 'string' || whole || pieces(value.type).length < 2) out.push({ line, value });
    else for (const piece of pieces(value.type)) out.push({ line, value: { ...value, type: piece, time } });
  }
  return out;
}

export function typeThroughIme(entries) {
  const out = [];
  let time = 0;
  for (const { line, value } of entries) {
    time = advance(time, value);
    if (typeof value.type !== 'string' || value.type === '') {
      out.push({ line, value });
      continue;
    }
    let composed = '';
    for (const piece of pieces(value.type)) {
      composed += piece;
      const end = Buffer.byteLength(composed);
      out.push({ line, value: { ime: { phase: 'preedit', text: composed, start: end, end }, time } });
    }
    out.push({ line, value: { ime: { phase: 'preedit', text: '' }, time } });
    out.push({ line, value: { ...value, time } });
  }
  return out;
}

export function isOpening(value) {
  return value.version !== undefined || value.agent === 'start' || Object.keys(value).every((key) => key === 'time' || openingWords.includes(key));
}

export function openingAt(preferences, fit) {
  return (entries) => {
    const at = headerIndex(entries) + 1;
    const lines = entries.slice(at);
    const cut = lines.findIndex(({ value }) => !isOpening(value));
    const kept = lines.slice(0, cut < 0 ? lines.length : cut).filter(({ value }) => value.expect === undefined);
    const first = lines[0]?.line ?? 1;
    const last = kept.at(-1)?.line ?? first;
    const opened = kept.map(({ line, value }) => {
      if (value.viewport) return { line, value: { ...value, viewport: fit(value.viewport) } };
      return value.preferences ? { line, value: { ...value, preferences: { ...value.preferences, ...preferences } } } : { line, value };
    });
    return [...entries.slice(0, at), { line: first, value: { preferences: { ...preferences }, time: 0 } }, ...opened, { line: last, value: { expect: {} } }];
  };
}
