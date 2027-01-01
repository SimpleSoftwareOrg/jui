// One run of one live scenario from its page's load to its verdict, and what a failed one leaves behind.
import { cpSync, mkdirSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { motionOf, readScenario } from '../../../../tools/scenario/js/compile.mjs';
import { liveFailures } from '../../../../tools/scenario/js/refusals.mjs';
import { consoleEvents, consoleLines, evaluate, until, webgl } from '../browser.mjs';
import { watchedPage } from '../rest.mjs';
import { root, stage, offsite, sharedImageWarnings, webkit, browserName, touch, ownClock } from './config.mjs';
import { summaryOf } from './report.mjs';
import { nativeRun, timedSteps, planOf } from './native.mjs';
import { Live } from './player.mjs';
import { OwnTimeLive } from './own_time.mjs';
import { checkRing, restHolds } from './ring.mjs';
import { byFinger, playSteps } from './excuse.mjs';

const traceEvents = `for (const type of ['pointerdown', 'pointermove', 'pointerup', 'pointercancel']) document.getElementById('screen')
  .addEventListener(type, (event) => console.log('trace', type, event.pointerType, event.offsetX, event.offsetY, event.buttons, event.timeStamp.toFixed(1)))`;

async function trace(live, step, name) {
  const { session } = live;
  if (process.env.LIVE_TRACE) {
    const events = consoleLines(session).filter((text) => text.includes('trace')).join(' | ');
    console.log(`  line ${step.line ?? '-'} ${JSON.stringify(step).slice(0, 80)} digest ${await live.page('digest()')} ${events}`);
    session.events.length = 0;
  }
  if (process.env.LIVE_SHOT && step.line === Number(process.env.LIVE_SHOT)) {
    const shot = await session.send('Page.captureScreenshot', { format: 'png' });
    writeFileSync(join(stage, 'live', name, 'shot.png'), Buffer.from(shot.result.data, 'base64'));
  }
}

// A red CI job uploads this folder (.github/workflows/ci.yml): per failed scenario the plan, its messages, the browser's ring
// (session.bin), the picture at the end, the console and the failures.
export const failedRoot = join(stage, '..', 'failed');

export async function picture(session, name) {
  const shot = await session.send('Page.captureScreenshot', { format: 'png' }).catch(() => null);
  if (shot?.result) writeFileSync(join(stage, 'live', name, 'failed.png'), Buffer.from(shot.result.data, 'base64'));
}

export function keep(name, mode, failures, lines) {
  const folder = join(failedRoot, `${name}-${mode}`);
  cpSync(join(stage, 'live', name), folder, { recursive: true });
  writeFileSync(join(folder, 'failures.txt'), `${failures.join('\n')}\n`);
  writeFileSync(join(folder, 'console.txt'), `${lines.join('\n')}\n`);
}

export const modeOf = (touch) => `${browserName}-${touch ? 'touch' : 'mouse'}${webgl ? '-webgl2' : ''}`.toLowerCase().replaceAll(' ', '-');

export let running = null;

const page = watchedPage(root, stage, 'scenario.html');

// `excused`: the header says that this page fails here, and it is over at its first failing check.
export async function runOne(session, server, path, excused = false, { time = null, late } = {}) {
  const name = basename(path, '.jsonl');
  mkdirSync(join(stage, 'live', name), { recursive: true });
  const native = nativeRun(name, path);
  const steps = planOf(name, path);
  const live = ownClock ? new OwnTimeLive(session, native, name, time) : new Live(session, native, name);
  running = live;
  const before = session.calls?.() ?? 0;
  if (timedSteps(steps)) Object.assign(live, { timed: true, heldFrom: 0 });
  const header = readScenario(path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  live.motion = motionOf(header);
  live.phone = header.device === 'phone';
  live.touch = byFinger(header, live.touch);
  await session.send('Page.navigate', { url: 'about:blank' });
  await live.viewport(steps.find((step) => step.viewport)?.viewport ?? [480, 640]);
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/${page}?plan=live/${name}/plan.json` });
  await until(session, 'window.runner ? "x" : null', 20000, 'scenario page');
  const opened = await live.opens(evaluate(session, 'window.runner.then((runner) => runner.error || "")'));
  if (opened) throw new Error(opened);
  const adapter = await live.page('adapter()');
  const backend = webkit ? adapter.vendor === 'webgl2' : webgl === (adapter.vendor === 'webgl2') && /swiftshader/i.test(adapter.architecture);
  if (!backend) live.fail(`backend ${JSON.stringify(adapter)}`);
  await evaluate(session, 'document.getElementById("screen").focus()');
  if (process.env.LIVE_TRACE) await evaluate(session, traceEvents);
  await live.preferences({});
  await live.begins();
  const first = steps.find((step) => step.viewport);
  live.excused = excused;
  const over = await playSteps(live, steps.filter((item) => item !== first), async (step) => {
    if (!step.expect && !step.messages && step.frame === undefined) await live.keyboardFollows(step.line, false);
    await trace(live, step, name);
  });
  await live.inFront(live.line);
  await live.letGo();
  if (!over) {
    Object.assign(live, { steps, path });
    await restHolds(live, await checkRing(live, server, name));
    liveFailures(await live.page('errors()'), header.refusedMessages).forEach((text) => live.fail(text));
    await live.lateHolds(late);
  }
  const drawn = await live.page('drawn()');
  await live.quiet();
  if (live.failures.length) await picture(session, name);
  await live.release();
  await session.send('Page.navigate', { url: 'about:blank' });
  const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log') && !offsite.test(line));
  if (lines.length) live.fail(`console: ${lines.join(' | ')}`);
  const tolerated = webgl ? consoleEvents(session).filter((line) => sharedImageWarnings.test(line)).length : 0;
  if (live.failures.length) keep(name, modeOf(live.touch), live.failures, consoleEvents(session));
  session.events.length = 0;
  return { ...summaryOf(live), tolerated, drawn, told: live.told, calls: (session.calls?.() ?? 0) - before };
}
