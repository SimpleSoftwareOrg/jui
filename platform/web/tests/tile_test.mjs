// A tile in a longer page (#1738, docs/web-driver.md): JUI takes a turn of the wheel or a swipe only where it can still move something that
// way; else it is the page's, as a browser does between an inner scroller and the page. The first event of a turn or a swipe decides for all
// of it: a list that comes to its end keeps what is left, and a turn that began beside the tile goes on in the page when the tile comes under
// the pointer. What the core says is one frame old: a turn too many stays with JUI, but the page never moves while the list still can.
// Usage: node tile_test.mjs STAGE PROFILE ICD
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const wait = 20000;
const pause = 300; // longer than tile.js waits for the next event of a turn, and a few frames
const between = 40;
const oneTurn = 180; // ms between two events: a busy machine may leave more, and then it was no turn
const tries = 10;
const above = 300; // px of page above the tile
const tall = 420;
const start = 200; // where the page stands before each case
const step = 60;
const far = 5000;
const lines = Array.from({ length: 30 }, (_, index) => `line${index}`);
const text = (id, words) => ({ id, component: 'Text', text: words });
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { level: 20, name: 'Ada' } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['note', 'field', 'tags', 'level', 'list'] },
    text('note', 'Note'), { id: 'field', component: 'TextField', label: 'Name', value: { '@path': '/name' } },
    { id: 'tags', component: 'List', direction: 'horizontal', children: lines.map((name) => `tag_${name}`) },
    { id: 'level', component: 'Slider', value: { '@path': '/level' }, max: 100, '@accessibility': { label: 'Level' } },
    { id: 'list', component: 'List', weight: 1, children: lines },
    ...lines.flatMap((name, index) => [text(name, `Line ${index}`), text(`tag_${name}`, `Tag ${index}`)]) ] } },
];
const page = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><link rel="icon" href="data:,">
<style>body{margin:0;height:3000px}canvas{position:absolute;left:20px;top:${above}px;width:300px;height:${tall}px;touch-action:none}</style>
<canvas id="screen" tabindex="0"></canvas><script type="module" src="demo.js"></script>`;
// The canvas in a box, on a page that is shorter than the window: a case makes the page or the box longer while the tile runs.
const short = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><link rel="icon" href="data:,">
<style>body{margin:0;height:600px}#box{position:absolute;left:20px;top:100px;width:300px;height:${tall}px}canvas{display:block;width:300px;height:${tall}px;touch-action:none}</style>
<div id="box"><canvas id="screen" tabindex="0"></canvas><div id="more"></div></div><script type="module" src="demo.js"></script>`;

