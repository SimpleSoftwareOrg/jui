// RUNNER=... node tools/scenario/tests/step_test.mjs OUT SCENARIO.jsonl...: the runner's stepping mode (stepper.mjs) against batch mode.
// Each scenario gets an `expect` after every input line once the agent has started. Batch mode plays the whole scenario once; stepping
// sends it one check at a time to one runner process. Every check's facts and the findings must be the same, and so must the last check of
// each prefix replayed in batch mode, which is what the explorer does without stepping. Prints how many lines each way plays. One more runner
// takes the whole scenario in one advance, as the explorer does when it goes back to a kept prefix: the last check and every finding must be
// the same.
import { deepStrictEqual, throws } from 'node:assert';
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { loadTable } from '../js/records.mjs';
import { loadCatalogs } from '../js/catalogs.mjs';
import { matrixIds, play } from '../explore/play.mjs';
import { Stepper, checkClock } from '../explore/stepper.mjs';

const root = join(import.meta.dirname, '../../..');

function expanded(file) {
  const lines = readFileSync(file, 'utf8').split('\n').filter((line) => line.trim()).map((line) => JSON.parse(line));
  const started = lines.findIndex((line) => line.agent !== undefined);
  const result = [];
  lines.forEach((line, index) => {
    if (line.expect !== undefined && result.at(-1)?.expect !== undefined) return;
    result.push(line);
    if (index >= started && line.expect === undefined && line.scenario === undefined) result.push({ expect: {} });
  });
  return result;
}

const findingKey = (finding) => `${finding.rule} ${finding.slot} ${finding.item} ${finding.frame} ${finding.detail}`;

async function stepThrough(context, lines) {
  const stepper = new Stepper(context);
  const results = [];
  const findings = [];
  for (let index = 1; index < lines.length; index += 1) {
    if (lines[index].expect === undefined) continue;
    const facts = await stepper.advance(lines.slice(0, index + 1));
    results.push(facts.result);
    findings.push(...facts.findings);
  }
  const { status, stderr } = await stepper.close();
  return { status, stderr, results, findings };
}

async function main() {
  const [out, ...files] = process.argv.slice(2);
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  let failed = 0;
  for (const file of files) {
    const lines = expanded(file);
    const header = lines[0].scenario;
    const context = { table, runner: process.env.RUNNER, ids: matrixIds(root, header.matrix?.[0] ?? 'ant-light-comfortable') };
    const batch = play({ ...context, out: join(out, 'batch') }, lines);
    const stepped = await stepThrough({ ...context, out: join(out, 'step') }, lines);
    const ends = lines.map((line, index) => (line.expect !== undefined ? index : -1)).filter((index) => index > 0);
    const prefixes = ends.map((end) => play({ ...context, out: join(out, 'prefix') }, lines.slice(0, end + 1)).results.at(-1));
    const replayed = ends.reduce((sum, end) => sum + end + 1, 0);
    const whole = new Stepper({ ...context, out: join(out, 'whole') });
    const once = await whole.advance(lines);
    const closed = await whole.close();
    try {
      deepStrictEqual(batch.status, 0, batch.stderr);
      deepStrictEqual(stepped.status, 0, stepped.stderr);
      deepStrictEqual(stepped.results.length, batch.results.length);
      stepped.results.forEach((result, index) => deepStrictEqual(result, batch.results[index], `check ${index}`));
      deepStrictEqual(stepped.findings.map(findingKey), batch.findings.map(findingKey));
      deepStrictEqual(prefixes, batch.results, 'the last check of every prefix is that of the whole scenario');
      deepStrictEqual(closed.status, 0, closed.stderr);
      deepStrictEqual(once.result, batch.results.at(-1), 'one advance over every check gives the last check');
      deepStrictEqual(once.findings.map(findingKey), batch.findings.map(findingKey), 'one advance over every check gives every finding');
      console.log(`step_test: ${file}: ${stepped.results.length} checks and ${stepped.findings.length} findings as in batch mode;`
        + ` stepping and batch play ${lines.length} lines, every prefix replayed ${replayed}`);
    } catch (error) {
      failed += 1;
      console.log(`step_test: ${file}: FAIL ${error.message.split('\n')[0]}`);
    }
  }
  process.exit(failed ? 1 : 0);
}

// The page's clock (#1418): a frame line may go up to a day on, and anywhere else only when it says so.
const at = (...walls) => walls.map((frame) => ({ frame }));
checkClock(at(5000, 5000, 5000 + 86400000, true));
checkClock([...at(5000), { jump: true, frame: 1 }, ...at(2)]);
throws(() => checkClock(at(5000, 4999)), /the page's clock stands at 5000/);
throws(() => checkClock(at(5000, 5001 + 86400000)), /the page's clock stands at 5000/);

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
