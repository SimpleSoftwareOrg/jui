// Copy, cut and paste answer from the hidden textarea's selection, not only the selection message last published by the core (#933): with
// the selection message held back after Ctrl+A, Ctrl+C copies the new selection and Ctrl+X puts it on the clipboard before deleting it;
// an obscured field gives nothing to the clipboard and a cut there deletes nothing, also while an IME composition holds the typed letters
// in the textarea. Usage: node clipboard_selection_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const control = 2;
const wait = 5000;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['name', 'pin', 'shown'] },
    { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'pin', component: 'TextField', label: 'PIN', variant: 'obscured', value: { '@path': '/pin' } },
    { id: 'shown', component: 'Text', text: { '@path': '/pin' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { name: '', pin: '1234' } } },
];
const codes = { Home: 36, a: 65, c: 67, v: 86, x: 88, z: 90, End: 35, Tab: 9 };
const commands = { c: 'Copy', x: 'Cut', v: 'Paste' };
const holdScript = `(() => {
  const Native = window.Worker;
  const hold = { active: false, held: [], seen: [] };
  window.__selectionHold = hold;
  window.Worker = function (...args) {
    const worker = new Native(...args);
    let handler = null;
    worker.addEventListener('message', (event) => {
      const data = event.data;
      if (data && data.type === 'selection') {
        hold.seen.push(data.text);
        if (hold.active) { hold.held.push(data); return; }
      }
      if (handler) handler(event);
    });
    Object.defineProperty(worker, 'onmessage', { get: () => handler, set: (next) => { handler = next; } });
    return worker;
  };
  window.Worker.prototype = Native.prototype;
})();`;

async function key(session, name, modifiers = 0) {
  const event = { key: name, code: name.length === 1 ? `Key${name.toUpperCase()}` : name, windowsVirtualKeyCode: codes[name], modifiers };
  const extra = modifiers && commands[name] ? { commands: [commands[name]] } : {};
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...event, ...extra });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', ...event });
}

async function selected(session, length) {
  await until(session, `(({ selectionStart, selectionEnd }) => selectionEnd - selectionStart === ${length} ? 'x' : null)(document.activeElement)`, wait, 'the selection');
}

