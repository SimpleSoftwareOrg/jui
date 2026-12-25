// The judge of motion.mjs (#1501): from the frames of one change, each with what is painted (`paint` lines, item by item as the graphics chip
// gets it), what a press and a screen reader are told, and when the core wants to be called again, it says what moved and what is wrong with it.
// It knows no component and no runner, so tests/motion_test.mjs can hand it frames with every fault.
import { courseFaults } from './motion_course.mjs';

export const frameMs = 16;
const none = 4294967295;
const boxKind = '0';
const wordKind = '2';
const asksWithinMs = 25;
const graceFrames = 2;
const middleWithin = 0.45;
const turnShare = 0.25;
const lengths = ['left', 'top', 'width', 'height', 'seen width', 'seen height'];
const colours = ['red', 'green', 'blue', 'alpha', 'edge red', 'edge green', 'edge blue', 'edge alpha'];
const shapes = ['radius', 'shape 1', 'shape 2', 'shape 3', 'shape 4', 'edge width'];
const channels = [...lengths, ...colours, ...shapes, 'content'];
const wordsOf = ['place', 'place', 'size', 'size', 'size', 'size', 'colour', 'colour', 'colour', 'opacity', 'colour', 'colour', 'colour', 'opacity', 'shape', 'shape', 'shape', 'shape', 'shape', 'shape', 'text'];
const contentAt = channels.length - 1;
// What is seen of a part stops growing once the whole part is in the window, so it is no course of its own.
const courseTolerance = channels.map((name) => (name.startsWith('seen') ? 0 : lengths.includes(name) ? 50 : colours.includes(name) ? 2 : 0));
const tolerance = channels.map((name) => (lengths.includes(name) ? 50 : colours.includes(name) ? 2 : name === 'content' ? 0 : 10));

const byteOf = (hex, at) => Number.parseInt(hex.slice(2 * at, 2 * at + 2), 16);

// A colour without alpha is no colour: what it fades from or to is the other end's.
function colourOf(hex) {
  const alpha = byteOf(hex, 3);
  return alpha === 0 ? [null, null, null, 0] : [byteOf(hex, 0), byteOf(hex, 1), byteOf(hex, 2), alpha];
}

function vectorOf(fields) {
  const [left, top, width, height, clipLeft, clipTop, clipRight, clipBottom] = fields.slice(2, 10).map(Number);
  const seen = (start, length, from, to) => Math.max(0, Math.min(start + length, to) - Math.max(start, from));
  const vector = [left, top, width, height, seen(left, width, clipLeft, clipRight), seen(top, height, clipTop, clipBottom), ...colourOf(fields[10]), ...colourOf(fields[11]), ...fields.slice(12, 19).map(Number)];
  return Object.assign(vector, { word: fields[1] === wordKind, ripple: fields[1] === boxKind && Number(fields[15]) > 0, clip: [clipLeft, clipTop, clipRight, clipBottom] });
}

const ownerOf = (result, draw) => (result.a11y[result.owners[draw]] ?? [none, none]).slice(0, 2).join(' ');

// The number of every draw among those of its kind and owner: it stays the same when a draw before it is outside of the window and paints nothing.
function numbersOf(result) {
  const counts = new Map();
  return (result.draws ?? []).map((line, draw) => {
    const family = `${ownerOf(result, draw)} ${line.split(' ', 1)[0]}`;
    counts.set(family, (counts.get(family) ?? -1) + 1);
    return `${line.split(' ', 1)[0]}:${counts.get(family)}`;
  });
}

// The painted items by the component that owns them, their kind, and their draw. The scroll bars come after the last draw and are no component's:
// smooth.mjs looks after them (docs/smooth.md).
export function itemsOf(result) {
  const items = new Map();
  const counts = new Map();
  const numbers = numbersOf(result);
  for (const fields of (result.paint ?? []).filter(([draw]) => Number(draw) < result.draws.length)) {
    const draw = Number(fields[0]);
    const family = `${ownerOf(result, draw)} ${fields[1]} ${numbers[draw]}`;
    const count = counts.get(family) ?? 0;
    counts.set(family, count + 1);
    items.set(`${family} ${count}`, vectorOf(fields));
  }
  return items;
}

