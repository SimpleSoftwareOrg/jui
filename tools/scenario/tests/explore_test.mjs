import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { matrixIds, play } from '../explore/play.mjs';
import { shrink } from '../explore/shrink.mjs';

const [out] = process.argv.slice(2);
const root = join(import.meta.dirname, '../../..');
const context = {
  table: { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) }, runner: process.env.RUNNER,
  ids: matrixIds(root, 'ant-light-comfortable'), out,
};
const planted = readFileSync(join(root, 'tools/scenario/tests/invariants/unnamed_button.jsonl'), 'utf8').split('\n').filter(Boolean).map((line) => JSON.parse(line));
const [header, viewport, frame, ...messages] = planted;
const noise = (time) => [{ key: 'Tab', time }, { pointer: ['down', 10, 10], time: time + 16000 }, { pointer: ['move', 40, 30], time: time + 32000 },
  { pointer: ['up', 40, 30], time: time + 48000 }, { type: 'Supercalifragilistic', time: time + 64000 }, { preferences: { scheme: 'dark', textScale: 150 }, time: time + 80000 }];
const tail = [...noise(100000), ...messages.slice(0, -1), ...noise(300000), { expect: {} }, ...noise(500000), { expect: {} }];
const named = (run) => run.findings.some((finding) => finding.rule === 'accessible_name' && finding.type === 'Button');
const reproduces = (head, lines) => named(play(context, [header, ...head, ...lines]));
const failures = [];
if (!reproduces([viewport, frame], tail)) failures.push('the planted scenario does not fail accessible_name on a Button');
const shrunk = shrink([viewport, frame], tail, reproduces, 300);
if (shrunk.lines.length > 10) failures.push(`it shrinks to ${shrunk.lines.length} lines, not 10 or fewer`);
if (!named(play(context, [header, ...shrunk.lines]))) failures.push('the shrunk scenario no longer fails');
if (shrunk.lines.some((line) => line.pointer || line.type || line.preferences)) failures.push(`noise is left: ${JSON.stringify(shrunk.lines)}`);
const drag = [{ key: 'Tab', time: 1 }, { pointer: ['down', 5, 5], time: 2 }, { pointer: ['move', 9, 5], time: 3 }, { pointer: ['move', 20, 5], time: 4 },
  { pointer: ['up', 20, 5], time: 5 }, { type: 'abc', time: 6 }, { expect: {} }];
const moved = (head, lines) => lines.some((line) => line.pointer?.[0] === 'move');
const buttonless = (lines) => {
  let pressed = false;
  return lines.some((line) => {
    const phase = line.pointer?.[0];
    pressed = phase === 'down' ? true : phase === 'up' ? false : pressed;
    return line.hover || (phase === 'move' && !pressed);
  });
};
const mouse = shrink([], drag, moved, 100);
if (!buttonless(mouse.lines)) failures.push(`a mouse run no longer shrinks a drag to its move: ${JSON.stringify(mouse.lines)}`);
const touch = shrink([], drag, moved, 100, true);
if (buttonless(touch.lines) || !touch.lines.some((line) => line.pointer?.[0] === 'down')) failures.push(`a touch run shrinks a drag to a button-less move: ${JSON.stringify(touch.lines)}`);
for (const failure of failures) console.error(`explore_test: ${failure}`);
console.log(`explore_test: ${tail.length + 2} lines shrink to ${shrunk.lines.length} in ${shrunk.runs} runs`);
process.exit(failures.length ? 1 : 0);
