// The web driver waits up to 60 s for Chrome's DevTools port (#644): a wrapper as CHROME execs the real Chrome, with the arguments it was given,
// only when launch() has waited 20 s in vain. Those pauses are over at once, and are added up; the ones after them are node's.
// Usage: node launch_test.mjs STAGE PROFILE ICD
import { execFileSync } from 'node:child_process';
import { chmodSync, existsSync, rmSync, writeFileSync } from 'node:fs';
import { writeFile } from 'node:fs/promises';
import { syncBuiltinESMExports } from 'node:module';
import { join } from 'node:path';
import { promises as pauses } from 'node:timers';
import { launch } from './browser.mjs';
import { turn } from './own_timers.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const realChrome = process.env.CHROME || 'google-chrome';
const late = 20000;
const wrapper = join(stage, 'chrome-slow-start.sh');
const gate = join(stage, 'chrome-slow-start.gate');
rmSync(gate, { force: true });
execFileSync('mkfifo', [gate]);
writeFileSync(wrapper, `#!/bin/sh\nread -r go < '${gate}'\nexec '${realChrome.replaceAll("'", "'\\''")}' "$@"\n`);
chmodSync(wrapper, 0o755);
process.env.CHROME = wrapper;

let waited = 0;
const { setTimeout: nodes } = pauses;
const counted = join(profile, 'counted'); // each try of launch() has a new profile, and counts from its own beginning
pauses.setTimeout = (milliseconds, ...given) => {
  if (!existsSync(counted)) {
    writeFileSync(counted, '');
    waited = 0;
  }
  if (waited >= late) return nodes(milliseconds, ...given);
  waited += milliseconds;
  if (waited >= late) writeFile(gate, 'go\n');
  return turn();
};
syncBuiltinESMExports();

async function main() {
  const { chrome, session, version } = await launch(profile, icd);
  let failed = false;
  try {
    const ok = waited >= late && Boolean(version);
    console.log(`${ok ? 'ok  ' : 'FAIL'} slow Chrome start took ${waited} ms (${version})`);
    failed = !ok;
  } finally {
    chrome.kill('SIGKILL');
    session.close();
    rmSync(gate);
  }
  process.exit(failed ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
