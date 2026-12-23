// What a keyboard leaves in the browser's textarea is what the core's field and the agent's data hold (#1199). Lists of events recorded from
// real keyboards (tests/keyboards/*.json) are played into the web driver in headless Chrome with the real core: Chrome's own test interface
// composes in another way than an Android keyboard does. An event is played as the browser gave it: the textarea first gets the text and the
// selection it had then, afterwards the event goes out. The events of a group follow each other at once, as they did on the phone; after each
// group the field and the textarea must hold the last text of the group, and still 0.1 s later. At the end a Text that shows the same value of
// the data model must read the same.
// Usage: node same_text_test.mjs STAGE PROFILE ICD
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { fileURLToPath } from 'node:url';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const keyboards = join(dirname(fileURLToPath(import.meta.url)), 'keyboards');
const wait = 5000;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['field', 'shown'] },
    { id: 'field', component: 'TextField', label: 'Field', value: { '@path': '/value' } },
    { id: 'shown', component: 'Text', text: { '@path': '/value' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { value: '' } } },
];

// The page's side: plays one group, and says what the field and the Text beside it hold.
const player = `(() => {
  const area = () => document.querySelector('textarea');
  const composition = new Set(['compositionstart', 'compositionupdate', 'compositionend']);
  let composing = false;
  window.playGroup = (events) => {
    for (const [type, data, text, start, end, inputType] of events) {
      const textarea = area();
      if (textarea.value !== text && type === 'input') textarea.value = text;
      if (textarea.selectionStart !== start || textarea.selectionEnd !== end) textarea.setSelectionRange(start, end);
      if (type === 'compositionstart') composing = true;
      if (type === 'compositionend') composing = false;
      if (composition.has(type)) textarea.dispatchEvent(new CompositionEvent(type, { data, bubbles: true }));
      if (type === 'input') textarea.dispatchEvent(new InputEvent(type, { data, inputType, isComposing: composing, bubbles: true }));
    }
  };
  window.heldText = () => JSON.stringify({ field: document.querySelector('[role=textbox]').textContent, textarea: area().value,
    selection: [area().selectionStart, area().selectionEnd], shown: [...document.querySelectorAll('[data-id]')].filter((each) => each.role !== 'textbox' && !each.children.length).at(-1)?.textContent });
})()`;

async function settles(session, holds) {
  const deadline = Date.now() + wait;
  let held = JSON.parse(await evaluate(session, 'window.heldText()'));
  while (!holds(held) && Date.now() < deadline) {
    await sleep(25);
    held = JSON.parse(await evaluate(session, 'window.heldText()'));
  }
  return held;
}

async function open(session, origin, { text, caret }) {
  await session.send('Page.navigate', { url: 'about:blank' });
  await session.send('Page.navigate', { url: `${origin}/plain/scenario.html?plan=live/same_text/plan.json` });
  await until(session, 'window.runner ? "x" : null', 20000, 'scenario page');
  const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
  if (opened) throw new Error(opened);
  await evaluate(session, 'window.runner.then((runner) => runner.messages("group-0.jsonl"))');
  await until(session, 'document.querySelector("[role=textbox]") ? "x" : null', wait, 'the field');
  await evaluate(session, `${player}; document.getElementById('screen').focus()`);
  await session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', key: 'Tab', code: 'Tab', windowsVirtualKeyCode: 9 });
  await session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'Tab', code: 'Tab', windowsVirtualKeyCode: 9 });
  await until(session, 'document.activeElement === document.querySelector("textarea") ? "x" : null', wait, 'the field to edit');
  await session.send('Input.insertText', { text });
  await settles(session, (held) => held.field === text && held.textarea === text);
  await evaluate(session, `document.querySelector('textarea').setSelectionRange(${caret}, ${caret})`);
  await sleep(100);
}

async function play(session, list) {
  for (const [index, events] of list.groups.entries()) {
    const [, , text] = events.at(-1);
    await evaluate(session, `window.playGroup(${JSON.stringify(events)})`);
    const held = await settles(session, ({ field, textarea }) => field === text && textarea === text);
    if (held.field !== text || held.textarea !== text) return `after group ${index + 1} the keyboard left ${JSON.stringify(text)}, the field holds ${JSON.stringify(held.field)}, the textarea ${JSON.stringify(held.textarea)}`;
    await sleep(100);
    const later = JSON.parse(await evaluate(session, 'window.heldText()'));
    if (later.field !== text) return `after group ${index + 1} the field goes on to ${JSON.stringify(later.field)}`;
  }
  const [, , text] = list.groups.at(-1).at(-1);
  const { shown } = await settles(session, (held) => held.shown === text);
  return shown === text ? '' : `the data holds ${JSON.stringify(shown)}, the field ${JSON.stringify(text)}`;
}

async function main() {
  const base = join(stage, 'live', 'same_text');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'group-0.jsonl'), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(base, 'plan.json'), JSON.stringify({ protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl',
    core: '../../jui.wasm', layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let [judged, failed] = [0, 0];
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 400, deviceScaleFactor: 1, mobile: false });
    for (const file of readdirSync(keyboards).sort()) {
      for (const list of JSON.parse(readFileSync(join(keyboards, file), 'utf8')).lists) {
        await open(session, `http://127.0.0.1:${server.address().port}`, list);
        const said = await play(session, list);
        console.log(`${said ? 'FAIL' : 'ok  '} same text: ${file.replace('.json', '')}: ${list.name}${said ? `: ${said}` : ''}`);
        judged++;
        if (said) failed++;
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
