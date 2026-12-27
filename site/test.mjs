// site/test.mjs SITE PROFILE ICD [RUNNER] [--save FILE]: the built site (site/build.sh) in headless Chrome on SwiftShader, as a phone
// meets it (a 390 x 844 mobile viewport with touch emulation): the till screen opens, a finger taps two of its buttons, then the Save
// session button (#277). The download must be jui-session-<version>-<UTC time>.bin, start with the replay ring header, hold exactly the
// header's entry count of entries, and end with the session's JSON (version, screen, matrix, device, viewport, scale, scroll). No request
// may leave the page while saving. With RUNNER (the native scenario runner) the file converts to a scenario (from_replay.mjs, #278) whose
// native frames have the session's digests from the first on (#379). --save FILE keeps the download (the fixture of tools/scenario/tests/sessions).
// The scenario player plays a scenario of touch with a finger (#677). The meter (?meter=1, #1089) must show a page at rest as 0, and a loop of frames, a timer chain and a frame drawn twice as what they are.
// Without site.js, main.js or its scenario the page says so and offers "Reload", and says when the graphics are given up (#1253).
// It prints the time from navigation to the first frame with content (the first accessibility update of the render side, #668).
import { copyFileSync, mkdirSync, readdirSync, readFileSync, renameSync, rmSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { inflateSync } from 'node:zlib';
import { evaluate, launch, serve, until } from '../platform/web/tests/browser.mjs';
import { convertSession, parseSession } from '../tools/scenario/js/from_replay.mjs';
import { loadTable } from '../tools/scenario/js/records.mjs';
import { loadCatalogs } from '../tools/scenario/js/catalogs.mjs';

const root = join(import.meta.dirname, '..');
const [site, profile, icd, ...rest] = process.argv.slice(2);
const save = rest.includes('--save') ? rest[rest.indexOf('--save') + 1] : null;
const runner = rest.find((argument, index) => !argument.startsWith('--') && rest[index - 1] !== '--save') ?? null;
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const phone = { width: 390, height: 844, deviceScaleFactor: 2, mobile: true };
const androidAgent = 'Mozilla/5.0 (Linux; Android 14; Pixel 8) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/130.0.0.0 Mobile Safari/537.36';
const tapPause = 300;
const failures = [];

function check(name, holds, detail = '') {
  console.log(`${holds ? 'ok  ' : 'FAIL'} site: ${name}${holds || !detail ? '' : ` (${detail})`}`);
  if (!holds) failures.push(name);
}

async function tap(session, [x, y]) {
  await session.send('Input.dispatchTouchEvent', { type: 'touchStart', touchPoints: [{ x, y, id: 1 }] });
  await sleep(50);
  await session.send('Input.dispatchTouchEvent', { type: 'touchEnd', touchPoints: [] });
  await sleep(tapPause);
}

const centre = (selector, index) => `(() => { const box = document.querySelectorAll(${JSON.stringify(selector)})[${index}]?.getBoundingClientRect();
  return box && box.width > 0 ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()`;

async function download(folder) {
  for (let attempt = 0; attempt < 100; attempt++) {
    const done = readdirSync(folder).filter((name) => !name.endsWith('.crdownload'));
    if (done.length) return done;
    await sleep(50);
  }
  return [];
}

async function findingsPage(session, base, site) {
  const bundle = JSON.parse(readFileSync(join(site, 'findings/findings.json'), 'utf8'));
  await session.send('Page.navigate', { url: `${base}/findings.html` });
  await until(session, 'document.querySelectorAll("#findings article").length', 30000, 'the findings page');
  const loaded = '[...document.querySelectorAll("#findings article img")].slice(0, 2).every((image) => image.complete && image.naturalWidth > 0)';
  await until(session, loaded, 10000, 'the first finding\'s frames').catch(() => false);
  const page = await evaluate(session, `(() => {
    const cards = [...document.querySelectorAll('#findings article')];
    const first = [...cards[0].querySelectorAll('img')];
    const links = cards.map((card) => [...card.querySelectorAll('.actions a')].map((link) => [link.textContent, link.href]));
    return { cards: cards.length, about: document.getElementById('about').textContent, wide: document.documentElement.scrollWidth,
      images: first.map((image) => image.complete && image.naturalWidth > 0), links, stored: localStorage.length + sessionStorage.length + document.cookie.length }; })()`);
  check(`the findings page lists the bundle's ${bundle.findings.length} findings`, page.cards === bundle.findings.length && page.cards > 0, `${page.cards}`);
  check('the findings page names the build that made the bundle', page.about.includes(bundle.build.slice(0, 7)), page.about);
  check('the findings page fits a 390 px phone screen', page.wide <= phone.width, `${page.wide} px`);
  check('the first finding shows the frame before and the frame at the finding', page.images.length === 2 && page.images.every(Boolean), JSON.stringify(page.images));
  check('every frame of the bundle is a file of the site', bundle.findings.every((finding) => [finding.before, finding.at].every((name) => name && readdirSync(join(site, 'findings')).includes(name))));
  const issues = page.links.flat().filter(([label]) => ['Accept', 'Reject', 'Duplicate'].includes(label)).map(([, href]) => new URL(href));
  const open = bundle.findings.filter((finding) => finding.status === 'open').length;
  check('Accept, Reject and Duplicate open a prefilled GitHub issue for every open finding', issues.length === 3 * open
    && issues.every((url) => url.origin === 'https://github.com' && url.pathname.endsWith('/issues/new') && url.searchParams.get('title') && url.searchParams.get('labels').includes('ux-checks')));
  check('the issue texts carry no local path', issues.every((url) => !/\/(home|data|tmp|Users)\//.test(url.searchParams.get('body'))));
  check('the findings page stores nothing', page.stored === 0);
  const play = page.links[0].find(([label]) => label === 'Play')[1];
  await session.send('Page.navigate', { url: play });
  await until(session, 'window.siteReady', 30000, 'the site');
  await until(session, 'document.getElementById("where").textContent', 30000, 'the first frame of the found scenario');
  check('Play opens the finding in the site\'s scenario player', true);
}

// A scenario of touch is played by a finger (#677): the swipe of its first step scrolls the List and leaves the focus where it was.
async function touchScenario(session, base) {
  await session.send('Page.navigate', { url: `${base}/index.html?view=scenario:basic/touch_field` });
  await until(session, 'window.siteReady', 30000, 'the site with a scenario');
  const fields = `[...document.querySelectorAll('#stage [role=textbox],#stage input:not(.jui-input),#stage textarea:not(.jui-input)')]`;
  await until(session, `${fields}.length || null`, 30000, 'the text fields of the scenario');
  const place = () => evaluate(session, `${fields}.map((field) => Math.round(field.getBoundingClientRect().y)).slice(0, 8)`);
  const before = await place();
  await evaluate(session, 'document.getElementById("next").click()');
  const moved = await until(session, `${fields}.some((field, index) => Math.abs(field.getBoundingClientRect().y - ${JSON.stringify(before)}[index]) > 50) || null`, 10000, 'the scroll').catch(() => false);
  check('the scenario player swipes with a finger: the List scrolls and no field takes the focus', moved && await evaluate(session, '!document.activeElement.matches(".jui-input")'),
    `${before} then ${await place()}`);
}

// The meter (?meter=1, #1089): the page rests at 0, and the meter would show a page that does not: a loop of animation frames, a timer
// chain and a frame drawn twice each show in their own row. The lines are read as the phone's owner reads them.
const meterRows = { drawn: 'frames drawn', equal: 'equal to the last', asked: 'frames asked for', timers: 'timers' };
const restSeconds = 5;

async function readMeter(session) {
  const text = await evaluate(session, 'document.getElementById("meter").textContent');
  const row = (name) => (text.split('\n').find((line) => line.startsWith(name)) ?? '').slice(name.length).trim().split(/\s+/).map(Number);
  return { text, ...Object.fromEntries(Object.entries(meterRows).map(([key, name]) => [key, row(name)])) };
}

async function meterRests(session) {
  for (let seconds = 0, quiet = 0; seconds < 40; seconds++) {
    const meter = await readMeter(session);
    const still = meter.drawn[1] > 0 && Object.keys(meterRows).every((key) => meter[key][0] === 0);
    quiet = still ? quiet + 1 : 0;
    if (quiet === restSeconds) return meter;
    await sleep(1000);
  }
  return null;
}

async function meterAfter(session, drawn) {
  for (let tries = 0; tries < 40; tries++) {
    const meter = await readMeter(session);
    if (meter.drawn[1] > drawn) return meter;
    await sleep(250);
  }
  return null;
}

// A resize to the size the canvas has draws the same picture once more. The meter after that frame, or null when none was drawn.
async function drawnAgain(session, drawn) {
  await evaluate(session, '(() => { const { width, height } = document.getElementById("screen"); window.jui.render.postMessage({ type: "resize", width, height }); })()');
  return meterAfter(session, drawn);
}

// Frames of a WebGL2 context of the test's own, on the page's thread: what the meter calls each one.
const wantedFrames = ['new', 'equal', 'texels:new', 'equal', 'instances:new', 'equal', 'colour:new', 'equal', 'texels:new', 'texels:new', 'equal', 'level:new', 'equal'];
// The first byte of two words, as when the scroll bar fades: a sum that never brings high bits down is the same for these two levels.
const levels = { before: 0, after: 64, between: 1 };

async function comparedFrames(session) {
  const steps = wantedFrames.map((each) => each.split(':'));
  const told = [];
  let before = await readMeter(session);
  for (const step of steps) {
    const change = step.length > 1 ? step[0] : '';
    await evaluate(session, `(() => {
      const own = window.meterFrames ??= { gl: document.createElement('canvas').getContext('webgl2'), size: 1, red: 0, level: ${levels.before} };
      const { gl } = own;
      own.size += ${change === 'instances'} ? 1 : 0;
      own.red += ${change === 'colour'} ? 0.5 : 0;
      own.level = ${change === 'level'} ? ${levels.after} : own.level;
      const faded = 7 + own.level * 2 ** 24;
      gl.bindBuffer(gl.ARRAY_BUFFER, own.buffer ??= gl.createBuffer());
      gl.bindTexture(gl.TEXTURE_2D, own.texture ??= gl.createTexture());
      if (${change === 'texels'}) gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 1, 1, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(4));
      gl.bufferData(gl.ARRAY_BUFFER, new Uint32Array([own.size, faded, ${levels.between}, faded]), gl.DYNAMIC_DRAW);
      gl.clearColor(own.red, 0, 0, 1);
      gl.drawArraysInstanced(gl.TRIANGLES, 0, 3, 1);
    })()`);
    const meter = await meterAfter(session, before.drawn[1]);
    if (meter === null) return [...told, 'not counted'];
    told.push(`${change ? `${change}:` : ''}${meter.equal[1] > before.equal[1] ? 'equal' : 'new'}`);
    before = meter;
  }
  return told;
}

async function meterPage(session, base, server) {
  check('without ?meter=1 the meter is neither loaded nor shown', !server.requests.some((url) => url.includes('meter.js'))
    && await evaluate(session, 'document.getElementById("meter").hidden'));
  await session.send('Page.navigate', { url: `${base}/index.html?view=screen:rows&meter=1` });
  await until(session, 'window.siteReady', 30000, 'the site with the meter');
  await until(session, 'document.getElementById("where").textContent', 30000, 'the first frame with the meter');
  const rest = await meterRests(session);
  check(`the page comes to rest: ${restSeconds} s without a frame, a timer or a request for one`, rest !== null, (await readMeter(session)).text);
  const { text, drawn, equal } = rest ?? await readMeter(session);
  check('the meter names the renderer, the thread and the time of a frame', /^WebG\S+ (in a worker|on the page), last frame \d+ s ago$/m.test(text) && /median [\d.]+ mean [\d.]+ max [\d.]+$/.test(text), text);
  const box = await evaluate(session, `(async () => {
    const each = document.getElementById('meter');
    const { timesLine } = await import('./meter.js');
    const fits = () => [each.scrollWidth, each.clientWidth, parseFloat(getComputedStyle(each).fontSize)];
    const [now, text] = [fits(), each.textContent];
    each.textContent = [99.94, 123.45, 1234.56].map((time) => timesLine([time])).join('\\n');
    const slow = fits();
    each.textContent = text;
    return [now, slow];
  })()`);
  check('the meter fits a phone\'s width in letters of 14 px, also after a slow frame', box.every(([needed, given, size]) => needed <= given && size >= 14), box.join(' and '));
  if (await evaluate(session, 'window.jui.inWorker')) {
    const again = await drawnAgain(session, drawn[1]);
    check('the first frame drawn again unchanged counts as equal', again !== null && again.equal[1] > equal[1], `${text}\n${again?.text}`);
  } else console.log('skip site: a frame drawn again unchanged (JUI draws on the page here)');
  const told = await comparedFrames(session);
  check('a frame is equal when it brings no texels and its instances and colour are those before it', told.join(' ') === wantedFrames.join(' '), told.join(' '));
  await evaluate(session, '(() => { const loop = () => requestAnimationFrame(loop); loop(); const chain = () => setTimeout(chain, 1); chain(); })()');
  await sleep(3000);
  const busy = await readMeter(session);
  check('a page that asks for a frame at every tick shows', busy.asked[0] > 0 && busy.drawn[0] === 0, busy.text);
  check('a timer chain shows', busy.timers[0] > 0, busy.text);
  console.log(rest?.text ?? '');
}

const loading = '(() => { const box = document.getElementById("loading"); return box && !box.hidden ? box.innerText : ""; })()';
const offers = `(() => { const said = ${loading}; return /Reload$/.test(said) ? said : null; })()`;

// What a person sees when a file of the page does not come, and that "Reload" helps once it is there.
async function missingFile(session, base, file, view) {
  renameSync(join(site, file), join(site, `${file}.away`));
  let said = '';
  try {
    await session.send('Page.navigate', { url: `${base}/index.html?view=${view}&without=${file}` });
    said = await until(session, offers, 9000, 'the words').catch(() => '');
  } finally {
    renameSync(join(site, `${file}.away`), join(site, file));
  }
  check(`without ${file} the page says so at once and offers "Reload"`, /could not start/.test(said), said);
  check(`without ${file} it says so once`, await evaluate(session, 'document.querySelectorAll("#stage [role=alert]").length') === 0);
  await tap(session, await evaluate(session, centre('#again', 0)) ?? [0, 0]);
  const came = await until(session, `window.firstFrame && ${loading} === "" || null`, 30000, 'the page').catch(() => false);
  check(`"Reload" brings the page once ${file} is there`, came === true, String(came));
}

// A file that is never answered: after 10 s the page offers "Reload"; when it comes after all, the page goes on by itself.
async function silentFile(session, base) {
  await session.send('Fetch.enable', { patterns: [{ urlPattern: '*/site.js' }] });
  const from = session.events.length;
  await session.send('Page.navigate', { url: `${base}/index.html?view=screen:till&silent` });
  const early = await until(session, `${loading} || null`, 5000, 'the page').catch(() => '');
  const late = await until(session, offers, 20000, 'the words').catch(() => '');
  check('a page that gets no answer offers "Reload" after 10 s', early.trim() === 'Loading…' && /still loading/.test(late), `${early} / ${late}`);
  for (const { method, params } of session.events.slice(from)) if (method === 'Fetch.requestPaused') await session.send('Fetch.continueRequest', { requestId: params.requestId });
  const came = await until(session, `window.firstFrame && ${loading} === "" || null`, 30000, 'the page').catch(() => false);
  check('and goes on by itself when the answer comes', came === true, String(came));
  await session.send('Fetch.disable');
}

// The graphics given up (#1370): the words stand on the page, and a tap on them brings the picture back and takes them away.
async function pictureGone(session) {
  // The site has no debug commands: it gets them for this one check. Chrome does not outlive the end of its graphics process again and again.
  copyFileSync(join(root, 'platform/web/js/debug.js'), join(site, 'js/debug.js'));
  try {
    for (const end = Date.now() + 60000; Date.now() < end && !(await evaluate(session, loading)); await sleep(500)) {
      await evaluate(session, 'jui.debug({ command: "lose" }).then(() => true)');
    }
  } finally {
    rmSync(join(site, 'js/debug.js'));
  }
  const said = await evaluate(session, loading);
  check('when the graphics are given up the page says what to do', /Tap here/.test(said) && !/Reload/.test(said), said);
  await tap(session, await evaluate(session, centre('#loading-text', 0)) ?? [0, 0]);
  await sleep(3000);
  check('a tap on the words takes them away, and they stay away', await evaluate(session, loading) === '', await evaluate(session, loading));
}

function pixelHex(png) {
  const parts = [];
  for (let at = 8; at < png.length;) {
    const length = png.readUInt32BE(at);
    if (png.toString('ascii', at + 4, at + 8) === 'IDAT') parts.push(png.subarray(at + 8, at + 8 + length));
    at += length + 12;
  }
  return `#${Buffer.from(inflateSync(Buffer.concat(parts)).subarray(1, 4)).toString('hex')}`;
}

async function themeChoice(session, base) {
  await session.send('Page.navigate', { url: `${base}/index.html?view=screen:till&theme=work&mode=dark` });
  await until(session, 'window.siteReady', 30000, 'the site in work dark');
  await until(session, 'window.firstFrame', 30000, 'the first frame in work dark');
  const choice = await evaluate(session, '(() => { const pick = document.getElementById("theme"); return [pick.value, pick.selectedOptions[0]?.textContent ?? ""]; })()');
  check('theme=work shows Work in the theme choice', choice[0] === 'work' && choice[1] === 'Work', JSON.stringify(choice));
  const corner = await evaluate(session, '(() => { const box = document.getElementById("screen").getBoundingClientRect(); return [Math.floor(box.x) + 2, Math.floor(box.y) + 2]; })()');
  let ground = '';
  for (const deadline = Date.now() + 10000; ground !== '#101113' && Date.now() < deadline; await sleep(50)) {
    const shot = await session.send('Page.captureScreenshot', { format: 'png', clip: { x: corner[0], y: corner[1], width: 1, height: 1, scale: 1 } });
    ground = pixelHex(Buffer.from(shot.result.data, 'base64'));
  }
  check('theme=work&mode=dark draws the work dark ground #101113', ground === '#101113', ground);
  await session.send('Page.navigate', { url: `${base}/index.html?view=screen:till&theme=nosuch&mode=light` });
  await until(session, 'window.siteReady', 30000, 'the site with an unknown theme');
  await until(session, 'window.firstFrame', 30000, 'the first frame with an unknown theme');
  const fallback = await evaluate(session, '(() => { const pick = document.getElementById("theme"); return [pick.value, pick.selectedOptions[0]?.textContent ?? ""]; })()');
  check('an unknown theme falls back to Ant in the theme choice', fallback[0] === 'ant' && fallback[1] === 'Ant', JSON.stringify(fallback));
}

async function main() {
  const server = await serve(site);
  const { chrome, session } = await launch(profile, icd);
  const folder = join(profile, 'downloads');
  rmSync(folder, { recursive: true, force: true });
  mkdirSync(folder, { recursive: true });
  try {
    await session.send('Emulation.setDeviceMetricsOverride', phone);
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Emulation.setUserAgentOverride', { userAgent: androidAgent });
    await session.send('Browser.setDownloadBehavior', { behavior: 'allow', downloadPath: folder, eventsEnabled: true });
    const base = `http://127.0.0.1:${server.address().port}/plain`;
    await session.send('Page.navigate', { url: `${base}/index.html?view=screen:till&theme=ant&density=comfortable&mode=light` });
    await until(session, 'window.siteReady', 30000, 'the site');
    await until(session, 'document.getElementById("where").textContent', 30000, 'the first frame');
    const first = await until(session, 'window.firstFrame', 30000, 'the first frame with content');
    console.log(`site: time to the first frame with content: ${first} ms after navigation (${await evaluate(session, 'document.getElementById("where").textContent')})`);
    check('the loading state is gone once the first frame with content is drawn', await evaluate(session, 'document.getElementById("loading").hidden'));
    check('the Save session button is visible', Boolean(await evaluate(session, centre('#save', 0))));
    await sleep(500);
    const fits = await evaluate(session, `(() => { const box = document.getElementById('screen').getBoundingClientRect();
      return [box.width, box.height, innerWidth, innerHeight, document.getElementById('screen').width]; })()`);
    check('the canvas fits the phone screen', fits[0] <= fits[2] && fits[1] <= fits[3], JSON.stringify(fits));
    await until(session, 'document.querySelectorAll("#stage [role=button]").length >= 2 || null', 20000, 'two till buttons');
    const points = await evaluate(session, `(() => { const screen = document.getElementById('screen').getBoundingClientRect();
      return [...document.querySelectorAll('#stage [role=button]')].map((element) => element.getBoundingClientRect())
        .map((box) => [box.x + box.width / 2, box.y + box.height / 2])
        .filter(([x, y]) => x > screen.left && x < screen.right && y > screen.top && y < Math.min(screen.bottom, innerHeight)).slice(0, 2); })()`);
    for (const point of points) await tap(session, point);
    check('two till buttons are tapped', points.length === 2, JSON.stringify(points));
    const before = server.requests.length;
    await tap(session, await evaluate(session, centre('#save', 0)));
    const files = await download(folder);
    check('the button downloads one file', files.length === 1, JSON.stringify(files));
    check('no request leaves the page while saving', server.requests.length === before, server.requests.slice(before).join(' '));
    if (files.length !== 1) return;
    check('the file is named jui-session-<version>-<UTC time>.bin', /^jui-session-[0-9a-f]{7}-\d{8}T\d{6}Z\.bin$/.test(files[0]), files[0]);
    const bytes = new Uint8Array(readFileSync(join(folder, files[0])));
    check('the file starts with the replay ring header', new DataView(bytes.buffer).getUint32(0, true) === 0x5249554a);
    const parsed = parseSession(table, bytes);
    const keys = ['version', 'screen', 'matrix', 'device', 'viewport', 'scale', 'scroll'];
    check('the session JSON follows the header\'s entry count of entries', keys.every((key) => key in parsed.session), JSON.stringify(parsed.session));
    check('the session names the screen, matrix entry, device and scroll profile', parsed.session.screen === 'till' && parsed.session.matrix === 'ant-light-comfortable'
      && parsed.session.device === 'android' && parsed.session.scroll === 'android', JSON.stringify(parsed.session));
    check('the ring holds the taps', parsed.entries.filter((entry) => entry.kind === 1 && new DataView(entry.body.buffer, entry.body.byteOffset).getUint32(4, true) === table.kinds.pointer.value).length >= 4);
    if (save) copyFileSync(join(folder, files[0]), save);
    if (!runner) return;
    const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
    const ids = [matrix.themes.findIndex((each) => each.theme === 'ant'), matrix.axes.modes.indexOf('light'), matrix.axes.densities.indexOf('comfortable')];
    const { gaps, frames } = convertSession(table, bytes, { matrix: 'ant-light-comfortable', agent: 'till', runner, ids, out: join(profile, 'from_replay') });
    check(`the session converts to a scenario whose ${frames} native frames have the session's digests`, frames > 0 && !gaps.length, gaps[0]);
  } finally {
    const base = `http://127.0.0.1:${server.address().port}/plain`;
    await themeChoice(session, base).catch((error) => check('the work theme', false, error.message));
    await touchScenario(session, base).catch((error) => check('a scenario of touch', false, error.message));
    await silentFile(session, base).catch((error) => check('no answer', false, error.message));
    for (const [file, view] of [['site.js', 'screen:till'], ['js/main.js', 'screen:till'], ['scenarios/basic/touch_field.jsonl', 'scenario:basic/touch_field']]) {
      await missingFile(session, base, file, view).catch((error) => check(`without ${file}`, false, error.message));
    }
    await pictureGone(session).catch((error) => check('the picture gone', false, error.message));
    await meterPage(session, base, server).catch((error) => check('the meter', false, error.message));
    await findingsPage(session, base, site).catch((error) => check('the findings page', false, error.message));
    chrome.kill('SIGTERM');
    server.close();
  }
}

main().then(() => process.exit(failures.length ? 1 : 0), (error) => {
  console.error(error);
  process.exit(1);
});
