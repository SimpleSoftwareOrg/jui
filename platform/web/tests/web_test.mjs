// The pages of the driver with a stub of the core (stub.wasm), on every path. The clock, the timers and the frames are the test's (stepped.mjs).
import { consoleLines, evaluate, installClock, launch, serve, until } from './browser.mjs';
import { readFileSync } from 'node:fs';
import { readFile, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { RecordBatch, textPhase } from '../js/main.js';
import { arrives, during, framesUntil, has as told, pass } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const stat = { records: 0, hello: 1, pointer: 2, key: 3, text: 4, viewport: 5, frame: 6, lastKey: 7, committed: 8, preedit: 9, actions: 13, dark: 14, drawn: 15, dropped: 16, contrast: 17, motion: 18, scale: 19, routes: 20, routeTail: 21 };
const answerFrames = 60;
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const near = (pixel, expected, tolerance = 2) => pixel.every((channel, index) => Math.abs(channel - expected[index]) <= tolerance);
const hex = (text) => [1, 3, 5].map((at) => parseInt(text.slice(at, at + 2), 16)).concat(255);

const page = (jui, expression) => during(jui.clock, evaluate(jui.session, expression));
const stats = async (jui) => (await page(jui, 'jui.debug({command:"stats",count:22}).then(r=>JSON.stringify(r.stats))').then(JSON.parse));
const pixels = async (jui, points) => JSON.parse(await page(jui, `jui.debug({command:"pixels",points:${JSON.stringify(points)}}).then(r=>JSON.stringify(r.pixels))`));

async function waitStat(jui, index, predicate, what) {
  let current = [];
  for (let frames = 0; frames <= answerFrames; frames++) {
    current = await stats(jui);
    if (predicate(current[index], current)) return current;
    await jui.clock.frame();
  }
  throw new Error(`no ${what} in ${answerFrames} frames: ${JSON.stringify(current)}`);
}

// What `expression` gives, as soon as it gives something.
async function comes(jui, expression, what) {
  if (await framesUntil(jui.session, jui.clock, `Boolean(${expression})`, answerFrames) === null) throw new Error(`no ${what} in ${answerFrames} frames`);
  return evaluate(jui.session, expression);
}

// The worker draws a state some time after its records have arrived, so the pixels are read in each frame until they are the wanted
// ones, and judged then. `wanted` holds a predicate for each point.
async function shown(jui, points, wanted) {
  for (let frames = 0; ; frames++) {
    const got = await pixels(jui, points);
    if (got.every((pixel, index) => wanted[index](pixel)) || frames === answerFrames) return got;
    await jui.clock.frame();
  }
}

const is = (colour) => (pixel) => near(pixel, hex(colour));

async function mouse(jui, type, x, y, buttons = 0) {
  await jui.session.send('Input.dispatchMouseEvent', { type, x, y, button: type === 'mouseMoved' ? 'none' : 'left', buttons, clickCount: 1 });
  await jui.clock.idle();
}

async function open(jui, url, label) {
  await jui.session.send('Page.navigate', { url });
  await until(jui.session, 'window.juiReady ? "x" : null', 'page');
  await page(jui, 'window.juiReady.then(() => true)');
  await arrives(jui.session, jui.clock, 'window.juiMessages.some(m => m.type === "ready" && m.source === "render")');
  await waitStat(jui, stat.drawn, (value) => value >= 1, 'first frame');
  const messages = JSON.parse(await page(jui, 'JSON.stringify(window.juiMessages.filter(m => m.type === "error" || m.type === "rejected"))'));
  check(`${label}: no error or rejected record`, messages.length === 0, JSON.stringify(messages));
}

async function scenePixels(jui, label, light) {
  const [corner, card, button] = await shown(jui, [[2, 2], [300, 300], [104, 40]],
    [light ? '#f5f5f5' : '#000000', light ? '#ffffff' : '#141414', light ? '#1677ff' : '#1668dc'].map(is));
  check(`${label}: layout colour`, near(corner, hex(light ? '#f5f5f5' : '#000000')), JSON.stringify(corner));
  check(`${label}: container colour`, near(card, hex(light ? '#ffffff' : '#141414')), JSON.stringify(card));
  check(`${label}: primary button`, near(button, hex(light ? '#1677ff' : '#1668dc')), JSON.stringify(button));
}

async function pointerScenario(jui, label) {
  await mouse(jui, 'mouseMoved', 104, 40);
  await waitStat(jui, stat.pointer, (value) => value >= 1, 'pointer move');
  check(`${label}: hover colour from the theme`, near((await shown(jui, [[104, 40]], [is('#4096ff')]))[0], hex('#4096ff')));
  await mouse(jui, 'mousePressed', 104, 40, 1);
  const pressed = await waitStat(jui, stat.actions, (value) => value >= 1, 'action');
  check(`${label}: pressed colour from the theme`, near((await shown(jui, [[104, 40]], [is('#0958d9')]))[0], hex('#0958d9')));
  check(`${label}: pointer down became a record and an action`, pressed[stat.pointer] >= 2 && pressed[stat.actions] === 1);
  const action = await comes(jui, 'window.juiMessages.find(m => m.source === "protocol" && m.type === "action") ? "yes" : null', 'action at protocol');
  check(`${label}: the action reaches the protocol worker`, action === 'yes');
  await mouse(jui, 'mouseReleased', 104, 40, 0);
}

async function textScenario(jui, label) {
  await mouse(jui, 'mouseMoved', 320, 88);
  await mouse(jui, 'mousePressed', 320, 88, 1);
  await mouse(jui, 'mouseReleased', 320, 88, 0);
  await page(jui, 'document.activeElement && document.activeElement.tagName');
  await comes(jui, 'document.activeElement.matches(".jui-input") ? "x" : null', 'textarea focus');
  await jui.session.send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'a', code: 'KeyA', text: 'a' });
  await jui.session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'a', code: 'KeyA' });
  const typed = await waitStat(jui, stat.key, (value) => value >= 2, 'key records');
  check(`${label}: key down and up arrive as records`, typed[stat.lastKey] === 'a'.codePointAt(0), JSON.stringify(typed));
  check(`${label}: a typed letter arrives as a text commit`, (await waitStat(jui, stat.committed, (value) => value >= 1, 'typed char'))[stat.committed] === 1);
  await jui.session.send('Input.imeSetComposition', { text: 'ab', selectionStart: 2, selectionEnd: 2 });
  const composing = await waitStat(jui, stat.preedit, (value) => value === 2, 'preedit');
  check(`${label}: IME preedit arrives as a text record`, composing[stat.preedit] === 2);
  await jui.session.send('Input.insertText', { text: 'ab' });
  const committed = await waitStat(jui, stat.committed, (value) => value >= 3, 'commit');
  check(`${label}: IME commit arrives as a text record`, committed[stat.committed] === 3 && committed[stat.preedit] === 0, JSON.stringify(committed));
  await page(jui, 'document.activeElement.dispatchEvent(Object.assign(new ClipboardEvent("paste", { clipboardData: new DataTransfer(), cancelable: true })))');
  await page(jui, `(() => { const data = new DataTransfer(); data.setData('text/plain', 'xyz'); document.activeElement.dispatchEvent(new ClipboardEvent('paste', { clipboardData: data, cancelable: true })); })()`);
  const pasted = await waitStat(jui, stat.committed, (value) => value >= 6, 'paste');
  check(`${label}: paste arrives as a text commit`, pasted[stat.committed] === 6, JSON.stringify(pasted));
  const copied = await comes(jui, `(() => { const data = new DataTransfer(); document.activeElement.dispatchEvent(new ClipboardEvent('copy', { clipboardData: data, cancelable: true })); return data.getData('text/plain') || null; })()`, 'copy');
  check(`${label}: copy gives the selection the core published`, copied === 'aabxyz', copied);
  check(`${label}: typed text bar is drawn`, (await shown(jui, [[40, 89]], [(pixel) => pixel[0] < 90]))[0][0] < 90);
}

