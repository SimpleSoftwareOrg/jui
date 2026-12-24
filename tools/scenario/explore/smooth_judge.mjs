// The judge of smooth.mjs (#1595): from two pictures of a page, item by item as the graphics chip gets them (`paint`, `scroll` and `clear`
// lines of the check dump), it says what changed that the scrolling does not explain, and how strongly each change pulls the eye: a number
// from 0 to 100, docs/smooth.md. It knows no runner and no component, so tests/smooth_test.mjs can hand it pictures with every fault.
export const stepMs = 32;
export const pxPerDegree = { desk: 39.6, phone: 33 };
export const bands = { fail: 50, warn: 20 };
const kinds = { box: 0, shadow: 1, glyph: 2, image: 3 };
const least = 0.05;
const jump = 0.26;
const fullArea = 0.16;
const seenContrast = 0.02;
const strongContrast = 0.2;
const strongStep = 0.1;
const inkShare = 0.2;
const smoothShare = 0.4;
const smoothFrames = 3;
const mostOfWay = 0.6;
const leastStep = 0.001; // a contrast step below this is rounding
const downShare = 0.5;
const busyShare = 0.8;
const askedShare = 0.3;
const place = 1;
const barReach = 16;

const glyph = (item) => item.kind === kinds.glyph;
const clamp = (value) => Math.max(0, Math.min(1, value));
const rising = (value, from, to) => (value <= from ? 0 : clamp(Math.log(value / from) / Math.log(to / from)));
const colourOf = (hex) => [0, 2, 4, 6].map((at) => Number.parseInt(hex.slice(at, at + 2), 16) / 255);
const over = ([red, green, blue, alpha], under) => [red, green, blue].map((value, at) => value * alpha + under[at] * (1 - alpha));
const linear = (value) => (value <= 0.04045 ? value / 12.92 : ((value + 0.055) / 1.055) ** 2.4);
export const luminance = ([red, green, blue]) => 0.2126 * linear(red) + 0.7152 * linear(green) + 0.0722 * linear(blue);
export const contrast = (one, other) => (one + other === 0 ? 0 : Math.abs(one - other) / (one + other));

const cut = (box, clip) => {
  const left = Math.max(box[0], clip[0]);
  const top = Math.max(box[1], clip[1]);
  return [left, top, Math.max(0, Math.min(box[0] + box[2], clip[2]) - left), Math.max(0, Math.min(box[1] + box[3], clip[3]) - top)];
};
const areaOf = (box) => box[2] * box[3];
const moved = (box, [across, down]) => [box[0] + across, box[1] + down, box[2], box[3]];
const edgesOf = ([left, top, width, height]) => [left, top, left + width, top + height];
const common = (one, other) => areaOf(cut(one, edgesOf(other)));
const apart = (one, other) => Math.max(...edgesOf(one).map((edge, at) => Math.abs(edge - edgesOf(other)[at])));
const inside = ([left, top, width, height], [across, down]) => across >= left && across < left + width && down >= top && down < top + height;
const holds = (outer, inner) => common(outer, inner) >= areaOf(inner) - 1;

// A text by all its words and its whole box: the letters that are painted are only those inside the clip.
function wordsAt(result, draw) {
  const [, left, top, width, height, , , words] = (result.draws[draw] ?? '').split(' ');
  if (!words) return null;
  const [across, down] = result.shifts?.[draw] ?? [0, 0];
  return { words, raw: [left - across, top - down, Number(width), Number(height)] };
}

