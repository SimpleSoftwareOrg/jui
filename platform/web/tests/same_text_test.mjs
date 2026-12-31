// What a keyboard leaves in the browser's textarea is what the core's field and the agent's data hold (#1199). Lists of events recorded from
// real keyboards (tests/keyboards/*.json) are played into the web driver in headless Chrome with the real core: Chrome's own test interface
// composes in another way than an Android keyboard does. An event is played as the browser gave it: the textarea first gets the text and the
// selection it had then, afterwards the event goes out. The events of a group follow each other at once, as they did on the phone. The field,
// the textarea and a Text that shows the same value of the data model must hold what the keyboard left (`play` says when), and the textarea
// must never be written while the keys come. `person` stands for a mouse and a hardware keyboard: the browser does the change (`end` says what
// must come out). `answers` inside a group hands over the answers that were held, between what the browser did and the event that tells of it.
// The clock, the timers and the frames are the test's (stepped.mjs).
// Usage: node same_text_test.mjs STAGE PROFILE ICD   (LISTS=words: only the lists with these words in the name)
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { consoleLines, evaluate, installClock, launch, serve } from './browser.mjs';
import { during, framesUntil, observed, openPlan, pass } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const keyboards = join(dirname(fileURLToPath(import.meta.url)), 'keyboards');
const answerFrames = 90;
const betweenMs = 60;
const afterMs = 100;
const lateMs = 500;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = ({ text, field, second }) => [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: second === undefined ? ['field', 'shown'] : ['field', 'second', 'shown'] },
    { id: 'field', component: 'TextField', label: 'Field', value: { '@path': '/value' }, ...field },
    { id: 'second', component: 'TextField', label: 'Second', value: { '@path': '/second' } },
    { id: 'shown', component: 'Text', text: { '@path': '/value' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { value: field ? text : '', second: second ?? '' } } },
];

// The page's side: plays one group, and says what the field and the Text beside it hold.
const player = `(() => {
  const area = () => [...document.querySelectorAll('.jui-input')].find((each) => !each.readOnly) ?? document.querySelector('.jui-input');
  const composition = new Set(['compositionstart', 'compositionupdate', 'compositionend']);
  let composing = false;
  const lose = [];
  // What a person does with a mouse and a keyboard: the browser itself changes the textarea, from what it holds at that moment. A page cannot
  // paste or cut, so the clipboard's event is made here, and what the browser does after it unless the page takes it over.
  const clip = (type, textarea, command, text) => {
    const clipboardData = new DataTransfer();
    if (text) clipboardData.setData('text/plain', text);
    if (textarea.dispatchEvent(new ClipboardEvent(type, { clipboardData, bubbles: true, cancelable: true }))) document.execCommand(command, false, text);
  };
  const person = {
    select: (textarea, [start, end]) => textarea.setSelectionRange(start, end),
    type: (textarea, text) => document.execCommand('insertText', false, text),
    back: () => document.execCommand('delete'),
    // AltGr as Windows gives it: Ctrl and Alt with AltGraph; the browser types the letter unless the page takes the key.
    // The browser's zoom and reload stay the browser's on the textarea and on the canvas; Tab stays the page's.
    browsers: () => {
      const given = (key, more) => ({ key, ...more, bubbles: true, cancelable: true });
      const keys = [['F5'], ['+', 'ctrlKey'], ['-', 'metaKey'], ['=', 'ctrlKey'], ['0', 'ctrlKey'], ['r', 'ctrlKey']];
      for (const target of [area(), document.querySelector('canvas')]) {
        for (const [key, held] of keys) {
          if (!target.dispatchEvent(new KeyboardEvent('keydown', given(key, held && { [held]: true })))) lose.push(target.tagName + ' takes ' + (held ?? '') + ' ' + key);
        }
        if (!target.dispatchEvent(new WheelEvent('wheel', given(undefined, { ctrlKey: true, deltaY: 100 })))) lose.push(target.tagName + ' takes the zoom wheel');
      }
      if (area().dispatchEvent(new KeyboardEvent('keydown', given('Tab')))) lose.push('Tab is left to the browser');
    },
    // Option on a Mac says AltGraph too: before a named key it stays Alt (Alt+Backspace takes a word).
    option: (textarea, key) => {
      for (const each of ['keydown', 'keyup']) textarea.dispatchEvent(new KeyboardEvent(each, { key, altKey: true, modifierAltGraph: true, bubbles: true, cancelable: true }));
    },
    altgr: (textarea, key) => {
      const given = { key, ctrlKey: true, altKey: true, modifierAltGraph: true, bubbles: true, cancelable: true };
      if (textarea.dispatchEvent(new KeyboardEvent('keydown', given))) document.execCommand('insertText', false, key);
      textarea.dispatchEvent(new KeyboardEvent('keyup', given));
    },
    paste: (textarea, text, times = 1) => clip('paste', textarea, 'insertText', text.repeat(times)),
    cut: (textarea) => clip('cut', textarea, 'delete'),
  };
  window.playGroup = (events) => {
    for (const [type, data, text, start, end, more] of events) {
      const textarea = area();
      if (type === 'person') { person[data](textarea, text, start); continue; }
      if (type === 'key') { for (const each of ['keydown', 'keyup']) textarea.dispatchEvent(new KeyboardEvent(each, { key: data, bubbles: true, cancelable: true })); continue; }
      if (type === 'answers') { window.release(); window.holding = true; continue; }
      if (type === 'blur' || type === 'focus') { textarea[type](); continue; }
      const typed = { data, inputType: more, isComposing: composing, bubbles: true };
      if (type === 'input') { textarea.dispatchEvent(new InputEvent('beforeinput', typed)); textarea.value = text; }
      if (textarea.value !== text) lose.push('at ' + type + ' ' + JSON.stringify(data) + ' the textarea holds ' + JSON.stringify(textarea.value) + ', the keyboard left ' + JSON.stringify(text));
      if (textarea.selectionStart !== start || textarea.selectionEnd !== end) textarea.setSelectionRange(start, end, type === 'selection' ? more : 'none');
      if (type === 'compositionstart') composing = true;
      if (type === 'compositionend') composing = false;
      if (composition.has(type)) textarea.dispatchEvent(new CompositionEvent(type, { data, bubbles: true }));
      if (type === 'input') textarea.dispatchEvent(new InputEvent(type, typed));
    }
  };
  window.lost = () => lose.splice(0).join('; ');
  window.heldText = () => JSON.stringify({ second: document.querySelectorAll('[role=textbox]')[1]?.textContent, field: document.querySelector('[role=textbox]').textContent, textarea: area().value,
    selection: [area().selectionStart, area().selectionEnd], shown: [...document.querySelectorAll('[data-id]')].filter((each) => each.role !== 'textbox' && !each.children.length).at(-1)?.textContent });
})()`;