async function themeScenario(jui, label) {
  await jui.session.send('Input.dispatchKeyEvent', { type: 'keyDown', key: 'd', code: 'KeyD', text: 'd' });
  await jui.session.send('Input.dispatchKeyEvent', { type: 'keyUp', key: 'd', code: 'KeyD' });
  await waitStat(jui, stat.dark, (value) => value === 1, 'dark');
  await mouse(jui, 'mouseMoved', 600, 380);
  const [corner, card] = await shown(jui, [[2, 2], [300, 300]], ['#000000', '#141414'].map(is));
  check(`${label}: dark mode switches layout and container`, near(corner, hex('#000000')) && near(card, hex('#141414')), JSON.stringify([corner, card]));
}

async function preferencesScenario(jui, label) {
  const features = (scheme, contrast, motion) => [{ name: 'prefers-color-scheme', value: scheme }, { name: 'prefers-contrast', value: contrast },
    { name: 'prefers-reduced-motion', value: motion }];
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('dark', 'more', 'reduce') });
  const changed = await waitStat(jui, stat.contrast, (value) => value === 1, 'high contrast preference');
  check(`${label}: prefers-color-scheme, prefers-contrast and prefers-reduced-motion arrive as a preferences record`,
    changed[stat.dark] === 1 && changed[stat.contrast] === 1 && changed[stat.motion] === 1, JSON.stringify(changed));
  const [button] = await shown(jui, [[104, 40]], [is('#73a4ea')]);
  check(`${label}: the high-contrast dark palette is drawn`, near(button, hex('#73a4ea')), JSON.stringify(button));
  await page(jui, 'document.documentElement.style.fontSize = "32px"');
  const scaled = await waitStat(jui, stat.scale, (value) => value === 200, 'text scale 200');
  check(`${label}: the text size of the page arrives as a text scale of 200 percent`, scaled[stat.scale] === 200, JSON.stringify(scaled));
  await page(jui, 'document.documentElement.style.fontSize = ""');
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('light', 'no-preference', 'no-preference') });
  const restored = await waitStat(jui, stat.contrast, (value, all) => value === 0 && all[stat.scale] === 100, 'preferences back to normal');
  check(`${label}: the preferences return to normal`, restored[stat.dark] === 0 && restored[stat.motion] === 0, JSON.stringify(restored));
}

async function fixedSchemeScenario(jui, base, label) {
  const features = (scheme, contrast, motion) => [{ name: 'prefers-color-scheme', value: scheme }, { name: 'prefers-contrast', value: contrast },
    { name: 'prefers-reduced-motion', value: motion }];
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('light', 'no-preference', 'no-preference') });
  await open(jui, `${base}/index.html?debug&adapter=swiftshader&core=stub.wasm&scheme=dark`, `${label} scheme=dark`);
  const initial = await waitStat(jui, stat.dark, (value) => value === 1, 'fixed dark');
  check(`${label}: scheme=dark overrides a light device`, initial[stat.dark] === 1, JSON.stringify(initial));
  await scenePixels(jui, `${label} scheme=dark`, false);
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('dark', 'more', 'reduce') });
  const high = await waitStat(jui, stat.contrast, (value) => value === 1, 'high contrast with fixed dark');
  check(`${label}: contrast and motion still follow the device`, high[stat.dark] === 1 && high[stat.contrast] === 1 && high[stat.motion] === 1, JSON.stringify(high));
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('light', 'no-preference', 'no-preference') });
  const light = await waitStat(jui, stat.contrast, (value) => value === 0, 'light device with fixed dark');
  check(`${label}: scheme=dark stays dark when the device switches to light`, light[stat.dark] === 1 && light[stat.motion] === 0, JSON.stringify(light));
  await scenePixels(jui, `${label} scheme=dark after change`, false);
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('dark', 'no-preference', 'no-preference') });
  await open(jui, `${base}/index.html?debug&adapter=swiftshader&core=stub.wasm&scheme=other`, `${label} scheme=other`);
  const fallback = await waitStat(jui, stat.dark, (value) => value === 1, 'unknown scheme follows a dark device');
  check(`${label}: an unknown scheme value follows the device`, fallback[stat.dark] === 1, JSON.stringify(fallback));
  await jui.session.send('Emulation.setEmulatedMedia', { features: features('light', 'no-preference', 'no-preference') });
}

