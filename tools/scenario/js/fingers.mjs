// The fingers that are down in a scenario. A `pointer` line has no finger's number: a `down` while a finger is down is another finger, and a
// `move` or an `up` is that of the finger nearest to its point (#1875). The browser's player asks here too (platform/web/tests/live/fingers.mjs).
export function nearest(held, x, y) {
  const far = (finger) => Math.hypot(finger.x - x, finger.y - y);
  return held.reduce((best, finger) => (best && far(best) <= far(finger) ? best : finger), undefined);
}

export const freeNumber = (held, first) => {
  let number = first;
  while (held.some((finger) => finger.id === number)) number += 1;
  return number;
};

// The number of one line's finger as the web driver gives it (#1873): 0 for a finger that comes down alone, another one for each that joins it. The core follows the first only.
export function numberOf(held, phase, x, y) {
  if (phase === 'down') held.push({ x, y, id: held.length ? freeNumber(held, 1) : 0 });
  const finger = phase === 'down' ? held.at(-1) : nearest(held, x, y);
  if (!finger) return 0;
  Object.assign(finger, { x, y });
  if (phase === 'up') held.splice(held.indexOf(finger), 1);
  if (phase === 'cancel') held.length = 0;
  return finger.id;
}
