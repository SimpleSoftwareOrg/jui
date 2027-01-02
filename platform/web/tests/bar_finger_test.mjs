// A finger that presses on the scrollbar and pulls at once has it (#2213): the bar is thick from the press on, the page follows it over its full length and nothing
// is pressed; a tap at the same place, and one of 240 ms, still presses what lies there; flicks one after the other scroll the page.
// Real touch events in a phone's page, for both touch profiles: an Android phone's and an iPhone's user agent. The clock, the timers and the frames
// are the test's (stepped.mjs).
// Usage: node bar_finger_test.mjs STAGE PROFILE ICD [PICTURES]: with a folder PICTURES, the page before the press and with the bar half way.
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { evaluate, installClock, launch, serve, webgl } from './browser.mjs';
import { frameMs, pass, picture, realFrame, stands } from './stepped.mjs';

const [stage, profile, icd, pictures] = process.argv.slice(2);
const barFrames = 7;
// The boxes are told when the list rests. On an iPhone it runs into its end later, with a slower flick, and bounces there.
const flickFrames = { android: 51, iphone: 95 };
const [width, height] = [390, 700];
const [inset, thicker, dotsPerPixel] = [2, 2, 2];
const distances = [5, 15, 25, 35, 42];
const phones = {
  android: 'Mozilla/5.0 (Linux; Android 10; K) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/143.0.0.0 Mobile Safari/537.36',
  iphone: 'Mozilla/5.0 (iPhone; CPU iPhone OS 18_6 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.6 Mobile/15E148 Safari/604.1',
};
const touchProfiles = { android: 0, iphone: 1 };
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const rows = Array.from({ length: 60 }, (unused, index) => `row${index}`);
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: rows },
    ...rows.map((id, index) => ({ id, component: 'CheckBox', label: `Line ${index + 1}`, value: { '@path': `/${id}` } }))] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: Object.fromEntries(rows.map((id) => [id, false])) } },
];
let failures = 0;

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} bar finger: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// The browser gives the page a finger's moves in frames of its own.
async function touch(session, clock, type, x, y) {
  await session.send('Input.dispatchTouchEvent', { type, touchPoints: type === 'touchEnd' ? [] : [{ x, y, id: 1 }], timestamp: 1 + await clock.now() / 1000 });
  await realFrame(session);
  await clock.idle();
}

const page = (session) => evaluate(session, `(() => {
  const boxes = [...document.querySelectorAll('[role=checkbox]')].map((element) => element.getBoundingClientRect());
  return { tops: boxes.map(({ top }) => top), offset: -boxes[0].top, end: boxes.at(-1).bottom, checked: document.querySelectorAll('[role=checkbox][aria-checked=true]').length };
})()`);

// The boxes for screen readers follow the picture by some frames: what the page shows once it is there, or after `most`.
async function settled(session, clock, there, most = barFrames) {
  let seen = await page(session);
  for (let count = 0; !there(seen) && count < most; count++) {
    await clock.frame();
    seen = await page(session);
  }
  return seen;
}

async function shot(session, name) {
  const data = await picture(session);
  if (pictures && name) writeFileSync(join(pictures, `${name}.png`), Buffer.from(data, 'base64'));
  return data;
}

// The bar as it is drawn: the longest run of rows whose dot beside the edge differs from the page's own there, and how many dots wide it is.
const drawn = (session, data) => evaluate(session, `(async () => {
  const bitmap = await createImageBitmap(new Blob([Uint8Array.from(atob('${data}'), (letter) => letter.charCodeAt(0))]));
  const context = new OffscreenCanvas(bitmap.width, bitmap.height).getContext('2d');
  context.drawImage(bitmap, 0, 0);
  const breadth = 40, { data } = context.getImageData(bitmap.width - breadth, 0, breadth, bitmap.height);
  const dark = (x, y) => data[(y * breadth + x) * 4] < data[(bitmap.height - 1) * breadth * 4] - 12;
  const column = breadth - ${(inset + 1) * dotsPerPixel};
  const seen = Array.from({ length: bitmap.height }, (unused, y) => y).filter((y) => dark(column, y));
  if (seen.length === 0) return null;
  const middle = seen[seen.length >> 1];
  let wide = 0;
  while (wide < breadth && dark(column - wide, middle)) wide++;
  return { top: seen[0] / ${dotsPerPixel}, bottom: (seen.at(-1) + 1) / ${dotsPerPixel}, wide: wide / ${dotsPerPixel} };
})()`);

// A finger that goes through these places, one in a frame.
async function glide(session, clock, places) {
  for (const [x, y] of places) {
    await touch(session, clock, 'touchMove', x, y);
    await clock.frame();
  }
}

async function scrollABit(session, clock, by) {
  await touch(session, clock, 'touchStart', 100, 400);
  await glide(session, clock, Array.from({ length: 6 }, (unused, step) => [100, 400 - by * (step + 1) / 6]));
  await pass(clock, 120);
  await touch(session, clock, 'touchEnd');
  await pass(clock, 100);
}

