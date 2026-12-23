import { launch, serve } from './browser.mjs';
import { evaluate, consoleLines } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const reasons = (outcome) => Object.fromEntries(outcome.results.map((result) => [result.catalog.split('/')[1], result.reason]));
const expectedDigest = 2095197044;

async function trial(session, origin, variant, extra = []) {
  await session.send('Page.navigate', { url: `${origin}/packages/probe.html` });
  for (let wait = 0; wait < 100 && !(await evaluate(session, 'typeof window.trial === "function"')); wait++) await new Promise((done) => setTimeout(done, 50));
  const outcome = JSON.parse(await evaluate(session, `window.trial(${JSON.stringify(variant)}, ${JSON.stringify(extra)})`));
  if (!outcome.results) throw new Error(`${variant}: ${outcome.error || JSON.stringify(outcome)}`);
  return outcome;
}

async function good(session, origin) {
  const cold = await trial(session, origin, 'good');
  check('good packages: both register', JSON.stringify(reasons(cold)) === JSON.stringify({ basic: 'ok', chart: 'ok' }), JSON.stringify(cold.results));
  check('good packages: placeholders until loaded, none after', cold.before.placeholders > 0 && cold.after.placeholders === 0, JSON.stringify([cold.before, cold.after]));
  check('good packages: the frame equals the spike\'s digest', cold.after.digest === expectedDigest, String(cold.after.digest));
  check('good packages: a second load of a catalog returns the same result without refetching', cold.memoised);
  const cached = await trial(session, origin, 'good');
  check('good packages: cached run registers the same', cached.after.digest === expectedDigest);
  console.log(`package load, ${cold.results.map((result) => `${result.catalog} ${result.milliseconds.toFixed(2)} ms`).join(', ')} (first run, whole trial ${cold.readyMs.toFixed(1)} ms)`);
  console.log(`package load, ${cached.results.map((result) => `${result.catalog} ${result.milliseconds.toFixed(2)} ms`).join(', ')} (cached run, whole trial ${cached.readyMs.toFixed(1)} ms)`);
}

async function refused(session, origin, variant, reason, allowed = [reason]) {
  const outcome = await trial(session, origin, variant);
  const found = reasons(outcome);
  check(`${variant}: chart is refused (${allowed.join(' or ')}), basic still loads`, allowed.includes(found.chart) && found.basic === 'ok', JSON.stringify(outcome.results));
  check(`${variant}: the surface stays usable with placeholders for the chart nodes`,
    outcome.after.placeholders > 0 && outcome.after.placeholders < outcome.before.placeholders && outcome.after.quads > 0, JSON.stringify([outcome.before, outcome.after]));
}

async function main() {
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  try {
    const origin = `http://127.0.0.1:${server.address().port}`;
    await good(session, origin);
    await refused(session, origin, 'badAbi', 'abi');
    await refused(session, origin, 'badCatalog', 'catalog');
    await refused(session, origin, 'outsideWindow', 'bounds', ['bounds', 'shape']);
    await refused(session, origin, 'missing', 'fetch');
    await refused(session, origin, 'notWasm', 'compile');
    await refused(session, origin, 'tampered', 'integrity');
    const missingExport = await trial(session, origin, 'missingExport');
    const chart = missingExport.results.find((result) => result.catalog.split('/')[1] === 'chart');
    const basic = missingExport.results.find((result) => result.catalog.split('/')[1] === 'basic');
    check('missingExport: chart is refused (instantiate) and the report names the missing function',
      chart.reason === 'instantiate' && /sdk_data_value/.test(chart.message || '') && basic.reason === 'ok', JSON.stringify(missingExport.results));
    const unknown = await trial(session, origin, 'good', ['jui/nope/v1']);
    check('unknown catalog id is reported and loads nothing', unknown.results.at(-1).reason === 'unknown-catalog' && unknown.after.placeholders === 0);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  const lines = consoleLines(session).filter((line) => line.startsWith('exception') || line.startsWith('error'));
  const unexpected = lines.filter((line) => !line.includes('404 (Not Found)'));
  check('no uncaught exception in the page or worker (only the one 404 of the missing package)', unexpected.length === 0 && lines.length === 1, lines.join(' | '));
  console.log(`${version}\n${results.join('\n')}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