async function axNodes(jui) {
  await jui.session.send('Accessibility.enable');
  const { result } = await jui.session.send('Accessibility.getFullAXTree');
  return result.nodes.filter((node) => !node.ignored).map((node) => ({ role: node.role?.value, name: node.name?.value || '',
    live: node.properties?.find((property) => property.name === 'live')?.value?.value }));
}

const has = (nodes, role, name) => nodes.some((node) => node.role === role && node.name === name);

async function a11yScenario(jui, label) {
  const first = await comes(jui, 'document.querySelectorAll("[data-jui-a11y] [data-id]").length === 4', 'a11y nodes');
  check(`${label}: the parallel DOM holds one element per semantic node`, first === true, String(first));
  const before = await axNodes(jui);
  check(`${label}: the accessibility tree has the button, the textbox and the group by name`,
    has(before, 'button', 'Send') && has(before, 'textbox', 'Message') && has(before, 'group', 'Demo'), JSON.stringify(before));
  check(`${label}: the canvas is hidden from assistive technology`, !before.some((node) => node.role === 'canvas'));
  const sent = (await stats(jui))[stat.actions];
  check(`${label}: the status node is a polite live region that says how many actions were sent`, before.some((node) => node.name === `Sent ${sent}`)
    && (await page(jui, 'document.getElementById("jui-node-4").getAttribute("aria-live")')) === 'polite', JSON.stringify(before));
  await page(jui, 'document.getElementById("jui-node-2").click()');
  await comes(jui, `document.getElementById("jui-node-4").textContent === "Sent ${sent + 1}"`, 'live region update');
  const after = await axNodes(jui);
  check(`${label}: an assistive-technology click reaches the core and the live region announces the result`, after.some((node) => node.name === `Sent ${sent + 1}`), JSON.stringify(after));
}

const functionKey = (jui, key, code) => ['rawKeyDown', 'keyUp'].reduce((done, type) => done.then(() => jui.session.send('Input.dispatchKeyEvent', { type, key, code: key, windowsVirtualKeyCode: code })), Promise.resolve());

async function hostCallsScenario(jui, label) {
  await page(jui, `(() => { window.saved = []; HTMLAnchorElement.prototype.click = function () { fetch(this.href).then((reply) => reply.text()).then((text) => window.saved.push([this.download, text])); }; return 1; })()`);
  await functionKey(jui, 'F2', 113);
  const saved = await comes(jui, 'window.saved.length ? JSON.stringify(window.saved) : null', 'download');
  check(`${label}: a save downloads its chunks as one file under its name`, saved === JSON.stringify([['stub.csv', 'a,b\n1,2\n']]), saved);
  await functionKey(jui, 'F3', 114);
  await comes(jui, 'location.hash === "#page-1" ? "x" : null', 'first route');
  await functionKey(jui, 'F3', 114);
  const pushed = await comes(jui, 'location.hash === "#page-2" ? String(history.length) : null', 'second route').catch(() => null);
  check(`${label}: a route change pushes a history entry`, pushed !== null, await page(jui, 'location.hash'));
  await page(jui, 'history.back()');
  const back = await waitStat(jui, stat.routes, (value) => value >= 1, 'route record');
  check(`${label}: going back sends the earlier route as a route record`, back[stat.routeTail] === '1'.charCodeAt(0), JSON.stringify(back));
  await functionKey(jui, 'F3', 114);
  await comes(jui, 'location.hash === "#page-3" ? "x" : null', 'third route');
  await functionKey(jui, 'F4', 115);
  const popped = await comes(jui, 'location.hash === "#page-1" ? "x" : null', 'route back').catch(() => null);
  await pass(jui.clock, 300);
  const after = await stats(jui);
  check(`${label}: a route back pops the history entry and sends no route record`, popped !== null && after[stat.routes] === back[stat.routes], `${await page(jui, 'location.hash')} ${after[stat.routes]}`);
}

function rowUpdate() {
  const [focused, active, positioned] = [384, 1 << 20, 1 << 21];
  const nodes = [[901, 0, 27, focused, []], [902, 901, 28, positioned | active, [5, 100, 0, 3, 0]], [903, 902, 29, positioned, [0, 0, 2, 3, 0]], [904, 0, 35, positioned, [2, 9, 0, 0, 2]], [905, 0, 36, 0, []]];
  const words = [nodes.length, ...nodes.flatMap(([id, parent, role, flags, position]) => [id, parent, id, role, flags, 0, 0, 10, 10, 0, 0, 0, ...position])];
  return new Uint8Array(Int32Array.from(words).buffer);
}

