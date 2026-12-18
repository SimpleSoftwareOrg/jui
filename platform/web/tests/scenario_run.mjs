import { readFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd, ...names] = process.argv.slice(2);

function verdict(scenario, result) {
  const expect = scenario.expect || {};
  const problems = [];
  if (result.error) problems.push(result.error);
  if (result.errors && result.errors.length) problems.push(`core refused records ${JSON.stringify(result.errors)}`);
  if ('actionCount' in expect && result.actions.length !== expect.actionCount) problems.push(`actions ${result.actions.length}, wanted ${expect.actionCount}`);
  if ('actions' in expect && JSON.stringify(result.actions) !== JSON.stringify(expect.actions)) problems.push(`actions ${JSON.stringify(result.actions)}`);
  if ('digest' in expect && result.digest !== expect.digest) problems.push(`digest ${result.digest}, wanted ${expect.digest}`);
  if ('canvasHash' in expect && result.canvas.hash !== expect.canvasHash) problems.push(`canvas ${result.canvas.hash}, wanted ${expect.canvasHash}`);
  return problems;
}

async function main() {
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failed = false;
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 640, height: 400, deviceScaleFactor: 1, mobile: false });
    for (const name of names) {
      const scenario = JSON.parse(await readFile(join(stage, name), 'utf8'));
      await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/scenario.html?scenario=${encodeURIComponent(name)}` });
      await until(session, 'window.scenarioResult ? "x" : null', 20000, 'scenario page');
      const result = JSON.parse(await evaluate(session, 'window.scenarioResult.then(r => JSON.stringify(r))'));
      const problems = verdict(scenario, result);
      const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
      if (lines.length) problems.push(`console: ${lines.join(' | ')}`);
      failed ||= problems.length > 0;
      console.log(`${problems.length ? 'FAIL' : 'ok  '} scenario ${scenario.name} ${JSON.stringify({ digest: result.digest, canvas: result.canvas && result.canvas.hash, actions: result.actions && result.actions.length })}${problems.length ? ` ${problems.join('; ')}` : ''}`);
    }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  process.exit(failed ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