// The items of a picture in CSS px. `owner` is the component and list item that drew it, `bar` the scroller whose bar it is.
export function pictureOf(result, scale = 1, view = null) {
  const px = (value) => Number(value) / 100 / scale;
  const none = 4294967295;
  const items = (result.paint ?? []).map((fields, order) => {
    const [slot, item, role = 0] = result.a11y[result.owners[Number(fields[0])]] ?? [none, none];
    const kind = Number(fields[1]);
    const said = kind === kinds.glyph ? wordsAt(result, Number(fields[0])) : null;
    const raw = said ? said.raw : fields.slice(2, 6).map(px);
    const drawn = fields.slice(6, 10).map(px);
    const clip = view ? [drawn[0], drawn[1], Math.min(drawn[2], view[0]), Math.min(drawn[3], view[1])] : drawn;
    const look = `${fields[10]} ${fields[11]} ${fields.slice(12, 18).join(' ')}`;
    return { order, slot, item, role, kind, raw, clip, box: cut(raw, clip), fill: fields[10], edge: fields[11], border: px(fields[17]), look, content: said ? said.words : fields[18], own: Number(fields[0]) < result.draws.length };
  });
  const scrolls = (result.scrolls ?? []).map(([slot, item, axis, left, top, width, height, content, offset, shifted]) => ({ slot, item, axis, box: [left, top, width, height], content, offset, over: shifted }));
  // A list of rows and a log paint whole rows and lay the header over them: what is seen of a row ends at their own box all the same.
  const roomOf = ({ slot, clip, box }) => scrolls.filter((scroll) => scroll.slot === slot && inside(scroll.box, [box[0] + box[2] / 2, box[1] + box[3] / 2])).reduce((room, scroll) => edgesOf(cut([room[0], room[1], room[2] - room[0], room[3] - room[1]], edgesOf(scroll.box))), clip);
  const own = items.filter((each) => each.own && areaOf(each.raw) > 0).map((each) => ({ ...each, room: roomOf(each) }));
  return { items: own, bars: barsOf(items.filter((each) => !each.own), scrolls), scrolls, clear: over(colourOf(result.clear ?? 'ffffffff'), [1, 1, 1]) };
}

// A bar belongs to the scroller at whose end it stands. Two scrollers can end at the same edge: it is the bar of the one whose length and offset
// it shows. A box as long as the scroller is the track under it.
function barsOf(items, scrolls) {
  const fits = scrolls.flatMap((scroll) => {
    const [across, along] = scroll.axis === 1 ? [0, 1] : [1, 0];
    const [start, size, ends] = [scroll.box[along], scroll.box[along + 2], edgesOf(scroll.box)[across + 2]];
    const own = items.filter(({ raw }) => Math.abs(raw[across] + raw[across + 2] + 2 - ends) < 1.5 && raw[along] >= start && raw[along] + raw[along + 2] <= start + size + 1);
    const long = ({ raw }) => raw[along + 2] >= size - 5;
    const track = own.length > 1 ? own.find(long) ?? null : null;
    return own.filter((each) => each !== track).map((thumb) => {
      const way = size - 4;
      const length = Math.min(way, Math.max(24, (way * size) / Math.max(1, scroll.content)));
      const place = start + 2 + ((way - thumb.raw[along + 2]) * Math.min(1, scroll.offset / Math.max(1, scroll.content - size)));
      return { scroll, thumb, track, along, off: Math.abs(place - thumb.raw[along]) + Math.abs(length - thumb.raw[along + 2]) };
    });
  });
  const bars = new Map();
  const taken = new Set();
  for (const { off, ...bar } of fits.toSorted((one, two) => one.off - two.off)) {
    const key = keyOf(bar.scroll);
    if (bars.has(key) || taken.has(bar.thumb)) continue;
    bars.set(key, bar);
    taken.add(bar.thumb);
  }
  return bars;
}

const keyOf = ({ slot, item, axis }) => `${slot} ${item} ${axis}`;

// How far the content of each scroller went, and nothing: what an item may have done without having changed.
export function shiftsOf(before, after, wheel = 0) {
  const old = new Map(before.scrolls.map((scroll) => [keyOf(scroll), scroll]));
  const ways = after.scrolls.map((scroll) => ({ scroll, was: old.get(keyOf(scroll)) })).filter(({ was }) => was)
    .map(({ scroll, was }) => ({ axis: scroll.axis, by: was.offset + was.over - scroll.offset - scroll.over })).filter(({ by }) => by !== 0);
  if (wheel !== 0 && ways.length) ways.push({ axis: 1, by: -wheel });
  const down = [0, ...ways.filter(({ axis }) => axis === 1).map(({ by }) => by)];
  const across = [0, ...ways.filter(({ axis }) => axis !== 1).map(({ by }) => by)];
  const sums = down.length === 3 ? [...down, down[1] + down[2]] : down;
  return across.flatMap((right) => sums.map((below) => [right, below]));
}

