// Copy, cut and paste answer from the hidden textarea's selection, not only the selection message last published by the core (#933): with
// the selection message held back after Ctrl+A, Ctrl+C copies the new selection and Ctrl+X puts it on the clipboard before deleting it;
// an obscured field gives nothing to the clipboard and a cut there deletes nothing, also while an IME composition holds the typed letters
// in the textarea. Usage: node clipboard_selection_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, frames, launch, serve, until } from './browser.mjs';
import { headerBytes, kind } from '../js/records_layout.js';

const [stage, profile, icd] = process.argv.slice(2);
const control = 2;
const shift = 8;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['name', 'pin', 'shown'] },
    { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'pin', component: 'TextField', label: 'PIN', variant: 'obscured', value: { '@path': '/pin' } },
    { id: 'shown', component: 'Text', text: { '@path': '/pin' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { name: '', pin: '1234' } } },
];
const readOnlyMessages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['name', 'note'] },
    { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'note', component: 'TextField', label: 'Note', readOnly: true, value: { '@path': '/note' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { name: '', note: '1234' } } },
];
const codes = { Home: 36, ArrowRight: 39, a: 65, c: 67, v: 86, x: 88, z: 90, End: 35, Tab: 9 };
const commands = { c: 'Copy', x: 'Cut', v: 'Paste' };
const holdScript = `(() => {
  const Native = window.Worker;
  const RealPost = MessagePort.prototype.postMessage;
  const hold = { active: false, both: false, held: [], seen: [], ime: 0, deliveredIme: 0, sent: 0 };
  const keyKind = ${kind.key};
  const textKind = ${kind.text};
  const header = ${headerBytes};
  window.__selectionHold = hold;
  MessagePort.prototype.postMessage = function (data, ...rest) {
    if (data && data.portBuffer && data.portLength >= header) {
      const view = new DataView(data.portBuffer);
      for (let at = 0; at + header <= data.portLength;) {
        const size = view.getUint32(at, true);
        if (size < header || at + size > data.portLength) break;
        const recordKind = view.getUint32(at + 4, true);
        const seq = view.getUint32(at + 8, true);
        if ((recordKind === keyKind || recordKind === textKind) && seq > hold.sent) hold.sent = seq;
        at += size;
      }
    }
    return RealPost.call(this, data, ...rest);
  };
  window.Worker = function (...args) {
    const worker = new Native(...args);
    let handler = null;
    hold.flush = () => {
      for (const data of hold.held.splice(0)) {
        if (data && data.type === 'ime') hold.deliveredIme = data.seen;
        if (handler) handler({ data });
      }
    };
    worker.addEventListener('message', (event) => {
      const data = event.data;
      if (data && data.type === 'selection') {
        hold.seen.push(data.text);
        if (hold.active) { hold.held.push(data); return; }
      }
      if (data && data.type === 'ime') {
        hold.ime = data.seen;
        if (hold.both) { hold.held.push(data); return; }
        hold.deliveredIme = data.seen;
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

async function typeKeys(session, text) {
  for (const letter of text) {
    await session.send('Input.dispatchKeyEvent', { type: 'keyDown', key: letter, text: letter });
    await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: letter });
  }
}

const textInputLoaded = `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/text_input.js'))`;

async function settle(session) {
  await frames(session, 2);
  await evaluate(session, 'window.jui.debug({ command: "frame" })');
  await frames(session, 5);
}

async function keyAnswered(session, name, modifiers, what) {
  await frames(session, 1);
  const beforeSent = await evaluate(session, 'window.__selectionHold.sent');
  await key(session, name, modifiers);
  await frames(session, 1);
  await until(session, `window.__selectionHold.sent > ${beforeSent} && window.__selectionHold.ime >= window.__selectionHold.sent ? "x" : null`, what);
}

async function waitFieldText(session, label, wanted) {
  const read = `document.querySelector('[data-jui-a11y] [role=textbox][aria-label=${JSON.stringify(label)}]')?.textContent ?? null`;
  await until(session, `(${read}) === ${JSON.stringify(wanted)} ? "x" : null`, `field ${label} to be ${JSON.stringify(wanted)}`).catch(() => null);
  return evaluate(session, read);
}

