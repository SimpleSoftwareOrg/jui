// While an obscured field is edited, the hidden element that takes the keys is a password input, and a plain field gets the textarea (#1225): a
// keyboard shows and learns the letters of everything else. Three fields, the middle one obscured, entered by tap and by Tab. The password
// input holds nothing after each key; left, it holds nothing in its value, its selection or its own undo step, nor when the page goes into the
// background; and what is put into it while nobody edits it does not reach the data. In Chrome, or with JUI_WEBKIT in Playwright's WebKit.
// What neither can show is the keyboard itself: that is seen on the emulator and on a phone.
// Usage: node password_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';
import { launchWebkit } from './webkit.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const webkit = Boolean(process.env.JUI_WEBKIT);
const wait = 10000;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const names = ['before', 'secret', 'after'];
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: [...names, 'shown'] },
    ...names.map((id) => ({ id, component: 'TextField', label: id, value: { '@path': `/${id}` }, ...(id === 'secret' && { variant: 'obscured' }) })),
    { id: 'shown', component: 'Text', text: { '@path': '/secret' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { before: '', secret: '', after: '' } } },
];
const hidden = "Object.defineProperty(document, 'hidden', { value: true, configurable: true }); document.dispatchEvent(new Event('visibilitychange')); delete document.hidden";
const plain = 'textarea/off';
const password = 'password/one-time-code';
const boxes = `(() => { const found = [...document.querySelectorAll('[role=textbox]')].map((each) => { const { x, y, width, height } = each.getBoundingClientRect(); return [x + width / 2, y + height * 0.65]; });
  return found.length === ${names.length} && found.every(([x]) => x > 0) ? JSON.stringify(found) : null; })()`;
const state = `(() => {
  const active = document.activeElement;
  const input = document.querySelector('input.jui-input');
  return JSON.stringify({ takes: active.matches('.jui-input') ? active.type + '/' + active.autocomplete : active.tagName, holds: active.value ?? '', left: input && active !== input ? [input.value, input.selectionStart, input.selectionEnd, input.readOnly] : null,
    shown: [...document.querySelectorAll('[data-id]')].filter((each) => each.role !== 'textbox' && !each.children.length).at(-1)?.textContent });
})()`;

async function main() {
  const base = join(stage, 'live', 'password');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'group-0.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ renderIn: webkit ? 'auto' : 'worker', expectAdapter: webkit ? '' : 'swiftshader',
    protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session, version } = webkit ? await launchWebkit() : await launch(profile, icd);
  let failed = 0;
  // Each check names the part of the page's state that must come true, and that must still hold a moment later.
  const check = async (what, wanted) => {
    const deadline = Date.now() + wait;
    const holds = (now) => Object.entries(wanted).every(([key, value]) => JSON.stringify(now[key]) === JSON.stringify(value));
    let now = JSON.parse(await evaluate(session, state));
    while (!holds(now) && Date.now() < deadline) {
      await sleep(25);
      now = JSON.parse(await evaluate(session, state));
    }
    if (holds(now)) {
      await sleep(100);
      now = JSON.parse(await evaluate(session, state));
    }
    if (!holds(now)) failed++;
    console.log(`${holds(now) ? 'ok  ' : 'FAIL'} password: ${what}${holds(now) ? '' : `: wanted ${JSON.stringify(wanted)}, got ${JSON.stringify(now)}`}`);
  };
  const tab = async (modifiers = 0) => {
    for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'Tab', code: 'Tab', windowsVirtualKeyCode: 9, modifiers });
  };
  const tap = async ([x, y]) => {
    await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] });
    await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
  };
  const type = (text) => session.send('Input.insertText', { text });
  // What a browser does when it fills a field: the value, then an input event without a type.
  const put = (value) => evaluate(session, `(() => { const input = document.querySelector('input.jui-input'); input.value = ${JSON.stringify(value)}; input.dispatchEvent(new Event('input', { bubbles: true })); })()`);
  const nothing = ['', 0, 0, true];
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 600, deviceScaleFactor: 2, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/scenario.html?plan=live/password/plan.json` });
    await until(session, 'window.runner ? "x" : null', 20000, 'scenario page');
    const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
    if (opened) throw new Error(opened);
    await evaluate(session, 'window.runner.then((runner) => runner.messages("group-0.jsonl"))');
    const [before, secret, after] = JSON.parse(await until(session, boxes, wait, 'the fields'));
    await tap(before);
    await check('a tap into a plain field gives the textarea the keys', { takes: plain });
    await tap(secret);
    await check('a tap into the obscured field gives them to the password input', { takes: password, holds: '' });
    await type('ab');
    await check('typed letters reach the data and do not stay in the password input', { takes: password, holds: '', shown: 'ab' });
    await tab();
    await check('Tab leaves nothing behind in it', { takes: plain, left: nothing });
    await put('stray');
    await check('what is put into it while nobody edits it goes nowhere', { takes: plain, left: nothing, shown: 'ab' });
    await tab(8);
    await check('Shift and Tab give the keys back to it', { takes: password, holds: '', shown: 'ab' });
    await evaluate(session, 'document.execCommand("undo")');
    await check('its own undo brings nothing back', { takes: password, holds: '', shown: 'ab' });
    await evaluate(session, `document.activeElement.value = 'half'; ${hidden}`);
    await check('nothing stays in it when the page goes into the background', { takes: password, holds: '', shown: 'ab' });
    await type('c');
    await check('and the next letter still reaches the field, in the place of what Tab had selected', { holds: '', shown: 'c' });
    await tap(after);
    await check('a tap into a plain field gives the textarea the keys again', { takes: plain, left: nothing });
    const stopped = await evaluate(session, `(() => {
      const input = document.querySelector('input.jui-input');
      window.jui.stop();
      input.value = 'untouched';
      ${hidden};
      return input.value + ', ' + document.querySelectorAll('.jui-input').length + ' left';
    })()`);
    if (stopped !== 'untouched, 0 left') failed++;
    console.log(`${stopped === 'untouched, 0 left' ? 'ok  ' : 'FAIL'} password: a stopped page has neither of the two elements and no listener that holds them: ${stopped}`);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    if (lines.length) { console.log(`FAIL password: console: ${lines.join(' | ')}`); failed++; }
  } finally {
    await chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`password in ${version ?? 'Chrome'}: ${failed ? `${failed} checks fail` : 'all checks hold'}`);
  process.exit(failed ? 1 : 0);
}

await main();