const near = (one, other) => one.every((value, at) => Math.abs(value - other[at]) <= place);
const sameLook = (one, other) => one.look === other.look && one.content === other.content;

const alone = 4294967295;
const group = (list, keyOfOne) => {
  const groups = new Map();
  for (const each of list) groups.set(keyOfOne(each), [...(groups.get(keyOfOne(each)) ?? []), each]);
  return groups;
};
const once = (list, keyOfOne) => new Map([...group(list, keyOfOne)].filter(([, all]) => all.length === 1).map(([key, [each]]) => [key, each]));
const texts = (items) => items.filter(glyph);
const byWords = ({ content }) => content;
const vector = (old, now) => [now.raw[0] - old.raw[0], now.raw[1] - old.raw[1]];

// The number of a list item is its place in the list, not its name: after a removed row the next one has it. What a row says names it. A row
// with other words than before is still the row of its number, when no other row took them. So is a row that says all it said and more, or
// less: at the edge of the view only some of its texts are painted, and it then reads like another row that is cut there.
function rowsAfter(before, after) {
  const rows = (items) => new Map([...group(texts(items).filter(({ item }) => item !== alone), ({ item }) => item)].map(([item, runs]) => [item, runs.map(byWords)]));
  const [was, now] = [rows(before.items), rows(after.items)];
  const words = (all) => once([...all].map(([item, runs]) => ({ item, said: runs.join(' ') })), ({ said }) => said);
  const [old, said] = [words(was), words(now)];
  const stays = (item) => now.has(item) && (within(was.get(item), now.get(item)) || within(now.get(item), was.get(item)));
  const found = new Map([...said].filter(([line]) => old.has(line) && !stays(old.get(line).item)).map(([line, { item }]) => [item, old.get(line).item]));
  const taken = new Set(found.values());
  return (item) => (item === alone ? 'one' : found.get(item) ?? (taken.has(item) ? `new ${item}` : item));
}

// Whether the longer list of texts holds every text of the shorter one, as often as it stands there.
function within(few, many) {
  const left = [...many];
  return few.every((said) => left.includes(said) && left.splice(left.indexOf(said), 1));
}

// The ways of the texts that both pictures hold once: what a component's texts did, its boxes did too.
export function waysOf(olds, news) {
  const [was, now] = [once(texts(olds), byWords), once(texts(news), byWords)];
  const ways = [...was].filter(([said]) => now.has(said)).map(([said, old]) => vector(old, now.get(said)));
  return ways.filter((way, at) => ways.findIndex((other) => near(way, other)) === at);
}

// A list of rows says nothing of how far a wheel or a finger moved them (its offset counts rows): the texts do, when two or more went the
// same way inside a scroller, along it.
export function rowsWent(before, after) {
  const [was, now] = [once(texts(before.items), byWords), once(texts(after.items), byWords)];
  const found = [];
  for (const { axis, box } of after.scrolls) {
    const ways = [...was].filter(([said, old]) => now.has(said) && common(old.box, box) > 0).map(([said, old]) => vector(old, now.get(said)));
    const along = ways.filter((way) => Math.abs(way[axis === 1 ? 0 : 1]) <= place && Math.abs(way[axis === 1 ? 1 : 0]) > place);
    found.push(...along.filter((way) => along.filter((other) => near(way, other)).length >= 2));
  }
  return found.filter((way, at) => found.findIndex((other) => near(way, other)) === at);
}

// Pairs of what stands where it is expected and looks the same, for one way.
function settled(olds, news, shift, still) {
  const free = new Set(news);
  const pairs = [];
  for (const old of olds) {
    const wanted = moved(old.raw, shift);
    const found = [...free].find((each) => sameLook(old, each) && near(wanted, each.raw) && (!still || near(old.box, each.box)));
    if (found) {
      free.delete(found);
      pairs.push([old, found]);
    }
  }
  return pairs;
}

