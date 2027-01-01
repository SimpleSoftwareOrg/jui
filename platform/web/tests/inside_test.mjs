// JUI inside somebody else's page (#265): a canvas in the middle of a page three screens long, with a button before and one after it. What
// JUI has no use for is the page's: the wheel, a finger, Tab, Page Down and Space. The rule is the same for each of `pages`: one turn, swipe
// or key changes what JUI shows or moves the page, never both; and after a few of them the page has moved. A dialog that is open keeps Tab.
// tile_test.mjs has the single cases of the wheel and the finger. `known` names what does not hold yet, with its issue: it is played too, and
// is red once it holds.
// The clock, the timers and the frames of JUI are the test's (stepped.mjs); the page scrolls in the browser's own frames, at once and not smoothly.
// Usage: node inside_test.mjs STAGE PROFILE ICD
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, until, webgl } from './browser.mjs';
import { framesUntil, goOnScrolling, open, pass, scrollsAtOnce, settle, swipe, wheel } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const pause = 300; // longer than tile.js waits for the next event of a turn, and a few frames
const above = 700;
const tall = 420;
const start = 550; // where the page stands before each row of acts: the canvas in the middle of the window
const most = 8; // acts until the page has to move
const between = 40;
const turnEvents = 12;
const answerFrames = 1;
const keys = { Tab: 9, 'Page Down': 34, 'Page Up': 33, Space: 32, End: 35, Home: 36, ArrowUp: 38, ArrowRight: 39, ArrowDown: 40 };
const text = (id, words) => ({ id, component: 'Text', text: words });
const lines = (count) => Array.from({ length: count }, (_, index) => `line${index}`);
const rows = (count) => [{ id: 'root', component: 'List', children: lines(count) }, ...lines(count).map((id, index) => text(id, `Line ${index}`))];
const button = (id, words) => [{ id, component: 'Button', child: `${id}_label`, action: { event: { name: id } } }, text(`${id}_label`, words)];
const pages = {
  'a List': rows(30),
  'a form': [
    { id: 'root', component: 'Column', children: ['name', 'agree', 'level', 'send'] },
    { id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'agree', component: 'CheckBox', label: 'Agree', value: { '@path': '/agree' } },
    { id: 'level', component: 'Slider', value: { '@path': '/level' }, max: 100, '@accessibility': { label: 'Level' } },
    ...button('send', 'Send'),
  ],
  'a page that fits': [{ id: 'root', component: 'Column', children: ['one', 'two'] }, text('one', 'One'), text('two', 'Two')],
  'an open dialog': [
    { id: 'root', component: 'Column', children: ['modal', 'list'] },
    { id: 'modal', component: 'Modal', trigger: 'open', content: 'inside' }, text('open', 'Open'),
    { id: 'inside', component: 'Column', children: ['words', 'yes'] }, text('words', 'Inside'), ...button('yes', 'Yes'),
    { id: 'list', component: 'List', weight: 1, children: lines(30) }, ...rows(30).slice(1),
  ],
};
const known = {};
const html = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><link rel="icon" href="data:,">
<style>body{margin:0;height:2100px}canvas{position:absolute;left:20px;top:${above}px;width:300px;height:${tall}px;touch-action:none}button{position:absolute;left:20px;top:${above - 60}px}#after{top:${above + tall + 30}px}</style>
<button id="before">Before</button><canvas id="screen" tabindex="0"></canvas><button id="after">After</button><script type="module" src="demo.js"></script>`;

let failures = 0;
function check(what, ok, detail = '') {
  const issue = known[what];
  const good = issue ? !ok : ok;
  console.log(`${good ? 'ok  ' : 'FAIL'} inside a page: ${what}${issue ? ` (known, ${issue})` : ''}${good ? '' : `: ${issue ? 'holds now, take its line out of `known`' : detail}`}`);
  failures += good ? 0 : 1;
}

// What JUI shows, as the accessibility mirror has it, measured from the canvas's corner.
const shown = `(() => {
  const corner = document.getElementById('screen').getBoundingClientRect();
  return [...document.querySelectorAll('[data-jui-a11y] *')].filter((each) => !each.children.length).map((each) => {
    const box = each.getBoundingClientRect();
    return [each.textContent, Math.round(box.x - corner.x), Math.round(box.y - corner.y)].join(' ');
  }).sort().join('|');
})()`;

class Inside {
  constructor(session, server, clock) { Object.assign(this, { session, server, clock }); }
  send(method, parameters) { return this.session.send(method, parameters); }
  read(what) { return evaluate(this.session, what); }
  rests() { return goOnScrolling(this.session, this.clock, pause); }
  async state() {
    await this.rests();
    return { page: await this.read('Math.round(scrollY)'), shown: await this.read(shown) };
  }
  async open(name, touch) {
    await this.send('Emulation.setDeviceMetricsOverride', { width: touch ? 390 : 800, height: 700, deviceScaleFactor: 1, mobile: touch });
    await this.send('Emulation.setTouchEmulationEnabled', { enabled: touch, maxTouchPoints: 5 });
    const file = `inside_${Object.keys(pages).indexOf(name)}.jsonl`;
    await open(this.session, this.clock, `http://127.0.0.1:${this.server.address().port}/plain/inside.html?debug&protocol=protocol.wasm&stream=${file}&render=${webgl ? 'auto' : 'worker&adapter=swiftshader'}`);
    await settle(this.clock);
    if (!await this.read(`document.querySelector('[data-jui-a11y]')?.textContent`)) throw new Error(`${name} is not there`);
    if (name === 'an open dialog') {
      await this.read(`[...document.querySelectorAll('[data-jui-a11y] [role=button]')].find((each) => /Open/.test(each.textContent + each.ariaLabel)).click()`);
      if (await framesUntil(this.session, this.clock, `/Inside/.test(document.querySelector('[data-jui-a11y]').textContent)`, answerFrames) === null) throw new Error('the dialog does not open');
    }
    await this.home();
  }
  async home() {
    await this.read(`scrollTo(0, ${start})`);
    await this.rests();
  }
  middle() { return [170, above + tall / 2 - start]; }
  wheel(down) { return wheel(this.session, this.clock, this.middle(), down); }
  swipe(down) {
    const [x, y] = this.middle();
    return swipe(this.session, this.clock, [[x, y - down / 2], [x, y + down / 2]]);
  }
  async press(name, modifiers = 0) {
    const key = { key: name === 'Space' ? ' ' : name.replace(' ', ''), code: name.replace(' ', ''), windowsVirtualKeyCode: keys[name], modifiers };
    await this.send('Input.dispatchKeyEvent', { type: 'keyDown', ...key, ...(name === 'Space' ? { text: ' ' } : {}) });
    await this.send('Input.dispatchKeyEvent', { type: 'keyUp', ...key });
  }
}