async function rowsScenario(jui, label) {
  const bytes = JSON.stringify([...rowUpdate()]);
  const found = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    const a11y = createA11y(canvas, () => {}, { element: document.createElement('textarea') });
    a11y.apply(new Uint8Array(${bytes}));
    const read = (id, names) => names.split(' ').map((name) => document.getElementById('jui-node-' + id).getAttribute(name));
    const found = [read(901, 'role aria-rowcount aria-colcount aria-activedescendant'), read(902, 'role aria-rowindex aria-colindex'),
      read(903, 'role aria-rowindex aria-colindex'), read(904, 'role aria-posinset aria-setsize aria-level'), read(905, 'role')];
    a11y.destroy();
    canvas.remove();
    return JSON.stringify(found);
  })`));
  const wanted = [['grid', '100', '3', 'jui-node-902'], ['row', '5', null], ['gridcell', null, '2'], ['treeitem', '2', '9', '2'], ['radiogroup']];
  check(`${label}: row entries carry ARIA positions, counts on the grid, level and the active descendant; a radio group is a radiogroup`, JSON.stringify(found) === JSON.stringify(wanted), JSON.stringify(found));
}

function roleUpdate(nodes) {
  const words = [nodes.length, ...nodes.flatMap(([id, parent, role, flags]) => [id, parent, id, role, flags, 0, 0, 10, 10, 0, 0, 0])];
  return [...new Uint8Array(Int32Array.from(words).buffer)];
}

async function roleChangeScenario(jui, label) {
  const [busy, shortened] = [1 << 12, 1 << 24];
  const updates = JSON.stringify([roleUpdate([[911, 0, 3, busy], [912, 911, 3, 0], [913, 0, 3, busy], [914, 0, 3, busy], [915, 0, 6, 0]]),
    roleUpdate([[911, 0, 31, 0], [913, 0, 6, 0], [914, 0, 1, 0], [915, 0, 6, shortened]])]);
  const found = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    const a11y = createA11y(canvas, () => {}, { element: document.createElement('textarea') });
    ${updates}.forEach((bytes) => a11y.apply(new Uint8Array(bytes)));
    const node = (id) => document.getElementById('jui-node-' + id);
    const found = [node(911).getAttribute('role'), node(912).parentElement === node(911), node(913).getAttribute('role'),
      node(913).getAttribute('contenteditable'), node(914).tagName, node(914).getAttribute('role'), document.querySelectorAll('[data-id="911"]').length,
      node(915).getAttribute('contenteditable')];
    a11y.destroy();
    canvas.remove();
    return JSON.stringify(found);
  })`));
  const wanted = ['combobox', true, 'textbox', 'plaintext-only', 'SPAN', null, 1, null];
  check(`${label}: a busy placeholder that turns into its real role takes that role, tag and editability, keeping its children; a textbox whose text was shortened is not editable`,
    JSON.stringify(found) === JSON.stringify(wanted), JSON.stringify(found));
}

function namedUpdate(nodes) {
  const words = [nodes.length];
  const padded = (text) => {
    const bytes = new Uint8Array(Math.ceil(text.length / 4) * 4);
    bytes.set(new TextEncoder().encode(text));
    return new Int32Array(bytes.buffer);
  };
  for (const [id, parent, role, flags, name, value = '', position = []] of nodes) {
    words.push(id, parent, id, role, flags, 0, 0, 10, 10, name.length, value.length, 0, ...position, ...padded(name), ...padded(value));
  }
  return [...new Uint8Array(Int32Array.from(words).buffer)];
}

async function namesBesideChildrenScenario(jui, label) {
  const [alert, status, button, icon, removed] = [11, 10, 2, 3, 1 << 14];
  const first = [[931, 0, alert, 0, 'Card declined'], [932, 931, button, 0, 'Retry'], [933, 0, status, 0, 'Sent'], [934, 0, button, 0, 'Favourite'], [935, 934, icon, 0, 'Star']];
  const second = [[931, 0, alert, 0, 'Card expired'], [933, 0, status, 0, 'Printed'], [934, 0, button, 0, 'Remove']];
  const updates = JSON.stringify([first, second, [[932, 931, button, removed, ''], [935, 934, icon, removed, '']]].map(namedUpdate));
  const found = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    const a11y = createA11y(canvas, () => {}, { element: document.createElement('textarea') });
    const read = (id) => { const { textContent, ariaLabel } = document.getElementById('jui-node-' + id); return [textContent, ariaLabel]; };
    const found = ${updates}.map((bytes) => { a11y.apply(new Uint8Array(bytes)); return [931, 933, 934].map(read); });
    a11y.destroy();
    canvas.remove();
    return JSON.stringify(found);
  })`));
  const wanted = [[['Card declinedRetry', null], ['Sent', null], ['', 'Favourite']], [['Card expiredRetry', null], ['Printed', null], ['', 'Remove']],
    [['Card expired', null], ['Printed', null], ['Remove', null]]];
  check(`${label}: a message that changes beside its buttons is written again, and a button with children carries its name once, as its label`,
    JSON.stringify(found) === JSON.stringify(wanted), JSON.stringify(found));
}

async function listItemScenario(jui, label) {
  const [item, button, positioned, removed] = [8, 2, 1 << 21, 1 << 14];
  const updates = JSON.stringify([[[951, 0, item, positioned, 'Pay', '', [2, 3, 0, 0, 0]], [952, 0, item, 0, 'Latte'], [953, 952, button, 0, 'Remove one'], [954, 0, item, 0, '']],
    [[953, 952, button, removed, '']]].map(namedUpdate));
  const found = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    const a11y = createA11y(canvas, () => {}, { element: document.createElement('textarea') });
    const read = (id) => { const { role, textContent, ariaLabel, ariaPosInSet, ariaSetSize } = document.getElementById('jui-node-' + id); return [role, textContent, ariaLabel, ariaPosInSet, ariaSetSize]; };
    const found = ${updates}.map((bytes) => { a11y.apply(new Uint8Array(bytes)); return [951, 952, 954].map(read); });
    a11y.destroy();
    canvas.remove();
    return JSON.stringify(found);
  })`));
  const [step, empty] = [['listitem', 'Pay', null, '2', '3'], ['listitem', '', null, null, null]];
  const wanted = [[step, ['listitem', 'Remove one', 'Latte', null, null], empty], [step, ['listitem', 'Latte', null, null, null], empty]];
  check(`${label}: a list item without children has its name as text and no label, beside its place; one with children has it once, as its label`,
    JSON.stringify(found) === JSON.stringify(wanted), JSON.stringify(found));
}