// What is left when everything that only scrolled is taken away: pairs that differ, items that came and items that went. A pair is the same
// row of the same component in the same role; inside it the texts say who is who.
export function changesOf(before, after, shifts) {
  const rowOf = rowsAfter(before, after);
  const part = (row) => ({ slot, item, role }) => `${slot} ${row(item)} ${role}`;
  const [was, now] = [group(before.items, part((item) => (item === alone ? 'one' : item))), group(after.items, part(rowOf))];
  const changes = [];
  for (const key of new Set([...was.keys(), ...now.keys()])) {
    const [olds, news] = [was.get(key) ?? [], now.get(key) ?? []];
    const ways = waysOf(olds, news);
    for (const kind of new Set([...olds, ...news].map((item) => item.kind))) ofOneKind(olds.filter((item) => item.kind === kind), news.filter((item) => item.kind === kind), shifts, ways, changes);
  }
  const other = shifts.length > 1 ? turned(before, after) : [];
  return changes.filter(({ old, now }) => !other.some((box) => common((now ?? old).box, box) > 0 && holds(box, (now ?? old).box)));
}

// Most of a component goes one way; what is left may have gone another, as the rows do under a header that stays.
function ofOneKind(was, now, shifts, ways, changes) {
  let [olds, news] = [was, now];
  const open = new Set(shifts);
  while (open.size && olds.length && news.length) {
    const tries = [...open].map((shift) => ({ shift, pairs: settled(olds, news, shift, shifts.length === 1) }));
    const best = tries.reduce((one, two) => (two.pairs.length > one.pairs.length ? two : one));
    if (best.pairs.length === 0) break;
    open.delete(best.shift);
    const done = new Set(best.pairs.flat());
    [olds, news] = [olds, news].map((list) => list.filter((each) => !done.has(each)));
  }
  pairUp(olds, news, shifts, ways, changes);
}

// After a turn by more than its height a scroller shows other content altogether: nothing in it can be told to have come or gone.
const turned = (before, after) => {
  const words = (picture, box) => new Set(texts(picture.items).filter((item) => common(item.box, box) > 0).map(byWords));
  return after.scrolls.map(({ box }) => ({ box, was: words(before, box), now: words(after, box) })).filter(({ was, now }) => was.size > 0 && now.size > 0 && ![...was].some((said) => now.has(said))).map(({ box }) => box);
};

const hidden = (raw, clip) => areaOf(cut(raw, clip)) < 1;
const scrolls = (way) => way.some((by) => by !== 0);

function pairUp(left, came, shifts, ways, changes) {
  const free = new Set(came);
  const pairs = new Map();
  const take = (fits) => {
    for (const old of left.filter((each) => !pairs.has(each))) {
      const now = [...free].find((each) => fits(old, each));
      if (now) {
        free.delete(now);
        pairs.set(old, now);
      }
    }
  };
  const leaves = (old) => shifts.some((way) => scrolls(way) && hidden(moved(old.raw, way), old.room));
  const enters = (now) => shifts.some((way) => scrolls(way) && hidden(moved(now.raw, way.map((by) => -by)), now.room));
  // What leaves at one end and enters at the other are two rows, also with equal words.
  const two = (old, each) => leaves(old) && enters(each);
  for (const way of ways) take((old, each) => old.look === each.look && near(moved(old.raw, way), each.raw) && !two(old, each));
  take((old, each) => glyph(old) && sameLook(old, each) && !two(old, each));
  take((old, each) => shifts.some((way) => near(moved(old.raw, way), each.raw)));
  const rest = left.filter((each) => !pairs.has(each) && !leaves(each));
  const others = [...free].filter((each) => !enters(each));
  if (rest.length === others.length && (ways.length === 0 || left.length === 1)) others.forEach((each, at) => pairs.set(rest[at], each));
  for (const [old, now] of pairs) {
    const way = shifts.toSorted((one, two) => apart(moved(old.raw, one), now.raw) - apart(moved(old.raw, two), now.raw))[0];
    changes.push({ old, now, wanted: cut(moved(old.raw, way), now.clip) });
  }
  const paired = new Set(pairs.values());
  for (const old of left.filter((each) => !pairs.has(each))) if (areaOf(old.box) >= 1 && !leaves(old)) changes.push({ old, now: null, wanted: old.box });
  for (const now of came.filter((each) => !paired.has(each))) if (areaOf(now.box) >= 1 && !enters(now)) changes.push({ old: null, now, wanted: null });
}

