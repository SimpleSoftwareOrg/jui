// The web driver waits up to 60 s for Chrome's DevTools port (#644): a wrapper as CHROME sleeps 20 s, then execs the real Chrome with
// the arguments it was given. Usage: node launch_test.mjs STAGE PROFILE ICD
import { chmodSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { launch } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const realChrome = process.env.CHROME || 'google-chrome';
const wrapper = join(stage, 'chrome-slow-start.sh');
writeFileSync(wrapper, `#!/bin/sh\nsleep 20\nexec '${realChrome.replaceAll("'", "'\\''")}' "$@"\n`);
chmodSync(wrapper, 0o755);
process.env.CHROME = wrapper;

async function main() {
  const started = Date.now();
  const { chrome, session, version } = await launch(profile, icd);
  let failed = false;
  try {
    const elapsed = Date.now() - started;
    const ok = elapsed >= 20000 && Boolean(version);
    console.log(`${ok ? 'ok  ' : 'FAIL'} slow Chrome start took ${elapsed} ms (${version})`);
    failed = !ok;
  } finally {
    chrome.kill('SIGKILL');
    session.close();
  }
  process.exit(failed ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
