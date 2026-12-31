// What is scrolled out of its container does not lie over what stands below it (#1448). A real page of the factory on a phone: the lines of its
// Log reach on beneath the card that shows a part of them, and there the field "Issue number" stands. The driver focuses a field inside the
// tap, or iOS shows no keyboard, unless another entry of the accessibility tree lies over it. With no frame after the tap, only that focus
// takes the letters. Then: no entry lies over a field, and the ones out of view are still there for a screen reader, which scrolls to them.
// The clock, the timers and the frames are the test's (stepped.mjs); the core runs on the page here, so no other frame is left.
// Usage: node out_of_view_test.mjs ROOT STAGE PROFILE ICD
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { framesUntil, open, realFrame, settle } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const answerFrames = 2;
const typed = '105';
const logged = 5;
const page = readFileSync(join(root, 'scenarios/hosts/factory_overview.jsonl'), 'utf8').split('\n').filter((line) => line.startsWith('{"version"'));
const field = `[...document.querySelectorAll('[role=textbox]')].find((each) => each.ariaLabel === 'Issue number' || document.getElementById(each.getAttribute('aria-labelledby'))?.textContent === 'Issue number')`;
// The page has `jui` before its renderer has started: the call that comes with it waits for the start.
const calling = `(() => {
  let given;
  Object.defineProperty(window, 'jui', { get: () => given, set(jui) {
    given = jui;
    jui.debug({ command: 'frame' }).then(() => 'x', (error) => error.message).then((answer) => { window.early = answer; });
  } });
})()`;
const over = `(() => {
  const entries = [...document.querySelectorAll('[data-jui-a11y] [data-id]')].filter((each) => !each.closest('[aria-hidden=true]'));
  const box = (each) => each.getBoundingClientRect();
  return entries.filter((each) => each.role === 'textbox').flatMap((text) => entries.filter((each) => !each.contains(text) && !text.contains(each)
    && box(each).height > 1 && box(each).top < box(text).bottom - 1 && box(each).bottom > box(text).top + 1 && box(each).left < box(text).right - 1 && box(each).right > box(text).left + 1)
    .map((each) => each.role + ' ' + (each.ariaLabel || each.textContent).slice(0, 40)));
})()`;
let failures = 0;

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} out of view: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

async function tap(session) {
  const [x, y] = await evaluate(session, `(({ x, y, width, height }) => [x + width / 2, y + height * 0.6])(${field}.getBoundingClientRect())`);
  await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] });
  await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
}

async function main() {
  mkdirSync(join(stage, 'out_of_view'), { recursive: true });
  writeFileSync(join(stage, 'out_of_view', 'page.jsonl'), `${page.join('\n')}\n`);
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: calling });
    const clock = await installClock(session, { ownFrames: true });
    await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug&protocol=protocol.wasm&stream=out_of_view/page.jsonl&render=main&adapter=${webgl ? 'webgl2' : 'swiftshader'}`);
    await framesUntil(session, clock, 'window.early', answerFrames);
    const early = await evaluate(session, 'window.early');
    check('a debug call waits for the renderer to start', early === 'x', early);
    await settle(clock);
    const { log, lines } = await evaluate(session, `(() => {
      const box = (each) => (({ top, bottom, height }) => ({ top, bottom, height }))(each.getBoundingClientRect());
      return { log: box(document.querySelector('[role=log]')), lines: [...document.querySelectorAll('[role=log] [role=listitem]')].map(box) };
    })()`);
    const away = lines.filter(({ height }) => height <= 1);
    check('every line is in the tree, and at least one is out of view', lines.length === logged && away.length > 0, JSON.stringify(lines));
    check('a line that has a size lies inside its Log', lines.every((line) => away.includes(line) || (line.top >= log.top - 1 && line.bottom <= log.bottom + 1)), JSON.stringify({ log, lines }));
    const found = await evaluate(session, over);
    check('no entry lies over a field', found.length === 0, found.join(' | '));
    await tap(session);
    await realFrame(session);
    const focus = await evaluate(session, 'document.activeElement.tagName');
    check('the tap focuses the field at once, without a frame', focus === 'TEXTAREA', focus);
    await session.send('Input.insertText', { text: typed });
    await framesUntil(session, clock, `${field}.textContent`, answerFrames);
    const got = await evaluate(session, `${field}.textContent`);
    check('letters typed right after the tap are in the field', got === typed, got);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