export function frameOf(result, at) {
  const { a11y, nodes, places, focus, modal, keyboard, a11yRows } = result;
  return { at, items: itemsOf(result), told: JSON.stringify([a11y, nodes, places, focus, modal, keyboard, a11yRows]), actions: result.actions.length, wake: result.wake };
}

const far = (one, other, channel) => one !== null && other !== null && Math.abs(one - other) > tolerance[channel];
const differ = (one, other) => (one === undefined || other === undefined ? one !== other : one.some((value, channel) => far(value, other[channel], channel)));
export const sameItems = (one, other) => one.items.size === other.items.size && [...one.items].every(([key, vector]) => !differ(vector, other.items.get(key)));
export const withoutRipple = (frame) => ({ ...frame, items: new Map([...frame.items].filter(([, vector]) => !vector.ripple)) });

// Of a word only the letters in the window are painted. While some are missing, the word stands where its edge in the window says, as long as at the end.
function wholeWord(now, end) {
  if (!now?.word || !end || now[contentAt] === end[contentAt]) return now;
  const whole = [...now];
  for (const axis of [0, 1]) {
    const [near, far] = [now[axis], now[axis] + now[axis + 2]];
    if (far - end[axis + 2] < now.clip[axis]) whole[axis] = far - end[axis + 2];
    else if (near + end[axis + 2] <= now.clip[axis + 2]) continue;
    whole[axis + 2] = end[axis + 2];
    whole[contentAt] = end[contentAt];
  }
  return whole;
}

const wholeWords = (frame, last) => ({ ...frame, items: new Map([...frame.items].map(([key, vector]) => [key, wholeWord(vector, last.items.get(key))])) });

const slotOf = (key) => Number(key.split(' ', 1)[0]);

// The words of what one item shows in a frame that is neither how it was nor how it will be.
function betweenOf(before, now, after) {
  if (now === undefined) return [];
  if (before === undefined && after === undefined) return ['effect'];
  const hit = channels.map((name, channel) => channel).filter((channel) => (before === undefined || far(now[channel], before[channel], channel)) && (after === undefined || far(now[channel], after[channel], channel)));
  if (now.ripple && hit.length) return ['effect'];
  const found = new Set(hit.map((channel) => wordsOf[channel]));
  if (found.has('place') || found.has('size')) for (const word of ['shape', 'text']) found.delete(word);
  return [...found];
}

function turnsOf(series, channel) {
  const values = series.filter((vector) => vector !== undefined).map((vector) => vector[channel]).filter((value) => value !== null);
  let direction = 0;
  let turns = 0;
  let edge = values[0];
  for (const value of values.slice(1)) {
    if (Math.abs(value - edge) <= tolerance[channel]) continue;
    const way = Math.sign(value - edge);
    turns += direction !== 0 && way !== direction ? 1 : 0;
    direction = way;
    edge = value;
  }
  return turns;
}

function shownAgain(series) {
  const shown = series.map((vector) => vector !== undefined);
  return shown.some((now, index) => !now && shown.slice(0, index).includes(true) && shown.slice(index + 1).includes(true));
}

const channelText = (series, channel) => series.map((vector) => vector?.[channel] ?? '-').filter((value, index, all) => value !== all[index - 1]).slice(0, 8)
  .map((value) => (lengths.includes(channels[channel]) && value !== '-' ? value / 100 : value)).join(' ');

// An effect (a ripple, a ring) comes and goes: its strength may rise and fall once. Everything else goes one way.
function backwards(series, key, nameOf) {
  if (shownAgain(series)) return `flickers: an item of ${nameOf(slotOf(key))} goes and comes back`;
  const passing = series[0] === undefined && series.at(-1) === undefined;
  const wrong = channels.findIndex((name, channel) => channel !== contentAt && turnsOf(series, channel) > (passing && wordsOf[channel] === 'opacity' ? 1 : 0));
  return wrong < 0 ? null : `runs backwards: ${nameOf(slotOf(key))}: ${channels[wrong]} ${channelText(series, wrong)}`;
}