const fieldText = (session, label) => evaluate(session, `document.querySelector('[data-jui-a11y] [role=textbox][aria-label=${JSON.stringify(label)}]')?.textContent ?? null`);

async function selected(session, length) {
  await until(session, `(({ selectionStart, selectionEnd }) => selectionEnd - selectionStart === ${length} ? 'x' : null)(document.activeElement)`, 'the selection');
}

async function value(session, wanted, what, failures) {
  const read = 'document.querySelector("textarea").value';
  await until(session, `(${read}) === ${JSON.stringify(wanted)} ? "x" : null`, what).catch(() => null);
  const got = await evaluate(session, read);
  const ok = got === wanted;
  console.log(`${ok ? 'ok  ' : 'FAIL'} ${what}: ${JSON.stringify(got)}`);
  if (!ok) failures.push(what);
  return got;
}

async function clipboard(session, wanted) {
  if (wanted === undefined) {
    await settle(session);
    return evaluate(session, 'navigator.clipboard.readText()');
  }
  await until(session, `navigator.clipboard.readText().then((text) => text === ${JSON.stringify(wanted)} ? "x" : null)`, `clipboard to be ${JSON.stringify(wanted)}`).catch(() => null);
  return evaluate(session, 'navigator.clipboard.readText()');
}

// A marker goes on the clipboard before a key, so that a text left there cannot pass for the key's answer.
const mark = (session) => evaluate(session, 'navigator.clipboard.writeText("untouched")');