// The same act again and again, until the page moves.
async function goes(it, what, act) {
  let before = await it.state();
  for (let i = 1; i <= most; i++) {
    await act();
    const after = await it.state();
    const [moved, changed] = [after.page !== before.page, after.shown !== before.shown];
    if (moved || !changed || i === most) {
      return check(what, moved && !changed, `act ${i}: the page ${moved ? 'moved' : `stands at ${after.page}`}, JUI ${changed ? `changed: ${before.shown}, then ${after.shown}` : 'did nothing'}`);
    }
    before = after;
  }
}

async function byMouse(it, name) {
  const [x, y] = it.middle();
  await it.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
  await goes(it, `${name}: the wheel down`, () => it.wheel(300));
  await it.home();
  await goes(it, `${name}: the wheel up`, () => it.wheel(-300));
  await it.home();
}

async function byKey(it, name) {
  const focus = `document.activeElement.id || document.activeElement.tagName`;
  const walk = async (from, modifiers) => {
    await it.read(`document.getElementById('${from}').focus({ preventScroll: true })`);
    const seen = [];
    while (seen.length < most && !['before', 'after'].includes(seen.at(-1))) {
      await it.press('Tab', modifiers);
      await it.rests();
      seen.push(await it.read(focus));
    }
    return seen;
  };
  if (name === 'an open dialog') {
    const seen = await walk('screen', 0);
    check(`${name}: Tab stays inside`, !seen.includes('before') && !seen.includes('after'), seen.join(' '));
  } else {
    const [on, back] = [await walk('before', 0), await walk('after', 8)];
    check(`${name}: Tab goes through JUI to what stands after it`, on.at(-1) === 'after', on.join(' '));
    check(`${name}: Shift+Tab goes back to what stands before it`, back.at(-1) === 'before', back.join(' '));
  }
  for (const key of ['Page Down', 'Space', 'End', 'ArrowDown', 'Page Up', 'Home', 'ArrowUp']) {
    await it.home();
    await it.read(`document.getElementById('screen').focus({ preventScroll: true })`);
    if (name === 'an open dialog' && key === 'Space') await presses(it, name);
    else await goes(it, `${name}: ${key}`, () => it.press(key));
  }
}

