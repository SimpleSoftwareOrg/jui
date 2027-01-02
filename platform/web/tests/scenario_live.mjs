// A2UI scenarios (scenarios/**/*.jsonl, docs/scenarios.md) live in headless Chrome on SwiftShader, through the web driver as a user
// meets it: the agent's messages as JSONL streams through the protocol worker and the protocol wasm, input as DOM events that Chrome
// dispatches (CDP Input: mouse with modifiers, keys, typed text, IME composition) to the driver's canvas and hidden textarea, and the
// real core (//catalogs/core:wasm) with the Ant fonts. The native runner plays the same file first (ant-light-comfortable, the web
// core's default theme); at every `expect` the page must reach the native frame digest, and the actions the protocol worker sends must
// match the expected ones. After every input step and at every `expect` the hidden textarea must be the focused element exactly while
// the core's focused node edits text (the driver's edit state): iOS opens the on-screen keyboard whenever a textarea takes focus in a
// gesture, so a tap on a Button, a list item or any other control must leave it unfocused. A `tap` presses where the native runner pressed. Lines a browser cannot produce from DOM events go in as
// platform records through the driver's inject: `ime` phases other than preedit (delete_surrounding, selection, compose_region),
// `leave` (a pointer cancel) in the touch pass or with a button down, `preferences`, and clipboard chords (Ctrl/Meta + C, X, V: the
// scenario's clipboard is the native one). Any other `leave` moves the mouse off the canvas, as a user does (#867).
// LIVE_TOUCH=1 is the touch pass (#268): a mobile viewport with touch emulation, `tap` and `pointer` lines as CDP touch events (moves
// with no button, wheels and presses with modifiers stay mouse events); a header with `"pointer": "touch"` or `"device": "phone"` is a touch run in every pass, so run.sh gives such a page to the touch pass only. `pointer` and `scroll` lines are device pixels (docs/scenarios.md): positions are divided by the viewport's scale, and a `scroll` at a scale other than 1 goes in as the driver's wheel record (Chrome divides a CDP wheel delta by the scale). In both passes the driver invariants hold after every input step
// and at every `expect`: the keyboard is up (a focused, typeable element) exactly while the core edits text, the textarea sits on the
// caret inside the visual viewport, the page never scrolls, and the textarea's inputMode follows the field (docs/web-driver.md).
// An `expect` with a `cursor` also reads the canvas's CSS cursor.
// An `a11y` line acts on the accessibility mirror's element of the native runner's node, as assistive technology does: click, focus, a key
// (Escape, an arrow, Page Up or Down), contextmenu, or new text (#959). A node under an open modal has no element there, so nothing can act on
// it. After a `focus` the mirror's own text box may hold the browser's focus instead of the hidden textarea.
// At every `expect` each accessibility mirror element's box must be its node's rect over the canvas (nested elements included), and its
// role its node's role in the last update; an `a11y` expectation with a `name` and a `box` needs a mirror element of that name on that box
// (CSS pixels from the canvas's corner).
// Time runs for real but for a pointer sequence: from a press until the first step that is not a `pointer`, `tap` or `frame` line (or
// messages that arrive while a finger or a button is down, which are drawn at the held clock), or
// until the digest of the first `expect` with no button down is compared (a glide would move the picture before it is read), the page's input stamps and frame times read the runner's clock (the scenario time since
// the press, as the native runner counts it), so a press the scenario holds never becomes the core's 500 ms long
// press on a slow runner, one the scenario times (a `move` line at the same place, 500 ms on) becomes one at that step, and the presses of a double or triple
// press stay as far apart as the scenario puts them however slowly the browser answers between them: a `frame` line makes the page
// draw one frame then, as the native runner does, even when nothing else would wake the render loop.
// A scenario with a timed `frame` line ({"frame": wall, "time": µs}) reads the runner's clock from the page's start to its end.
// A scenario whose header says "packages": "late" holds the page's package loads until its {"packages": "load"} line, as the native runner does.
// A `burst` line comes in while the page draws nothing, each event at its own time, and the page then draws one frame at the latest of these
// times: all the records must have come with that frame, or the line fails (#1163). A `frame` in a burst is that late frame.
// A raw `record` line is played as what makes the record: a `pointer` of a wheel turns the wheel with its modifiers, a `route` goes back in
// the browser's history, to an entry that the page itself made. Any other raw record fails as an unknown step.
// The page counts as settled (after a `messages` line, and before the keyboard checks of an input step) only once its digest stays the
// same and no package load is in flight or still to be drawn (the debug `busy`: the frame a landing wakes has run): a component's
// package may land after the frames it first draws, and input sent before the component is drawn misses it, as a native run never does.
// LIVE_TRACE=1 prints each step with the digest after it and the DOM pointer events; LIVE_SHOT=LINE saves a screenshot after that line.
// A console warning or error fails the scenario, except one about an off-site URL: a placeholder image on example.org never loads,
// blocked by CORS online and unreachable offline, and the native runner draws it as missing either way.
// LIVE_CORE says which core the pass plays (live/core_file.mjs): `recording`, or `plain` (when unset), which has no ring. A page that turns out
// to have the other one fails its scenario, and the last lines name the file.
// On the recording core each live scenario's ring, saved as a session, also replays natively through ring_check (RING_CHECK, //tools/scenario:ring_check, #276):
// a frame at every frame the browser drew, every invariant on each (in the touch pass as a touch run, unless the scenario also sent mouse
// events), and a violation fails the scenario with the browser frame, the input before it, and whether the native run shows it too or
// only the browser's cadence does.
// A scenario whose header's `notLive` names how it is played here is played too, up to its first failing check, and must still fail: once it passes, it is red (a
// `sometimes:` pass may pass or fail, and is counted). No line excuses a hang, and a `sometimes:` line no exception. Any other
// scenario that fails is played twice more and is red only when one of those fails too; else it is named in the job summary. A
// scenario that has not ended after LIVE_LIMIT seconds (300) fails with the line it was at, and the next one gets a new browser.
// After its last line each live scenario must come to rest in the browser too (rest.mjs, #1089): no animation frame and no timer waits in the
// page or a worker, and a second look finds nothing drawn and no message sent since. The last lines say how many were judged.
// LIVE_CLOCK=test: the page's time is the test's and waits for nothing (live/own_time.mjs); live/own_time.tsv names what fails or is late there.
// LIVE_LATE=MS: with it each file that the page asks for comes that much later.
// Usage: RING_CHECK=... node scenario_live.mjs ROOT STAGE PROFILE ICD RUNNER SCENARIO.jsonl...
import { appendFileSync, existsSync, mkdirSync, readFileSync, renameSync, rmSync } from 'node:fs';
import { basename, dirname, join, relative } from 'node:path';
import { readScenario } from '../../../tools/scenario/js/compile.mjs';
import { consoleEvents, hangGuard, launch, serve, webgl } from './browser.mjs';
import { launchWebkit, Unsupported } from './webkit.mjs';
import { stagedFontFailures, webFontGap } from './font_gap.mjs';
import { root, stage, profile, icd, paths, stubOpen, nothingDrawnRuns, NothingDrawn, webkit, browserName, touch, scenarioLimit, core, ownClock } from './live/config.mjs';
import { coreFiles } from './live/core_file.mjs';
import { modeLabel, summaryOf, failureLine } from './live/report.mjs';
import { Live } from './live/player.mjs';
import { byFinger, excuseOf, ownRules } from './live/excuse.mjs';
import { ownTime } from './live/own_time.mjs';
import { failedRoot, picture, keep, modeOf, running, runOne } from './live/run.mjs';

