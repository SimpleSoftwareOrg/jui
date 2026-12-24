import { readFileSync, writeFileSync } from 'node:fs';
import { Compiler, Interner } from './a2ui.mjs';
import { expectKeys, rowKeys, rowsKeys } from './check.mjs';
import { a11yKeys } from './invariants.mjs';
import { NONE, encodeRecord, loadTable } from './records.mjs';
import { keyCode, modifierBits, named } from './keys.mjs';
import { Pace } from './pace.mjs';

export const step = { records: 1, check: 2, tap: 3, options: 4, burst: 5, packages: 6, a11y: 7 };
const option = { touch: 1, phone: 2, reach: 4, checksOnly: 256, extraFrames: 512, packagesLate: 1024, traceScroll: 2048, finger: 4096, seedShift: 16 };
const headerKeys = ['title', 'matrix', 'agent', 'device', 'page', 'browser', 'pointer', 'packages', 'trace', 'cadence', 'variants', 'known', 'knownInVariants',
  'knownAtOpening', 'cutAtOpening', 'knownLive', 'knownReach', 'knownTwins', 'noTwins', 'notLive', 'refusedMessages', 'session', 'explore', 'ux', 'unknownKeys', 'motion'];
const preferenceKeys = ['scheme', 'contrast', 'motion', 'textScale', 'scroll'];
const pointerUnit = 64;
const scaleUnit = 1024;
const rightButton = 2;

// "touch" plays every press as a finger; "mouse" is a page about the mouse, which the live web test leaves out by touch
function checkPointer({ pointer, device }) {
  if (pointer === undefined || pointer === 'touch' || (pointer === 'mouse' && device !== 'phone')) return;
  throw new Error(`pointer: ${pointer} is not "touch" or "mouse", or a phone's page names the mouse`);
}

export function readScenario(path) {
  const lines = readFileSync(path, 'utf8').split('\n');
  const entries = [];
  lines.forEach((line, index) => {
    if (line.trim() === '' || line.trimStart().startsWith('//')) return;
    try {
      entries.push({ line: index + 1, value: JSON.parse(line) });
    } catch (error) {
      throw new Error(`${path}:${index + 1}: ${error.message}`);
    }
  });
  return entries;
}

function onlyKnown(place, given, known) {
  const unknown = Object.keys(given ?? {}).filter((key) => !known.includes(key));
  if (unknown.length) throw new Error(`${place}: unknown key ${unknown.join(', ')}, so nothing would check it; known: ${known.join(', ')}`);
}