function movementOf(frames) {
  const keys = new Set(frames.flatMap((frame) => [...frame.items.keys()]));
  const moved = new Map();
  const series = new Map();
  for (const key of keys) {
    const each = frames.map((frame) => frame.items.get(key));
    series.set(key, each);
    for (const word of each.slice(1, -1).flatMap((now) => betweenOf(each[0], now, each.at(-1)))) moved.set(word, key);
  }
  return { moved, series };
}

const alphaAt = channels.indexOf('alpha');
const areaOf = (vector) => (vector ? vector[2] * vector[3] : 0);

const seenAlpha = 16;

// The largest item with a fill (no focus ring) that comes, goes or changes its strength: a panel that stands at once while its words fade has not faded.
function largestOf(series) {
  let largest = null;
  for (const [key, each] of series) {
    const [from, to] = [each[0], each.at(-1)];
    const changes = from === undefined ? to !== undefined : to === undefined || far(from[alphaAt], to[alphaAt], alphaAt);
    const area = Math.max(...[from, to].map((vector) => (vector && vector[alphaAt] > seenAlpha ? areaOf(vector) : 0)));
    if (changes && area > (largest?.area ?? 0)) largest = { key, area, vector: to ?? from };
  }
  return largest;
}

const fades = (each) => each.slice(1, -1).some((now) => betweenOf(each[0], now, each.at(-1)).includes('opacity'));
const liesOn = (vector, panel) => [0, 1].every((axis) => vector[axis] >= panel[axis] && vector[axis] + vector[axis + 2] <= panel[axis] + panel[axis + 2]);

const shadowKind = '1';

// What must fade and stands at once: the panel, or something that comes with it and lies on it. A shadow comes later than its panel.
function standsAtOnce(all) {
  const series = new Map([...all].filter(([key]) => key.split(' ')[2] !== shadowKind));
  const largest = largestOf(series);
  if (!largest) return null;
  if (!fades(series.get(largest.key))) return { key: largest.key, text: 'the largest part of', rest: 'only smaller ones change their opacity' };
  const early = [...series].find(([, each]) => each[0] === undefined && each.at(-1) && each.at(-1)[alphaAt] > seenAlpha && liesOn(each.at(-1), largest.vector) && !fades(each));
  return early ? { key: early[0], text: 'a part of', rest: 'while the panel under it comes in' } : null;
}

const listed = (names) => names.join(' and ');