// The canvas fills an <iframe> from another origin, whose own page has nothing to scroll.
const inner = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><link rel="icon" href="data:,">
<style>html,body{margin:0;height:100%}canvas{display:block;width:100%;height:100%;touch-action:none}</style><canvas id="screen" tabindex="0"></canvas><script type="module" src="demo.js"></script>`;
const outer = `<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1"><link rel="icon" href="data:,">
<style>body{margin:0;height:3000px}iframe{position:absolute;left:20px;top:${above}px;width:300px;height:${tall}px;border:0}</style><iframe></iframe>`;

let failures = 0;
function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} tile: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// A line that is out of view has no element: the first one in view and its place say how far the list is.
const place = (words) => `(() => { const top = document.getElementById('screen').getBoundingClientRect(); const seen = [...document.querySelectorAll('[data-jui-a11y] *')].filter((each) => !each.children.length && /^${words} \\d+$/.test(each.textContent)).map((each) => { const box = each.getBoundingClientRect(); return [each.textContent, Math.round(box.x - top.x), Math.round(box.y - top.y)]; }); return JSON.stringify(seen.sort((a, b) => a[1] - b[1] || a[2] - b[2])[0]); })()`;
const scrolled = 'Math.round(scrollY)';
const boxOf = (what) => `(() => { const found = [...document.querySelectorAll('[data-jui-a11y] *')].find((each) => ${what}); const box = found?.getBoundingClientRect(); return box ? { x: Math.max(box.x, 24), y: box.y, width: box.width, height: box.height } : null; })()`;
const spots = { note: "each.textContent === 'Note'", field: "each.getAttribute('role') === 'textbox'", tags: "/^Tag \\d+$/.test(each.textContent) && !each.children.length", level: "each.getAttribute('role') === 'slider'" };

class Page {
  constructor(session) { this.session = session; }
  async state() {
    await sleep(pause);
    return { page: await evaluate(this.session, scrolled), list: await evaluate(this.session, place('Line')), tags: await evaluate(this.session, place('Tag')), level: await evaluate(this.session, `document.querySelector('[role=slider]').getAttribute('aria-valuetext')`) };
  }
  // The page at its start, and the middle of what the case is about.
  async at(spot) {
    await evaluate(this.session, `scrollTo(0, ${start})`);
    await sleep(100);
    const box = spot === 'list' ? { x: 40, y: above - start + tall - 60, width: 100, height: 0 } : await evaluate(this.session, boxOf(spots[spot]));
    return [spot === 'tags' ? 200 : box.x + Math.min(box.width / 2, 40), box.y + box.height / 2];
  }
  wheel([x, y], down, across = 0) { return this.session.send('Input.dispatchMouseEvent', { type: 'mouseWheel', x, y, deltaX: across, deltaY: down }); }
  // The longest time between two of its events, by the page's own clock.
  async turn(at, down, times) {
    await evaluate(this.session, `window.stamps = []; window.stamp ??= addEventListener('wheel', (event) => stamps.push(event.timeStamp), true) ?? true`);
    for (const amount of Array.isArray(down) ? down : Array(times).fill(down)) { this.wheel(at, amount); await sleep(between); }
    await sleep(pause);
    return evaluate(this.session, 'Math.max(...stamps.slice(1).map((time, index) => time - stamps[index]))');
  }
  hover([x, y]) { return this.session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y }); }
  touch(type, points) { return this.session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y, id: 1 })) }); }
  async swipe([x, y], ...ways) {
    let at = [x, y];
    await this.touch('touchStart', [at]);
    await sleep(between);
    for (const [across, down] of ways) {
      for (let i = 1; i <= 8; i++) { await this.touch('touchMove', [[at[0] + across * i / 8, at[1] + down * i / 8]]); await sleep(16); }
      at = [at[0] + across, at[1] + down];
    }
    await sleep(100); // no flick: the lift comes from a finger that rests
    await this.touch('touchEnd', []);
  }
}

// Against the canvas: the page may have moved in between.
const same = (a, b, ...names) => names.every((name) => a[name] === b[name]);
const told = (a, b) => `${JSON.stringify(a)}, then ${JSON.stringify(b)}`;

async function wheels(it) {
  const run = async (what, spot, act, judge) => {
    const at = await it.at(spot);
    await it.hover(at);
    const before = await it.state();
    await act(at);
    const after = await it.state();
    check(what, judge(before, after), told(before, after));
  };
  const pageOnly = (a, b) => b.page > a.page && same(a, b, 'list', 'tags', 'level');
  const listOnly = (a, b) => b.list !== a.list && same(a, b, 'page');
  // Several events of one turn, from the list's top; `begin` gives the place of the pointer.
  const turn = async (what, begin, down, times, judge) => {
    for (let i = 1; ; i++) {
      await it.wheel(await it.at('list'), -far);
      await sleep(pause);
      const at = await begin();
      await it.hover(at);
      const before = await it.state();
      const gap = await it.turn(at, down, times);
      const after = await it.state();
      if (gap <= oneTurn || i === tries) return check(what, gap <= oneTurn && judge(before, after), `${told(before, after)}, ${Math.round(gap)} ms between two events`);
    }
  };
  // A page whose clock stands at 0, as a scenario sets it: the first event begins a turn there too.
  await run('the first event of a page moves the list, also at time 0', 'list', (at) => evaluate(it.session, `(() => {
    const event = new WheelEvent('wheel', { deltaY: ${step}, clientX: ${at[0]}, clientY: ${at[1]}, bubbles: true, cancelable: true });
    Object.defineProperty(event, 'timeStamp', { value: 0 });
    document.getElementById('screen').dispatchEvent(event);
  })()`), listOnly);
  await run('and back up to its top', 'list', (at) => it.wheel(at, -far), listOnly);
  await run('the wheel over a text moves the page', 'note', (at) => it.wheel(at, step), pageOnly);
  await run('a pointer that goes on from a text to the list begins a turn there', 'note', async (at) => { await it.wheel(at, step); await it.wheel([at[0], 400], step); }, (a, b) => b.page === a.page + step && b.list !== a.list);
  await run('and the list back to its top', 'list', (at) => it.wheel(at, -far), listOnly);
  await run('the wheel over a slider moves the page', 'level', (at) => it.wheel(at, step), pageOnly);
  await run('the wheel over a list moves the list', 'list', (at) => it.wheel(at, step), listOnly);
  await run('and back up', 'list', (at) => it.wheel(at, -step), listOnly);
  await run('up at the top of the list moves the page', 'list', (at) => it.wheel(at, -step), (a, b) => b.page < a.page && same(a, b, 'list'));
  await turn('down and at once up again, before a frame can tell: both are the list\'s', () => it.at('list'), [step, -step, -step], 0, (a, b) => same(a, b, 'page', 'list'));
  await turn('a turn that comes to the end of the list stays there', () => it.at('list'), 200, 12, listOnly);
  await run('the next turn moves the page', 'list', (at) => it.wheel(at, step), pageOnly);
  await run('up from the end moves the list', 'list', (at) => it.wheel(at, -far), listOnly);
  await run('across over a list that goes down is the page\'s', 'list', (at) => it.wheel(at, 0, step), (a, b) => same(a, b, 'list', 'tags'));
  await run('down over a list that goes across moves the page', 'tags', (at) => it.wheel(at, step), pageOnly);
  await run('across over a list that goes across moves it', 'tags', (at) => it.wheel(at, 0, step), (a, b) => b.tags !== a.tags && same(a, b, 'page'));
  const beside = async () => { await evaluate(it.session, 'scrollTo(0, 0)'); return [40, above - 20]; };
  await turn('a turn that began beside the tile stays the page\'s when the list comes under the pointer', beside, 50, 8, (a, b) => b.page === a.page + 400 && same(a, b, 'list', 'tags'));
  await run('an event that nobody can cancel is the page\'s alone', 'list', (at) => evaluate(it.session, `document.getElementById('screen').dispatchEvent(new WheelEvent('wheel', { deltaY: ${step}, clientX: ${at[0]}, clientY: ${at[1]}, bubbles: true, cancelable: false }))`), (a, b) => same(a, b, 'page', 'list'));
}

async function swipes(it) {
  const run = async (what, spot, ways, judge) => {
    const at = await it.at(spot);
    const before = await it.state();
    await it.swipe(at, ...ways);
    const after = await it.state();
    check(what, judge(before, after), told(before, after));
  };
  const pageOnly = (a, b) => b.page !== a.page && same(a, b, 'list', 'tags', 'level');
  const listOnly = (a, b) => b.list !== a.list && same(a, b, 'page', 'tags', 'level');
  await run('a finger up over a text moves the page', 'note', [[0, -80]], pageOnly);
  await run('a finger up over a list moves the list', 'list', [[0, -80]], listOnly);
  await run('a finger down moves it back, with a part that is nobody\'s', 'list', [[0, 160]], listOnly);
  await run('a finger down at the top of the list moves the page', 'list', [[0, 80]], pageOnly);
  await run('a finger that turns round keeps the list', 'list', [[0, -80], [0, 160]], (a, b) => same(a, b, 'page'));
  await run('a finger up over a list that goes across moves the page', 'tags', [[0, -80]], pageOnly);
  await run('a finger across moves that list', 'tags', [[-80, 0]], (a, b) => b.tags !== a.tags && same(a, b, 'page'));
  await run('a slider dragged across and then down keeps the finger', 'level', [[80, 0], [0, 80]], (a, b) => b.level !== a.level && same(a, b, 'page', 'list'));
  await run('a finger up that began on a slider moves the page', 'level', [[0, -80]], pageOnly);
  for (let i = 0; i < 4; i++) await it.swipe(await it.at('list'), [0, -280]);
  await run('a finger at the end of the list moves the page', 'list', [[0, -80]], pageOnly);
  // A finger that stops a glide types nowhere (#1098), and on a busy machine the last swipe may have left one.
  await until(it.session, `!(${atWork}.word & 256) || null`, wait, 'the end of the glide');
  const at = await it.at('field');
  await it.swipe(at);
  await until(it.session, `document.activeElement.className === 'jui-input' || null`, wait, 'the field');
  await run('a finger up over the field that is edited moves the page', 'field', [[0, -80]], pageOnly);
}

// Where nothing around the tile can go the way of the gesture, JUI has all of it, as on a page of its own (a button lets go when the finger
// slides off it). It is asked at each turn: this page begins short and grows.
async function grows(it, how, act) {
  const { session } = it;
  const ways = { down: [0, -80], across: [-80, 0] };
  const style = (page, box) => `document.body.style.cssText = '${page}'; document.getElementById('box').style.cssText = '${box}'; document.getElementById('more').style.height = '${box ? 900 : 0}px'`;
  const cases = [
    ['a page that cannot scroll leaves JUI everything', '', '', 'down', 'JUI'],
    ['the same page, grown since, moves', 'height:3000px', '', 'down', 'page'],
    ['a page that goes down has no use for a way across', 'height:3000px', '', 'across', 'JUI'],
    ['a page that is locked leaves JUI everything', 'height:3000px;overflow:hidden', '', 'down', 'JUI'],
    ['a box that only cuts off leaves JUI everything', '', 'overflow:hidden', 'down', 'JUI'],
    ['a box that scrolls moves', '', 'overflow:auto', 'down', 'box'],
    ['short again, the page leaves JUI everything', '', '', 'down', 'JUI'],
  ];
  await evaluate(session, `window.seen = {}; for (const type of ['wheel', 'touchmove', 'pointercancel']) addEventListener(type, (event) => { seen[type] = event.defaultPrevented; }, { passive: true })`);
  for (const [what, body, box, way, whose] of cases) {
    await evaluate(session, `scrollTo(0, 0); document.getElementById('box').scrollTop = 0`);
    await sleep(pause);
    await evaluate(session, style(body, box));
    await sleep(pause);
    const note = await evaluate(session, boxOf(spots.note));
    const at = [way === 'across' ? 200 : note.x + 20, note.y + note.height / 2];
    await act(at, ways[way], () => evaluate(session, 'seen = {}'));
    await sleep(pause);
    const after = JSON.parse(await evaluate(session, `JSON.stringify({ page: scrollY, box: document.getElementById('box').scrollTop, ...seen })`));
    const taken = after.wheel ?? (after.touchmove && !('pointercancel' in after));
    const moved = after.page > 0 ? 'page' : after.box > 0 ? 'box' : 'JUI';
    check(`${how}: ${what}`, moved === whose && taken === (whose === 'JUI'), JSON.stringify(after));
  }
}

// Until tile.js is there JUI keeps every gesture, so the cases wait for its mark on the canvas.
const atWork = `document.getElementById('screen').tile`;
const ready = (session) => until(session, `${atWork} && ${atWork} !== window.formerTile || null`, wait, 'tile.js');

async function opened(session, server, name, render = webgl ? 'auto' : 'worker') {
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/${name}?debug&protocol=protocol.wasm&stream=tile.jsonl&render=${render}${webgl ? '' : '&adapter=swiftshader'}` });
  await until(session, `/Line 0/.test(document.querySelector('[data-jui-a11y]')?.textContent) || null`, wait, 'the list');
  await sleep(pause);
}

