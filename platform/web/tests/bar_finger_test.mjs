// A finger that presses on the scrollbar and pulls at once has it (#2213): the bar is thick from the press on, the page follows it over its full length and nothing
// is pressed; a tap at the same place, and one of 240 ms, still presses what lies there; flicks one after the other scroll the page.
// Real touch events in a phone's page, for both touch profiles: an Android phone's and an iPhone's user agent.
// Usage: node bar_finger_test.mjs STAGE PROFILE ICD [PICTURES]: with a folder PICTURES, the page before the press and with the bar half way.
import { writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd, pictures] = process.argv.slice(2);
const wait = 20000;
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

const touch = (session, type, x, y) => session.send('Input.dispatchTouchEvent', { type, touchPoints: type === 'touchEnd' ? [] : [{ x, y, id: 1 }] });

const page = (session) => evaluate(session, `(() => {
  const boxes = [...document.querySelectorAll('[role=checkbox]')].map((element) => element.getBoundingClientRect());
  return { tops: boxes.map(({ top }) => top), offset: -boxes[0].top, end: boxes.at(-1).bottom, checked: document.querySelectorAll('[role=checkbox][aria-checked=true]').length };
})()`);

// The boxes for screen readers follow the picture by some frames, by more on a busy machine: what the page shows once it is there, or after 3 s.
async function settled(session, there) {
  let seen = await page(session);
  for (const from = Date.now(); !there(seen) && Date.now() - from < 3000;) {
    await sleep(25);
    seen = await page(session);
  }
  return seen;
}

async function shot(session, name) {
  const { data } = (await session.send('Page.captureScreenshot', { format: 'png' })).result;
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

async function scrollABit(session, by) {
  await touch(session, 'touchStart', 100, 400);
  for (let step = 1; step <= 6; step++) await touch(session, 'touchMove', 100, 400 - by * step / 6);
  await sleep(120);
  await touch(session, 'touchEnd');
  await sleep(100);
}

async function start(session, address, agent) {
  await session.send('Emulation.setUserAgentOverride', { userAgent: agent });
  await session.send('Page.navigate', { url: address });
  await until(session, `document.querySelectorAll('[role=checkbox]').length > 5 || null`, wait, 'the lines');
  await sleep(500);
  await evaluate(session, `(() => { window.heard = []; ['pointerdown', 'pointercancel', 'pointerup'].forEach((type) => addEventListener(type, (event) => heard.push(type), true)); })()`);
}

async function pull(session, phone, distance) {
  const name = phone === 'android' && distance === 25;
  let before, thin;
  for (let time = 0; time < 3 && !thin; time++) { // a picture that took longer than the bar stays is taken again after another scroll
    await scrollABit(session, 60);
    before = await page(session);
    thin = await drawn(session, await shot(session, name && 'before-the-press'));
  }
  if (!thin) return check(`${phone}, ${distance} px: the bar shows after a scroll`, false, JSON.stringify(before));
  const [x, y] = [width - distance, Math.round((thin.top + thin.bottom) / 2)];
  await touch(session, 'touchStart', x, y);
  await touch(session, 'touchMove', x, y + 20);
  await touch(session, 'touchMove', x, height / 2);
  await sleep(250);
  const half = await settled(session, ({ offset }) => offset > before.offset + 200);
  const thick = await drawn(session, await shot(session, name && 'held-half-way'));
  await touch(session, 'touchMove', x, height - 1);
  const end = await settled(session, (seen) => seen.end <= height + 1);
  await touch(session, 'touchMove', x, 1);
  const top = await settled(session, ({ offset }) => offset <= 1);
  await touch(session, 'touchEnd');
  await sleep(200);
  const last = await page(session);
  const heard = await evaluate(session, 'heard.splice(0)');
  const said = `${JSON.stringify({ thin, thick, before: before.offset, half: half.offset, end: end.end, top: top.offset, checked: last.checked })}, ${heard.join(' ')}`;
  check(`${phone}, ${distance} px: the page follows the bar over its full length`, half.offset > before.offset + 200 && end.end <= height + 1 && top.offset <= 1, said);
  check(`${phone}, ${distance} px: the bar is thick`, thick?.wide > thin.wide + thicker, said);
  check(`${phone}, ${distance} px: nothing is pressed and the finger is not taken away`, last.checked === 0 && !heard.includes('pointercancel'), said);
}

async function tap(session, phone, held) {
  await scrollABit(session, 60);
  const before = await page(session);
  const thin = await drawn(session, await shot(session));
  const row = before.tops.map((top, index) => (top + (before.tops[index + 1] ?? top)) / 2).find((middle) => thin && middle > thin.top && middle < thin.bottom);
  await touch(session, 'touchStart', width - distances[4], row ?? 100);
  await sleep(held);
  await touch(session, 'touchEnd');
  await sleep(300);
  const after = await settled(session, ({ checked }) => checked === before.checked + 1);
  check(`${phone}: a tap of ${held} ms on the bar presses the line below`, after.checked === before.checked + 1 && Math.abs(after.offset - before.offset) < 1, JSON.stringify({ thin, row, before: before.offset, after: after.offset, checked: after.checked }));
}

async function flicks(session, phone) {
  const from = (await page(session)).offset;
  for (let time = 0; time < 4; time++) {
    await touch(session, 'touchStart', width - distances[1], 500);
    for (let step = 1; step <= 5; step++) await touch(session, 'touchMove', width - distances[1], 500 - step * 40);
    await touch(session, 'touchEnd');
    await sleep(60);
  }
  const to = (await settled(session, ({ offset }) => offset > from + 500)).offset;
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
    for (const [phone, agent] of Object.entries(phones)) {
      await start(session, address, agent);
      const profiles = await evaluate(session, `import('./js/main.js').then(({ scrollProfile }) => scrollProfile())`);
      check(`${phone}: the page scrolls as this phone does`, profiles === touchProfiles[phone], profiles);
      for (const distance of distances) await pull(session, phone, distance);
      await tap(session, phone, 40);
      await tap(session, phone, 240);
      await flicks(session, phone);
    }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