// The core's answers reach the page `window.lateBy` ms late, in their order, or, while `window.holding`, only at `window.release()`.
const lateScript = `(() => {
  const { Worker: Native, setTimeout: byTheClock } = window; // the timers are those of installClock
  const held = [];
  window.lateBy = 0;
  window.holding = false;
  window.release = () => { window.holding = false; held.splice(0).forEach((each) => each()); };
  window.answers = () => held.filter(({ data }) => data.type === 'ime').length;
  window.answered = (text) => held.some(({ data }) => data.type === 'ime' && (data.edit ? data.edit.text : null) === text);
  window.Worker = function (...args) {
    const worker = new Native(...args);
    let handler = null;
    worker.addEventListener('message', (event) => {
      const pass = () => handler?.(event);
      if (window.holding) held.push(Object.assign(pass, { data: event.data }));
      else if (window.lateBy) byTheClock.call(window, pass, window.lateBy);
      else pass();
    });
    Object.defineProperty(worker, 'onmessage', { get: () => handler, set: (next) => { handler = next; } });
    return worker;
  };
  window.Worker.prototype = Native.prototype;
})()`;

let clock;

async function comes(session, expression, what) {
  if (await framesUntil(session, clock, expression, answerFrames) === null) throw new Error(`no ${what} in ${answerFrames} frames`);
}

async function settles(session, holds) {
  let held = JSON.parse(await evaluate(session, 'window.heldText()'));
  for (let frames = 0; !holds(held) && frames < answerFrames; frames++) {
    await clock.frame();
    held = JSON.parse(await evaluate(session, 'window.heldText()'));
  }
  return held;
}

const base = join(stage, 'live', 'same_text');
const write = (file, lines) => writeFileSync(join(base, file), `${lines.map((message) => JSON.stringify(message)).join('\n')}\n`);
let files = 0;
async function send(session, lines, held = false) {
  const file = `group-${++files}.jsonl`;
  write(file, lines);
  const sent = `window.runner.then((runner) => runner.messages('${file}'))`;
  await during(clock, evaluate(session, held ? `void ${sent}.catch(() => {})` : sent));
}

async function open(session, origin, list) {
  const { text, caret } = list;
  await session.send('Page.navigate', { url: 'about:blank' });
  write('group-0.jsonl', messages(list));
  await openPlan(session, clock, `${origin}/plain/scenario.html?plan=live/same_text/plan.json`, 'Boolean(document.querySelector("[role=textbox]"))');
  await evaluate(session, `${player}; document.getElementById('screen').focus()`);
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Tab', code: 'Tab', windowsVirtualKeyCode: 9 });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Tab', code: 'Tab', windowsVirtualKeyCode: 9 });
  await comes(session, 'document.activeElement.matches(".jui-input")', 'field to edit');
  if (!list.field) await session.send('Input.insertText', { text });
  await settles(session, (held) => held.shown === text && (list.field?.variant === 'obscured' || held.textarea === text));
  await observed(session, `document.activeElement.setSelectionRange(${caret}, ${caret})`);
  await pass(clock, afterMs);
}

// A key of the browser's own, with what the browser does after it unless the page takes it over.
const keys = { z: { key: 'z', code: 'KeyZ', windowsVirtualKeyCode: 90, modifiers: 2 }, Enter: { key: 'Enter', code: 'Enter', windowsVirtualKeyCode: 13, text: '\r' } };
async function press(session, name) {
  await session.send('Input.dispatchKeyEvent', { type: keys[name].text ? 'keyDown' : 'rawKeyDown', ...keys[name] });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', ...keys[name] });
}

