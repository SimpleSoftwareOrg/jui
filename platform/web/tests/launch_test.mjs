// The web driver waits up to 60 s for Chrome to say where it listens (#644), tries once more, and then gives up. A wrapper as CHROME execs the real
// Chrome, with the arguments it was given, only when the test lets it. The time of the wait is the test's.
// Usage: node launch_test.mjs STAGE PROFILE ICD
import { execFileSync } from 'node:child_process';
import { chmodSync, rmSync, writeFileSync } from 'node:fs';
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { launch } from './browser.mjs';
import { ownTimers, turn } from './own_timers.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const realChrome = process.env.CHROME || 'google-chrome';
const late = 20000;
const longest = 60000;
const wrapper = join(stage, 'chrome-slow-start.sh');
const gate = join(stage, 'chrome-slow-start.gate');
rmSync(gate, { force: true });
execFileSync('mkfifo', [gate]);
writeFileSync(wrapper, `#!/bin/sh\nread -r go < '${gate}'\nexec '${realChrome.replaceAll("'", "'\\''")}' "$@"\n`);
chmodSync(wrapper, 0o755);
process.env.CHROME = wrapper;

const own = ownTimers();
let failed = false;
const check = (what, ok, detail) => {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${what} (${detail})`);
  failed ||= !ok;
};
// Until launch() waits, or is over: a launch() that gives up too early is red and not a test that hangs.
const waits = async (starting) => {
  let over = false;
  const ends = () => { over = true; };
  starting.then(ends, ends);
  while (!own.left().length && !over) await turn();
};

async function startsLate() {
  const starting = launch(profile, icd);
  await waits(starting);
  own.run(late);
  check(`after ${late} ms of a slow start launch() still waits`, own.left()[0] === longest - late, `${own.left()} ms more`);
  await writeFile(gate, 'go\n');
  const { chrome, session, version } = await starting;
  check('and has the browser when it comes', /^(Headless)?Chrome\/\d/.test(version) && session.calls() > 0, version);
  chrome.kill('SIGKILL');
  session.close();
}

async function neverStarts() {
  const starting = launch(profile, icd).then(() => 'started', ({ message }) => message);
  for (const attempt of ['first', 'second']) {
    await waits(starting);
    own.run(longest - 1);
    check(`the ${attempt} try waits its whole time`, own.left()[0] === 1, `${own.left()} ms more`);
    own.run(1);
  }
  const message = await starting;
  check('a Chrome that never says where it listens is red', message.startsWith('chrome did not start (twice)'), message.trim());
}

own.install();
try {
  await startsLate();
  await neverStarts();
} finally {
  own.restore();
  rmSync(gate);
}
process.exit(failed ? 1 : 0);
