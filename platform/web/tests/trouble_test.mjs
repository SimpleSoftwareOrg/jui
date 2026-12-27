// The web page in trouble. A person does the same things on a host's page once with all well and once in each trouble; what the agent got,
// what the fields hold, after each thing and at the end, and the last picture must be those of the quiet run. The troubles: every file refused
// once; no animation frame for 2 s around each thing (page and worker); the graphics device lost before each thing; the render worker's
// answers 300 ms late; the agent's line cut before the person starts, and the page sent again. The pages are hosts' (scenarios/hosts).
// A difference that is known stands in `known` with its issue; an entry that excuses nothing in a run that played it fails.
// Three plays go side by side (the plays mostly wait), each with its own server, profile and browser; they are judged when all are in.
// Usage: node trouble_test.mjs ROOT STAGE PROFILE ICD   (TROUBLES=a,b PAGES=x,y choose, SIDE=n plays side by side)
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { basename, join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { inflateSync } from 'node:zlib';
import { evaluate, launch, serve, until } from './browser.mjs';
import { coreFault, coreFiles, coreOf } from './live/core_file.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const pages = (process.env.PAGES || 'factory_start_form,factory_overview,posting_keys').split(',');
const troubles = (process.env.TROUBLES || 'quiet,refused,noframe,lost,late,cut').split(',');
const side = Number(process.env.SIDE || 3);
const gap = 2000;
const lateMs = 300;
const frameCount = 'window.juiMessages.filter((message) => message.type === "frame").length';
const core = coreOf(process.env.LIVE_CORE); // the pages set no `replay`, as most hosts
const known = []; // { issue, page, trouble }

// Holds the animation frames of the page or of a worker while it is told to.
const frames = `if (!self.heldFrames) {
  self.heldFrames = [];
  const real = self.requestAnimationFrame?.bind(self);
  if (real) self.requestAnimationFrame = (call) => (self.holding ? self.heldFrames.push(call) : real(call));
  new BroadcastChannel('trouble').onmessage = ({ data }) => { self.holding = data; if (!data) self.heldFrames.splice(0).forEach((call) => real(call)); };
}`;
// In the page: the same, the workers started through it, and their answers as late as window.lateBy says.
const inPage = `${frames}
(() => {
  const Native = window.Worker;
  window.lateBy = 0;
  window.Worker = function (url, options) {
    const source = [location.origin + '/plain/trouble/frames.js', String(new URL(url, location.href))].map((each) => 'import ' + JSON.stringify(each) + ';').join('');
    const worker = new Native(URL.createObjectURL(new Blob([source], { type: 'text/javascript' })), options);
    let handler = null;
    worker.addEventListener('message', (event) => { const pass = () => handler?.call(worker, event); window.lateBy ? setTimeout(pass, window.lateBy) : pass(); });
    Object.defineProperty(worker, 'onmessage', { get: () => handler, set: (next) => { handler = next; } });
    return worker;
  };
  window.Worker.prototype = Native.prototype;
})();`;

// The server in front of the stage: it keeps the agent's stream open, takes the actions, and can refuse or cut.
async function front(inner, lines) {
  const state = { refuse: false, down: false, asked: new Set(), posts: [], open: new Set() };
  const server = createServer(async (request, response) => {
    const url = request.url.split('?')[0];
    const byPage = request.headers['sec-fetch-dest'] === 'document'
      || (request.headers['sec-fetch-dest'] === 'script' && !request.headers.referer?.includes('render_host') && !request.headers.referer?.startsWith('blob:'));
    if (state.down) { request.socket.destroy(); return; }
    if (state.refuse && !byPage && request.method === 'GET' && !state.asked.has(url)) { state.asked.add(url); response.writeHead(503); response.end(); return; }
    if (url === '/plain/trouble/stream') {
      response.writeHead(200, { 'content-type': 'application/jsonl', 'cache-control': 'no-store' });
      response.write(lines);
      state.open.add(response);
      response.on('close', () => state.open.delete(response));
      return;
    }
    if (url === '/plain/trouble/actions') {
      const parts = [];
      for await (const part of request) parts.push(part);
      state.posts.push(Buffer.concat(parts).toString());
      response.writeHead(200);
      response.end();
      return;
    }
    const passed = await fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
    response.writeHead(passed.status, Object.fromEntries(['content-type', 'cache-control'].map((name) => [name, passed.headers.get(name) ?? ''])));
    response.end(Buffer.from(await passed.arrayBuffer()));
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  return Object.assign(state, {
    server,
    port: server.address().port,
    cut() { state.down = true; for (const response of state.open) response.socket.destroy(); },
  });
}

const picture = async (session) => (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;

const drawn = (session) => evaluate(session, frameCount);

async function steady(session) {
  let [last, same] = [await picture(session), 0];
  for (let reads = 0; same < 6 && reads < 100; reads++) {
    await sleep(200);
    const next = await picture(session);
    same = next === last ? same + 1 : 0;
    last = next;
  }
  return last;
}

const fieldTexts = `JSON.stringify([...document.querySelectorAll('[data-jui-a11y] [role=textbox]')].map((each) => each.textContent))`;
const boxOf = (role) => `(() => { const found = [...document.querySelectorAll('[data-jui-a11y] [role=${role}]')].map((each) => each.getBoundingClientRect())
  .find((box) => box.width > 0 && box.y > 0 && box.bottom < innerHeight); return found ? [found.x + found.width / 2, found.y + found.height / 2] : null; })()`;

async function tap(session, [x, y]) {
  await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y }] });
  await sleep(60);
  await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
}

