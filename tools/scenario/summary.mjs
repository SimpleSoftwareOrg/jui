// tools/scenario/summary.mjs [--base REV] LABEL=REPORT ...: a short markdown summary of the scenario checks of a CI job, for
// $GITHUB_STEP_SUMMARY. Each REPORT is the saved output of one check (run.sh, variants.sh, explore/reach.mjs, explore/hover.mjs, explore/motion.mjs, explore/smooth.mjs, explore/twins.mjs, explore/swipe.mjs, explore/press.mjs, explore/both.mjs, explore/limits.mjs, tests/self_test.sh, or any
// tool that prints `FAIL ...` lines and ends in a summary line); a missing report shows as not run. With --base, the known entries that
// scenario headers gain against that revision (`known`, `knownInVariants`, `knownAtOpening`, `cutAtOpening`, `knownLive`, `knownReach`, `knownTwins`, `noTwins`, `notLive` and `variants` opt-outs) and the gaps
// that catalogs/hover.tsv, catalogs/motion.tsv, tools/scenario/gestures.tsv and smooth_known.tsv gain are listed, so a reviewer sees every finding a PR excuses.
import { execFileSync } from 'node:child_process';
import { existsSync, readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { knownIn } from './explore/smooth_known.mjs';

const listed = ['known', 'knownInVariants', 'knownAtOpening', 'knownLive', 'knownReach', 'knownTwins'];
const gapTables = ['catalogs/hover.tsv', 'catalogs/motion.tsv', 'tools/scenario/gestures.tsv'];
const jumps = 'tools/scenario/smooth_known.tsv';
const failureCap = 20;

function checkRow(label, path) {
  if (!existsSync(path)) return { row: `| ${label} | not run | | |`, failures: [] };
  const lines = readFileSync(path, 'utf8').split('\n').filter((line) => line.trim());
  const failures = lines.filter((line) => /^(FAIL |  )|^(?:hover_expected|motion_expected|gesture_kept): (?!\d+ rows)|: control_reachable: |: twins: |swipe_scrolls: (?!a finger)|: finger_reaches: |many_entries: (?!\d)|: rows: |^rows: (?!\d)|turned_back: (?!\d)|: turned_back: |: press: |: both_at_once: |^nothing_lost: (?!judged)|^nothing_jumps: (?!judged)|: fixed: remove |^self_test: (?!ok$)/.test(line));
  const last = lines.at(-1) ?? '';
  const passed = failures.length === 0 && !/^FAIL/.test(last);
  const opted = lines.filter((line) => line.includes('(opted out:')).length;
  const note = opted ? `${opted} with opt-outs` : '';
  return { row: `| ${label} | ${passed ? 'pass' : '**fail**'} | ${last.replace(/\|/g, '\\|')} | ${note} |`, failures: failures.map((line) => `${label}: ${line.trim()}`) };
}

function scenarioFiles(root) {
  const files = [];
  const walk = (folder) => {
    for (const entry of readdirSync(join(root, folder), { withFileTypes: true })) {
      const path = join(folder, entry.name);
      if (entry.isDirectory() && entry.name !== 'goldens') walk(path);
      else if (entry.name.endsWith('.jsonl')) files.push(path);
    }
  };
  walk('scenarios');
  return files;
}

function entriesOf(text) {
  const first = text.split('\n').find((line) => line.trim() && !line.trimStart().startsWith('//'));
  let header = {};
  try {
    header = JSON.parse(first ?? '{}').scenario ?? {};
  } catch {
    return [];
  }
  const entries = listed.flatMap((field) => (header[field] ?? []).map((entry) => `${field}: ${entry}`));
  if (header.noTwins) entries.push(`noTwins: ${header.noTwins}`);
  entries.push(...Object.entries(header.notLive ?? {}).map(([passes, why]) => `notLive: ${passes}: ${why}`));
  entries.push(...Object.entries(header.cutAtOpening ?? {}).map(([component, why]) => `cutAtOpening: ${component}: ${why}`));
  return [...entries, ...Object.entries(header.variants ?? {}).map(([variant, reason]) => `variants: ${variant}: ${reason}`)];
}

function baseText(root, base, path) {
  try {
    return execFileSync('git', ['-C', root, 'show', `${base}:${path}`], { encoding: 'utf8', stdio: ['ignore', 'pipe', 'ignore'] });
  } catch {
    return '';
  }
}

function gapsIn(text) {
  const [head, ...rows] = text.split('\n').filter(Boolean).map((line) => line.split('\t'));
  const at = head?.indexOf('gap');
  const names = ['component', 'part', 'change', 'gesture'].map((name) => head?.indexOf(name) ?? -1).filter((column) => column >= 0);
  return rows.filter((fields) => fields[at] !== '-').map((fields) => `gap ${fields[at]}: ${names.map((column) => fields[column]).join('.')}`);
}

function newGaps(root, base, table) {
  const before = new Set(gapsIn(baseText(root, base, table)));
  return gapsIn(readFileSync(join(root, table), 'utf8')).filter((gap) => !before.has(gap)).map((gap) => `\`${table}\` ${gap}`);
}

function newJumps(root, base) {
  const told = (text) => knownIn(text).map(({ kind, cause, issue, page }) => `${page}: ${kind}, ${cause} (${issue})`);
  const before = new Set(told(baseText(root, base, jumps)));
  return told(readFileSync(join(root, jumps), 'utf8')).filter((line) => !before.has(line)).map((line) => `\`${jumps}\` ${line}`);
}

function newKnown(root, base) {
  const added = [...gapTables.flatMap((table) => newGaps(root, base, table)), ...newJumps(root, base)];
  for (const path of scenarioFiles(root)) {
    const before = new Set(entriesOf(baseText(root, base, path)));
    for (const entry of entriesOf(readFileSync(join(root, path), 'utf8'))) if (!before.has(entry)) added.push(`\`${path}\` ${entry}`);
  }
  return added;
}

function baseKnown(root, base) {
  try {
    execFileSync('git', ['-C', root, 'cat-file', '-e', `${base}^{commit}`], { stdio: 'ignore' });
    return true;
  } catch {
    return false;
  }
}

function main() {
  const root = join(fileURLToPath(import.meta.url), '../../..');
  const list = process.argv.slice(2);
  const at = list.indexOf('--base');
  const base = at >= 0 ? list.splice(at, 2)[1] : null;
  const rows = list.map((pair) => {
    const split = pair.indexOf('=');
    return checkRow(pair.slice(0, split), pair.slice(split + 1));
  });
  const out = ['### Scenario checks', '', '| Check | Result | Summary | Notes |', '|---|---|---|---|', ...rows.map((each) => each.row)];
  const failures = rows.flatMap((each) => each.failures);
  if (failures.length) out.push('', `Failures (first ${Math.min(failures.length, failureCap)} of ${failures.length}):`, '', ...failures.slice(0, failureCap).map((line) => `    ${line}`));
  if (base && baseKnown(root, base)) {
    const added = newKnown(root, base);
    out.push('', added.length ? `**New known entries and opt-outs** against the base (${added.length}):` : 'No new known entries or opt-outs against the base.');
    if (added.length) out.push('', ...added.map((line) => `- ${line}`));
  } else if (base) {
    out.push('', `Known entries not compared: the base ${base} is not in this checkout.`);
  }
  process.stdout.write(`${out.join('\n')}\n`);
}

main();
