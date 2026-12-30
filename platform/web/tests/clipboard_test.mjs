// Copy, cut and paste through the browser's own clipboard events in the web driver (#290), in headless Chrome on SwiftShader with the
// real core: a TextField takes "alpha", Ctrl+A selects it (the core), Ctrl+C copies it (the browser's copy event, answered with the
// core's selection), Home and Ctrl+V paste it at the caret (not where typing goes on, which the core merges into the typing step), Ctrl+Z takes the paste back as one undo step; Ctrl+X cuts the selection
// (cut event: the selection is deleted) and Ctrl+V puts it back. A selection made in the hidden textarea itself (what iOS's long
// press and Select All make) reaches the core: Copy then copies what the textarea selected. The field's value is read from the
// textarea, which mirrors the focused editor. The textarea's own selection is not painted over the field (#669). An IME that reopens
// the composition on an existing word (Android keyboards' setComposingRegion, CDP's replacement range) replaces that word (#839).
// Usage: node clipboard_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const control = 2;
const shift = 8;
const bulgarian = { a: '\u0430', c: '\u0446', v: '\u0436', x: '\u044c', z: '\u0437', Z: '\u0417' };
const wait = 5000;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['name', 'note'] },
    { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'note', component: 'TextField', label: 'Note', readOnly: true, value: { '@path': '/note' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { name: '', note: 'kept' } } },
];
const codes = { Home: 36, a: 65, c: 67, v: 86, x: 88, z: 90, End: 35, Tab: 9 };
const commands = { c: 'Copy', x: 'Cut', v: 'Paste' };
const selectionScript = `(() => {
  const Native = window.Worker;
  window.__selectionSeen = [];
  window.__imeSeen = 0;
  window.Worker = function (...args) {
    const worker = new Native(...args);
    let handler = null;
    worker.addEventListener('message', (event) => {
      if (event.data && event.data.type === 'selection') window.__selectionSeen.push(event.data.text);
      if (event.data && event.data.type === 'ime') window.__imeSeen++;
      if (handler) handler(event);
    });
    Object.defineProperty(worker, 'onmessage', { get: () => handler, set: (next) => { handler = next; } });
    return worker;
  };
  window.Worker.prototype = Native.prototype;
})();`;

async function key(session, name, modifiers = 0, shown = name) {
  const event = { key: shown, code: name.length === 1 ? `Key${name.toUpperCase()}` : name, windowsVirtualKeyCode: codes[name], modifiers };
  const extra = modifiers && commands[name] ? { commands: [commands[name]] } : {};
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...event, ...extra });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', ...event });
}

async function recompose(session, start, end, steps) {
  for (const text of steps) {
    await session.send('Input.imeSetComposition', { text, selectionStart: text.length, selectionEnd: text.length, replacementStart: start, replacementEnd: end });
    await sleep(100);
  }
  await session.send('Input.insertText', { text: steps.at(-1) });
}

async function selected(session, length) {
  await until(session, `(({ selectionStart, selectionEnd }) => selectionEnd - selectionStart === ${length} ? 'x' : null)(document.querySelector('textarea'))`, wait, 'the selection');
}

async function selectInTextarea(session, start, end) {
  await evaluate(session, `new Promise((resolve) => {
    const textarea = document.querySelector('textarea');
    document.addEventListener('selectionchange', () => resolve(true), { once: true });
    textarea.setSelectionRange(${start}, ${end});
  })`);
}

// A marker goes on the clipboard before a key, so that a text left there cannot pass for the key's answer.
const mark = (session) => evaluate(session, 'navigator.clipboard.writeText("untouched")');

async function waitClipboard(session, wanted) {
  const deadline = Date.now() + wait;
  let got = await evaluate(session, 'navigator.clipboard.readText()');
  while (got !== wanted && Date.now() < deadline) {
    await sleep(25);
    got = await evaluate(session, 'navigator.clipboard.readText()');
  }
  return got;
}