async function groupLabelScenario(jui, label) {
  const group = 3;
  const updates = JSON.stringify(namedUpdate([[941, 0, group, 0, 'Pages'], [942, 0, group, 0, '', '2 of 3'], [943, 0, group, 0, 'Paid', '12']]));
  const found = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    const a11y = createA11y(canvas, () => {}, { element: document.createElement('textarea') });
    a11y.apply(new Uint8Array(${updates}));
    const found = [941, 942, 943].map((id) => ['aria-label', 'aria-valuetext'].map((name) => document.getElementById('jui-node-' + id).getAttribute(name)));
    a11y.destroy();
    canvas.remove();
    return JSON.stringify(found);
  })`));
  const wanted = [['Pages', null], ['2 of 3', '2 of 3'], ['Paid 12', '12']];
  check(`${label}: a group is labelled with its name, its value or both, since no reader says a group's value`, JSON.stringify(found) === JSON.stringify(wanted), JSON.stringify(found));
}

// The names are Chrome's own, from the tree that a screen reader gets.
async function pressedNamesScenario(jui, label) {
  const [text, button, group, list, item, focusable] = [1, 2, 3, 7, 8, 1 << 8];
  const steps = [[[961, 0, button, 0, ''], [962, 961, group, 0, ''], [963, 962, group, 0, ''], [964, 963, text, 0, 'Sat 16'], [965, 962, text, 0, '21:30'],
    [966, 0, list, 0, 'Nights'], [967, 966, item, focusable, 'Entry list']], [[963, 962, group, 0, 'Date']], [[963, 962, group, 0, '']]].map(namedUpdate);
  await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    window.pressedNames = { canvas, a11y: createA11y(canvas, () => {}, { element: document.createElement('textarea') }) };
  })`);
  const found = [];
  for (const update of steps) {
    const roles = await page(jui, `(window.pressedNames.a11y.apply(new Uint8Array(${JSON.stringify(update)})), JSON.stringify([962, 963].map((id) => document.getElementById('jui-node-' + id).role)))`);
    const names = (await axNodes(jui)).filter(({ role, name }) => ['button', 'listitem'].includes(role) && /Sat 16|21:30|Entry list/.test(name)).map(({ name }) => name);
    found.push([names, JSON.parse(roles)]);
  }
  await page(jui, '(window.pressedNames.a11y.destroy(), window.pressedNames.canvas.remove(), delete window.pressedNames)');
  const [plain, named] = [[['Sat 16 21:30', 'Entry list'], [null, null]], [['Date 21:30', 'Entry list'], [null, 'group']]];
  check(`${label}: a button is named by the words inside it, through what only holds them together, and a list item that can be pressed by its own`,
    JSON.stringify(found) === JSON.stringify([plain, named, plain]), JSON.stringify(found));
}

// A value that Chrome's tree does not take from `aria-valuetext` is in the name, or is the text of a field.
async function saidValuesScenario(jui, label) {
  const [button, combobox, date, alert, focusable] = [2, 31, 26, 11, 1 << 8];
  const update = JSON.stringify(namedUpdate([[971, 0, button, focusable, 'Stay', '24 to 27 December'], [972, 0, combobox, focusable, 'Size', 'Large'],
    [973, 0, date, focusable, 'Date', '24.12.2026'], [974, 0, alert, focusable, 'Card declined']]));
  await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    window.saidValues = { canvas, a11y: createA11y(canvas, () => {}, { element: document.createElement('textarea') }) };
    window.saidValues.a11y.apply(new Uint8Array(${update}));
  })`);
  const { result } = await jui.session.send('Accessibility.getFullAXTree');
  const elements = result.nodes.filter(({ role }) => !/Text/.test(role?.value));
  const found = elements.map(({ name, value }) => [name?.value, value?.value]).filter(([name]) => /^(Stay|Size|Date|Card)/.test(name));
  await page(jui, '(window.saidValues.a11y.destroy(), window.saidValues.canvas.remove(), delete window.saidValues)');
  const wanted = [['Stay 24 to 27 December', undefined], ['Size', 'Large'], ['Date', '24.12.2026'], ['Card declined', undefined]];
  check(`${label}: the value of a button is in its name, that of a field its text, and an alert with the focus has a name`, wanted.every(([name, value]) => found.some((each) => each[0] === name && each[1] === value)),
    JSON.stringify(found));
}

