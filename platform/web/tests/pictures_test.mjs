// What decodes pictures is a file of its own, js/pictures.js, that the render worker loads with the first picture of a page (#265,
// docs/images.md). A page with two pictures and a button, behind a server that holds the file back or does not have it, drawn by the worker
// and by the main thread:
// - on its way: the pictures have been asked for all the same, their places are grey, and the button acts; when the file comes both are there,
//   and it was asked for once;
// - not there: asked for five times, the host hears of it once, the places keep their size and the button acts; when the person comes back to
//   the page and the file is there again, so are the pictures;
// - a page without an Image does not ask for it.
// The clock, the timers and the frames are the test's, and its time goes on only while no request is on its way (stepped.mjs).
// JUI_WEBGL=1 runs the WebGL2 driver.
// Usage: node pictures_test.mjs STAGE PROFILE ICD
import { createServer } from 'node:http';
import { basename } from 'node:path';
import { crc32, deflateSync } from 'node:zlib';
import { evaluate, installClock, launch, serve, until, webgl } from './browser.mjs';
import { answers, behind, coreReady, has, picture, requests } from './stepped.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const rest = 30000; // longer than all the pauses between the tries
const answerMs = 50;
const shownMs = 1000; // two frames, and the time in which the browser decodes
const refusedMs = 9000; // five tries, and the pauses between them
const triesInAll = 5;
const pictureSide = 40;
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const button = [{ id: 'open', component: 'Button', child: 'words', action: { event: { name: 'open', context: {} } } }, { id: 'words', component: 'Text', text: 'Open' }];
const images = ['first', 'second'].map((id) => ({ id, component: 'Image', url: `${id}.png`, description: id, variant: 'smallFeature' }));
let failures = 0;
let opened = 0;

function chunk(type, data) {
  const body = Buffer.concat([Buffer.from(type), data]);
  const out = Buffer.alloc(body.length + 8);
  out.writeUInt32BE(data.length, 0);
  body.copy(out, 4);
  out.writeUInt32BE(crc32(body), body.length + 4);
  return out;
}

function red() {
  const rows = Buffer.alloc((pictureSide * 3 + 1) * pictureSide);
  for (let at = 0; at < rows.length; at++) rows[at] = at % (pictureSide * 3 + 1) % 3 === 1 ? 255 : 0;
  const header = Buffer.from([0, 0, 0, pictureSide, 0, 0, 0, pictureSide, 8, 2, 0, 0, 0]);
  return Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', header), chunk('IDAT', deflateSync(rows)), chunk('IEND', Buffer.alloc(0))]);
}

// The page comes from the server of its own play: two plays side by side on one stage must not get each other's pictures.
function linesOf(port, more) {
  const components = [{ id: 'root', component: 'Column', children: [...more.map(({ id }) => id), 'open'] }, ...more.map((image) => ({ ...image, url: `http://127.0.0.1:${port}/${image.url}` })), ...button];
  const messages = [{ version: '1.0', createSurface: { surfaceId: 'main', catalogId } }, { version: '1.0', updateComponents: { surfaceId: 'main', components } }];
  return `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`;
}

// `state.fate`: 'held' until the test lets go, 'absent', or nothing.
async function serverOf(inner, fate, more) {
  const state = { fate, asked: 0, pictures: 0, sent: 0 };
  const held = new Promise((resolve) => { state.free = resolve; });
  const server = answers();
  const answer = async (request, response) => {
    const name = basename(request.url.split('?')[0]);
    if (request.method === 'POST') {
      for await (const part of request) void part;
      state.sent++;
      return response.end();
    }
    if (name.endsWith('.png')) {
      state.pictures++;
      return response.writeHead(200, { 'content-type': 'image/png' }).end(red());
    }
    if (name === 'page.jsonl') return response.end(linesOf(outer.address().port, more));
    if (name === 'pictures.js') {
      state.asked++;
      if (state.fate === 'held') await server.until(held, response);
      if (state.fate === 'absent') return response.writeHead(404).end();
    }
    const reply = await fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
    response.writeHead(reply.status, Object.fromEntries([...reply.headers].filter(([key]) => ['content-type', 'cache-control'].includes(key))));
    return response.end(Buffer.from(await reply.arrayBuffer()));
  };
  const outer = createServer((request, response) => { server.begins(); answer(request, response).finally(server.ends); });
  await new Promise((resolve) => outer.listen(0, '127.0.0.1', resolve));
  return { state, server, outer, port: outer.address().port };
}

// How many pixels of the screen are the red of the pictures.
const redOf = (shot) => `(async () => {
  const bitmap = await createImageBitmap(await (await fetch('data:image/png;base64,${shot}')).blob());
  const context = new OffscreenCanvas(bitmap.width, bitmap.height).getContext('2d');
  context.drawImage(bitmap, 0, 0);
  const { data } = context.getImageData(0, 0, bitmap.width, bitmap.height);
  let count = 0;
  for (let at = 0; at < data.length; at += 4) count += data[at] > 200 && data[at + 1] < 60 && data[at + 2] < 60;
  return count;
})()`;