// In an obscured field, a password input, the browser leaves the clipboard as it is, as in every password field. Since then no answer comes
// that could be waited for, the key itself must be seen to reach the field.
async function leftAlone(session, chord) {
  await mark(session);
  await evaluate(session, `window.__reached = ''; document.activeElement.addEventListener('keydown', ({ key, ctrlKey, target }) => { if (key === '${chord}' && ctrlKey) window.__reached = target.type; })`);
  await key(session, chord, control);
  await until(session, 'window.__reached || null', 'the key');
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
  writeFileSync(join(base, 'read-only.jsonl'), `${readOnlyMessages.map((message) => JSON.stringify(message)).join('\n')}\n`);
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
    await until(session, 'window.runner ? "x" : null', 'scenario page');
    const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
    if (opened) throw new Error(opened);
    await evaluate(session, 'window.runner.then((runner) => runner.messages("group-0.jsonl"))');
    await evaluate(session, 'document.getElementById("screen").focus()');
    await until(session, 'window.runner.then((runner) => runner.focus().textarea || document.querySelector("[role=textbox]") ? "x" : null)', 'the field');
    await key(session, 'Tab');
    await until(session, 'document.activeElement === document.querySelector("textarea") ? "x" : null', 'the field to edit');
    await session.send('Input.insertText', { text: 'alpha' });
    await value(session, 'alpha', 'typed', failures);

    await evaluate(session, 'window.__selectionHold.active = true');
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, 'window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null', 'the held selection message');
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
    await until(session, `window.__selectionHold.seen.length > ${beforeOld} && window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null`, 'the old selection message');
    await evaluate(session, 'window.__selectionHold.active = true');
    await session.send('Input.insertText', { text: 'bravo' });
    await value(session, 'bravo', 'typed over the selection', failures);
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, 'window.__selectionHold.seen.at(-1) === "bravo" ? "x" : null', 'the held new selection');
    await mark(session);
    await key(session, 'c', control);
    const copyClipboard = await clipboard(session, 'bravo');
    check('copy with the selection message held does not put the old selection on the clipboard', copyClipboard === 'bravo',
      JSON.stringify({ clipboard: copyClipboard, old: 'alpha', current: 'bravo' }), failures);
    await value(session, 'bravo', 'copy leaves the text in place', failures);

    // During a composition, copy answers from the textarea, never the old selection; an idle cut (no letter changed yet) copies it and sends
    // Delete, and an active cut leaves the clipboard and text alone.
    await evaluate(session, `document.activeElement.dispatchEvent(new CompositionEvent('compositionstart', { data: 'bravo' }))`);
    await mark(session);
    await key(session, 'c', control);
    const idleCopy = await clipboard(session, 'bravo');
    check('copy during an idle composition with the selection message held copies from the textarea', idleCopy === 'bravo',
      JSON.stringify({ clipboard: idleCopy, old: 'alpha', current: 'bravo' }), failures);
    await value(session, 'bravo', 'idle copy leaves the text in place', failures);
    await mark(session);
    await key(session, 'x', control);
    const idleValue = await value(session, '', 'idle cut deletes the selection', failures);
    const idleCut = await clipboard(session, 'bravo');
    check('cut during an idle composition with the selection message held copies from the textarea and deletes it',
      idleCut === 'bravo' && idleValue === '', JSON.stringify({ clipboard: idleCut, text: idleValue, old: 'alpha' }), failures);
    await evaluate(session, `document.activeElement.dispatchEvent(new CompositionEvent('compositionend', { data: '' }))`);
    await session.send('Input.insertText', { text: 'bravo' });
    await value(session, 'bravo', 'text put back after the idle cut', failures);
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, 'window.__selectionHold.seen.at(-1) === "bravo" ? "x" : null', 'the held bravo selection');

    await session.send('Input.imeSetComposition', { text: 'delta', selectionStart: 0, selectionEnd: 5 });
    await until(session, 'document.activeElement.value === "delta" ? "x" : null', 'the active composition');
    await evaluate(session, 'document.activeElement.setSelectionRange(0, 5)');
    await selected(session, 5);
    await mark(session);
    await key(session, 'c', control);
    const activeCopy = await clipboard(session, 'delta');
    check('copy during an active composition with the selection message held copies from the textarea', activeCopy === 'delta',
      JSON.stringify({ clipboard: activeCopy, old: 'alpha', current: 'delta' }), failures);
    await value(session, 'delta', 'active copy leaves the text in place', failures);
    await mark(session);
    await key(session, 'x', control);
    const activeCut = await clipboard(session);
    const activeValue = await evaluate(session, 'document.activeElement.value');
    check('cut during an active composition with the selection message held leaves the clipboard and text alone',
      activeCut === 'untouched' && activeValue === 'delta', JSON.stringify({ clipboard: activeCut, text: activeValue, old: 'alpha' }), failures);
    await session.send('Input.insertText', { text: '' });

    await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.held.length = 0');
    await session.send('Input.insertText', { text: 'bravo' });
    await value(session, 'bravo', 'text put back with selection messages flowing', failures);
    const beforeIdle = await evaluate(session, 'window.__selectionHold.seen.length');
    await key(session, 'a', control);
    await selected(session, 5);
    await until(session, `window.__selectionHold.seen.length > ${beforeIdle} && window.__selectionHold.seen.at(-1) === "bravo" ? "x" : null`, 'the bravo selection message');
    await evaluate(session, `document.activeElement.dispatchEvent(new CompositionEvent('compositionstart', { data: 'bravo' }))`);
    await mark(session);
    await key(session, 'c', control);
    const idleCopyOpen = await clipboard(session, 'bravo');
    check('copy during an idle composition without holding the selection message copies from the textarea', idleCopyOpen === 'bravo',
      JSON.stringify({ clipboard: idleCopyOpen, current: 'bravo' }), failures);
    await value(session, 'bravo', 'idle copy without hold leaves the text in place', failures);
    await mark(session);
    await key(session, 'x', control);
    const idleValueOpen = await value(session, '', 'idle cut without hold deletes the selection', failures);
    const idleCutOpen = await clipboard(session, 'bravo');
    check('cut during an idle composition without holding the selection message copies from the textarea and deletes it',
      idleCutOpen === 'bravo' && idleValueOpen === '', JSON.stringify({ clipboard: idleCutOpen, text: idleValueOpen }), failures);
    await evaluate(session, `document.activeElement.dispatchEvent(new CompositionEvent('compositionend', { data: '' }))`);
    await session.send('Input.insertText', { text: 'bravo' });
    await value(session, 'bravo', 'text put back after the unheld idle cut', failures);

    await key(session, 'Tab');
    await until(session, 'document.activeElement.type === "password" && document.activeElement.getAttribute("aria-label") === "PIN" ? "x" : null', 'the obscured field');
    await until(session, '[...document.querySelectorAll("[data-jui-a11y] [data-id]")].some((element) => element.textContent === "1234") ? "x" : null', 'the obscured value');
    await evaluate(session, `(() => {
      const target = document.activeElement;
      window.__reached = '';
      const onKey = ({ key, ctrlKey }) => {
        if (key === 'a' && ctrlKey) {
          window.__reached = target.type;
          target.removeEventListener('keydown', onKey);
        }
      };
      target.addEventListener('keydown', onKey);
    })()`);
    await key(session, 'a', control);
    await until(session, 'window.__reached === "password" ? "x" : null', 'select-all in the obscured field');
    await settle(session);
    const maskedCopy = await leftAlone(session, 'c');
    check('copy in an obscured field leaves the clipboard as it is', maskedCopy === untouched,
      JSON.stringify({ clipboard: maskedCopy, old: 'alpha' }), failures);
    const maskedCut = await leftAlone(session, 'x');
    check('cut in an obscured field leaves the clipboard as it is', maskedCut === untouched,
      JSON.stringify({ clipboard: maskedCut, old: 'alpha' }), failures);
    await settle(session);
    const maskedShown = await evaluate(session, '[...document.querySelectorAll("[data-jui-a11y] [data-id]")].some((element) => element.textContent === "1234")');
    check('cut in an obscured field deletes nothing it did not copy', maskedShown === true, JSON.stringify({ shown: maskedShown }), failures);
    for (const chord of ['c', 'x']) {
      await session.send('Input.imeSetComposition', { text: '9876', selectionStart: 4, selectionEnd: 4 });
      await until(session, 'document.activeElement.value === "9876" ? "x" : null', 'the composed letters');
      await evaluate(session, 'document.activeElement.setSelectionRange(0, 4)');
      await selected(session, 4);
      const composedClipboard = await leftAlone(session, chord);
      check(`${commands[chord].toLowerCase()} while composing in an obscured field leaves the clipboard as it is`, composedClipboard === untouched,
        JSON.stringify({ clipboard: composedClipboard }), failures);
      const eventName = commands[chord].toLowerCase();
      const shownValue = '[...document.querySelectorAll("[data-jui-a11y] [data-id]")].filter((element) => element.role !== "textbox" && !element.children.length).at(-1)?.textContent';
      const beforeSynthetic = chord === 'x' && await until(session, `(${shownValue}) === "9876" ? "9876" : null`, 'the shown composed value');
      const synthetic = await evaluate(session, `(() => {
        const data = new DataTransfer();
        const event = new ClipboardEvent('${eventName}', { clipboardData: data, bubbles: true, cancelable: true });
        document.activeElement.dispatchEvent(event);
        return { prevented: event.defaultPrevented, text: data.getData('text/plain') };
      })()`);
      check(`${eventName} event while composing in an obscured field with a stale selection writes nothing`,
        !synthetic.prevented && synthetic.text === '', JSON.stringify(synthetic), failures);
      if (chord === 'x') {
        await settle(session);
        const afterSynthetic = await evaluate(session, '[...document.querySelectorAll("[data-jui-a11y] [data-id]")].filter((element) => element.role !== "textbox" && !element.children.length).at(-1)?.textContent');
        check('cut event while composing in an obscured field deletes nothing',
          beforeSynthetic === '9876' && afterSynthetic === '9876', JSON.stringify({ before: beforeSynthetic, after: afterSynthetic }), failures);
      }
      await session.send('Input.insertText', { text: '' });
    }

    await session.send('Page.navigate', { url: `${origin}/plain/scenario.html?plan=live/clipboard-selection/plan.json` });
    await until(session, 'window.runner ? "x" : null', 'scenario page for read-only field');
    const readOnlyOpened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
    if (readOnlyOpened) throw new Error(readOnlyOpened);
    await evaluate(session, 'window.runner.then((runner) => runner.messages("read-only.jsonl"))');
    await evaluate(session, 'document.getElementById("screen").focus()');
    await until(session, 'window.runner.then((runner) => runner.focus().textarea || document.querySelector("[role=textbox]") ? "x" : null)', 'the field for read-only check');
    await key(session, 'Tab');
    await until(session, 'document.activeElement === document.querySelector("textarea") && document.activeElement.getAttribute("aria-label") === "Name" ? "x" : null', 'the editable field before read-only');
    await frames(session, 1);
    const tabSentBefore = await evaluate(session, 'window.__selectionHold.sent');
    await key(session, 'Tab');
    await until(session, 'document.activeElement.id === "screen" && document.querySelector("textarea").readOnly ? "x" : null', 'the read-only field');
    await until(session, `window.__selectionHold.sent > ${tabSentBefore} && window.__selectionHold.ime >= window.__selectionHold.sent && window.__selectionHold.seen.at(-1) === "1234" ? "x" : null`, 'the read-only selection');
    await evaluate(session, 'window.__copyReached = 0; window.__cutReached = 0; const s = document.getElementById("screen"); s.addEventListener("copy", () => window.__copyReached++); s.addEventListener("cut", () => window.__cutReached++);');
    await mark(session);
    await key(session, 'c', control);
    const noteCopy = await clipboard(session, '1234');
    check('copy in a read-only field with the selection message flowing copies the selection', noteCopy === '1234',
      JSON.stringify({ clipboard: noteCopy }), failures);
    await evaluate(session, 'window.__selectionHold.active = true; window.__selectionHold.both = true;');
    await mark(session);
    await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17, modifiers: control });
    await key(session, 'c', control);
    await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Control', code: 'ControlLeft', windowsVirtualKeyCode: 17, modifiers: 0 });
    const noteCtrlCopy = await clipboard(session, '1234');
    check('copy in a read-only field after a bare Control keydown with ime and selection held still copies the selection', noteCtrlCopy === '1234',
      JSON.stringify({ clipboard: noteCtrlCopy }), failures);
    await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.both = false; window.__selectionHold.flush();');
    await frames(session, 1);
    await until(session, 'window.__selectionHold.ime >= window.__selectionHold.sent ? "x" : null', 'the answers to bare Control');
    await keyAnswered(session, 'a', control, 'the answer to unchanged select-all');
    await mark(session);
    await key(session, 'c', control);
    const noteCopyAgain = await clipboard(session, '1234');
    check('copy in a read-only field after an unchanged select-all still copies the selection', noteCopyAgain === '1234',
      JSON.stringify({ clipboard: noteCopyAgain }), failures);
    await evaluate(session, 'window.__selectionHold.active = true; window.__selectionHold.both = true;');
    await mark(session);
    const immediateSentBefore = await evaluate(session, 'window.__selectionHold.sent');
    const immediateCopyBefore = await evaluate(session, 'window.__copyReached');
    await key(session, 'a', control);
    await key(session, 'c', control);
    await until(session, `window.__copyReached > ${immediateCopyBefore} ? "x" : null`, 'the immediate copy event after select-all');
    const immediateState = await evaluate(session, '({ sent: window.__selectionHold.sent, deliveredIme: window.__selectionHold.deliveredIme })');
    const noteImmediateCopy = await clipboard(session);
    check('copy in a read-only field right after select-all while ime is unanswered still copies the selection (#2428)',
      immediateState.sent > immediateSentBefore && immediateState.deliveredIme < immediateState.sent && noteImmediateCopy === '1234',
      JSON.stringify({ ...immediateState, before: immediateSentBefore, clipboard: noteImmediateCopy, expected: '1234' }), failures);
    await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.both = false; window.__selectionHold.flush();');
    await frames(session, 1);
    await until(session, 'window.__selectionHold.deliveredIme >= window.__selectionHold.sent ? "x" : null', 'the answer to select-all for #2428');
    await mark(session);
    await key(session, 'x', control);
    const noteCut = await clipboard(session, '1234');
    await settle(session);
    const noteAfterCut = await fieldText(session, 'Note');
    check('cut in a read-only field with the selection message flowing copies and deletes nothing', noteCut === '1234' && noteAfterCut === '1234',
      JSON.stringify({ clipboard: noteCut, text: noteAfterCut }), failures);
    await evaluate(session, 'window.__selectionHold.active = true');
    await key(session, 'Home');
    await key(session, 'ArrowRight', shift);
    await until(session, 'window.__selectionHold.seen.at(-1) === "1" ? "x" : null', 'the narrowed read-only selection');
    const copyBefore = await evaluate(session, 'window.__copyReached');
    await mark(session);
    await key(session, 'c', control);
    await until(session, `window.__copyReached > ${copyBefore} ? "x" : null`, 'the held copy event on the canvas');
    const noteHeldCopy = await clipboard(session);
    check('copy in a read-only field with the selection message held does not copy the old selection', noteHeldCopy !== '1234',
      JSON.stringify({ clipboard: noteHeldCopy, old: '1234', current: '1' }), failures);
    const cutBefore = await evaluate(session, 'window.__cutReached');
    await mark(session);
    await key(session, 'x', control);
    await until(session, `window.__cutReached > ${cutBefore} ? "x" : null`, 'the held cut event on the canvas');
    const noteHeldCut = await clipboard(session);
    const noteHeldAfterCut = await fieldText(session, 'Note');
    check('cut in a read-only field with the selection message held does not copy the old selection or delete text',
      noteHeldCut !== '1234' && noteHeldAfterCut === '1234', JSON.stringify({ clipboard: noteHeldCut, text: noteHeldAfterCut, old: '1234' }), failures);

    await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.both = false; window.__selectionHold.flush();');
    await frames(session, 1);
    const restoreSent = await evaluate(session, 'window.__selectionHold.sent');
    await key(session, 'a', control);
    await until(session, `window.__selectionHold.sent > ${restoreSent} && window.__selectionHold.ime >= window.__selectionHold.sent && window.__selectionHold.seen.at(-1) === "1234" ? "x" : null`, 'restored read-only selection');
    await evaluate(session, 'window.__selectionHold.active = true; window.__selectionHold.both = true;');
    await key(session, 'Home');
    await key(session, 'ArrowRight', shift);
    await until(session, 'window.__selectionHold.seen.at(-1) === "1" ? "x" : null', 'the narrowed read-only selection with ime held');
    const copyBothBefore = await evaluate(session, 'window.__copyReached');
    await mark(session);
    await key(session, 'c', control);
    await until(session, `window.__copyReached > ${copyBothBefore} ? "x" : null`, 'the both-held copy event on the canvas');
    const noteBothCopy = await clipboard(session);
    check('copy in a read-only field with ime and selection held does not copy the old selection', noteBothCopy !== '1234',
      JSON.stringify({ clipboard: noteBothCopy, old: '1234', current: '1' }), failures);
    const cutBothBefore = await evaluate(session, 'window.__cutReached');
    await mark(session);
    await key(session, 'x', control);
    await until(session, `window.__cutReached > ${cutBothBefore} ? "x" : null`, 'the both-held cut event on the canvas');
    const noteBothCut = await clipboard(session);
    const noteBothAfterCut = await fieldText(session, 'Note');
    check('cut in a read-only field with ime and selection held does not copy the old selection or delete text',
      noteBothCut !== '1234' && noteBothAfterCut === '1234', JSON.stringify({ clipboard: noteBothCut, text: noteBothAfterCut, old: '1234' }), failures);

    let release;
    const held = new Promise((resolve) => { release = resolve; });
    server.before = (path) => (path.endsWith('/text_input.js') ? held : null);
    try {
      await session.send('Page.navigate', { url: `${origin}/plain/scenario.html?plan=live/clipboard-selection/plan.json` });
      await until(session, 'window.runner ? "x" : null', 'scenario page before text_input.js');
      const reopened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
      if (reopened) throw new Error(reopened);
      await evaluate(session, 'window.runner.then((runner) => runner.messages("group-0.jsonl"))');
      await evaluate(session, 'document.getElementById("screen").focus()');
      await until(session, 'window.runner.then((runner) => runner.focus().textarea || document.querySelector("[role=textbox]") ? "x" : null)', 'the field before text_input.js');
      await key(session, 'Tab');
      await until(session, 'document.activeElement === document.querySelector("textarea") ? "x" : null', 'the field to edit before text_input.js');
      check('text_input.js is held back before early clipboard checks', !await evaluate(session, textInputLoaded), '', failures);

      await typeKeys(session, 'alpha');
      check('typed before text_input.js', await waitFieldText(session, 'Name', 'alpha') === 'alpha', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      await key(session, 'a', control);
      await until(session, 'window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null', 'alpha selection before text_input.js');
      await mark(session);
      await key(session, 'c', control);
      const earlyCopy = await clipboard(session, 'alpha');
      const earlyCopyText = await fieldText(session, 'Name');
      check('copy before text_input.js with the selection message flowing copies the selection', earlyCopy === 'alpha' && earlyCopyText === 'alpha',
        JSON.stringify({ clipboard: earlyCopy, text: earlyCopyText }), failures);
      await mark(session);
      await key(session, 'x', control);
      const earlyCut = await clipboard(session, 'alpha');
      const earlyCutText = await waitFieldText(session, 'Name', '');
      check('cut before text_input.js with the selection message flowing copies and deletes the selection', earlyCut === 'alpha' && earlyCutText === '',
        JSON.stringify({ clipboard: earlyCut, text: earlyCutText }), failures);

      await typeKeys(session, 'alpha');
      check('typed alpha again before text_input.js', await waitFieldText(session, 'Name', 'alpha') === 'alpha', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      const beforeEarlyHold = await evaluate(session, 'window.__selectionHold.seen.length');
      await key(session, 'a', control);
      await until(session, `window.__selectionHold.seen.length > ${beforeEarlyHold} && window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null`, 'old alpha selection before text_input.js');
      await evaluate(session, 'window.__selectionHold.active = true');
      await typeKeys(session, 'bravo');
      check('typed bravo over alpha before text_input.js', await waitFieldText(session, 'Name', 'bravo') === 'bravo', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      await key(session, 'a', control);
      await until(session, 'window.__selectionHold.seen.at(-1) === "bravo" ? "x" : null', 'held bravo selection before text_input.js');
      check('text_input.js is still held back during the held cut', !await evaluate(session, textInputLoaded), '', failures);
      await mark(session);
      await key(session, 'x', control);
      const earlyHeldCut = await clipboard(session);
      const earlyHeldText = await fieldText(session, 'Name');
      check('cut before text_input.js with the selection message held keeps the text or puts it on the clipboard',
        earlyHeldCut === 'bravo' || earlyHeldText === 'bravo', JSON.stringify({ clipboard: earlyHeldCut, text: earlyHeldText, old: 'alpha' }), failures);
      await mark(session);
      await key(session, 'c', control);
      const earlyHeldCopy = await clipboard(session);
      check('copy before text_input.js with the selection message held does not copy the old selection',
        earlyHeldCopy !== 'alpha', JSON.stringify({ clipboard: earlyHeldCopy, old: 'alpha', current: 'bravo' }), failures);

      await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.both = false; window.__selectionHold.flush();');
      await keyAnswered(session, 'a', control, 'the answer to select-all before clearing');
      await key(session, 'Backspace');
      await waitFieldText(session, 'Name', '');
      await typeKeys(session, 'alpha');
      check('typed alpha for both-held check before text_input.js', await waitFieldText(session, 'Name', 'alpha') === 'alpha', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      const beforeBothHold = await evaluate(session, 'window.__selectionHold.seen.length');
      await frames(session, 1);
      const beforeBothSent = await evaluate(session, 'window.__selectionHold.sent');
      await key(session, 'a', control);
      await until(session, `window.__selectionHold.sent > ${beforeBothSent} && window.__selectionHold.ime >= window.__selectionHold.sent && window.__selectionHold.seen.length > ${beforeBothHold} && window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null`, 'alpha selection before both-held');
      await evaluate(session, 'window.__selectionHold.active = true; window.__selectionHold.both = true;');
      await evaluate(session, 'navigator.clipboard.writeText("pasted")');
      await key(session, 'v', control);
      check('pasted over alpha before text_input.js', await waitFieldText(session, 'Name', 'pasted') === 'pasted', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      await evaluate(session, 'navigator.clipboard.writeText("mark")');
      await key(session, 'x', control);
      const earlyPasteCut = await clipboard(session);
      const earlyPasteText = await fieldText(session, 'Name');
      check('cut after paste before text_input.js with ime and selection held leaves clipboard and text alone',
        earlyPasteCut === 'mark' && earlyPasteText === 'pasted', JSON.stringify({ clipboard: earlyPasteCut, text: earlyPasteText, old: 'alpha' }), failures);
      await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.both = false; window.__selectionHold.flush();');
      await keyAnswered(session, 'a', control, 'the answer to select-all after paste check');
      await key(session, 'Backspace');
      await waitFieldText(session, 'Name', '');
      await typeKeys(session, 'alpha');
      check('typed alpha again for both-held cut check before text_input.js', await waitFieldText(session, 'Name', 'alpha') === 'alpha', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      const beforeBothCutHold = await evaluate(session, 'window.__selectionHold.seen.length');
      await frames(session, 1);
      const beforeBothCutSent = await evaluate(session, 'window.__selectionHold.sent');
      await key(session, 'a', control);
      await until(session, `window.__selectionHold.sent > ${beforeBothCutSent} && window.__selectionHold.ime >= window.__selectionHold.sent && window.__selectionHold.seen.length > ${beforeBothCutHold} && window.__selectionHold.seen.at(-1) === "alpha" ? "x" : null`, 'alpha selection before both-held cut');
      await evaluate(session, 'window.__selectionHold.active = true; window.__selectionHold.both = true;');
      await typeKeys(session, 'bravo');
      await key(session, 'a', control);
      await until(session, 'window.__selectionHold.seen.at(-1) === "bravo" ? "x" : null', 'held bravo selection with ime held');
      check('text_input.js is still held back during the both-held cut', !await evaluate(session, textInputLoaded), '', failures);
      await mark(session);
      await key(session, 'x', control);
      const earlyBothCut = await clipboard(session);
      const earlyBothText = await fieldText(session, 'Name');
      check('cut before text_input.js with ime and selection held keeps the text or puts it on the clipboard',
        earlyBothCut === 'bravo' || earlyBothText === 'bravo', JSON.stringify({ clipboard: earlyBothCut, text: earlyBothText, old: 'alpha' }), failures);
      await mark(session);
      await key(session, 'c', control);
      const earlyBothCopy = await clipboard(session);
      check('copy before text_input.js with ime and selection held does not copy the old selection',
        earlyBothCopy !== 'alpha', JSON.stringify({ clipboard: earlyBothCopy, old: 'alpha', current: 'bravo' }), failures);

      await evaluate(session, 'window.__selectionHold.active = false; window.__selectionHold.both = false; window.__selectionHold.flush();');
      await keyAnswered(session, 'a', control, 'the answer to select-all before double-cut');
      await key(session, 'Backspace');
      await waitFieldText(session, 'Name', '');
      await typeKeys(session, 'abcdef');
      check('typed abcdef for double-cut check before text_input.js', await waitFieldText(session, 'Name', 'abcdef') === 'abcdef', JSON.stringify({ text: await fieldText(session, 'Name') }), failures);
      await key(session, 'Home');
      await key(session, 'ArrowRight', shift);
      await key(session, 'ArrowRight', shift);
      await frames(session, 1);
      const beforeDoubleCutSent = await evaluate(session, 'window.__selectionHold.sent');
      await key(session, 'ArrowRight', shift);
      await until(session, `window.__selectionHold.sent > ${beforeDoubleCutSent} && window.__selectionHold.ime >= window.__selectionHold.sent && window.__selectionHold.seen.at(-1) === "abc" ? "x" : null`, 'abc selection before double cut');
      const doubleCut = await evaluate(session, `(() => {
        const target = document.activeElement;
        return [0, 1].map(() => {
          const data = new DataTransfer();
          const event = new ClipboardEvent('cut', { clipboardData: data, bubbles: true, cancelable: true });
          target.dispatchEvent(event);
          return data.getData('text/plain');
        });
      })()`);
      const doubleCutText = await waitFieldText(session, 'Name', 'def');
      await settle(session);
      const doubleCutSettled = await fieldText(session, 'Name');
      check('two quick cuts before text_input.js delete only the first selection',
        doubleCut[0] === 'abc' && doubleCut[1] === '' && doubleCutText === 'def' && doubleCutSettled === 'def',
        JSON.stringify({ cuts: doubleCut, text: doubleCutSettled }), failures);
    } finally {
      release();
      server.before = null;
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