// The part Modal is the button that opens it and the parent of its dialog.
async function openedDialogScenario(jui, label) {
  const [text, button, dialog, focusable] = [1, 2, 12, 1 << 8];
  const opened = namedUpdate([[971, 0, button, 0, ''], [972, 971, button, focusable, ''], [973, 972, text, 0, 'Open it'], [974, 971, dialog, 0, 'Ask first'], [975, 974, text, 0, 'Long words'], [976, 974, button, focusable, 'Fine'],
    [977, 0, text, 0, 'Tail']]);
  await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    window.openedDialog = { canvas, a11y: createA11y(canvas, () => {}, { element: document.createElement('textarea') }) };
  })`);
  const parents = await page(jui, `(window.openedDialog.a11y.apply(new Uint8Array(${JSON.stringify(opened)})), JSON.stringify([...[974, 975, 976].map((id) => document.getElementById('jui-node-' + id).parentElement.id), document.getElementById('jui-node-974').previousElementSibling.textContent]))`);
  const names = (await axNodes(jui)).filter(({ role, name }) => ['button', 'dialog'].includes(role) && /Open it|Ask first|Fine/.test(name)).map(({ role, name }) => `${role} ${name}`).sort();
  await page(jui, '(window.openedDialog.a11y.destroy(), window.openedDialog.canvas.remove(), delete window.openedDialog)');
  const found = JSON.stringify([JSON.parse(parents), names]);
  check(`${label}: a button that opened a dialog keeps its own name, and the dialog stands after the page with its words and buttons`,
    found === JSON.stringify([['', 'jui-node-974', 'jui-node-974', 'Tail'], ['button Fine', 'button Open it', 'button Open it', 'dialog Ask first']]), found);
}

async function shortenedFieldScenario(jui, label) {
  const [focusable, shortened] = [1 << 8, 1 << 24];
  const updates = JSON.stringify([focusable | shortened, focusable].map((flags) => roleUpdate([[921, 0, 6, flags]])));
  const found = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const canvas = document.body.appendChild(document.createElement('canvas'));
    canvas.tabIndex = 0;
    const [sent, values, holder] = [[], [], document.activeElement];
    const a11y = createA11y(canvas, (...record) => sent.push(record), { element: document.createElement('textarea') }, (...value) => values.push(value));
    const found = ${updates}.map((bytes) => {
      a11y.apply(new Uint8Array(bytes));
      const field = document.getElementById('jui-node-921');
      canvas.blur();
      field.focus();
      const focused = [field, canvas].indexOf(document.activeElement);
      document.execCommand('insertText', false, 'x');
      return [focused, sent.splice(0), values.splice(0)];
    });
    a11y.destroy();
    canvas.remove();
    holder.focus();
    return JSON.stringify(found);
  })`));
  const wanted = [[1, [[921, 1, 0]], []], [0, [[921, 1, 0]], [[921, 'x']]]];
  check(`${label}: a text box with a shortened value hands its focus to the canvas and sends no value; a whole one keeps the focus and sends what is typed`,
    JSON.stringify(found) === JSON.stringify(wanted), JSON.stringify(found));
}

async function closeWatcherScenario(jui, label) {
  const [dialog, menu, menuItem, button, removed, expanded, hasExpanded] = [12, 16, 17, 2, 1 << 14, 1 << 3, 1 << 4];
  const encode = (nodes) => JSON.stringify(roleUpdate(nodes));
  const result = JSON.parse(await page(jui, `import('./js/a11y.js').then(({ createA11y }) => {
    const saved = window.CloseWatcher;
    const live = [];
    const sent = [];
    class FakeWatcher {
      constructor() { this.destroyed = false; live.push(this); }
      destroy() { this.destroyed = true; }
      back() { this.destroyed = true; this.onclose(); }
    }
    const active = () => live.filter((watcher) => !watcher.destroyed);
    window.CloseWatcher = FakeWatcher;
    const canvas = document.body.appendChild(document.createElement('canvas'));
    const a11y = createA11y(canvas, (...record) => sent.push(record), { element: document.createElement('textarea') });
    const apply = (bytes) => a11y.apply(new Uint8Array(bytes));
    const url = location.href;
    const len = history.length;

    // Single dialog opened and closed by Back; history and URL stay unchanged.
    apply(${encode([[981, 0, dialog, 0]])});
    const openCount = active().length;
    const historyOpen = [history.length === len, location.href === url];
    active()[0].back();
    const backSent = sent.splice(0);
    apply(${encode([[981, 0, dialog, removed]])});
    const afterBack = [active().length, history.length === len, location.href === url];

    // Closed by its own button (no Back): watcher is destroyed.
    apply(${encode([[981, 0, dialog, 0]])});
    apply(${encode([[981, 0, dialog, removed]])});
    const afterButton = [active().length, history.length === len, location.href === url];

    // Two dialogs, second opened after first with a smaller id: opening order, not tree order.
    apply(${encode([[982, 0, dialog, 0]])});
    apply(${encode([[980, 0, dialog, 0]])});
    active()[0].back();
    const firstOfTwo = sent.splice(0);
    apply(${encode([[980, 0, dialog, removed]])});
    active()[0].back();
    const secondOfTwo = sent.splice(0);
    apply(${encode([[982, 0, dialog, removed]])});
    const afterTwo = active().length;

    // Same dialog opened, closed with Back and opened again, three times.
    const thrice = [];
    for (let round = 0; round < 3; round++) {
      apply(${encode([[981, 0, dialog, 0]])});
      active()[0].back();
      thrice.push(sent.splice(0));
      apply(${encode([[981, 0, dialog, removed]])});
    }

    // Menu (with a menuitem child) opened inside dialog, then closed menu alone leaves no watcher.
    apply(${encode([[983, 0, dialog, 0]])});
    apply(${encode([[984, 983, menu, hasExpanded]])});
    apply(${encode([[984, 983, menu, hasExpanded | expanded], [988, 984, menuItem, 0]])});
    active()[0].back();
    const menuBack = sent.splice(0);
    apply(${encode([[984, 983, menu, hasExpanded], [988, 984, menuItem, removed]])});
    active()[0].back();
    const dialogAfterMenu = sent.splice(0);
    apply(${encode([[983, 0, dialog, removed]])});
    const closedMenuAlone = active().length;
    apply(${encode([[984, 0, menu, removed]])});

    // Opener-button menu with a menuitem child: Back sends Escape to the item; without items no watcher.
    apply(${encode([[985, 0, dialog, 0], [986, 985, menu, 0], [987, 986, button, 0]])});
    apply(${encode([[995, 986, menuItem, 0]])});
    active()[0].back();
    const openerMenuBack = sent.splice(0);
    apply(${encode([[995, 986, menuItem, removed]])});
    apply(${encode([[985, 0, dialog, removed]])});
    apply(${encode([[986, 0, menu, 0], [987, 986, button, 0]])});
    const closedOpenerAlone = active().length;
    apply(${encode([[986, 0, menu, removed]])});

    // A dialog that stays open after Back re-arms the watcher for the next Back.
    apply(${encode([[993, 0, dialog, 0]])});
    active()[0].back();
    active()[0].back();
    const stayedOpen = sent.splice(0);
    apply(${encode([[993, 0, dialog, removed]])});
    const afterOpener = active().length;

    // Parent dialog removed while a menu inside it is open: both are pruned and no watcher is left.
    apply(${encode([[991, 0, dialog, 0]])});
    apply(${encode([[992, 991, menu, hasExpanded | expanded], [994, 992, menuItem, 0]])});
    apply(${encode([[991, 0, dialog, removed]])});
    const afterParentRemoved = active().length;

    // Closed watcher cleanup when a11y is destroyed with a dialog open.
    apply(${encode([[989, 0, dialog, 0]])});
    a11y.destroy();
    const afterDestroy = active().length;

    // Without CloseWatcher: opening and closing a dialog works without throwing.
    delete window.CloseWatcher;
    let missingError = '';
    try {
      const a11y2 = createA11y(canvas, () => {}, { element: document.createElement('textarea') });
      a11y2.apply(new Uint8Array(${encode([[990, 0, dialog, 0]])}));
      a11y2.apply(new Uint8Array(${encode([[990, 0, dialog, removed]])}));
      a11y2.destroy();
    } catch (error) { missingError = String(error); }
    window.CloseWatcher = saved;
    canvas.remove();
    return JSON.stringify({ openCount, historyOpen, backSent, afterBack, afterButton, firstOfTwo, secondOfTwo, afterTwo, thrice, menuBack, dialogAfterMenu, closedMenuAlone, openerMenuBack, closedOpenerAlone, stayedOpen, afterOpener, afterParentRemoved, afterDestroy, missingError });
  })`));
  const expected = {
    openCount: 1, historyOpen: [true, true], backSent: [[981, 6, 0]], afterBack: [0, true, true], afterButton: [0, true, true],
    firstOfTwo: [[980, 6, 0]], secondOfTwo: [[982, 6, 0]], afterTwo: 0, thrice: [[[981, 6, 0]], [[981, 6, 0]], [[981, 6, 0]]],
    menuBack: [[988, 6, 0]], dialogAfterMenu: [[983, 6, 0]], closedMenuAlone: 0, openerMenuBack: [[995, 6, 0]], closedOpenerAlone: 0, stayedOpen: [[993, 6, 0], [993, 6, 0]], afterOpener: 0, afterParentRemoved: 0, afterDestroy: 0, missingError: '',
  };
  check(`${label}: CloseWatcher sends one Escape to the topmost open dialog or menuitem in opening order, leaves history unchanged and handles missing CloseWatcher`,
    JSON.stringify(result) === JSON.stringify(expected), JSON.stringify(result));
}