const places = 'JSON.stringify([...document.querySelectorAll("[data-jui-a11y] [role=img]")].map((each) => { const { width, height } = each.getBoundingClientRect(); return [width, height]; }))';

async function page(inner, render, fate, more = images) {
  const { state, server, outer, port } = await serverOf(inner, fate, more);
  const { chrome, session } = await launch(`${profile}-${opened++}`, icd);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 500, deviceScaleFactor: 1, mobile: false });
  const clock = await installClock(session, { ownFrames: true, lateFiles: true });
  const { becomes: comes, pass } = behind(clock, server, await requests(session));
  const becomes = (test, wait) => comes(test, 1, wait);
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/index.html?debug&adapter=swiftshader&render=${render}&protocol=protocol.wasm&stream=page.jsonl&actions=/actions` });
  // The browser takes its own time for the graphics device, as later for a picture it decodes: a limit in the page's time begins after the start.
  await until(session, `window.juiMessages && ${coreReady} && ${has('fonts')} && ${has('streamed')} || null`, 'the start');
  const check = (what, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} pictures ${webgl ? 'WebGL2' : 'WebGPU'} ${render}: ${what}${ok ? '' : `: ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  const reds = async () => evaluate(session, redOf(await picture(session)));
  const press = async () => {
    const before = state.sent;
    if (!await becomes(() => evaluate(session, 'Boolean(document.querySelector("[data-jui-a11y] [role=button]"))'), answerMs)) throw new Error('the button is not there');
    const [x, y] = JSON.parse(await evaluate(session, '(() => { const { x, y, width, height } = document.querySelector("[data-jui-a11y] [role=button]").getBoundingClientRect(); return JSON.stringify([x + width / 2, y + height / 2]); })()'));
    for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
    return becomes(() => state.sent > before, answerMs);
  };
  const told = async () => JSON.parse(await evaluate(session, 'JSON.stringify((window.juiMessages ?? []).filter(({ type }) => type === "error").map(({ error }) => error))'));
  return { session, state, check, becomes, pass, reds, press, told, places: () => evaluate(session, places), close: () => { chrome.kill('SIGKILL'); outer.close(); outer.closeAllConnections(); } };
}

async function held(inner, render) {
  const it = await page(inner, render, 'held');
  it.check('on its way: both pictures are asked for already', await it.becomes(() => it.state.asked === 1 && it.state.pictures === 2, answerMs), JSON.stringify(it.state));
  it.check('on its way: the button acts', await it.press());
  it.check('on its way: the places are empty', await it.reds() === 0, `${await it.reds()} red`);
  const before = await it.places();
  it.state.free();
  it.check('it has come: both pictures are there', await it.becomes(async () => await it.reds() > pictureSide * pictureSide * 2, shownMs), `${await it.reds()} red`);
  it.check('it has come: nothing has moved', JSON.parse(before).length === 2 && await it.places() === before, `${before} ${await it.places()}`);
  it.check('asked for once', it.state.asked === 1, `${it.state.asked} times`);
  it.check('the host hears no error', (await it.told()).length === 0, JSON.stringify(await it.told()));
  it.close();
  return before;
}

async function absent(inner, render, size) {
  const it = await page(inner, render, 'absent');
  it.check('not there: the host is told', await it.becomes(async () => (await it.told()).length > 0, refusedMs), JSON.stringify(it.state));
  await it.pass(rest);
  const told = await it.told();
  it.check('not there: once, with the name of the file', told.length === 1 && told[0].includes('pictures.js'), JSON.stringify(told));
  it.check('not there: asked for five times', it.state.asked === triesInAll, `${it.state.asked} times`);
  it.check('not there: the places keep their size', await it.places() === size, `${await it.places()} not ${size}`);
  it.check('not there: they are empty', await it.reds() === 0, `${await it.reds()} red`);
  it.check('not there: the button acts', await it.press());
  it.state.fate = '';
  await evaluate(it.session, 'dispatchEvent(new Event("online"))');
  it.check('the person comes back and the file is there: so are the pictures', await it.becomes(async () => await it.reds() > pictureSide * pictureSide * 2, shownMs), `${await it.reds()} red, ${JSON.stringify(it.state)}`);
  it.close();
}

async function none(inner, render) {
  const it = await page(inner, render, '', []);
  it.check('a page without an Image: the button acts', await it.press());
  it.check('and the file is not asked for', it.state.asked === 0, `${it.state.asked} times`);
  it.close();
}

const inner = await serve(stage);
for (const render of ['worker', 'main']) {
  const size = await held(inner, render);
  await absent(inner, render, size);
  await none(inner, render);
}
inner.close();
process.exit(failures ? 1 : 0);
