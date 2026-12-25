// The browser draws what the agent sent at once, the runner at the next input or expect. A line between them that only moves the clock makes the
// runner's picture that much younger: a press soon after is judged by the page before it there, and in the browser by the new one (#1864).
// Only the last change counts: when that one is too young in both, both judge the press by a page before it.
import { Pace, seenMicroseconds } from './pace.mjs';

const clockLines = ['frame', 'viewport', 'preferences'];
const pressed = (value) => value.tap !== undefined || value.pointer?.[0] === 'down' || value.key !== undefined || value.a11y !== undefined;

export function lateChange(entries) {
  const pace = new Pace();
  let [shown, time, change] = [false, 0, null];
  for (const { line, value } of entries) {
    if (value.version !== undefined || value.agent !== undefined) {
      pace.message();
      if (shown) change = { line, sent: time };
      shown ||= Boolean(value.agent ?? value.updateComponents ?? value.createSurface?.components);
    } else if (value.scenario === undefined && value.packages === undefined) {
      if (change && !clockLines.some((kind) => value[kind] !== undefined)) change.drawn ??= time;
      if (value.expect !== undefined) continue;
      for (const step of value.burst ?? [value]) {
        time = step.time ?? time + pace.before(step);
        if (!pressed(step) || !change || change.drawn === change.sent) continue;
        if (time >= change.sent + seenMicroseconds && time < change.drawn + seenMicroseconds) {
          return `line ${line}: a browser draws line ${change.line} ${Math.round((change.drawn - change.sent) / 1000)} ms before the runner does and judges this press by another page: put the line that moves the clock before line ${change.line}`;
        }
      }
    }
  }
  return null;
}
