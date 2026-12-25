// tools/scenario/explore/steady.mjs, for the step `read` of both.mjs (#1912): what stays where it is when an entry comes into a page that is read.
// What a finger is on stays, always; what it tapped too, but where its List stands at the very start. Without one, what is below a new entry in the window stays; where none came into the
// window, or nothing is below it, the first place of the page does.
import { viewport } from './swipe.mjs';

const textKind = '2';

// The texts in the window and where they stand there: a draw keeps its place in the page, the shift says how far it is scrolled.
export function standing({ draws, shifts, owners }, everywhere = false) {
  return draws.flatMap((line, index) => {
    const [kind, left, top, width, height, , , hex] = line.split(' ');
    const [across, down] = shifts[index] ?? [0, 0];
    const at = { text: hex === '-' ? '' : Buffer.from(hex ?? '', 'hex').toString(), owner: owners[index], scrolled: [across, down], left: left - across, top: top - down, width: Number(width), height: Number(height) };
    const inside = at.top >= 0 && at.top + at.height <= viewport[1] && at.left >= 0 && at.left < viewport[0];
    return kind === textKind && at.text && (everywhere || inside) ? [at] : [];
  });
}

const alike = (one, other) => one.text === other.text && one.left === other.left;

export const holds = (text, [left, top]) => left >= text.left && left < text.left + text.width && top >= text.top && top < text.top + text.height;

// The text that stands at a point.
export const under = (result, point) => standing(result).findLast((each) => holds(each, point));

// How far a text went: 0 when it stands there still or only says something else there, null when it is gone. Of several with the same words the
// nearest counts.
export function moved(text, before, after) {
  const now = standing(after, true);
  const ways = now.filter((each) => alike(each, text)).map(({ top }) => top - text.top);
  if (ways.length > 0) return ways.reduce((least, way) => (Math.abs(way) < Math.abs(least) ? way : least));
  const instead = now.find(({ left, top }) => left === text.left && top === text.top);
  return instead && !standing(before, true).some((each) => alike(each, instead)) ? 0 : null;
}

// Whether a List at its very start made room for a new entry: nothing is scrolled there, and the entry shows above the text, or the line of the
// text went aside for it. That is right after a tap, not under a finger.
export function madeRoom(text, before, after, isNew) {
  const now = standing(after, true);
  const line = standing(before).filter(({ top }) => top === text.top);
  const aside = line.some((was) => now.some((each) => each.text === was.text && each.top === was.top && each.left > was.left && each.scrolled[0] === 0));
  return aside || now.some((each) => isNew(each.text) && each.top <= text.top && each.scrolled[1] === 0);
}

// What is below the entries that came into the window: how far the first old text under each went, or null when there is nothing to judge.
// Of two entries at two places only one can have what is below it stay.
export function belowNew(before, after, isNew) {
  const old = standing(before);
  const now = standing(after);
  const ways = now.filter(({ text }) => isNew(text) && !old.some((each) => each.text === text)).flatMap((entry) => {
    const lower = now.filter((each) => each.top >= entry.top + entry.height && !isNew(each.text) && old.some((was) => alike(was, each)));
    if (lower.length === 0) return [];
    // Words that stand there once say where they went; those of two rows may be the other row's.
    const once = lower.filter((each) => old.filter((was) => was.text === each.text).length === 1);
    const first = (once.length > 0 ? once : lower).reduce((least, each) => (each.top < least.top ? each : least));
    return [first.top - old.filter((was) => alike(was, first)).reduce((near, was) => (Math.abs(was.top - first.top) < Math.abs(near.top - first.top) ? was : near)).top];
  });
  return ways.length > 0 ? ways.reduce((least, way) => (Math.abs(way) < Math.abs(least) ? way : least)) : null;
}