// The colour under an item, and whether something opaque lies over all of it.
function under(picture, item) {
  const [across, down] = [item.box[0] + item.box[2] / 2, item.box[1] + item.box[3] / 2];
  let colour = picture.clear;
  for (const each of picture.items) {
    if (each.order >= item.order) break;
    if (each.kind !== kinds.box) continue;
    const [left, top, right, bottom] = edgesOf(each.box);
    if (across >= left && across < right && down >= top && down < bottom) colour = over(colourOf(each.fill), colour);
  }
  return colour;
}
const covered = (picture, item) => picture.items.some((each) => each.order > item.order && each.kind === kinds.box && each.fill.endsWith('ff') && holds(each.box, item.box));

const inkOf = (item) => (glyph(item) ? inkShare : 1);

// What an item shows: its fill and its edge against what lies under it, each with the area it covers.
function layersOf(item, ground) {
  const shown = luminance(over(colourOf(item.fill), ground));
  const edge = item.border > 0 ? luminance(over(colourOf(item.edge), ground)) : null;
  return { ground: luminance(ground), fill: shown, edge };
}

// A number that goes on in its place is what it is there for: it is counted and never fails.
export function pullOf({ edge = 0, step = 0, against = 0, area, grows, busy, asked, smooth, counts }, perDegree) {
  const size = rising(edge / perDegree, least, jump);
  const bright = rising(step, seenContrast, strongStep);
  const strength = Math.max(size * rising(against, seenContrast, strongContrast), bright * rising(step, seenContrast, strongContrast));
  const reach = Math.min(1, Math.sqrt(area / perDegree ** 2 / fullArea));
  return Math.min(counts ? bands.fail - 1 : 100, 100 * strength * reach * (smooth ? smoothShare : 1) * (grows ? 1 : downShare) * (busy ? busyShare : 1) * (asked ? askedShare : 1));
}

function comes(picture, item, grows) {
  const { ground, fill, edge } = layersOf(item, under(picture, item));
  const whole = { step: contrast(fill, ground), area: areaOf(item.box) * inkOf(item) };
  const line = edge === null ? null : { step: contrast(edge, ground), area: 2 * (item.box[2] + item.box[3]) * item.border };
  return [whole, line].filter(Boolean).map((each) => ({ ...each, against: each.step, edge: Infinity, grows }));
}

// The share of a text that is another one: a clock that goes on by a second changes one of its letters. `counts` says that only digits
// became other digits.
function otherLetters(old, now) {
  const letters = (words) => [...Buffer.from(String(words), 'hex').toString()];
  const [was, is] = [letters(old), letters(now)];
  if (was.length !== is.length || is.length === 0) return { share: 1, counts: false };
  const others = is.map((letter, at) => [was[at], letter]).filter(([one, other]) => one !== other);
  return { share: others.length / is.length, counts: others.flat().every((letter) => /\d/.test(letter)) };
}

function differs(after, { old, now, wanted }) {
  // Both over the ground of now: rows that pass under a translucent bar change the ground, not the bar.
  const ground = under(after, now);
  const [was, is] = [layersOf(old, ground), layersOf(now, ground)];
  const both = common(wanted, now.box);
  const spread = areaOf(wanted) + areaOf(now.box) - 2 * both;
  const edge = apart(wanted, now.box);
  const against = contrast(is.fill, is.ground);
  const grows = areaOf(now.box) >= areaOf(wanted) - 1;
  const parts = [{ edge: edge > place ? edge : 0, against, area: spread * inkOf(now), grows }];
  parts.push({ step: contrast(was.fill, is.fill), area: both * inkOf(now), grows: contrast(is.fill, is.ground) >= contrast(was.fill, was.ground) });
  if (is.edge !== null || was.edge !== null) {
    const line = 2 * (now.box[2] + now.box[3]) * Math.max(old.border, now.border);
    const [one, two] = [was.edge ?? was.ground, is.edge ?? is.ground];
    parts.push({ step: contrast(one, two), area: line, grows: contrast(two, is.ground) >= contrast(one, was.ground) });
    parts.push({ edge: edge > place ? edge : 0, against: contrast(two, is.ground), area: line, grows });
  }
  if (glyph(now) && old.content !== now.content) {
    const { share, counts } = otherLetters(old.content, now.content);
    parts.push({ step: against, area: areaOf(now.box) * inkShare * share, grows: true, text: true, counts });
  }
  return parts;
}