async function value(session, wanted, what, failures) {
  const read = 'document.querySelector("textarea").value';
  const deadline = Date.now() + wait;
  let got = await evaluate(session, read);
  while (got !== wanted && Date.now() < deadline) {
    await sleep(25);
    got = await evaluate(session, read);
  }
  const ok = got === wanted;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${what}: ${JSON.stringify(got)}`);
  if (!ok) failures.push(what);
  return got;
}

async function clipboard(session, wanted) {
  if (wanted === undefined) {
    await sleep(100);
    return evaluate(session, 'navigator.clipboard.readText()');
  }
  const deadline = Date.now() + wait;
  let text = await evaluate(session, 'navigator.clipboard.readText()');
  while (text !== wanted && Date.now() < deadline) {
    await sleep(25);
    text = await evaluate(session, 'navigator.clipboard.readText()');
  }
  return text;
}

// A marker goes on the clipboard before a key, so that a text left there cannot pass for the key's answer.
const mark = (session) => evaluate(session, 'navigator.clipboard.writeText("untouched")');

// In an obscured field, a password input, the browser leaves the clipboard as it is, as in every password field. Since then no answer comes
// that could be waited for, the key itself must be seen to reach the field.
async function leftAlone(session, chord) {
  await mark(session);
  await evaluate(session, `window.__reached = ''; document.activeElement.addEventListener('keydown', ({ key, ctrlKey, target }) => { if (key === '${chord}' && ctrlKey) window.__reached = target.type; })`);
  await key(session, chord, control);
  await until(session, 'window.__reached || null', wait, 'the key');
  await sleep(300);
  return `${await clipboard(session)}, the key reached a ${await evaluate(session, 'window.__reached')} input`;
}
const untouched = 'untouched, the key reached a password input';

function check(name, ok, detail, failures) {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures.push(name);
}

async function main() {
  const base = join(stage, 'live', 'clipboard-selection');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'group-0.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const origin = `http://127.0.0.1:${server.address().port}`;
  const { chrome, session } = await launch(profile, icd);
  const failures = [];
  try {
    await session.send('Browser.grantPermissions', { origin, permissions: ['clipboardReadWrite', 'clipboardSanitizedWrite'] });
    await session.send('Page.bringToFront');
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: holdScript });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 320, height: 160, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.navigate', { url: `${origin}/plain/scenario.html?plan=live/clipboard-selection/plan.json` });
    await until(session, 'window.runner ? "x" : null', 20000, 'scenario page');
    const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
    if (opened) throw new Error(opened);
    await evaluate(session, 'window.runner.then((runner) => runner.messages("group-0.jsonl"))');
    await evaluate(session, 'document.getElementById("screen").focus()');
    await until(session, 'window.runner.then((runner) => runner.focus().textarea || document.querySelector("[role=textbox]") ? "x" : null)', wait, 'the field');
    await key(session, 'Tab');
    await until(session, 'document.activeElement === document.querySelector("textarea") ? "x" : null', wait, 'the field to edit');
    await session.send('Input.insertText', { text: 'alpha' });
    await value(session, 'alpha', 'typed', failures);

    await evaluate(session, 'window.__selectionHold.active = true');
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, 'window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null', wait, 'the held selection message');
    await mark(session);
    await key(session, 'x', control);
    const cutValue = await value(session, '', 'cut deletes the selection', failures);
    const cutClipboard = await clipboard(session, 'alpha');
    check('cut with the selection message held puts the selected text on the clipboard', cutClipboard === 'alpha',
      JSON.stringify({ text: cutValue, clipboard: cutClipboard }), failures);

    await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.held.length = 0');
    await session.send('Input.insertText', { text: 'alpha' });
    await value(session, 'alpha', 'typed alpha again', failures);
    const beforeOld = await evaluate(session, 'window.__selectionHold.seen.length');
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, `window.__selectionHold.seen.length > ${beforeOld} && window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null`, wait, 'the old selection message');
    await evaluate(session, 'window.__selectionHold.active = true');
    await session.send('Input.insertText', { text: 'bravo' });
    await value(session, 'bravo', 'typed over the selection', failures);
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, 'window.__selectionHold.seen.at(-1) === "bravo" ? "x" : null', wait, 'the held new selection');
    await mark(session);
    await key(session, 'c', control);
    const copyClipboard = await clipboard(session, 'bravo');
    check('copy with the selection message held does not put the old selection on the clipboard', copyClipboard === 'bravo',
      JSON.stringify({ clipboard: copyClipboard, old: 'alpha', current: 'bravo' }), failures);
    await value(session, 'bravo', 'copy leaves the text in place', failures);

    await key(session, 'Tab');
    await until(session, 'document.activeElement.type === "password" && document.activeElement.getAttribute("aria-label") === "PIN" ? "x" : null', wait, 'the obscured field');
    await until(session, '[...document.querySelectorAll("[data-jui-a11y] [data-id]")].some((element) => element.textContent === "1234") ? "x" : null', wait, 'the obscured value');
    await key(session, 'a', control);
    await sleep(200);
    const maskedCopy = await leftAlone(session, 'c');
    check('copy in an obscured field leaves the clipboard as it is', maskedCopy === untouched,
      JSON.stringify({ clipboard: maskedCopy, old: 'alpha' }), failures);
    const maskedCut = await leftAlone(session, 'x');
    check('cut in an obscured field leaves the clipboard as it is', maskedCut === untouched,
      JSON.stringify({ clipboard: maskedCut, old: 'alpha' }), failures);
    await sleep(300);
    const maskedShown = await evaluate(session, '[...document.querySelectorAll("[data-jui-a11y] [data-id]")].some((element) => element.textContent === "1234")');
    check('cut in an obscured field deletes nothing it did not copy', maskedShown === true, JSON.stringify({ shown: maskedShown }), failures);
    for (const chord of ['c', 'x']) {
      await session.send('Input.imeSetComposition', { text: '9876', selectionStart: 4, selectionEnd: 4 });
      await until(session, 'document.activeElement.value === "9876" ? "x" : null', wait, 'the composed letters');
      await evaluate(session, 'document.activeElement.setSelectionRange(0, 4)');
      await selected(session, 4);
      const composedClipboard = await leftAlone(session, chord);
      check(`${commands[chord].toLowerCase()} while composing in an obscured field leaves the clipboard as it is`, composedClipboard === untouched,
        JSON.stringify({ clipboard: composedClipboard }), failures);
      await session.send('Input.insertText', { text: '' });
    }
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    if (lines.length) { console.log(`FAIL console: ${lines.join(' | ')}`); failures.push('console'); }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures.length ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