const headerOf = (path) => readScenario(path).find((entry) => entry.value.scenario)?.value.scenario ?? {};

const nameOf = (path) => relative(join(root, 'scenarios'), path).replace(/\.jsonl$/, '');
const ownList = ownClock ? readFileSync(new URL('./live/own_time.tsv', import.meta.url), 'utf8') : '';

async function within(limit, name, run) {
  let release;
  const late = new Promise((resolve, reject) => {
    release = hangGuard(limit, () => reject(Object.assign(new Error(`hung: no end after ${limit / 1000} s, at line ${running?.name === name ? running.line ?? '-' : '-'}`), { hung: true })));
  });
  run.catch(() => {});
  return Promise.race([run, late]).finally(() => release());
}

// The job summary of a CI run, when there is one.
function summarize(head, lines) {
  console.log(head);
  if (process.env.GITHUB_STEP_SUMMARY) appendFileSync(process.env.GITHUB_STEP_SUMMARY, `${[head, ...lines.map((line) => `- ${line}`)].join('\n')}\n`);
}

async function main() {
  Object.assign(process.env, webFontGap.native);
  const fontFailures = stagedFontFailures(root, stage);
  for (const failure of fontFailures) console.log(`FAIL ${failureLine('web fonts', touch, 0, 0, failure)}`);
  const server = await serve(stage);
  const open = async () => {
    const browser = await (webkit ? launchWebkit() : launch(profile, icd));
    browser.session.launched = Date.now();
    await browser.session.send('Page.addScriptToEvaluateOnNewDocument', { source: stubOpen });
    return { ...browser, time: ownClock ? await ownTime(browser.session, server) : null };
  };
  let { chrome, session, time } = await open();
  let known = 0;
  const varying = { passed: 0, failed: 0 };
  const late = { count: 0, latest: 0, scenarios: 0 };
  let failed = fontFailures.length;
  let ran = 0;
  let taken = 0;
  let rested = 0;
  let cores = 0;
  let mice = 0;
  let empty = 0;
  // players side by side share the list: whoever makes the folder of an entry plays it
  const queue = process.env.LIVE_QUEUE;
  const take = (index) => {
    if (!queue) return true;
    try {
      mkdirSync(join(queue, String(index)));
      return true;
    } catch (error) {
      if (error.code !== 'EEXIST') throw error;
      return false;
    }
  };
  const flaky = [];
  try {
    // One run of one scenario in a new page; a hung one leaves a new browser behind.
    const play = async (path, excused, mostLate) => {
      let outcome;
      try {
        outcome = await within(scenarioLimit, basename(path, '.jsonl'), runOne(session, server, path, excused, { time, late: mostLate }));
      } catch (error) {
        const hung = Boolean(error.hung);
        const nothing = error instanceof NothingDrawn;
        const failure = nothing || hung ? error.message : String(error.stack || error);
        const name = basename(path, '.jsonl');
        const live = running?.name === name ? running : new Live(null, null, name);
        live.excused = false;
        live.fail(failure);
        if (!hung) await live.release().catch(() => {});
        if (!(error instanceof Unsupported)) {
          if (!hung) await picture(session, name);
          keep(name, modeOf(Boolean(process.env.LIVE_TOUCH)), live.failures, consoleEvents(session));
        }
        outcome = { ...summaryOf(live), hung, thrown: true, nothing, skipped: error instanceof Unsupported && error.message };
        if (hung) {
          const gone = webkit || new Promise((resolve) => { chrome.once('exit', resolve); });
          if (await chrome.kill('SIGKILL') !== false) await gone;
          ({ chrome, session, time } = await open());
        }
      }
      return outcome;
    };
    for (const [index, path] of paths.entries()) {
      if (!take(index)) continue;
      taken += 1;
      // a page about the mouse says nothing about a finger
      if (touch && headerOf(path).pointer === 'mouse') {
        mice += 1;
        console.log(`left out: live scenario ${basename(path, '.jsonl')} by touch, a page of the mouse ("pointer": "mouse")`);
        continue;
      }
      const own = ownRules(ownList, nameOf(path), byFinger(headerOf(path), touch));
      const excuse = excuseOf(headerOf(path), { webkit, webgl, touch }) ?? own.excuse;
      const sometimes = excuse?.sometimes === true;
      const started = Date.now();
      let outcome = await play(path, excuse !== undefined && !sometimes, own.late);
      let once = null;
      // A run that fails by chance must not turn the job red: it is played twice more, and red when either of them fails. What
      // passed both is named in the job summary and its first failure kept. A hang is red at once.
      if (process.env.LIVE_RETRY !== '0' && outcome.failures.length && !outcome.skipped && !outcome.hung && excuse === undefined) {
        const first = outcome;
        // the first run's pictures stay: a later failure is kept beside them, not over them
        const kept = join(failedRoot, `${basename(path, '.jsonl')}-${modeOf(first.touch)}`);
        const aside = `${kept}-first`;
        rmSync(aside, { recursive: true, force: true });
        if (existsSync(kept)) renameSync(kept, aside);
        const reruns = [await play(path, false, own.late), await play(path, false, own.late)];
        const bad = reruns.find((run) => run.failures.length);
        outcome = bad ?? reruns[1];
        if (!bad) once = first;
        // for the nightly, which repeats what is listed (flaky.sh)
        const browser = webkit ? 'webkit' : webgl ? 'webgl' : 'chrome';
        const wrong = /digest ([0-9a-f]{16}), native/.exec(first.failures[0])?.[1] ?? '-';
        if (!bad && !ownClock) appendFileSync(join(dirname(failedRoot), 'flaky.tsv'), `${nameOf(path)}\t${browser}\t${process.env.LIVE_TOUCH ? 1 : 0}\t${wrong}\n`);
      }
      // the work of a run, the same on every machine when the clock is the test's
      if (outcome.calls) console.log(`work: ${nameOf(path)} ${outcome.calls} calls, ${outcome.drawn} frames drawn${outcome.told ? ` ${JSON.stringify(outcome.told)}` : ''}`);
      // what the shards are dealt out by (live_seconds.tsv)
      console.log(`time: ${nameOf(path)} ${((Date.now() - started) / 1000).toFixed(1)} s`);
      if (outcome.skipped) {
        console.log(`skip live scenario ${outcome.name} in ${browserName}: ${outcome.skipped}`);
        continue;
      }
      ran += 1;
      rested += outcome.rested ? 1 : 0;
      cores += outcome.coreSeen ? 1 : 0;
      if (excuse === undefined && outcome.told?.late) {
        late.count += outcome.told.late;
        late.scenarios += 1;
        late.latest = Math.max(late.latest, outcome.told.latest);
      }
      const { hung = false, thrown = false } = outcome;
      // No line excuses a hang. A `sometimes:` line excuses a difference only: a run that throws is red.
      const broke = hung || (sometimes && thrown);
      const elsewhere = excuse?.at !== undefined && outcome.failures.length > 0 && outcome.firstFailed !== excuse.at;
      const still = excuse !== undefined && outcome.failures.length > 0 && !broke && !elsewhere;
      known += still && !sometimes ? 1 : 0;
      if (sometimes && !broke) varying[outcome.failures.length ? 'failed' : 'passed'] += 1;
      if (still) rmSync(join(failedRoot, `${basename(path, '.jsonl')}-${modeOf(outcome.touch)}`), { recursive: true, force: true });
      failed += broke || (!still && !sometimes && (outcome.failures.length || excuse !== undefined)) ? 1 : 0;
      const summary = `${outcome.failures.length ? 'FAIL' : 'ok  '} live scenario ${outcome.name} in ${browserName}${outcome.touch ? ' by touch' : ''}${webgl ? ' on WebGL2' : ''} (${outcome.checks} checks, ${outcome.edited} with the textarea focused)`;
      const failedAt = outcome.firstFailed ? `first failing check ${outcome.firstFailed}` : 'failed before the first check';
      if (broke) console.log(`${summary.replace(/^ok  /, 'FAIL')}, mode ${modeLabel(outcome.touch)}, ${failedAt}`);
      else if (sometimes) console.log(`ok   live scenario ${outcome.name} in ${browserName}: excluded, fails sometimes (${excuse.why}); ${still ? `failed this time, ${failedAt}` : 'passed this time'}`);
      else if (still) console.log(`ok   live scenario ${outcome.name} in ${browserName}: excluded, still fails (${excuse.why}); ${failedAt}`);
      else if (elsewhere) console.log(`${summary}, mode ${modeLabel(outcome.touch)}, ${failedAt}, where ${excuse.from} says ${excuse.at} (${excuse.why})`);
      else if (excuse !== undefined) console.log(`FAIL live scenario ${outcome.name} in ${browserName} passes now: take ${excuse.name} out of ${excuse.from ?? 'the notLive in its header'} (${excuse.why})`);
      else console.log(outcome.failures.length ? `${summary}, mode ${modeLabel(outcome.touch)}, ${failedAt}` : summary);
      if (outcome.tolerated) console.log(`  note: ${outcome.tolerated} Chrome shared-image warnings tolerated`);
      for (const failure of still ? outcome.failures.slice(0, 1) : outcome.failures) console.log(`  ${still ? 'excluded: ' : ''}${failure}`);
      if (once) {
        const reason = String(once.failures[0]).split('\n')[0].slice(0, 300);
        flaky.push(`sometimes: ${once.name}, check ${once.firstFailed ?? '-'}, ${browserName}${once.touch ? ' by touch' : ''}${webgl ? ' on WebGL2' : ''}: ${reason}`);
        console.log(`  ${flaky.at(-1)} (passed twice after it)`);
      }
      empty = outcome.nothing && !still ? empty + 1 : 0;
      if (empty === nothingDrawnRuns) {
        console.log(`FAIL live scenarios: nothing drawn in ${empty} scenarios, stopped`);
        break;
      }
    }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`core file: ${coreFiles[core]} (${core}), which ${cores} of the ${ran} that ran were seen to have`);
  console.log(`at rest: ${rested} of the ${ran} that ran were judged after their last line`);
  console.log(`live scenarios: ${ran} of ${queue ? taken : paths.length} ran in ${browserName}, ${known} of them excluded by their notLive${ownClock ? ' or own_time.tsv' : ''} and still failing; of the ones that fail sometimes, ${varying.passed} passed and ${varying.failed} failed; ${mice} pages of the mouse left out`);
  // a player that came when the others had taken everything ran nothing, and that is no failure
  const none = !ran && !mice && (!queue || taken > 0);
  if (none) console.log('FAIL live scenarios: none ran');
  if (ownClock) summarize(`live scenarios by the clock of the test${touch ? ' by touch' : ''}: ${late.count} answers late in ${late.scenarios} of ${ran}, the latest by ${late.latest.toFixed(1)} ms`, []);
  summarize(`live scenarios in ${browserName}${process.env.LIVE_TOUCH ? ' by touch' : ''}${webgl ? ' on WebGL2' : ''}: ${flaky.length} of ${ran} failed once and passed twice after`, flaky);
  process.exit(failed || none ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