// That time and no more: what is left after the last whole frame is less than one.
async function holds(clock, milliseconds) {
  const end = await clock.now() + milliseconds;
  for (let count = Math.floor(milliseconds / frameMs); count > 0; count--) await clock.frame();
  await clock.advanceTo(end);
}

async function start(session, clock, address, agent) {
  await session.send('Emulation.setUserAgentOverride', { userAgent: agent });
  await session.send('Page.navigate', { url: address });
  await stands(session, clock);
  await pass(clock, 500);
  if (await evaluate(session, `document.querySelectorAll('[role=checkbox]').length`) <= 5) throw new Error('the lines are not there');
  await evaluate(session, `(() => { window.heard = []; ['pointerdown', 'pointercancel', 'pointerup'].forEach((type) => addEventListener(type, (event) => heard.push(type), true)); })()`);
}

async function pull(session, clock, phone, distance) {
  const name = phone === 'android' && distance === 25;
  await scrollABit(session, clock, 60);
  const before = await page(session);
  const thin = await drawn(session, await shot(session, name && 'before-the-press'));
  if (!thin) return check(`${phone}, ${distance} px: the bar shows after a scroll`, false, JSON.stringify(before));
  const [x, y] = [width - distance, Math.round((thin.top + thin.bottom) / 2)];
  await touch(session, clock, 'touchStart', x, y);
  await touch(session, clock, 'touchMove', x, y + 20);
  await touch(session, clock, 'touchMove', x, height / 2);
  await pass(clock, 250);
  const half = await settled(session, clock, ({ offset }) => offset > before.offset + 200);
  const thick = await drawn(session, await shot(session, name && 'held-half-way'));
  await touch(session, clock, 'touchMove', x, height - 1);
  const end = await settled(session, clock, (seen) => seen.end <= height + 1);
  await touch(session, clock, 'touchMove', x, 1);
  const top = await settled(session, clock, ({ offset }) => offset <= 1);
  await touch(session, clock, 'touchEnd');
  await pass(clock, 200);
  const last = await page(session);
  const heard = await evaluate(session, 'heard.splice(0)');
  const said = `${JSON.stringify({ thin, thick, before: before.offset, half: half.offset, end: end.end, top: top.offset, checked: last.checked })}, ${heard.join(' ')}`;
  check(`${phone}, ${distance} px: the page follows the bar over its full length`, half.offset > before.offset + 200 && end.end <= height + 1 && top.offset <= 1, said);
  check(`${phone}, ${distance} px: the bar is thick`, thick?.wide > thin.wide + thicker, said);
  check(`${phone}, ${distance} px: nothing is pressed and the finger is not taken away`, last.checked === 0 && !heard.includes('pointercancel'), said);
}

async function tap(session, clock, phone, held) {
  await scrollABit(session, clock, 60);
  const before = await page(session);
  const thin = await drawn(session, await shot(session));
  const row = before.tops.map((top, index) => (top + (before.tops[index + 1] ?? top)) / 2).find((middle) => thin && middle > thin.top && middle < thin.bottom);
  await touch(session, clock, 'touchStart', width - distances[4], row ?? 100);
  await holds(clock, held);
  await touch(session, clock, 'touchEnd');
  await pass(clock, 300);
  const after = await page(session);
  check(`${phone}: a tap of ${held} ms on the bar presses the line below`, after.checked === before.checked + 1 && Math.abs(after.offset - before.offset) < 1, JSON.stringify({ thin, row, before: before.offset, after: after.offset, checked: after.checked }));
}

async function flicks(session, clock, phone) {
  const from = (await page(session)).offset;
  let shown = await picture(session);
  for (let time = 0; time < 4; time++) {
    await touch(session, clock, 'touchStart', width - distances[1], 500);
    await glide(session, clock, Array.from({ length: 5 }, (unused, step) => [width - distances[1], 500 - (step + 1) * 40]));
    await touch(session, clock, 'touchEnd');
    await pass(clock, 60);
    const after = await picture(session);
    check(`${phone}: flick ${time + 1} moves the picture`, after !== shown, 'the same picture as before it');
    shown = after;
  }
  const to = (await settled(session, clock, ({ offset }) => offset > from + 500, flickFrames[phone])).offset;
  check(`${phone}: flicks one after the other beside the bar scroll the page`, to > from + 500, `from ${from} to ${to}`);
}

async function main() {
  writeFileSync(join(stage, 'bar_finger.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  const address = `http://127.0.0.1:${server.address().port}/plain/index.html?debug&protocol=protocol.wasm&stream=bar_finger.jsonl&render=worker&adapter=${webgl ? 'webgl2' : 'swiftshader'}`;
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: dotsPerPixel, mobile: true });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    const clock = await installClock(session, { ownFrames: true });
    for (const [phone, agent] of Object.entries(phones)) {
      await start(session, clock, address, agent);
      const profiles = await evaluate(session, `import('./js/main.js').then(({ scrollProfile }) => scrollProfile())`);
      check(`${phone}: the page scrolls as this phone does`, profiles === touchProfiles[phone], profiles);
      for (const distance of distances) await pull(session, clock, phone, distance);
      await tap(session, clock, phone, 40);
      await tap(session, clock, phone, 240);
      await flicks(session, clock, phone);
    }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