// A site opens and closes tiles: nothing of a stopped one stays behind, and its canvas can be started again where it draws on the main thread.
async function stopped(it) {
  const { session } = it;
  const listeners = async () => {
    const { result } = await session.send('Runtime.evaluate', { expression: 'window' });
    const found = await session.send('DOMDebugger.getEventListeners', { objectId: result.result.objectId });
    return found.result.listeners.filter(({ type }) => type === 'scroll').length;
  };
  const list = await it.at('list');
  await it.hover(list);
  await it.wheel(list, step);
  await sleep(pause);
  const running = await listeners();
  await evaluate(session, 'jui.stop()');
  const left = await listeners();
  check('the page has one listener for a tile that scrolls with it, and none after stop()', running === 1 && left === 0, `${running}, then ${left}`);
  const before = await evaluate(session, scrolled);
  await it.wheel(list, step);
  await sleep(pause);
  const after = await evaluate(session, scrolled);
  check('the wheel over a stopped tile moves the page', after === before + step, `${before}, then ${after}`);
  await evaluate(session, `window.formerTile = ${atWork}; import('./demo.js?again').then(() => juiReady)`);
  await until(session, `/Line 0/.test(document.querySelector('[data-jui-a11y]')?.textContent) || null`, wait, 'the list, started again');
  await ready(session);
  await sleep(pause);
  const again = [];
  for (const spot of ['list', 'note']) {
    const at = await it.at(spot);
    await it.hover(at);
    again.push(await it.state());
    await it.wheel(at, step);
    again.push(await it.state());
  }
  const [a, b, c, d] = again;
  check('a tile started again on its canvas: the wheel moves its list, and over a text the page', b.list !== a.list && same(a, b, 'page') && d.page > c.page && same(c, d, 'list'), `${told(a, b)}; ${told(c, d)}`);
  const wrong = session.events.filter(({ method }) => method === 'Runtime.exceptionThrown').length;
  check('none of it is an error', wrong === 0, `${wrong} exceptions`);
}