// "notLive": {"PASSES": "#N why the web does not play it"}, PASSES `all` or some of mouse,touch,webgl,webkit, each maybe `sometimes:`
const livePass = '(sometimes:)?(mouse|touch|webgl|webkit)';
function checkNotLive(given = {}) {
  for (const [passes, why] of Object.entries(given)) {
    if (!new RegExp(`^(all|${livePass}(,${livePass})*)$`).test(passes)) throw new Error(`notLive: ${passes} is not all or some of mouse,touch,webgl,webkit, each maybe sometimes:`);
    if (!/^#\d+ .{10}/.test(why)) throw new Error(`notLive ${passes}: "#N reason", the issue and why the web does not play it`);
  }
}

// "cutAtOpening": {"COMPONENT": "why this target may be cut at the side when the page opens at 320 px and 200 % text"}
function checkCut(given = {}) {
  for (const [component, why] of Object.entries(given)) {
    if (!(why?.length >= 10)) throw new Error(`cutAtOpening ${component}: say why it may open cut`);
  }
}

function checkKeys(expect) {
  onlyKnown('expect', expect, expectKeys);
  for (const [id, wanted] of Object.entries(expect.a11y ?? {})) onlyKnown(`expect a11y ${id}`, wanted, a11yKeys);
  for (const [id, wanted] of Object.entries(expect.a11yRows ?? {})) {
    onlyKnown(`expect a11yRows ${id}`, wanted, rowsKeys);
    for (const entry of wanted.entries ?? []) onlyKnown(`expect a11yRows ${id} entry`, entry, rowKeys);
  }
}

const numbers = (least, most) => (value) => Array.isArray(value) && value.length >= least && value.length <= most && value.every(Number.isFinite);
const strings = (value) => Array.isArray(value) && value.every((word) => typeof word === 'string');
const object = (value) => typeof value === 'object' && value !== null && !Array.isArray(value);

// The form each step takes. Another one was taken apart all the same: {"hover": "delete"} became the point ("d", "e"), nothing was
// hovered, and the picture was stored as the hovered one (#1762).
const forms = {
  hover: ['[x, y]', numbers(2, 2)],
  scroll: ['[x, y, down] or [x, y, down, across]', numbers(3, 4)],
  viewport: ['[width, height] or [width, height, scale]', numbers(2, 3)],
  pointer: ['["down", x, y, modifier...]', (value) => Array.isArray(value) && typeof value[0] === 'string' && numbers(2, 2)(value.slice(1, 3)) && strings(value.slice(3))],
  key: ['"name" or ["name", modifier...]', (value) => typeof value === 'string' || (strings(value) && value.length > 0)],
  type: ['"text"', (value) => typeof value === 'string'],
  leave: ['true', (value) => value === true],
  frame: ['a wall clock or true', (value) => value === true || Number.isFinite(value)], // true: a frame whose wall clock does not matter, as sweeps write it
  time: ['a number', Number.isFinite],
  refused: ['a number', Number.isFinite],
  ime: ['{"phase": ...}', object],
  preferences: ['{...}', object],
  burst: ['[step, ...]', (value) => Array.isArray(value) && value.every(object)],
};

export function checkForm(value) {
  for (const [name, [form, holds]] of Object.entries(forms)) {
    if (value[name] !== undefined && !holds(value[name])) throw new Error(`${name}: ${JSON.stringify(value[name])} is not ${form}`);
  }
  if (Array.isArray(value.burst)) value.burst.forEach(checkForm);
}

// A scenario checks something, and what its last input does is checked too.
export function uncheckedEnd(entries) {
  const last = entries.findLastIndex(({ value }) => value.expect !== undefined);
  if (last < 0) return 'it has no expect line, so it checks nothing';
  return last < entries.length - 1 ? `line ${entries[last + 1].line}: nothing checks what comes after the last expect` : null;
}

// The core judges a press by what the person has seen (#1284), and the runner hands a picture over only at an expect: a frame line moves the
// clock. An agent that writes, waits for a frame line and writes again means that the first page stood there. Without an expect nobody saw it,
// and the press after it is judged as on another page.
export function unseenPage(entries) {
  let [drawn, changed, ticked, unseen] = [false, false, false, 0];
  for (const { line, value } of entries) {
    if (value.expect !== undefined) [changed, ticked, unseen] = [false, false, 0];
    else if (value.version !== undefined || value.agent !== undefined) {
      if (ticked) unseen = line;
      drawn ||= Boolean(value.agent ?? value.updateComponents ?? value.createSurface?.components);
      [changed, ticked] = [drawn, false];
    } else if (value.frame !== undefined) ticked = changed;
    else if (unseen && (value.tap !== undefined || value.pointer?.[0] === 'down')) {
      return `line ${line}: the page that line ${unseen} replaces was never handed over, so the press is not judged by it: put {"expect": {}} before line ${unseen}`;
    }
  }
  return null;
}

export function compileScenario(table, entries, createAgent = null, variant = {}) {
  const steps = [];
  const checks = [];
  let batch = [];
  let sequence = 1;
  let time = 0;
  let current = 0;
  const pace = new Pace();
  const lines = [];
  const taps = [];
  const messages = [];
  const send = (message) => {
    messages.push({ line: current, message });
    pace.message();
    compiler.message(message);
  };
  const interner = new Interner(table);
  const record = (kind, values) => {
    lines[sequence] = current;
    batch.push(encodeRecord(table, kind, values, sequence++));
  };
  const flush = () => {
    if (batch.length === 0) return;
    steps.push({ tag: step.records, payload: concat(batch) });
    batch = [];
  };
  const compiler = new Compiler(table, interner, record);
  // Every host sends the time before it draws. In a page that plays full motion the runner gets it too, before each input that has no `frame`
  // line of its own: a colour's way counts from there (#1501).
  let wall = 0;
  const hostTick = (value) => {
    wall = value.frame ?? wall;
    if (input.motion === 'full' && value.frame === undefined) record('frame', { time, wall, frame: 0 });
  };
  const input = { table, record, interner, now: (value) => { const pause = pace.before(value); time = value.time ?? time + pause; hostTick(value); return time; }, surface: null };
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  input.device = header.device === 'phone' ? table.enums.device_phone : table.enums.device_other;
  if (header.page) input.device |= table.enums.device_window;
  if (header.browser) input.device |= table.enums.device_browser;
  input.finger = variant.finger || header.pointer === 'touch' || header.device === 'phone';
  input.motion = motionOf(header);
  input.pinned = entries.some(({ value }) => value.frame !== undefined && value.time !== undefined);
  const agent = header.agent && createAgent ? createAgent(header.agent) : null;
  let lastActions = [];
  const options = checkOptions(header) | (input.finger ? option.finger : 0) | cadenceOptions({ cadence: header.cadence, ...variant });
  if (options) steps.push({ tag: step.options, payload: words([options, 0]) });
  for (const { line, value } of entries) {
    current = input.line = line;
    watchWall(input, value);
    try {
      checkForm(value);
      if (value.version !== undefined) send(value);
      else if (value.agent !== undefined) {
        if (!agent) throw new Error('an agent line needs "agent" in the scenario line');
        const answered = value.actions ?? lastActions;
        for (const message of value.agent === 'start' ? agent.start() : answered.flatMap((action) => agent.act(action))) send(message);
      } else if (value.expect !== undefined) {
        checkKeys(value.expect);
        input.checkedSinceUp = true;
        lastActions = value.expect.actions ?? [];
        flush();
        steps.push(checkStep(checks.length, value.expect));
        const cursorGone = input.tapped && value.expect.cursor !== undefined;
        checks.push({ line, expect: cursorGone ? { ...value.expect, cursor: 'default' } : value.expect });
      } else if (value.burst !== undefined) {
        flush();
        for (const entry of value.burst) inputRecord(input, entry);
        steps.push({ tag: step.burst, payload: concat(batch) });
        batch = [];
      } else if (value.packages === 'load') {
        flush();
        steps.push({ tag: step.packages, payload: words([value.bound ?? 0, value.bound === undefined ? 1 : 0]) });
      } else if (value.tap !== undefined) {
        const at = input.now(value);
        flush();
        steps.push(tapStep(interner, value.tap, at));
        taps.push(line);
      } else if (value.a11y !== undefined) {
        flush();
        steps.push(a11yStep(table, interner, value.a11y));
      } else if (value.scenario !== undefined) {
        onlyKnown('scenario', value.scenario, headerKeys);
        checkNotLive(value.scenario.notLive);
        checkPointer(value.scenario);
        checkCut(value.scenario.cutAtOpening);
      }
      else inputRecord(input, value);
    } catch (error) {
      throw new Error(`line ${line}: ${error.message}`);
    }
  }
  flush();
  return { steps: encodeSteps(steps), checks, names: interner.names(), lines, taps, messages, unpinned: input.unpinned ?? null };
}

function cadenceOptions({ cadence, seed = 0, reach = false }) {
  const checks = reach ? option.reach : 0;
  if (cadence === 'checks') return checks | option.checksOnly;
  return cadence === 'extra' ? (checks | option.extraFrames | ((seed & 0xffff) << option.seedShift)) >>> 0 : checks;
}

// The live page lets its clock go on at every expect, so two clicks that are close here are far apart there, and may be two single ones
// there and one double one here. A press that states such a "time" needs the clock pinned: a line with both "frame" and "time". Told in run.mjs, not
// thrown: the sweeps build entries of their own and play them natively only.
function watchClicks(input, phase, time, stated) {
  if (phase === 'down' && stated !== undefined && !input.pinned && input.checkedSinceUp && time - input.upAt < 1000000) {
    const apart = Math.round((time - input.upAt) / 1000);
    input.unpinned ??= `line ${input.line}: a click ${apart} ms after the last one with an expect between: add {"frame": 1766000000000, "time": 0} before the first press`;
  }
  if (phase === 'up') [input.upAt, input.checkedSinceUp] = [time, false];
}

// A windowed list asks once more when the view has rested (#1685), and in the live page a frame of its own may let that rest pass before the
// scenario's first {"frame": wall} line: the question then carries the real time, and a check after that line refuses it. So a scenario that
// acts before its first such line and expects the question after it needs one before the input (#1772).
const inputLines = ['pointer', 'tap', 'scroll', 'key', 'type', 'ime', 'a11y', 'burst'];

function watchWall(input, value) {
  if (value.frame !== undefined) input.walled = true;
  else if (!input.walled && inputLines.some((kind) => value[kind] !== undefined)) input.earlyLine ??= input.line;
  else if (input.walled && input.earlyLine && value.expect?.actions?.some((action) => action.name === 'jui.visibleRange')) {
    input.unpinned ??= `line ${input.line}: a jui.visibleRange after a "frame" line, and line ${input.earlyLine} acts before any: add {"frame": 1766000000000} before it`;
  }
}

// option_painted in src/runner.h: a check also says what is painted, item by item, and when the core wants the next frame.
const tracePaint = 8192;
// option_full_motion: a run plays with reduced motion, so that a picture never depends on when it is taken, unless the header says "motion": "full".
const fullMotion = 16384;

export function motionOf({ motion = 'reduced' }) {
  if (motion !== 'full' && motion !== 'reduced') throw new Error(`a scenario's motion is "full" or "reduced", not ${JSON.stringify(motion)}`);
  return motion;
}

function checkOptions(header) {
  const phone = header.device === 'phone';
  const late = header.packages === 'late' ? option.packagesLate : 0;
  const trace = { scroll: option.traceScroll, paint: tracePaint }[header.trace] ?? 0;
  return (phone || header.pointer === 'touch' ? option.touch : 0) | (phone ? option.phone : 0) | late | trace | (motionOf(header) === 'full' ? fullMotion : 0);
}

// A touch run presses with a finger. As in the browser (scenario_live.mjs), presses with a modifier and moves with nothing down are a mouse's.
function buttonsOf(input, phase, names) {
  const finger = input.finger && !names.length && (phase !== 'move' || input.down);
  if (phase !== 'move') input.down = phase === 'down';
  input.tapped = finger; // a finger leaves no hover, so no mouse cursor, until a mouse moves or presses
  return (names.includes('right') ? rightButton : 0) | (finger ? input.table.enums.button_touch : 0);
}

function inputRecord(input, entry) {
  const { table, record } = input;
  const time = input.now(entry);
  if (entry.record !== undefined) {
    if (!table.kinds[entry.record] || table.kinds[entry.record].value < table.kinds.pointer.value) throw new Error(`record: ${entry.record} is not an input kind`);
    const values = { ...(entry.values ?? {}), time };
    record(entry.record, values);
  } else if (entry.viewport) {
    const [width, height, scale = 1] = entry.viewport;
    record('viewport', { time, width: width * scale, height: height * scale, scale: Math.round(scale * scaleUnit), device: input.device });
  } else if (entry.frame !== undefined) {
    record('frame', { time, wall: entry.frame, frame: 0 });
  } else if (entry.hover) {
    const [x, y] = entry.hover;
    record('pointer', { time, phase: table.enums.pointer_move, pointer: 0, pos_x: x * pointerUnit, pos_y: y * pointerUnit });
  } else if (entry.leave) {
    record('pointer', { time, phase: table.enums.pointer_cancel, pointer: 0, pos_x: 0, pos_y: 0 });
  } else if (entry.pointer) {
    const [phase, x, y, ...modifiers] = entry.pointer;
    watchClicks(input, phase, time, entry.time);
    record('pointer', { time, phase: named(table, 'pointer', phase), pointer: 0, pos_x: x * pointerUnit, pos_y: y * pointerUnit,
      buttons: buttonsOf(input, phase, modifiers), modifiers: modifierBits(table, modifiers.filter((name) => name !== 'right')) });
  } else if (entry.scroll) {
    const [x, y, delta, across = 0] = entry.scroll;
    record('pointer', { time, phase: table.enums.pointer_scroll, pointer: 0, pos_x: x * pointerUnit, pos_y: y * pointerUnit, delta_y: delta * pointerUnit,
      delta_x: across * pointerUnit });
  } else if (entry.key !== undefined) {
    const [name, ...modifiers] = Array.isArray(entry.key) ? entry.key : [entry.key];
    // "held" is a key that stays down and repeats twice, as a keyboard sends it.
    const flags = modifiers.includes('held') ? [0, 1, 1] : [0];
    const bits = modifierBits(table, modifiers.filter((modifier) => modifier !== 'held'));
    flags.forEach((repeated) => record('key', { time, phase: table.enums.key_down, code: keyCode(table, name), modifiers: bits, flags: repeated }));
  } else if (entry.preferences) {
    onlyKnown('preferences', entry.preferences, preferenceKeys);
    const { scheme = 'light', contrast = 'normal', motion = input.motion, textScale = 100, scroll = 'android' } = entry.preferences;
    record('preferences', { time, scheme: named(table, 'scheme', scheme), contrast: named(table, 'contrast', contrast), motion: named(table, 'motion', motion),
      text_scale: textScale, scroll: named(table, 'scroll', scroll) });
  } else if (entry.type !== undefined) {
    record('text', { time, phase: table.enums.text_commit, text: entry.type });
  } else if (entry.ime) {
    const { phase, text = '', start = 0, end = 0 } = entry.ime;
    record('text', { time, phase: named(table, 'text', phase), cursor_start: start, cursor_end: end, text });
  } else if (entry.refused !== undefined) {
    // what the protocol tells the page when it refuses a message for room: the code, or 0 when the content came after all
    record('error', { code: entry.refused, surface: 0, component: NONE });
  } else {
    throw new Error(`unknown step: ${JSON.stringify(entry)}`);
  }
}

function tapTarget(tap) {
  if (!Array.isArray(tap)) return [null, tap, undefined];
  if (tap.length === 1) return [null, tap[0], undefined];
  if (tap.length === 2 && typeof tap[1] === 'number') return [null, tap[0], tap[1]];
  return tap;
}

function componentOf(interner, tap) {
  const [surfaceId, componentId, item] = tapTarget(tap);
  const keys = [...interner.components.keys()];
  const known = [...interner.components.entries()].find(([key]) => key.endsWith(`\u0000${componentId}`) && (surfaceId === null || key.startsWith(`${surfaceId}\u0000`)));
  if (!known) {
    const surfaces = [...new Set(keys.map((key) => key.split('\u0000')[0]))].join(', ');
    throw new Error(`tap: unknown component ${componentId}${surfaceId === null ? '' : ` on surface ${surfaceId}`}; a tap is "componentId", ["componentId", item] or ["surfaceId", "componentId", item]; surfaces: ${surfaces || 'none'}`);
  }
  return [known[1], item ?? NONE];
}

const tapStep = (interner, tap, time) => ({ tag: step.tap, payload: concat([words(componentOf(interner, tap)), new Uint8Array(new BigUint64Array([BigInt(time)]).buffer)]) });

function a11yStep(table, interner, [name, target, argument = 0, [row, column = 0] = [NONE]]) {
  const action = table.enums[`a11y_${name}`];
  if (action === undefined) throw new Error(`a11y: unknown action ${name}`);
  return { tag: step.a11y, payload: words([...componentOf(interner, target), action, argument, row, column]) };
}

function checkStep(index, expect) {
  const paths = Object.keys(expect.data ?? {});
  const text = new TextEncoder().encode(paths.map((path) => `${path}\u0000`).join(''));
  const head = words([index, expect.golden ? 1 : 0]);
  return { tag: step.check, payload: concat([head, text]) };
}

function words(list) {
  return new Uint8Array(new Uint32Array(list).buffer);
}

function concat(pieces) {
  const total = pieces.reduce((sum, piece) => sum + piece.length, 0);
  const out = new Uint8Array(total);
  let at = 0;
  for (const piece of pieces) {
    out.set(piece, at);
    at += piece.length;
  }
  return out;
}

function encodeSteps(steps) {
  const pieces = [];
  for (const { tag, payload } of steps) {
    pieces.push(words([tag, payload.length]), payload, new Uint8Array((8 - (payload.length % 8)) % 8));
  }
  return concat(pieces);
}