async function run(jui, base, query, label, withText) {
  await open(jui, `${base}/index.html?debug&adapter=swiftshader&core=stub.wasm${query}`, label);
  const adapter = JSON.parse(await page(jui, 'jui.debug({command:"adapter"}).then(r=>JSON.stringify(r.adapter))'));
  check(`${label}: the adapter is SwiftShader`, adapter && adapter.architecture === 'swiftshader', JSON.stringify(adapter));
  await scenePixels(jui, label, true);
  await pointerScenario(jui, label);
  if (withText) await textScenario(jui, label);
  if (withText) await preferencesScenario(jui, label);
  if (withText) await a11yScenario(jui, label);
  if (withText) await hostCallsScenario(jui, label);
  if (withText) await rowsScenario(jui, label);
  if (withText) await namesBesideChildrenScenario(jui, label);
  if (withText) await groupLabelScenario(jui, label);
  if (withText) await pressedNamesScenario(jui, label);
  if (withText) await saidValuesScenario(jui, label);
  if (withText) await openedDialogScenario(jui, label);
  if (withText) await listItemScenario(jui, label);
  if (withText) await shortenedFieldScenario(jui, label);
  if (withText) await roleChangeScenario(jui, label);
  if (withText) await closeWatcherScenario(jui, label);
  await themeScenario(jui, label);
  await scenePixels(jui, `${label} dark`, false);
}

async function streamScenario(jui, base, server) {
  const batch = new RecordBatch(16384);
  for (let index = 0; index < 200; index++) batch.text(index, textPhase.commit, 1, 1, 'q');
  await writeFile(join(stage, 'records.bin'), batch.take());
  await open(jui, `${base}/index.html?debug&adapter=swiftshader&core=stub.wasm&stream=records.bin&replay=replay-sink&recording=stub.wasm`, 'record stream');
  const counted = await waitStat(jui, stat.committed, (value) => value >= 200, 'records from the protocol worker');
  check('record stream: 200 records cross the protocol worker and the channel whole', counted[stat.committed] === 200 && counted[stat.text] === 200, JSON.stringify(counted));
  const replay = JSON.parse(await page(jui, 'jui.uploadReplay().then(r=>JSON.stringify(r))'));
  check('record stream: a replay upload of a core without a ring answers reason off', replay.type === 'replay' && replay.reason === 'off' && !replay.ring,
    JSON.stringify(replay));
  const manifest = JSON.parse(await readFile(join(stage, 'catalogs', 'manifest.json'), 'utf8'));
  const request = server.requests.find((url) => url.startsWith('/coi/records.bin?'));
  const advertised = request && JSON.parse(new URL(request, base).searchParams.get('a2uiRendererCapabilities'));
  check('record stream: the stream request advertises the release\'s catalogs (a2uiRendererCapabilities)',
    advertised && JSON.stringify(advertised['1.0'].supportedCatalogIds) === JSON.stringify(manifest.supportedCatalogIds), String(request));
}