// The box a finger or a mouse stands on. Inside a scroller it asks nothing of the scroller: that is the ground, not the thing touched.
export function touchedAt(point, { places, scrolls: scrollers = [] }) {
  const ground = new Set(scrollers.map(([slot]) => slot));
  const on = (each) => each[6] === 0 && !ground.has(each[0]) && inside(each.slice(2, 6), point);
  return places.filter(on).slice(-1).map((each) => each.slice(2, 6));
}

const wordsOf = (item) => (item.kind === kinds.glyph ? 'text' : item.kind === kinds.shadow ? 'shadow' : item.kind === kinds.image ? 'picture' : item.kind === kinds.box ? 'box' : 'shape');
const round = (box) => box.map((value) => Math.round(value * 10) / 10);

// One change with its strongest part: `what` names it, `from` and `to` are its boxes and colours.
function told(before, after, change) {
  const { old, now } = change;
  const item = now ?? old;
  if (old && covered(before, old) && (!now || covered(after, now))) return null;
  if (!old && covered(after, now)) return null;
  const parts = !old ? comes(after, now, true) : !now ? comes(before, old, false) : differs(after, change);
  const what = !old ? 'appears' : !now ? 'goes' : null;
  const shown = (each) => (each ? { box: round(each.box), fill: each.fill } : null);
  return { slot: item.slot, item: item.item, part: wordsOf(item), what, parts, from: old ? { box: round(change.wanted), fill: old.fill } : null, to: shown(now), box: item.box };
}

// Where the mouse counts as being at a bar: its whole way, not the thumb alone.
const stripOf = ({ scroll: { box }, along }) => (along === 1 ? [box[0] + box[2] - barReach, box[1], barReach, box[3]] : [box[0], box[1] + box[3] - barReach, box[2], barReach]);

// The bar: its thumb goes where the offset sends it, and its length, its width and its strength stay.
function barChanges(before, after, shifts) {
  const changes = [];
  for (const key of new Set([...before.bars.keys(), ...after.bars.keys()])) {
    const [was, now] = [before.bars.get(key), after.bars.get(key)];
    for (const part of ['thumb', 'track']) {
      const [old, each] = [was?.[part] ?? null, now?.[part] ?? null];
      if (!old && !each) continue;
      if (!old && shifts.some((way) => scrolls(way) && hidden(moved(each.raw, way.map((by) => -by)), each.clip))) continue;
      if (!each && shifts.some((way) => scrolls(way) && hidden(moved(old.raw, way), old.clip))) continue;
      let wanted = old?.box ?? null;
      if (old && each && part === 'thumb') {
        const { scroll, along } = now;
        const track = scroll.box[along + 2] - 4;
        const room = Math.max(1, scroll.content - scroll.box[along + 2]);
        const length = old.raw[along + 2];
        const place = scroll.box[along] + 2 + ((track - length) * Math.min(scroll.offset, room)) / room;
        const side = old.raw[1 - along] + edgesOf(scroll.box)[3 - along] - edgesOf(was.scroll.box)[3 - along];
        wanted = cut(along === 1 ? [side, place, old.raw[2], length] : [place, side, length, old.raw[3]], each.clip);
      } else if (old && each) wanted = moved(old.box, [0, 1].map((at) => now.scroll.box[at] - was.scroll.box[at]));
      const one = told(before, after, { old, now: each, wanted });
      if (one) changes.push({ ...one, slot: (now ?? was).scroll.slot, item: (now ?? was).scroll.item, strip: stripOf((now ?? was)), part: part === 'thumb' ? 'scroll bar' : 'scroll track' });
    }
  }
  return changes;
}