// frames[0] is the page at rest before the change, frames[1] the first one after it.
export function judge(verdict, shown, { reduced = false, nameOf = (slot) => `slot ${slot}`, ways = [] } = {}) {
  const last = shown.at(-1);
  const frames = shown.map((frame) => wholeWords(frame, last));
  const { moved, series } = movementOf(frames);
  const faults = [];
  const fault = (kind, text) => faults.push({ kind, text: `${kind}: ${text}` });
  const ended = frames.findLastIndex((frame) => !sameItems(frame, last)) + 1;
  const seen = [...moved.keys()];
  const where = (words) => listed(words.map((word) => `${word} (${nameOf(slotOf(moved.get(word)))})`));
  if (ended === 0 && frames[0].told === last.told) return { faults: [{ kind: 'nothing', text: 'nothing changes: the page looks and says the same after the step' }], moved: seen, ms: 0 };
  if (reduced) {
    if (seen.length) fault('reduced', `with reduced motion it still moves: ${where(seen)}`);
    return { faults, moved: seen, ms: 0 };
  }
  const missing = verdict.moves.filter((word) => !moved.has(word));
  const extra = seen.filter((word) => !verdict.moves.includes(word) && !verdict.may.includes(word));
  if (missing.length) fault('jumps', `${listed(missing)} should move for ${verdict.most} ms`);
  const stands = verdict.moves.includes('opacity') && !missing.includes('opacity') ? standsAtOnce(series) : null;
  if (stands) fault('jumps', `${stands.text} ${nameOf(slotOf(stands.key))} stands at once, ${stands.rest}`);
  if (extra.length) fault('moves', `though it should not: ${where(extra)}`);
  const ms = frames[ended].at - frames[0].at;
  if (ms > verdict.most + graceFrames * frameMs) fault('long', `it ends after ${ms} ms, the table says ${verdict.most}`);
  for (const [key, each] of series) {
    const wrong = backwards(each, key, nameOf);
    if (wrong) faults.push({ kind: 'backwards', text: wrong });
  }
  if (!faults.length) faults.push(...courseFaults(series, frames, { tolerance: courseTolerance, ways, most: verdict.most, nameOf: (key) => nameOf(slotOf(key)) }));
  const asks = ({ wake }) => wake && wake.after <= asksWithinMs * 1000 && wake.cause !== 'scrollbar';
  // The last steps of a soft change are too small to be seen: until its time is over it may ask.
  const until = Math.max(frames[ended].at, frames[0].at + verdict.most + graceFrames * frameMs);
  const after = frames.slice(ended + 1).find((frame) => frame.at > until && asks(frame));
  if (after) fault('asks', `it still wants a frame ${after.at - frames[ended].at} ms after its end (${after.wake.cause})`);
  const still = frames.findIndex((frame, index) => index > 0 && index < ended && !sameItems(frame, frames[index + 1]) && !asks(frame) && frame.wake?.cause !== 'scrollbar');
  if (still >= 0) fault('still', `it moves on after ${frames[still].at - frames[0].at} ms without asking for a frame: in the browser it stands still there`);
  if (frames[1].told !== last.told) fault('waits', 'what can be pressed, the focus or what a screen reader is told is not the end state at the first frame');
  if (frames.slice(2).some((frame) => frame.actions > 0)) fault('waits', 'the action is sent later than at the first frame');
  return { faults, moved: seen, ms };
}

// Where every item that is there at the end set out from: the page before the change, or the first picture that has it.
function startsOf(frames) {
  const starts = new Map();
  for (const key of frames.at(-1).items.keys()) starts.set(key, frames.find((frame) => frame.items.has(key)).items.get(key));
  return [...starts].map(([key, from]) => ({ key, from, to: frames.at(-1).items.get(key) }));
}

// The frame in the middle of a change, where it is turned round; null when no picture stands between its ends.
export function middleOf(frames) {
  const starts = startsOf(frames);
  const share = (frame) => {
    const shares = starts.flatMap(({ key, from, to }) => {
      const now = frame.items.get(key);
      return now ? from.map((value, channel) => (channel !== contentAt && far(value, to[channel], channel) && now[channel] !== null ? (now[channel] - value) / (to[channel] - value) : null)).filter((value) => value !== null) : [];
    });
    return shares.length ? shares.reduce((sum, value) => sum + value, 0) / shares.length : null;
  };
  const found = frames.map((frame, index) => ({ index, off: Math.abs((share(frame) ?? 2) - 0.5) })).toSorted((one, two) => one.off - two.off)[0];
  return found.off < middleWithin ? found.index : null;
}

// Turned round, the first picture after it stands near the last one before it, measured by the whole way of the change. What had already
// arrived in the middle jumped there, and may jump back.
export function turnFault(frames, before, after, nameOf = (slot) => `slot ${slot}`) {
  for (const { key, from, to } of startsOf(frames)) {
    const [one, other] = [before, after].map((frame) => frame.items.get(key));
    if (!one) continue;
    const arrived = (channel) => one[channel] === null || !far(one[channel], to[channel], channel);
    const jumps = (value, channel) => !arrived(channel) && (!other || (other[channel] !== null && Math.abs(other[channel] - one[channel]) > turnShare * Math.abs(to[channel] - value) + tolerance[channel]));
    const wrong = from.findIndex((value, channel) => channel !== contentAt && far(value, to[channel], channel) && jumps(value, channel));
    if (wrong >= 0) return `turned round half way, it jumps: ${nameOf(slotOf(key))}: ${channels[wrong]} ${channelText([one, other], wrong)}`;
  }
  return null;
}
