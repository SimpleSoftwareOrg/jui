// At rest nothing runs in the browser either (#1089): the count of site/watch.js, judged. A page is at rest when no thread has an
// animation frame or a timer to run, and a second look finds every count as it was: nothing drawn, no message sent, no wait on shared
// memory woken, no resize or scroll event. What is outstanding is read, not waited for; only a round without a timer needs the second look.
import { readFileSync, renameSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate } from './browser.mjs';

const counts = { drawn: 'frames drawn', asked: 'animation frames asked for', timers: 'timers run', posted: 'messages sent', woken: 'waits woken',
  resized: 'resize events', scrolled: 'scroll events' };
const settleMs = 15000;
const pollMs = 50;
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
window.look = watchPage();
await import('./${source}');
</script>`));
  return name;
}

// A thread that is still starting on a busy machine answers late; one that hangs never does.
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

// Waits until nothing is outstanding. The first look, or what keeps the page busy.
export async function comeToRest(session, { limit = settleMs, ...state } = {}) {
  const deadline = Date.now() + limit;
  for (;;) {
    const threads = await look(session);
    const left = outstanding(threads, state);
    if (!left.length) return { threads, at: Date.now(), problems: [] };
    if (Date.now() > deadline) return { threads, at: Date.now(), problems: [`does not come to rest in ${limit / 1000} s: ${left.join(', ')}`] };
    await sleep(pollMs);
  }
}

// The look after `least` ms must find what the first one found. What was under way may still arrive once (an image that failed to load, the
// scroll event of a field), so a look that finds a change is followed by another one; what goes round changes the counts at every look.
export async function stayAtRest(session, first, { least, ...state }) {
  let { threads, at, problems } = first;
  for (let looks = 0; looks < looksMost && !problems.length; looks++) {
    await sleep(Math.max(0, at + least - Date.now()));
    const after = await look(session);
    problems = outstanding(after, state);
    const changed = state.wakes ? [] : moved(threads, after);
    if (!problems.length && !changed.length) return [];
    if (looks === looksMost - 1) problems.push(...changed);
    [threads, at] = [after, Date.now()];
  }
  return first.problems.length ? first.problems : [`runs on at rest, ${Date.now() - first.at} ms later: ${problems.join(', ')}`];
}
