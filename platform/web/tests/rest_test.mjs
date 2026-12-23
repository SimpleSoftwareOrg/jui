// At rest the browser runs nothing for JUI (#1089): one page with a Button, a TextField and a long list, on the real core, judged by
// rest.mjs after its start, a tap, with the focused field, after typing, after a glide, hidden behind another tab (once from rest, once in
// the middle of a glide) and shown again. Every page is played with the renderer in its worker and on the page, with and without
// cross-origin isolation (shared memory or messages between the threads); JUI_WEBGL=1 plays them on WebGL2. scenario_live.mjs judges the
// rest of every live scenario; this test has the states that no scenario has.
// Then the judge itself: a page or a worker that runs on in one of six ways must be called busy, each time with the reason.
// Usage: node rest_test.mjs ROOT STAGE PROFILE ICD. The last line says how many states and faults were judged.
import { writeFile } from 'node:fs/promises';
import { loadavg } from 'node:os';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';
import { comeToRest, outstanding, stayAtRest, watchedPage } from './rest.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const label = webgl ? 'WebGL2' : 'WebGPU';
const rowCount = 80;
const stateLeast = 300;
const pageLeast = 1000;
const pressed = 150;
const wantedJudged = { states: 32, faults: 6 };
const judged = { states: 0, faults: 0 };
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} rest ${label}: ${name}${ok ? '' : ` ${detail}`}`);
  failures += ok ? 0 : 1;
}

const rows = Array.from({ length: rowCount }, (none, index) => ({ id: `row_${index}`, component: 'Text', text: `Row ${index}` }));
const content = [
  { version: '1.0', createSurface: { surfaceId: 'rest', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'rest', value: { note: '' } } },
  { version: '1.0', updateComponents: { surfaceId: 'rest', components: [
    { id: 'root', component: 'List', children: ['go', 'note', ...rows.map(({ id }) => id)] },
    { id: 'go', component: 'Button', child: 'go_label', action: { event: { name: 'go' } } },
    { id: 'go_label', component: 'Text', text: 'Go' },
    { id: 'note', component: 'TextField', label: 'Note', value: { '@path': '/note' } },
    ...rows,
  ] } },
];

async function rests(session, name, { least = stateLeast, ...state } = {}) {
  const problems = await stayAtRest(session, await comeToRest(session, state), { least, ...state });
  judged.states++;
  check(name, problems.length === 0, problems.join('; '));
}

const touch = (session, type, x, y) => session.send('Input.dispatchTouchEvent', { type, touchPoints: type === 'touchEnd' ? [] : [{ x, y, id: 1 }] });

async function tap(session, role) {
  const [x, y] = await until(session, `(() => { const box = document.querySelector('[role=${role}]')?.getBoundingClientRect(); return box ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()`, 20000, `the ${role}`);
  await touch(session, 'touchStart', x, y);
  await sleep(pressed);
  await touch(session, 'touchEnd');
}

async function fling(session) {
  await touch(session, 'touchStart', 200, 500);
  for (let y = 460; y >= 260; y -= 40) await touch(session, 'touchMove', 200, y);
  await touch(session, 'touchEnd');
}

const drawn = async (session) => (await evaluate(session, 'window.look()')).reduce((sum, each) => sum + (each.drawn ?? 0), 0);

// Something must have been drawn by what was done, or the rest after it says nothing. On a busy machine a short tap can be lost (#1125),
// so what drew nothing in 3 s is told and done again, twice at most.
async function draws(session, name, act) {
  const before = await drawn(session);
  for (let tries = 0; tries < 3; tries++) {
    if (tries) console.log(`note rest ${label}: ${name} drew nothing, done again (#1125)`);
    await act();
    const deadline = Date.now() + 3000;
    while (Date.now() < deadline) {
      if (await drawn(session) > before) return check(`${name} draws`, true);
      await sleep(50);
    }
  }
  return check(`${name} draws`, false, 'after three times');
}

async function hide(session, during) {
  const { result } = await session.send('Target.createTarget', { url: 'about:blank' });
  await session.send('Target.activateTarget', { targetId: result.targetId });
  await until(session, 'document.hidden || null', 10000, `the hidden page ${during}`);
  return result.targetId;
}

async function show(session, targetId) {
  await session.send('Target.closeTarget', { targetId });
  await session.send('Page.bringToFront');
  await until(session, '!document.hidden || null', 10000, 'the page in front again');
}

async function open(session, base, page, path, render) {
  await session.send('Page.navigate', { url: `${base}/${path}/${page}?debug&protocol=protocol.wasm&stream=rest.jsonl&render=${render}${webgl ? '' : '&adapter=swiftshader'}` });
  await started(session, 'window.juiReady ? "x" : null', 20000, 'the page');
  await started(session, 'window.juiReady.then(() => true)', 30000, 'jui');
  await started(session, 'window.juiMessages.some((message) => message.type === "fonts") && window.juiMessages.some((message) => message.type === "streamed") || null', 60000, 'fonts and stream');
  const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter(({ type }) => ["error", "rejected", "protocol-error"].includes(type)))');
  if (errors !== '[]') throw new Error(`the page reports ${errors}`);
}

async function states(session, name) {
  await rests(session, `${name}, started`, { least: pageLeast });
  await draws(session, `${name}, a tap`, () => tap(session, 'button'));
  await rests(session, `${name}, after a tap`);
  await draws(session, `${name}, the focus`, () => tap(session, 'textbox'));
  await rests(session, `${name}, with the field focused`);
  await draws(session, `${name}, typing`, () => session.send('Input.insertText', { text: 'two cups' }));
  await rests(session, `${name}, after typing`);
  await draws(session, `${name}, a fling`, () => fling(session));
  await rests(session, `${name}, after a glide`);
  let other = await hide(session, 'at rest');
  await rests(session, `${name}, hidden`, { hidden: true, least: pageLeast });
  await show(session, other);
  await fling(session);
  other = await hide(session, 'in a glide');
  await rests(session, `${name}, hidden in the middle of a glide`, { hidden: true, least: pageLeast });
  await show(session, other);
  await rests(session, `${name}, shown again`, { least: pageLeast });
}

