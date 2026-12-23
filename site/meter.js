// The demo page's meter (?meter=1, #1089): what JUI does while the page rests and while a finger moves, read on the phone itself.
// Loaded before the driver starts, it counts in the page and in the driver's workers (watch.js) and shows, at most once a second and
// outside the canvas: frames drawn, those equal to the frame before, animation frames asked for, timers run, the processor time of the
// last frames and the time since the last one. The driver knows nothing of it; without the parameter none of this is loaded. Its own
// timer and the time of its comparing are left out. Not counted: the work of the GPU.
import { later, now, watchPage } from './watch.js';

const refreshMilliseconds = 1000;
const sum = (threads, key) => threads.reduce((total, thread) => total + (thread[key] ?? 0), 0);
const row = (name, last, all) => `${name.padEnd(18)}${String(last).padStart(8)}${String(all).padStart(10)}`;
// From 100 ms on without a decimal: the line must fit a phone's width.
const rounded = (value) => (Number.isFinite(value) ? String(value < 100 ? Math.round(value * 10) / 10 : Math.round(value)) : '-');

export function timesLine(times) {
  const sorted = [...times].sort((one, other) => one - other);
  const mean = times.reduce((total, time) => total + time, 0) / times.length;
  return `ms a frame: median ${rounded(sorted[(sorted.length - 1) >> 1])} mean ${rounded(mean)} max ${rounded(sorted.at(-1))}`;
}

function report(threads, last) {
  const drawing = threads.find((thread) => thread.drawn);
  const since = drawing && Math.max(0, Math.floor((performance.timeOrigin + now() - drawing.last) / 1000));
  const totals = Object.fromEntries(['drawn', 'equal', 'asked', 'timers'].map((key) => [key, sum(threads, key)]));
  const line = (name, key) => row(name, totals[key] - (last[key] ?? 0), totals[key]);
  const text = [
    drawing ? `${drawing.renderer} ${drawing.thread === 'page' ? 'on the page' : 'in a worker'}, last frame ${since} s ago` : 'no frame yet',
    row('', '/second', 'all'), line('frames drawn', 'drawn'), line('equal to the last', 'equal'), line('frames asked for', 'asked'), line('timers', 'timers'),
    timesLine(drawing?.times ?? []),
  ].join('\n');
  return { totals, text };
}

export function startMeter(place) {
  const look = watchPage();
  let last = {};
  const refresh = async () => {
    const { totals, text } = report(await look(), last);
    last = totals;
    place.textContent = text;
    later(refresh, refreshMilliseconds);
  };
  place.hidden = false;
  refresh();
  return look;
}
