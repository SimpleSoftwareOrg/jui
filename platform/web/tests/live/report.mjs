// How the live player words a failure and a scenario's result.
import { webgl } from '../browser.mjs';

export function subset(expected, actual) {
  if (expected === null || typeof expected !== 'object') return expected === actual;
  if (actual === null || typeof actual !== 'object') return false;
  return Object.entries(expected).every(([key, value]) => subset(value, actual[key]));
}

export function modeLabel(isTouch) {
  return `${isTouch ? 'touch' : 'mouse'}${webgl ? ', WebGL2' : ''}`;
}

// Checks are counted from 1 as they start; 0 is before the first one.
function placeLabel(check, firstFailed) {
  if (!check) return 'before the first check';
  if (firstFailed === check) return `check ${check}`;
  return `check ${check}, first failing ${firstFailed ? `check ${firstFailed}` : 'before the first check'}`;
}

export const summaryOf = ({ name, touch: isTouch, checks, edited, firstFailed, failures, rested, coreSeen }) =>
  ({ name, touch: isTouch, checks, edited, firstFailed, failures, rested, coreSeen });

export function failureLine(name, isTouch, check, firstFailed, message) {
  return `scenario ${name}, mode ${modeLabel(isTouch)}, ${placeLabel(check, firstFailed)}: ${message}`;
}
