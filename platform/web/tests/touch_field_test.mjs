// After a tap into a text field the next touch must land on an editable element, or a phone's browser has nothing to open its edit menu for
// (#290). Two fields under each other; a tap into the first, then into the second, then back, on a page with touch. After each tap the hidden
// textarea must lie over that field: as wide as the field, on its text line, the element under the finger, and with the field's text in it.
// A slow tap lifts when the textarea is already under the finger, so the browser gives its mouse events to the textarea: it must take the focus
// then too. Then a finger that comes down on the text line must reach the textarea and not the canvas. In Chrome, or with JUI_WEBKIT in Playwright's
// WebKit (webkit.sh), where a tap has no length. What neither can show is the edit menu itself: it belongs to Safari on iOS.
// The clock, the timers and the frames are the test's (stepped.mjs).
// Usage: node touch_field_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve } from './browser.mjs';
import { framesUntil, openPlan, tap } from './stepped.mjs';
import { installWebkitClock, launchWebkit, tapWebkit } from './webkit.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const webkit = Boolean(process.env.JUI_WEBKIT);
const answerFrames = 60;
const quick = 20;
const slow = 200;
const values = ['two cups of tea', 'one coffee'];
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['first', 'second'] },
    { id: 'first', component: 'TextField', label: 'First', value: { '@path': '/first' } },
    { id: 'second', component: 'TextField', label: 'Second', value: { '@path': '/second' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { first: values[0], second: values[1] } } },
];

const boxes = `(() => { const found = [...document.querySelectorAll('[role=textbox]')].map((each) => { const { x, y, width, height } = each.getBoundingClientRect(); return [x, y, width, height]; });
  return found.length === 2 && found.every((box) => box[2] > 0) ? JSON.stringify(found) : null; })()`;

// What lies over field `box`, in words; an empty text when the textarea is where a finger needs it.
const wrong = ([x, y, width, height], value) => `(() => {
  const textarea = document.querySelector('textarea');
  const box = textarea.getBoundingClientRect();
  if (document.activeElement !== textarea) return 'the textarea does not have the focus';
  if (textarea.value !== ${JSON.stringify(value)}) return 'the textarea holds ' + JSON.stringify(textarea.value);
  if (Math.abs(box.left - ${x}) > 1 || Math.abs(box.width - ${width}) > 1) return 'the textarea is ' + box.width + ' px wide from ' + box.left + ', the field ${width} from ${x}';
  if (box.top < ${y} || box.bottom > ${y + height} + 1) return 'the textarea lies from ' + box.top + ' to ' + box.bottom + ', the field from ${y} to ${y + height}';
  const under = document.elementFromPoint(${x + width / 2}, box.top + box.height / 2);
  return under === textarea ? '' : 'a finger on the text finds ' + under?.tagName;
})()`;

async function lies(session, clock, box, value) {
  await framesUntil(session, clock, `!${wrong(box, value)}`, answerFrames);
  return evaluate(session, wrong(box, value));
}

async function main() {
  const base = join(stage, 'live', 'touch_field');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'group-0.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ renderIn: webkit ? 'auto' : 'worker', expectAdapter: webkit ? '' : 'swiftshader',
    protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session, version } = webkit ? await launchWebkit() : await launch(profile, icd);
  const failures = [];
  const check = (what, said) => {
    console.log(`${said ? 'FAIL' : 'ok  '} touch field: ${what}${said ? `: ${said}` : ''}`);
    if (said) failures.push(what);
  };
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 600, deviceScaleFactor: 2, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    const clock = await (webkit ? installWebkitClock : installClock)(session, { ownFrames: true });
    const finger = webkit ? tapWebkit : tap;
    await openPlan(session, clock, `http://127.0.0.1:${server.address().port}/plain/scenario.html?plan=live/touch_field/plan.json`, `Boolean(${boxes})`);
    const fields = JSON.parse(await evaluate(session, boxes));
    await evaluate(session, `window.touched = []; document.addEventListener('pointerdown', ({ target }) => window.touched.push(target.tagName), true)`);
    for (const [name, index, heldMs] of [['the first field', 0, quick], ['the second field', 1, slow], ['the first field again', 0, slow]]) {
      const [x, y, width, height] = fields[index];
      await finger(session, clock, x + width / 2, y + height * 0.65, heldMs);
      check(`a tap into ${name} lays the textarea over it`, await lies(session, clock, fields[index], values[index]));
      await evaluate(session, 'window.touched.length = 0');
      const line = await evaluate(session, `(({ top, height }) => top + height / 2)(document.querySelector('textarea').getBoundingClientRect())`);
      await finger(session, clock, x + width / 2, line, quick);
      const touched = await evaluate(session, 'window.touched.join()');
      check(`the next touch on ${name} reaches the textarea`, touched === 'TEXTAREA' ? '' : `it reaches ${touched}`);
    }
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`touch field in ${version ?? 'Chrome'}: ${failures.length ? `${failures.length} checks fail` : 'all checks hold'}`);
  process.exit(failures.length ? 1 : 0);
}

await main();
