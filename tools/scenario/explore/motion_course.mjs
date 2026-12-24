// How a change runs (#1501), from the same series as motion_judge.mjs. Two faults: an ease that shows fewer than 30 pictures a second, which is worse
// than none, and a course that is not one of the look's own (theme/ways.tsv). The course may start 20 ms late and be off by 0.06 of the way on average.
const pictureMs = 16.384;
const gapMs = 34;
const lagMs = 20;
const offMost = 0.06;
const leastSteps = 20;
const bigSteps = 4;
const rounds = 40;

export function readWays(text) {
  return text.trim().split('\n').slice(1).map((line) => line.split('\t')).map(([look, kind, ms, ...rest]) => ({ look, kind, ms: Number(ms), curve: rest.slice(0, 4).map(Number) }));
}

const bezier = (first, second, part) => 3 * (1 - part) ** 2 * part * first + 3 * (1 - part) * part ** 2 * second + part ** 3;

export function shareAt({ ms, curve: [x1, y1, x2, y2] }, time) {
  const across = Math.min(1, Math.max(0, time / ms));
  let [low, high] = [0, 1];
  for (let round = 0; round < rounds; round++) {
    const middle = (low + high) / 2;
    if (bezier(x1, x2, middle) < across) low = middle; else high = middle;
  }
  return Math.min(1, bezier(y1, y2, low));
}

// The numbers that change enough to be read as a course: from the first picture that has the item to the last one.
function coursesOf(series, tolerance, times) {
  const courses = [];
  for (const [key, each] of series) {
    const start = each.findIndex((vector) => vector !== undefined);
    const last = each.at(-1);
    if (start < 0 || !last) continue;
    last.forEach((to, channel) => {
      const values = each.slice(start).map((vector) => vector?.[channel]);
      if (values.some((value) => value === undefined || value === null) || tolerance[channel] === 0 || Math.abs(to - values[0]) < leastSteps * tolerance[channel]) return;
      courses.push({ key, channel, step: tolerance[channel], values, times: times.slice(start) });
    });
  }
  return courses;
}

function coarse({ values, times, step }) {
  let since = null;
  for (let at = 1; at < values.length; at++) {
    if (values[at] === values[at - 1]) continue;
    if (since !== null && times[at] - times[since] > gapMs && Math.abs(values[at] - values[at - 1]) > bigSteps * step) return times[at] - times[since];
    since = at;
  }
  return 0;
}

// Seen pictures are up to one step old, so the course may lie anywhere between now and `lagMs` plus a picture ago.
function offBy({ values, times }, way) {
  const [from, to] = [values[0], values.at(-1)];
  const until = times.findIndex((time) => time >= way.ms);
  const count = until < 0 ? times.length : until;
  let best = 1;
  for (let lag = 0; lag <= lagMs + pictureMs; lag += pictureMs / 4) {
    const begun = shareAt(way, times[0] - lag);
    const sum = times.slice(0, count).reduce((all, time, at) => all + Math.abs((values[at] - from) / (to - from) - (shareAt(way, time - lag) - begun) / (1 - begun)), 0);
    best = Math.min(best, sum / Math.max(1, count));
  }
  return best;
}

export function courseFaults(series, frames, { tolerance, ways, most, nameOf }) {
  const times = frames.map((frame) => frame.at - frames[0].at);
  const courses = coursesOf(series, tolerance, times).filter(({ values, times: at }) => values.some((value, index) => index > 0 && at[index] < most && value !== values[0] && value !== values.at(-1)));
  const slow = courses.map((course) => ({ course, gap: coarse(course) })).find(({ gap }) => gap > 0);
  if (slow) return [{ kind: 'coarse', text: `coarse: ${nameOf(slow.course.key)} stands still for ${slow.gap} ms on its way: fewer than 30 pictures a second` }];
  const own = ways.filter((way) => way.ms === most);
  const off = courses.map((course) => ({ course, off: Math.min(...own.map((way) => offBy(course, way))) })).find((each) => own.length > 0 && each.off > offMost);
  return off ? [{ kind: 'course', text: `course: ${nameOf(off.course.key)} is ${off.off.toFixed(2)} of its way beside the look's course for ${most} ms` }] : [];
}