// Each starts a loop that ends when window.enough is set, and is called busy for its reason.
const inWorker = (body) => `window.loop = new Worker(URL.createObjectURL(new Blob([${JSON.stringify(body)}], { type: 'text/javascript' })), { type: 'module' })`;
const faults = [
  ['a loop of animation frames', '(function again() { if (!window.enough) requestAnimationFrame(again); })()', /page: 1 animation frames to run/],
  ['a chain of timers', '(function again() { if (!window.enough) setTimeout(again, 20); })()', /page: setTimeout of 20 ms to run/],
  ['an interval', 'window.interval = setInterval(() => { if (window.enough) clearInterval(window.interval); }, 50)', /page: setInterval of 50 ms to run/],
  ['a message that answers itself', `(() => { const { port1, port2 } = window.pair = new MessageChannel();
    for (const port of [port1, port2]) port.onmessage = () => { if (!window.enough) port.postMessage('again'); };
    port1.postMessage('first'); })()`, /page: messages sent \d+ then \d+/],
  ['an observer that resizes what it observes', `(() => { const box = document.body.appendChild(document.createElement('div')); box.style.cssText = 'position:fixed;width:10px;height:10px;left:-99px';
    let wide = 10; new ResizeObserver(() => { if (!window.enough) box.style.width = (wide ^= 1) + 'px'; }).observe(box); })()`, /page: resize events \d+ then \d+/],
  ['a chain of timers in a worker', inWorker('const again = () => setTimeout(again, 20); again();'), /worker: setTimeout of 20 ms to run/],
];

async function judges(session) {
  for (const [name, start, reason] of faults) {
    await evaluate(session, `window.enough = false; ${start}; true`);
    await sleep(200);
    const problems = await stayAtRest(session, await comeToRest(session, { limit: 500 }), { least: 200 });
    judged.faults++;
    check(`${name} is called busy`, reason.test(problems.join('; ')), `the judge says: ${problems.join('; ') || 'at rest'}`);
    await evaluate(session, 'window.enough = true; window.loop?.terminate(); true');
    const after = await comeToRest(session);
    check(`${name}, ended: at rest again`, after.problems.length === 0, after.problems.join('; '));
  }
}

// A worker asked right after its start does not listen yet: it must be asked again until it answers. One that never answers is called silent.
const startedNow = (body, patience) => `(async () => {
  const loop = new Worker(URL.createObjectURL(new Blob([${JSON.stringify(body)}], { type: 'text/javascript' })), { type: 'module' });
  const threads = await window.look(${patience});
  loop.terminate();
  return threads;
})()`;

async function answers(session) {
  const early = outstanding(await evaluate(session, startedNow('setInterval(() => {}, 50)', 10000))).join('; ');
  check('a worker asked right after its start answers', /worker: setInterval of 50 ms to run/.test(early), `the judge says: ${early || 'at rest'}`);
  const never = outstanding(await evaluate(session, startedNow('for (;;);', 1000))).join('; ');
  check('a worker that never answers is called silent', /thread does not answer/.test(never), `the judge says: ${never || 'at rest'}`);
}

// What had arrived when a page did not start, and whether the browser still gives it frames, so that a start that hangs explains itself. The
// count of the threads says the same of the worker: animation frames asked for that never came.
const arrived = `(async () => JSON.stringify({ hidden: document.hidden,
  frame: await Promise.race([new Promise((resolve) => requestAnimationFrame(() => resolve('comes'))), new Promise((resolve) => setTimeout(() => resolve('does not come'), 2000))]),
  arrived: [...new Set((window.juiMessages ?? []).map(({ source, type, state }) => [source, type, state].filter(Boolean).join(' ')))] }))()`;

async function started(session, expression, milliseconds, what) {
  try {
    await until(session, expression, milliseconds, what);
  } catch (error) {
    const threads = await evaluate(session, 'window.look ? window.look(5000).then((all) => JSON.stringify(all)) : "no count"').catch(String);
    throw new Error(`${error.message}; load ${loadavg()[0].toFixed(0)}; page ${await evaluate(session, arrived).catch(String)}; threads ${threads}`);
  }
}

async function main() {
  await writeFile(join(stage, 'rest.jsonl'), content.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const page = watchedPage(root, stage, 'index.html');
  const server = await serve(stage);
  const base = `http://127.0.0.1:${server.address().port}`;
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 640, deviceScaleFactor: 1, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    for (const path of ['plain', 'coi']) {
      for (const render of ['worker', 'main']) {
        const name = `${path === 'coi' ? 'isolated' : 'not isolated'}, drawn ${render === 'main' ? 'on the page' : 'in the worker'}`;
        await open(session, base, page, path, render);
        check(`${name}: shared memory and place as asked`, await evaluate(session, `window.jui.shared === ${path === 'coi'} && window.jui.inWorker === ${render === 'worker'}`));
        await states(session, name);
      }
    }
    await judges(session);
    await answers(session);
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  check('every state and every fault was judged', Object.entries(wantedJudged).every(([key, count]) => judged[key] === count), JSON.stringify(judged));
  console.log(`rest ${label}: ${judged.states} states and ${judged.faults} faults judged`);
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