// The walk with Tab has left JUI's focus on the button of the dialog: Space is the button's.
async function presses(it, name) {
  const sent = () => it.read(`juiMessages.filter(({ type, json }) => type === 'action' && /"yes"/.test(json)).length`);
  const [before, already] = [await it.state(), await sent()];
  await it.press('Space');
  const after = await it.state();
  check(`${name}: Space presses the button and leaves the page`, await sent() === already + 1 && after.page === before.page, `${already} presses, then ${await sent()}; the page at ${before.page}, then ${after.page}`);
}

// A slider has a use for every arrow, also at its end.
async function slider(it) {
  await it.home();
  await it.read(`document.querySelector('[data-jui-a11y] [role=slider]').focus({ preventScroll: true })`);
  await it.rests();
  const level = () => it.read(`document.querySelector('[data-jui-a11y] [role=slider]').getAttribute('aria-valuetext')`);
  await it.press('End');
  await it.rests();
  const [before, full] = [await it.state(), await level()];
  for (const key of ['ArrowRight', 'ArrowUp', 'ArrowRight']) await it.press(key);
  const after = await it.state();
  check('an arrow on a slider at its end moves nothing', full === '100' && await level() === full && after.page === before.page && after.shown === before.shown, `${full}, then ${await level()}; the page at ${before.page}, then ${after.page}`);
}

// The keys of this test do move a page: else the lines above would say nothing.
async function control(it) {
  for (const key of ['Page Down', 'Space']) {
    await it.home();
    await it.read(`document.activeElement.blur()`);
    const before = await it.state();
    await it.press(key);
    check(`${key} outside of JUI moves the page`, (await it.state()).page > before.page);
  }
}

// The list grows while a turn of the wheel goes on, after a third of it: the turn keeps its owner, and the next one finds the new lines.
async function grows(it) {
  await it.open('a List', false);
  const [x, y] = it.middle();
  await it.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
  await it.wheel(9000);
  const end = await it.state();
  const streamed = `juiMessages.filter(({ type }) => type === 'streamed').length`;
  const already = await it.read(streamed);
  for (let i = 0; i < turnEvents; i++) {
    if (i === turnEvents / 3) {
      await it.read(`jui.protocol.postMessage({ type: 'stream', url: new URL('inside_more.jsonl', location.href).href, tag: 'more' })`);
      await until(it.session, `${streamed} > ${already}`, 'the new lines');
    }
    await it.wheel(5);
    await pass(it.clock, between);
  }
  const during = await it.state();
  // The new lines may show below the last one, which stays where it was.
  const stands = during.shown.split('|').includes(end.shown.split('|').find((each) => each.startsWith('Line 29 ')));
  check('a list that grows during a turn: JUI and the page do not both move', during.page === end.page || stands, `${end.page}, then ${during.page}; ${end.shown}, then ${during.shown}`);
  await it.home();
  const before = await it.state();
  await it.wheel(200);
  const after = await it.state();
  check('and the next turn moves the list, not the page', after.shown !== before.shown && after.page === before.page, `${before.page}, then ${after.page}`);
}

function write() {
  const stream = (components, first) => [...first, { version: '1.0', updateComponents: { surfaceId: 'main', components } }].map((message) => `${JSON.stringify(message)}\n`).join('');
  const opening = [
    { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
    { version: '1.0', updateDataModel: { surfaceId: 'main', value: { level: 20, name: 'Ada', agree: false } } },
  ];
  Object.values(pages).forEach((components, index) => writeFileSync(join(stage, `inside_${index}.jsonl`), stream(components, opening)));
  writeFileSync(join(stage, 'inside_more.jsonl'), stream(rows(60), []));
  writeFileSync(join(stage, 'inside.html'), html);
}

async function main() {
  write();
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd, scrollsAtOnce);
  const it = new Inside(session, server, await installClock(session, { ownFrames: true }));
  try {
    await session.send('Emulation.setFocusEmulationEnabled', { enabled: true });
    for (const name of Object.keys(pages)) {
      await it.open(name, false);
      await it.read(`document.getElementById('screen').focus({ preventScroll: true })`);
      await goes(it, `${name}: Page Down before any pointer`, () => it.press('Page Down'));
      await it.open(name, false);
      await byMouse(it, name);
      await byKey(it, name);
      if (name === 'a List') await control(it);
      if (name === 'a form') await slider(it);
      await it.open(name, true);
      await goes(it, `${name}: a finger up`, () => it.swipe(-160));
      await it.home();
      await goes(it, `${name}: a finger down`, () => it.swipe(160));
    }
    await grows(it);
    const wrong = session.events.filter(({ method }) => method === 'Runtime.exceptionThrown').length;
    check('no error on any of the pages', wrong === 0, `${wrong}`);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