async function advertisedExtensions(jui, base, server) {
  await writeFile(join(stage, 'agent.jsonl'), '{"version":"1.0","createSurface":{"surfaceId":"s","catalogId":"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json"}}\n');
  const asked = new Promise((resolve) => { server.before = (url) => { if (url === '/coi/agent.jsonl') resolve(server.requests.find((each) => each.startsWith(`${url}?`))); }; });
  await open(jui, `${base}/index.html?debug&adapter=swiftshader&core=stub.wasm&protocol=protocol.wasm&stream=agent.jsonl`, 'protocol stream');
  const manifest = JSON.parse(await readFile(join(stage, 'catalogs', 'manifest.json'), 'utf8'));
  const request = await asked;
  const advertised = request && JSON.parse(new URL(request, base).searchParams.get('a2uiRendererCapabilities'));
  check('protocol stream: the request advertises the protocol wasm\'s capabilities (proto_capabilities) with the release\'s catalogs',
    advertised && JSON.stringify(advertised['1.0'].supportedCatalogIds) === JSON.stringify(manifest.supportedCatalogIds)
      && advertised.org_simplesoftware_jui_limits?.messageDepth > 0 && Array.isArray(advertised.org_simplesoftware_jui_basic?.TextField),
    String(request));
}

async function demoPage(jui, base) {
  await jui.session.send('Page.navigate', { url: `${base}/index.html?debug&adapter=swiftshader` });
  await until(jui.session, 'window.juiReady ? "x" : null', 'page');
  await page(jui, 'window.juiReady.then(() => true)');
  await arrives(jui.session, jui.clock, `${told('fonts')} || ${told('error')}`);
  const errors = JSON.parse(await page(jui, 'JSON.stringify(window.juiMessages.filter(m => m.type === "error" || m.type === "rejected"))'));
  check('demo page: no error or rejected record', errors.length === 0, JSON.stringify(errors));
  const fonts = JSON.parse(await page(jui, 'JSON.stringify(window.juiMessages.find(m => m.type === "fonts").results)'));
  check('demo page: the real core, in its window of the shared memory, commits every font chunk of the theme',
    fonts.length > 0 && fonts.every((entry) => entry.status === 0), JSON.stringify(fonts));
  const memory = JSON.parse(await page(jui, 'jui.debug({command:"memory"}).then(r=>JSON.stringify(r))'));
  const manifest = JSON.parse(await readFile(join(stage, 'catalogs', 'manifest.json'), 'utf8'));
  check('demo page: the core runs on the shared memory and table of the release layout', memory.imported === true
    && memory.bytes === manifest.layout.memoryPages * 65536 && memory.tableSlots === manifest.layout.tableSlots, JSON.stringify(memory));
}

// Runs in the page and in a worker. A browser shows WebGPU, the clipboard and more only to a page of a secure address, so an empty page is not enough.
function namesOfTheBrowser() {
  const seen = new Set();
  const add = (object) => {
    for (let current = object; current; current = Object.getPrototypeOf(current)) for (const name of Object.getOwnPropertyNames(current)) seen.add(name);
  };
  add(globalThis);
  for (const name of Object.getOwnPropertyNames(globalThis)) {
    let value;
    try { value = globalThis[name]; } catch { continue; }
    if (typeof value === 'function' && value.prototype) add(value.prototype);
    if (value && typeof value === 'object') add(value);
  }
  if (globalThis.document) add(document.body.style);
  return [...seen];
}

// It comes before the test's clock, whose names are none of the browser's.
async function ownNamesScenario(session, base) {
  await session.send('Page.navigate', { url: `${base}/index.html?debug&adapter=swiftshader&core=stub.wasm` });
  await until(session, 'window.juiReady ? "x" : null', 'page');
  await until(session, 'window.juiReady.then(() => true)', 'jui');
  const names = readFileSync(new URL('../js/own_names.txt', import.meta.url), 'utf8').split('\n').filter(Boolean).map((line) => line.split(' ')[0]);
  const inWorker = JSON.stringify(`postMessage((${namesOfTheBrowser})())`);
  const places = {
    'a page': `JSON.stringify((${namesOfTheBrowser})())`,
    'a worker': `new Promise((resolve, reject) => {
      const worker = new Worker(URL.createObjectURL(new Blob([${inWorker}])));
      worker.onmessage = ({ data }) => { worker.terminate(); resolve(JSON.stringify(data)); };
      worker.onerror = ({ message }) => reject(new Error(message));
    })`,
  };
  for (const [place, expression] of Object.entries(places)) {
    const seen = new Set(JSON.parse(await evaluate(session, expression)));
    const missed = ['requestAdapter', 'mapAsync', 'onSubmittedWorkDone', 'postMessage'].filter((name) => !seen.has(name));
    check(`the names of the browser in ${place} are all seen`, missed.length === 0, missed.join(', '));
    const clashes = names.filter((name) => seen.has(name));
    check(`no name in own_names.txt belongs to an interface or style of ${place}`, names.length > 0 && clashes.length === 0, clashes.join(', '));
  }
}

async function main() {
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 640, height: 400, deviceScaleFactor: 1, mobile: false });
    const origin = `http://127.0.0.1:${server.address().port}`;
    await ownNamesScenario(session, `${origin}/plain`);
    const jui = { session, clock: await installClock(session, { ownFrames: true }) };
    await run(jui, `${origin}/plain`, '', 'transfer channel', true);
    await fixedSchemeScenario(jui, `${origin}/plain`, 'transfer channel');
    await run(jui, `${origin}/coi`, '', 'ring channel', false);
    await streamScenario(jui, `${origin}/coi`, server);
    await advertisedExtensions(jui, `${origin}/coi`, server);
    await demoPage(jui, `${origin}/coi`);
    check('ring channel page is cross-origin isolated', (await page(jui, 'window.jui.shared')) === true);
    await run(jui, `${origin}/plain`, '&render=main', 'render on the main thread', false);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  console.log(`${version}\n${results.join('\n')}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