async function arrow(session) {
  for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'ArrowLeft', code: 'ArrowLeft', windowsVirtualKeyCode: 37, modifiers: 8 });
}

// What the person does. Each says whether the page had something to do it on.
const gestures = {
  async letters(session) {
    const at = await evaluate(session, boxOf('textbox'));
    if (!at) return false;
    await tap(session, at);
    await sleep(500);
    for (const text of ['a', 'b']) { await session.send('Input.insertText', { text }); await sleep(100); }
    return true;
  },
  async selection(session) {
    if (!await evaluate(session, boxOf('textbox'))) return false;
    await arrow(session);
    await session.send('Input.insertText', { text: 'Z' });
    return true;
  },
  async press(session) {
    const at = await evaluate(session, boxOf('button'));
    if (at) await tap(session, at);
    return Boolean(at);
  },
  async drag(session) {
    const at = (y) => ({ touchPoints: [{ x: 200, y }] });
    await session.send('Input.dispatchTouchEvent', { type: 'touchStart', ...at(700) });
    for (let y = 660; y >= 300; y -= 40) await session.send('Input.dispatchTouchEvent', { type: 'touchMove', ...at(y) });
    await sleep(300);
    await session.send('Input.dispatchTouchEvent', { type: 'touchMove', ...at(300) });
    await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
    return true;
  },
};

const channel = (session, holding) => evaluate(session, `new BroadcastChannel('trouble').postMessage(${holding}); self.holding = ${holding};
  if (!${holding}) self.heldFrames.splice(0).forEach((call) => requestAnimationFrame(call)); true`);

// Around each gesture.
const around = {
  async noframe(session, server, gesture) {
    await channel(session, true);
    const did = await gesture();
    await sleep(gap);
    await channel(session, false);
    return did;
  },
  async lost(session, server, gesture, name) {
    const seen = await drawn(session);
    await evaluate(session, 'jui.debug({ command: "lose" }).then(() => true)');
    // What is pressed before the page is back counts for nothing (#1414), so the person presses when a frame has been drawn again. The
    // browser may show the old picture all the while, and each loss in a row is waited out longer (render_host.js). Typing does not wait.
    if (name === 'press' || name === 'letters') await until(session, `${frameCount} > ${seen} || null`, 30000, 'a frame after the device was lost');
    return gesture();
  },
  // the line goes before the person starts and comes back: what they do then is on the page of the new session
  async cut(session, server, gesture, name) {
    if (name === 'letters') {
      server.cut();
      await sleep(gap);
      server.down = false;
      await sleep(gap);
      await steady(session);
    }
    return gesture();
  },
};

