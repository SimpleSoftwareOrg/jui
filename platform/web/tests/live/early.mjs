// What a browser will say of a new or changed scenario, told in a second and without one: .github/factory/early.sh and check.sh ask it.
// Two rules, on the scenarios that differ from BASE, new files included:
//   - the player plays every step (player.mjs). Its own step(), act() and burst() are called, with every other method of it a stand-in, so
//     there is no second list of the steps;
//   - an Enter or Space straight after a message of the agent, whose next `expect` names an action, comes at least 250 ms after it. The core
//     sends no action whose data changed less than 200 ms ago (#1334): natively no time passes, so only the browser sees the refusal (#2243).
//     Only `expect` and `frame` lines stand between such a message and the key, and the times are those of pace.mjs. What BASE has already
//     stays: the same key after the same message in the file as it was, or in a scenario that the change deletes.
// A header with `notLive` counts as in scenario_live.mjs: a page that has to fail in every pass is not judged, and a `sometimes:` pass excuses no
// step that the player does not know.
// Usage, in the repository to judge: node early.mjs ROOT BASE, ROOT the tree this file is in. A line `FAIL file:line: step: cure` for each
// finding, then a summary. Exit 0: no finding, 1: findings, or git or a file cannot be read.
import { execFileSync } from 'node:child_process';
import { readScenario } from '../../../../tools/scenario/js/compile.mjs';
import { Pace, readMicroseconds } from '../../../../tools/scenario/js/pace.mjs';
import { excuseOf } from './excuse.mjs';
import { Live } from './player.mjs';

const base = process.argv[3];
const own = ['step', 'act', 'burst'];
const passes = [{}, { touch: true }, { webgl: true }, { webgl: true, touch: true }, { webkit: true, touch: true }];

const fromAgent = (value) => value.version !== undefined || value.agent !== undefined;

// Whether a pass is red when the page fails there; `throws`: it breaks off, which a `sometimes:` does not excuse.
function counts(header, throws) {
  return passes.some((pass) => {
    if (pass.touch && header.pointer === 'mouse') return false;
    const excuse = excuseOf(header, pass);
    return !excuse || (throws && excuse.sometimes);
  });
}

function dryPlayer() {
  const get = (live, key, self) => {
    const value = Reflect.get(live, key, self);
    return typeof value === 'function' && !own.includes(key) ? async () => [] : value;
  };
  return new Proxy(new Live(null, null, 'early'), { get });
}

async function unknownSteps(entries) {
  const live = dryPlayer();
  const found = [];
  for (const { line, value } of entries) {
    if (value.scenario || fromAgent(value)) continue;
    await live.step({ line, ...value }).catch((error) => {
      const cure = 'no browser can play it; write a "pointer", "tap", "key" or other line of docs/scenarios.md (variants.sh plays the finger)';
      found.push({ line, said: `${error.message.replace(/^line \d+: /, '').replace(`"line":${line},`, '').slice(0, 100)}: ${cure}` });
    });
  }
  return found;
}

const presses = (value) => ['Enter', ' ', 'Space'].includes([value.key].flat()[0]);

function tooEarly(entries) {
  const found = [];
  const gaps = new Pace();
  // `later`: how much the times that are told here move what comes after them. They say what to write, they do not judge.
  let [clock, later, news, pressed] = [0, 0, null, []];
  const input = (value, line) => {
    const next = clock + gaps.before(value);
    if (value.time !== undefined) later = Math.max(0, next + later - value.time);
    clock = value.time ?? next;
    if (value.frame !== undefined) return;
    if (news && presses(value) && clock - news.at < readMicroseconds) pressed.push({ line, value, news, at: clock });
    news = null;
  };
  for (const { line, value } of entries) {
    if (fromAgent(value)) {
      gaps.message();
      if (value.agent ?? value.updateDataModel ?? value.updateComponents) news = { line, at: clock, text: JSON.stringify(value) };
    } else if (value.expect) {
      if (value.expect.actions?.length) {
        for (const each of pressed) {
          found.push({ ...each, time: each.news.at + later + readMicroseconds });
          later += each.news.at + readMicroseconds - each.at;
        }
      }
      pressed = [];
    } else if (!value.scenario && !value.packages) for (const each of value.burst ?? [value]) input(each, line);
  }
  return found.map(({ line, value, time, news: { line: after, text } }) => {
    const cure = `write ${JSON.stringify({ ...value, time })} (or later; microseconds)`;
    return { line, same: `${text}\n${JSON.stringify(value)}`, said: `${JSON.stringify(value)}: ${cure}: a browser sends no action within 200 ms of line ${after}, the native run does (#1334)` };
  });
}

const git = (...words) => execFileSync('git', ['-c', 'core.quotePath=false', ...words], { encoding: 'utf8', maxBuffer: 2 ** 30, stdio: ['ignore', 'pipe', 'pipe'] });
const names = (...words) => git(...words, '--', 'scenarios/*.jsonl').split('\0').filter(Boolean);
const differ = (filter) => names('diff', '-z', '--no-renames', '--name-only', `--diff-filter=${filter}`, base);

// The keys that BASE has too early already. A file that is not there, or cannot be read, has none.
function earlyBefore(path) {
  try {
    const text = git('show', `${base}:${path}`);
    const entries = text.split('\n').filter((line) => line.trim() && !line.trimStart().startsWith('//')).map((line) => ({ line: 0, value: JSON.parse(line) }));
    return tooEarly(entries).map(({ same }) => same);
  } catch {
    return [];
  }
}

function newlyEarly(entries, path) {
  const found = tooEarly(entries);
  if (!found.length) return found;
  const before = [path, ...deleted].flatMap(earlyBefore);
  return found.filter(({ same }) => {
    const at = before.indexOf(same);
    if (at >= 0) before.splice(at, 1);
    return at < 0;
  });
}

async function judge(path) {
  try {
    const entries = readScenario(path);
    const header = entries.find(({ value }) => value.scenario)?.value.scenario ?? {};
    return [...(counts(header, true) ? await unknownSteps(entries) : []), ...(counts(header, false) ? newlyEarly(entries, path) : [])];
  } catch (error) {
    return [{ line: 0, said: error.message }];
  }
}

const deleted = differ('D');
const changed = [...new Set([...differ('d'), ...names('ls-files', '-z', '-o', '--exclude-standard')])].sort();
let count = 0;
for (const path of changed) {
  for (const { line, said } of (await judge(path)).sort((one, other) => one.line - other.line)) {
    count += 1;
    console.log(`FAIL ${path.replace(/\p{Cc}/gu, '?')}:${line}: ${said}`);
  }
}
console.log(`early_live: ${count} steps that a browser cannot play or plays otherwise, in ${changed.length} new or changed scenarios`);
process.exitCode = count ? 1 : 0;
