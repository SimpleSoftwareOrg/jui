// At rest nothing runs in the browser either (#1089): the count of site/watch.js, judged. A page is at rest when no thread has an
// animation frame or a timer to run, and a second look finds every count as it was: nothing drawn, no message sent, no wait on shared
// memory woken, no resize or scroll event. What is outstanding is read, not waited for; only a round without a timer needs the second look.
import { readFileSync, renameSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate } from './browser.mjs';

const counts = { drawn: 'frames drawn', asked: 'animation frames asked for', timers: 'timers run', posted: 'messages sent', woken: 'waits woken',
  resized: 'resize events', scrolled: 'scroll events' };
const settleFrames = 900;
const framesPerSecond = 60;
const looksMost = 4;
// One timer each that runs once and ends: what it is for.
const meant = [
  { thread: 'page', delay: 10000, why: 'the wait for the answer whether a worker has WebGPU' },
  { thread: 'page', delay: 60000, why: 'a saved file\'s address is let go' },
];

// Written whole or not at all: a second player beside this one may be reading it.
function place(path, text) {
  writeFileSync(`${path}.${process.pid}`, text);
  renameSync(`${path}.${process.pid}`, path);
}

// A copy of a page of the stage that starts the count before anything else.
export function watchedPage(root, stage, page) {
  place(join(stage, 'watch.js'), readFileSync(join(root, 'site/watch.js')));
  const text = readFileSync(join(stage, page), 'utf8');
  const tag = /<script type="module" src="([^"]+)"><\/script>/;
  if (!tag.test(text)) throw new Error(`${page} has no module script to start after the count`);
  const name = `watched_${page}`;
  place(join(stage, name), text.replace(tag, (whole, source) => `<script type="module">
import { watchPage } from './watch.js';
const frame = requestAnimationFrame.bind(window);
window.uncounted = () => new Promise((resolve) => frame(() => resolve(true)));
window.look = watchPage();
await import('./${source}');
</script>`));
  return name;
}

// A thread that is still starting on a busy machine answers late; one that hangs never does. The page counts this time, a test with a clock of its own moves it.
const patience = 10000;
export const look = (session) => evaluate(session, `window.look(${patience})`);

// The engine's own wake-up is the one timer that the renderer may keep, and only where the native run has one too. In a hidden tab the
// browser runs no animation frame, so one that waits there costs nothing.
export function outstanding(threads, { wakes = false, hidden = false } = {}) {
  return threads.flatMap((each) => {
    if (each.silent) return [`the ${each.thread} thread does not answer`];
    const free = each.waiting.filter(({ name, delay }) => name === 'setInterval' || !meant.some((known) => known.thread === each.thread && known.delay === delay));
    const own = wakes && each.drawn && free.length === 1 && free[0].name === 'setTimeout' ? [] : free;
    return [!hidden && each.frames && `${each.thread}: ${each.frames} animation frames to run`, each.work && `${each.thread}: ${each.work} frames the graphics chip has not finished`, ...own.map(({ name, delay }) => `${each.thread}: ${name} of ${delay} ms to run`)].filter(Boolean);
  });
}

export function moved(before, after) {
  return after.flatMap((each, index) => Object.entries(counts).filter(([key]) => each[key] !== before[index]?.[key])
    .map(([key, name]) => `${each.thread}: ${name} ${before[index]?.[key]} then ${each[key]}${key === 'posted' ? ` (${each.sent.slice(before[index]?.posted - each.posted).join(', ')})` : ''}`));
}

// What a page goes on by between two looks: a frame of the browser, which the count does not see. A test whose clock and frames are its own
// (stepped.mjs) gives its own step.
export const browserFrame = (session) => () => evaluate(session, 'window.uncounted()');

// Goes on until nothing is outstanding, `limit` frames at most. The first look, or what keeps the page busy.
export async function comeToRest(session, { limit = settleFrames, step = browserFrame(session), ...state } = {}) {
  for (let frames = 0; ; frames++) {
    const threads = await look(session);
    const left = outstanding(threads, state);
    if (!left.length) return { threads, problems: [] };
    if (frames === limit) return { threads, problems: [`does not come to rest in ${limit} frames: ${left.join(', ')}`] };
    await step();
  }
}

// The look `least` ms later, told in frames, must find what the first one found. What was under way may still arrive once (an image that failed
// to load, the scroll event of a field), so a look that finds a change is followed by another one; what goes round changes the counts at every look.
export async function stayAtRest(session, first, { least, step = browserFrame(session), ...state }) {
  let { threads, problems } = first;
  if (problems.length) return problems;
  const between = Math.ceil(least * framesPerSecond / 1000);
  for (let looks = 0; looks < looksMost; looks++) {
    for (let frames = 0; frames < between; frames++) await step();
    const after = await look(session);
    problems = [...outstanding(after, state), ...(state.wakes ? [] : moved(threads, after))];
    if (!problems.length) return [];
    threads = after;
  }
  return [`runs on at rest, ${looksMost * between} frames later: ${problems.join(', ')}`];
}