async function play(server, profileDir, trouble) {
  const { chrome, session } = await launch(profileDir, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: inPage });
    server.refuse = trouble === 'refused';
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=trouble/stream&actions=trouble/actions` });
    await until(session, 'window.juiReady?.then(() => true)', 30000, 'the page');
    await until(session, `document.querySelector('[data-jui-a11y] [role=button]') ? true : null`, 60000, 'the content');
    await steady(session);
    if (trouble === 'late') await evaluate(session, `window.lateBy = ${lateMs}`);
    const [done, after] = [[], []];
    for (const [name, gesture] of Object.entries(gestures)) {
      const run = () => gesture(session);
      const did = around[trouble] ? await around[trouble](session, server, run, name) : await run();
      if (did) done.push(name);
      await steady(session);
      after.push(`${name} ${await evaluate(session, fieldTexts)}`);
    }
    await sleep(gap);
    const last = await steady(session);
    const fault = coreFault(core, await evaluate(session, 'window.jui.uploadReplay()'));
    if (fault) throw new Error(fault);
    const fields = await evaluate(session, fieldTexts);
    const actions = server.posts.join('').split('\n').filter(Boolean)
      // without the time, the digest of the picture the person saw (a caret blinks, so two quiet runs differ in it), and the number of the press,
      // which holds the random number of the session
      .map((line) => line.replace(/"timestamp":"[^"]*",?/g, '').replace(/,?"metadata":\{"extensions":\{("org_simplesoftware_jui_(digest|press)":"[0-9a-f-]*",?)*\}\}/, ''));
    const errors = await evaluate(session, `JSON.stringify(window.juiMessages.filter((message) => message.type === 'error' || message.type === 'rejected').map((message) => String(message.error ?? message.type)))`);
    return { done: done.join(' '), after: after.join('; '), fields, actions: JSON.stringify(actions), picture: last, errors };
  } finally {
    chrome.kill('SIGTERM');
  }
}

// How many pixels of two screenshots differ, and the box around them.
function unlike(one, two) {
  const pixels = (data) => {
    const file = Buffer.from(data, 'base64');
    const [width, height, channels] = [file.readUInt32BE(16), file.readUInt32BE(20), file[25] === 6 ? 4 : 3];
    const parts = [];
    for (let at = 8; at < file.length; at += file.readUInt32BE(at) + 12) if (file.toString('latin1', at + 4, at + 8) === 'IDAT') parts.push(file.subarray(at + 8, at + 8 + file.readUInt32BE(at)));
    const raw = inflateSync(Buffer.concat(parts));
    const stride = width * channels;
    const out = Buffer.alloc(stride * height);
    for (let y = 0; y < height; y++) {
      const filter = raw[y * (stride + 1)];
      for (let x = 0; x < stride; x++) {
        const left = x >= channels ? out[y * stride + x - channels] : 0;
        const up = y ? out[(y - 1) * stride + x] : 0;
        const corner = y && x >= channels ? out[(y - 1) * stride + x - channels] : 0;
        const guess = left + up - corner;
        const [byLeft, byUp, byCorner] = [left, up, corner].map((each) => Math.abs(guess - each));
        const near = byLeft <= byUp && byLeft <= byCorner ? left : byUp <= byCorner ? up : corner;
        out[y * stride + x] = raw[y * (stride + 1) + 1 + x] + [0, left, up, (left + up) >> 1, near][filter];
      }
    }
    return { out, width, height, channels };
  };
  const [a, b] = [pixels(one), pixels(two)];
  let [count, most, box] = [0, 0, [a.width, a.height, 0, 0]];
  for (let at = 0; at < a.out.length; at += a.channels) {
    const off = Math.max(...[0, 1, 2].map((each) => Math.abs(a.out[at + each] - b.out[at + each])));
    if (!off) continue;
    const [x, y] = [(at / a.channels) % a.width, Math.floor(at / a.channels / a.width)];
    count++;
    most = Math.max(most, off);
    box = [Math.min(box[0], x), Math.min(box[1], y), Math.max(box[2], x), Math.max(box[3], y)];
  }
  return `${count} pixels by at most ${most}, within ${box.join(' ')}`;
}

// Every play of every page, `side` at a time: what each gave, or what it threw.
async function playAll(inner) {
  const plays = pages.flatMap((page) => {
    const lines = readFileSync(join(root, 'scenarios/hosts', `${page}.jsonl`), 'utf8').split('\n').filter((line) => line.startsWith('{"version"')).join('\n');
    return troubles.map((trouble) => ({ page, trouble, lines: `${lines}\n` }));
  });
  let next = 0;
  await Promise.all(Array.from({ length: side }, async (_, slot) => {
    while (next < plays.length) {
      const each = plays[next++];
      const server = await front(inner, each.lines);
      const started = Date.now();
      try { each.got = await play(server, `${profile}-${slot}`, each.trouble); } catch (error) { each.got = { thrown: error.message.slice(0, 300) }; }
      each.seconds = ((Date.now() - started) / 1000).toFixed(0);
      server.server.closeAllConnections();
      server.server.close();
    }
  }));
  return plays;
}

// Against the quiet play of the same page. True: a finding.
function judge({ page, trouble, got, seconds }, quiet) {
  if (process.env.SHOTS && got.picture) writeFileSync(join(process.env.SHOTS, `${page}-${trouble}.png`), Buffer.from(got.picture, 'base64'));
  // a pixel one step off is the raster's (an atlas filled in another order), not another picture
  const near = (key) => key === 'picture' && got.picture && quiet.picture && / by at most 1,/.test(unlike(got.picture, quiet.picture));
  const differs = ['thrown', 'done', 'after', 'fields', 'actions', 'picture'].filter((key) => got[key] !== quiet[key] && !near(key));
  if (quiet.thrown && !differs.length) differs.push('thrown');
  const excuse = known.find((entry) => entry.page === page && entry.trouble === trouble);
  const excused = excuse && differs.length > 0 && !got.thrown;
  if (excuse && !differs.length) console.log(`FAIL trouble ${page} ${trouble}: fixed: remove the entry of #${excuse.issue} from known`);
  console.log(`${excused ? `known #${excuse.issue}` : differs.length ? 'FAIL' : 'ok  '} trouble ${page} ${trouble} (${seconds} s): ${got.thrown ?? `done ${got.done}`}`);
  if (trouble === 'quiet' && !got.thrown) console.log(`     quiet: fields ${got.fields} actions ${got.actions.slice(0, 300)}`);
  for (const key of differs.filter((each) => each !== 'picture' && each !== 'thrown')) console.log(`     ${key}: ${String(got[key]).slice(0, 300)} | quiet ${String(quiet[key]).slice(0, 300)}`);
  if (differs.includes('picture') && got.picture && quiet.picture) console.log(`     the last picture differs in ${unlike(got.picture, quiet.picture)}`);
  if (got.errors && got.errors !== '[]') console.log(`     errors: ${got.errors.slice(0, 300)}`);
  return Boolean((differs.length && !excused) || (excuse && !differs.length));
}

async function main() {
  process.setMaxListeners(0);
  const inner = await serve(stage);
  mkdirSync(join(stage, 'trouble'), { recursive: true });
  writeFileSync(join(stage, 'trouble/frames.js'), frames);
  const started = Date.now();
  const plays = await playAll(inner);
  // the first trouble of a page is what the others are judged by: quiet, unless TROUBLES leaves it out
  const failures = plays.filter((each) => judge(each, plays.find((first) => first.page === each.page).got)).length;
  console.log(`trouble: ${plays.length} plays, ${side} side by side, on ${coreFiles[core]}, ${failures} failed, ${((Date.now() - started) / 1000).toFixed(0)} s`);
  inner.close();
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