// A reload brings the page back to where it stood, maybe before tile.js is there: the mirror stands on the canvas all the same.
async function restored(session, server) {
  let give;
  const held = new Promise((resolve) => { give = resolve; });
  server.before = (url) => (url.endsWith('/tile.js') ? held : null);
  await opened(session, server, 'tile.html');
  await evaluate(session, `scrollTo(0, ${start})`);
  await sleep(pause);
  const offset = `(${boxOf(spots.note)}).y - document.getElementById('screen').getBoundingClientRect().y`;
  const without = await evaluate(session, offset);
  give();
  await ready(session);
  await sleep(pause);
  const first = await evaluate(session, offset);
  await evaluate(session, `scrollTo(0, ${start + step})`);
  await sleep(pause);
  const then = await evaluate(session, offset);
  server.before = null;
  check('a page that scrolled before tile.js came: the mirror stands on the canvas', Math.abs(first - then) < 1, `${without} without the file, ${first} with it, then ${then} from the canvas's top`);
}

// Only the framed page can say that the page around it scrolls (`outerScrolls`): then JUI leaves it what it has no use for itself.
async function framed(session, server, other, how, act) {
  const { port } = other.address();
  const query = `debug&protocol=protocol.wasm&stream=tile.jsonl&render=${webgl ? 'auto' : 'worker&adapter=swiftshader'}`;
  for (const says of [true, false]) {
    session.events.length = 0;
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/outer.html` });
    await until(session, `document.querySelector('iframe') ? true : null`, wait, 'the outer page');
    await evaluate(session, `document.querySelector('iframe').src = 'http://127.0.0.1:${port}/plain/inner.html?${query}${says ? '&outer' : ''}'; scrollTo(0, ${start})`);
    const inside = async (expression) => {
      const context = session.events.filter(({ method, params }) => method === 'Runtime.executionContextCreated' && params.context.origin.endsWith(`:${port}`)).at(-1);
      const reply = context && await session.send('Runtime.evaluate', { contextId: context.params.context.id, expression, awaitPromise: true, returnByValue: true });
      return reply?.result?.result?.value;
    };
    for (const end = Date.now() + wait; !await inside(`/Line 0/.test(document.querySelector('[data-jui-a11y]')?.textContent) && !!${atWork}`) && Date.now() < end;) await sleep(25);
    const state = async () => { await sleep(pause); return { page: await evaluate(session, scrolled), list: await inside(place('Line')) }; };
    const run = async (what, spot, judge) => {
      await evaluate(session, `scrollTo(0, ${start})`);
      const box = await inside(boxOf(spots[spot]));
      const at = spot === 'list' ? [60, above - start + tall - 60] : [20 + box.x + 20, above - start + box.y + box.height / 2];
      const before = await state();
      await act(at);
      const after = await state();
      check(`${how} in a frame${says ? '' : ' that says nothing'}: ${what}`, before.list && judge(before, after), told(before, after));
    };
    await run(`over a text ${says ? 'the outer page moves' : 'JUI keeps it'}`, 'note', (a, b) => same(a, b, 'list') && b.page > a.page === says);
    await run('over a list the list moves', 'list', (a, b) => same(a, b, 'page') && b.list !== a.list);
  }
}

async function main() {
  writeFileSync(join(stage, 'tile.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(stage, 'tile.html'), page);
  writeFileSync(join(stage, 'short.html'), short);
  writeFileSync(join(stage, 'inner.html'), inner);
  writeFileSync(join(stage, 'outer.html'), outer);
  const server = await serve(stage);
  const other = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  const it = new Page(session);
  const loads = () => server.requests.filter((url) => url.includes('/tile.js?') || url.endsWith('/tile.js')).length;
  const action = () => evaluate(session, `document.getElementById('screen').style.touchAction`);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 800, height: 700, deviceScaleFactor: 1, mobile: false });
    await opened(session, server, 'index.html');
    check('a canvas that is the page does not load tile.js', loads() === 0 && await action() === '', `${loads()} requests, ${await action()}`);
    await opened(session, server, 'tile.html');
    await ready(session);
    await wheels(it);
    check('tile.js is asked for once', loads() === 1, `${loads()} requests`);
    await restored(session, server);
    await opened(session, server, 'short.html');
    await ready(session);
    await grows(it, 'wheel', async (at, [across, down], fresh) => { await it.hover(at); await sleep(pause); await fresh(); await it.wheel(at, -down, -across); });
    const turns = async (at, down) => { await it.hover(at); await sleep(pause); await it.wheel(at, down); };
    await framed(session, server, other, 'the wheel', (at) => turns(at, step));
    session.events.length = 0;
    await opened(session, server, 'tile.html', 'main');
    await ready(session);
    await stopped(it);
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 700, deviceScaleFactor: 2, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await opened(session, server, 'tile.html');
    await ready(session);
    await swipes(it);
    await opened(session, server, 'short.html');
    await ready(session);
    await grows(it, 'finger', async (at, way, fresh) => { await fresh(); await it.swipe(at, way); });
    await framed(session, server, other, 'a finger', (at) => it.swipe(at, [0, -80]));
    server.absent = /tile\.js$/;
    session.events.length = 0;
    const asked = loads();
    await opened(session, server, 'tile.html');
    const [at, before] = [await it.at('note'), await it.state()];
    await it.swipe(at, [0, -80]);
    const after = await it.state();
    const wrong = session.events.filter(({ method }) => method === 'Runtime.exceptionThrown').length;
    check('without tile.js every gesture stays with JUI, and the host hears of no error', same(before, after, 'page') && wrong === 0 && loads() > asked && loads() <= asked + 5, `${told(before, after)}; ${wrong} exceptions, ${loads() - asked} requests`);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    other.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