const sizes = ({ from, to }) => Math.max(Math.abs(from.box[2] - to.box[2]), Math.abs(from.box[3] - to.box[3]));
const nameOf = (part, change) => change.what ?? (part.text ? 'other text' : !part.edge ? 'colour' : sizes(change) > place ? 'size' : 'place');

// A colour that goes on by less than an eye sees. It pulls nothing, but it belongs to the fade it ends or begins (smoothed).
function faintOf(change) {
  const [part] = change.parts.filter(({ step = 0, edge = 0 }) => step > leastStep && edge === 0).toSorted((one, two) => two.step - one.step);
  return part && change.from && change.to ? { ...change, what: 'colour', facts: part, pull: 0 } : null;
}

// Every change between two pictures with its pull. `asked` says whether the person asked for a change in this box.
export function judge(before, after, { shifts, perDegree, busy = false, asked = () => false }) {
  const all = [...changesOf(before, after, shifts).map((change) => told(before, after, change)), ...barChanges(before, after, shifts)].filter(Boolean);
  return all.map((change) => {
    const wished = asked(change);
    const best = change.parts.map((part) => ({ part, facts: { ...part, busy, asked: wished } })).map((each) => ({ ...each, pull: pullOf(each.facts, perDegree) })).toSorted((one, two) => two.pull - one.pull)[0];
    return { ...change, what: nameOf(best.part, change), facts: best.facts, pull: best.pull, asked: wished };
  }).map((change) => (change.pull > 0 ? change : faintOf(change))).filter(Boolean);
}

// A change that goes on the same way for three pictures or more is a movement, not a jump: it pulls less. `steps` holds the changes of each
// picture; the same part is found by its component, its item and its kind. Coming, going and a new colour are one way: a fade. A picture in which
// it goes on too faintly to be seen counts too, unless one picture takes more than `mostOfWay`: a jump with a faint end stays a jump.
const wayOf = ({ what, facts, from, to }) => (['appears', 'goes', 'colour'].includes(what) ? `light ${facts.grows}` : what === 'other text' ? null : `${what} ${[0, 1, 2, 3].map((at) => Math.sign(Math.round(to.box[at] - from.box[at]))).join(' ')}`);
export function smoothed(steps, perDegree) {
  const named = (change) => `${change.slot} ${change.item} ${change.part} ${wayOf(change)}`;
  const seen = steps.map((changes) => new Map(changes.filter(wayOf).map((change) => [named(change), change])));
  const runOf = (key, at) => {
    let [first, last] = [at, at];
    while (seen[first - 1]?.has(key)) first -= 1;
    while (seen[last + 1]?.has(key)) last += 1;
    return seen.slice(first, last + 1).map((each) => each.get(key));
  };
  const goesOn = (change, at) => {
    const run = wayOf(change) ? runOf(named(change), at) : [];
    const steps = run.map(({ facts }) => facts.step ?? 0);
    const even = Math.max(...steps) <= mostOfWay * steps.reduce((sum, step) => sum + step, 0);
    return run.length >= smoothFrames && (even || run.filter(({ pull }) => pull > 0).length >= smoothFrames);
  };
  const smooth = (change) => ({ ...change, smooth: true, pull: pullOf({ ...change.facts, smooth: true }, perDegree) });
  return steps.map((changes, at) => changes.filter(({ pull }) => pull > 0).map((change) => (goesOn(change, at) ? smooth(change) : change)));
}

// Three components or more that go the same way in one picture are one event: the page moved under the eye.
export function together(changes) {
  const events = new Map();
  for (const change of changes.filter(({ what }) => what === 'place')) {
    const way = [0, 1].map((at) => Math.round(change.to.box[at] - change.from.box[at])).join(',');
    events.set(way, [...(events.get(way) ?? []), change]);
  }
  const whole = [...events].filter(([, all]) => new Set(all.map(({ slot, item }) => `${slot} ${item}`)).size >= 3);
  const taken = new Set(whole.flatMap(([, all]) => all));
  const strongest = (all) => all.toSorted((one, two) => two.pull - one.pull)[0];
  return [...changes.filter((change) => !taken.has(change)), ...whole.map(([way, all]) => ({ ...strongest(all), part: 'page', way, parts: all.length }))];
}