async function undo(session, wanted) {
  await press(session, 'z');
  const held = await settles(session, ({ field, textarea }) => field === wanted && textarea === wanted);
  return held.field === wanted && held.textarea === wanted ? '' : `one step back gives ${JSON.stringify(held.field)}, not ${JSON.stringify(wanted)}`;
}

// Both hold what the keyboard left, unless the list says what else must come out (`end`). With a second field, that one is edited at the end.
function wrong(list, held) {
  const { end: last = list.groups.filter(Array.isArray).at(-1).at(-1)[2], secondEnd } = list;
  const end = Array.isArray(last) ? last.map(([text, times]) => text.repeat(times)).join('') : last;
  const obscured = list.field?.variant === 'obscured';
  const same = held.textarea === (obscured ? '' : secondEnd ?? end) && held.second === secondEnd;
  if (held.shown === end && same && (obscured || held.field === end)) return '';
  return `the end must be ${JSON.stringify([end, secondEnd])}, but it is ${JSON.stringify(held)}`;
}

const agentChanges = (field) => [{ version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'field', component: 'TextField', label: 'Field', value: { '@path': '/value' }, ...field }] } }];
const agentWrites = (value) => [{ version: '1.0', updateDataModel: { surfaceId: 'main', path: '/value', value } }];

// One group of the list: events of the keyboard, `press`, a key of the browser's own, `release`, which lets the answers through that were held, or what the agent does: a text it
// writes, or properties it gives the field, with `answer`, the text that the core then tells the page (null: nothing is edited).
async function step(session, group, held) {
  if (group === 'release') return evaluate(session, 'window.release()');
  if (group.press) return press(session, group.press);
  if (Array.isArray(group)) {
    // Records of the agent and of the keyboard that reach one frame are read the agent's first, so the agent waits for the answer to the keys.
    const before = await evaluate(session, `(() => { const before = window.answers(); window.playGroup(${JSON.stringify(group)}); return before; })()`);
    return held && group.some(([type]) => type === 'input') && comes(session, `!window.holding || window.answers() > ${before}`, 'answer to the keys');
  }
  await send(session, group.field ? agentChanges(group.field) : agentWrites(group.agent), held);
  return held && comes(session, `window.answered(${JSON.stringify(group.field ? group.answer : group.agent)})`, 'answer to what the agent did');
}

async function same(session, list, index) {
  const [, , text] = list.groups[index].at(-1);
  const held = await settles(session, ({ field, textarea }) => field === text && textarea === text);
  return held.field === text && held.textarea === text ? '' : `after group ${index + 1} the keyboard left ${JSON.stringify(text)}, but it is ${JSON.stringify(held)}`;
}

// `prompt`: each group is judged before the next one comes. `late`: the groups come every 60 ms and only the end is judged, but the textarea
// must hold what the keyboard left in it at every event. `held`: the page gets no answer before the list says `release` or ends.
async function play(session, list, mode) {
  await evaluate(session, `window.lateBy = ${mode === 'late' ? lateMs : 0}; window.holding = ${mode === 'held'}`);
  for (const [index, group] of list.groups.entries()) {
    await step(session, group, mode === 'held');
    if (mode === 'late') await pass(clock, betweenMs);
    const said = mode === 'prompt' && list.end === undefined ? await same(session, list, index) : '';
    if (said) return said;
  }
  if (mode === 'held') await evaluate(session, 'window.release()');
  await settles(session, (held) => !wrong(list, held));
  await pass(clock, afterMs + (mode === 'late' ? lateMs : 0));
  const said = wrong(list, JSON.parse(await evaluate(session, 'window.heldText()'))) || await evaluate(session, 'window.lost()');
  return said || list.undo === undefined ? said : undo(session, list.undo);
}

async function main() {
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let [judged, failed] = [0, 0];
  try {
    clock = await installClock(session, { ownFrames: true });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: lateScript });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 400, deviceScaleFactor: 1, mobile: false });
    for (const file of readdirSync(keyboards).sort()) {
      for (const list of JSON.parse(readFileSync(join(keyboards, file), 'utf8')).lists.filter(({ name }) => name.includes(process.env.LISTS ?? ''))) {
        for (const mode of list.held ? ['held'] : ['prompt', 'late']) {
          await open(session, `http://127.0.0.1:${server.address().port}`, list);
          const said = await play(session, list, mode);
          console.log(`${said ? 'FAIL' : 'ok  '} same text: ${file.replace('.json', '')}${mode === 'prompt' ? '' : `, ${mode} answers`}: ${list.name}${said ? `: ${said}` : ''}`);
          judged++;
          if (said) failed++;
        }
      }
    }
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    if (lines.length) { console.log(`FAIL same text: console: ${lines.join(' | ')}`); failed++; }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`same text: ${judged} lists judged, ${failed} fail`);
  process.exit(failed || !judged ? 1 : 0);
}

await main();