async function clipboard(session, wanted, what, failures) {
  const got = await waitClipboard(session, wanted);
  console.log(`${got === wanted ? 'ok  ' : 'FAIL'} ${what}: ${JSON.stringify(got)}`);
  if (got !== wanted) failures.push(what);
}

async function value(session, wanted, what, failures) {
  const read = 'document.querySelector("textarea").value';
  const deadline = Date.now() + wait;
  let got = await evaluate(session, read);
  while (got !== wanted && Date.now() < deadline) {
    await sleep(25);
    got = await evaluate(session, read);
  }
  console.log(`${got === wanted ? 'ok  ' : 'FAIL'} ${what}: ${JSON.stringify(got)}`);
  if (got !== wanted) failures.push(what);
}

async function main() {
  const base = join(stage, 'live', 'clipboard');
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
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: selectionScript });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 320, height: 200, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.navigate', { url: `${origin}/plain/scenario.html?plan=live/clipboard/plan.json` });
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
    await key(session, 'a', control);
    await selected(session, 5);
    await session.send('DOM.enable');
    await session.send('CSS.enable');
    const { root } = (await session.send('DOM.getDocument')).result;
    const { nodeId } = (await session.send('DOM.querySelector', { nodeId: root.nodeId, selector: 'textarea' })).result;
    const { pseudoElements = [] } = (await session.send('CSS.getMatchedStylesForNode', { nodeId })).result;
    const rules = pseudoElements.filter((entry) => entry.pseudoType === 'selection').flatMap((entry) => entry.matches.map((match) => match.rule.style.cssText));
    const hidden = rules.some((text) => /background:\s*transparent/.test(text));
    console.log(`${hidden ? 'ok  ' : 'FAIL'} the textarea's own selection is not painted: ${JSON.stringify(rules)}`);
    if (!hidden) failures.push('textarea selection painted');
    await mark(session);
    await key(session, 'c', control);
    await waitClipboard(session, 'alpha');
    await key(session, 'Home');
    await selected(session, 0);
    await key(session, 'v', control);
    await value(session, 'alphaalpha', 'copy, then paste at the caret', failures);
    await key(session, 'z', control);
    await value(session, 'alpha', 'undo takes the paste back in one step', failures);
    await key(session, 'a', control);
    await selected(session, 5);
    await mark(session);
    await key(session, 'x', control);
    await waitClipboard(session, 'alpha');
    await value(session, '', 'cut deletes the selection', failures);
    await key(session, 'v', control);
    await value(session, 'alpha', 'paste puts the cut text back', failures);
    await selectInTextarea(session, 1, 3);
    await until(session, 'window.__selectionSeen.at(-1) === "lp" ? "x" : null', wait, 'the textarea selection to reach the core');
    await mark(session);
    await key(session, 'c', control);
    await waitClipboard(session, 'lp');
    await key(session, 'End');
    await selected(session, 0);
    await key(session, 'v', control);
    await value(session, 'alphalp', 'a selection made in the textarea reaches the core and is what Copy copies', failures);
    await key(session, 'a', control);
    await selected(session, 7);
    await session.send('Input.insertText', { text: 'Table 7' });
    await value(session, 'Table 7', 'typed over the selection', failures);
    await recompose(session, 6, 7, ['7', '7b']);
    await value(session, 'Table 7b', 'an IME that recomposes the word before the caret replaces it (Gboard\'s setComposingRegion)', failures);
    await selectInTextarea(session, 3, 3);
    await recompose(session, 0, 5, ['Table', 'Tables']);
    await value(session, 'Tables 7b', 'a recomposed word around the caret is replaced whole', failures);
    await key(session, 'a', control, bulgarian.a);
    await selected(session, 9);
    console.log('ok   Cyrillic Ctrl+A selects all');
    await mark(session);
    await key(session, 'c', control, bulgarian.c);
    await clipboard(session, 'Tables 7b', 'Cyrillic Ctrl+C copies the selection', failures);
    await mark(session);
    await key(session, 'x', control, bulgarian.x);
    await clipboard(session, 'Tables 7b', 'Cyrillic Ctrl+X copies before deleting', failures);
    await value(session, '', 'Cyrillic Ctrl+X deletes the selection', failures);
    await key(session, 'v', control, bulgarian.v);
    await value(session, 'Tables 7b', 'Cyrillic Ctrl+V pastes the cut text back', failures);
    await key(session, 'z', control, bulgarian.z);
    await value(session, '', 'Cyrillic Ctrl+Z undoes the paste', failures);
    await key(session, 'z', control | shift, bulgarian.Z);
    await value(session, 'Tables 7b', 'Cyrillic Ctrl+Shift+Z redoes the paste', failures);
    await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17, modifiers: control });
    await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: bulgarian.z, code: 'KeyZ', windowsVirtualKeyCode: codes.z, modifiers: control });
    await value(session, '', 'Cyrillic Ctrl+Z before Control is released undoes', failures);
    await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17, modifiers: 0 });
    await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: bulgarian.z, code: 'KeyZ', windowsVirtualKeyCode: codes.z, modifiers: 0 });
    await sleep(100);
    await value(session, '', 'releasing the Cyrillic key after Control changes nothing and types nothing', failures);
    const ownLost = await evaluate(session, `(() => {
      const lost = [];
      for (const target of [document.querySelector('textarea'), document.getElementById('screen')]) {
        for (const [key, code] of [['${bulgarian.c}', 'KeyC'], ['${bulgarian.v}', 'KeyV'], ['${bulgarian.x}', 'KeyX'], ['\\u0440', 'KeyR']]) {
          const event = new KeyboardEvent('keydown', { key, code, ctrlKey: true, bubbles: true, cancelable: true });
          if (!target.dispatchEvent(event)) lost.push(target.tagName + ' cancelled Ctrl+' + code);
        }
        for (const [key, code] of [['${bulgarian.c}', 'Comma'], ['Ä', 'Quote'], ['ç', 'KeyC']]) {
          const event = new KeyboardEvent('keydown', { key, code, ctrlKey: true, bubbles: true, cancelable: true });
          if (target.dispatchEvent(event)) lost.push(target.tagName + ' left Ctrl+' + key + '/' + code + ' to the browser');
        }
      }
      return lost.join('; ');
    })()`);
    console.log(`${ownLost ? 'FAIL' : 'ok  '} Cyrillic Ctrl+C/V/X/R stay the browser's; non-Key codes and Latin letters are unchanged${ownLost ? `: ${ownLost}` : ''}`);
    if (ownLost) failures.push('Cyrillic own chords');
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    if (lines.length) { console.log(`FAIL console: ${lines.join(' | ')}`); failures.push('console'); }
    await key(session, 'Tab');
    await until(session, 'document.activeElement.id === "screen" && document.querySelector("textarea").readOnly ? "x" : null', wait, 'the read-only field, without a keyboard');
    await until(session, 'window.__selectionSeen.at(-1) === "kept" ? "x" : null', wait, 'the read-only selection');
    const imeBefore = await evaluate(session, 'window.__imeSeen');
    await key(session, 'a', control);
    await until(session, `window.__imeSeen > ${imeBefore} ? "x" : null`, wait, 'the answer to select-all in the read-only field');
    await mark(session);
    await key(session, 'c', control);
    const copied = await waitClipboard(session, 'kept');
    console.log(`${copied === 'kept' ? 'ok  ' : 'FAIL'} a read-only field copies its selection: ${JSON.stringify(copied)}`);
    if (copied !== 'kept') failures.push('read-only copy');
    const imeBeforeBg = await evaluate(session, 'window.__imeSeen');
    await key(session, 'a', control, bulgarian.a);
    await until(session, `window.__imeSeen > ${imeBeforeBg} ? "x" : null`, wait, 'the answer to Cyrillic select-all in the read-only field');
    await mark(session);
    await key(session, 'c', control, bulgarian.c);
    await clipboard(session, 'kept', 'a read-only field copies its selection with Cyrillic Ctrl+A and Ctrl+C', failures);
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
