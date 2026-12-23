// Image.fit means what CSS object-fit means (#1155): a red circle in a portrait and in a landscape source, one Image per fit, in boxes of
// another shape. The circle's size on the screen is measured: it is a circle, or cut, for every fit but fill, which stretches it.
// And ten different pictures in one row at scale 2 are all there (#1156).
// JUI_WEBGL=1 runs the WebGL2 driver. JUI_FIT_SHOTS=DIR keeps the two pictures there.
// Usage: node image_fit_test.mjs STAGE PROFILE ICD
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { deflateSync, crc32 } from 'node:zlib';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const fits = ['contain', 'cover', 'fill', 'none', 'scaleDown'];
const radius = 30;
const guests = 10;
const sources = { portrait: [100, 200], landscape: [200, 100] };
const settleLimit = 20000;
const steadyReads = 8;
const slack = 2;
const sleep = (milliseconds) => new Promise((resolve) => setTimeout(resolve, milliseconds));

function chunk(type, data) {
  const body = Buffer.concat([Buffer.from(type), data]);
  const out = Buffer.alloc(body.length + 8);
  out.writeUInt32BE(data.length, 0);
  body.copy(out, 4);
  out.writeUInt32BE(crc32(body), body.length + 4);
  return out;
}

function circle([width, height]) {
  const rows = Buffer.alloc((width * 3 + 1) * height, 255);
  for (let y = 0; y < height; y++) {
    rows[y * (width * 3 + 1)] = 0;
    for (let x = 0; x < width; x++) {
      if (Math.hypot(x + 0.5 - width / 2, y + 0.5 - height / 2) <= radius) rows.fill(0, y * (width * 3 + 1) + 2 + x * 3, y * (width * 3 + 1) + 4 + x * 3);
    }
  }
  const header = Buffer.from([0, 0, 0, 0, 0, 0, 0, 0, 8, 2, 0, 0, 0]);
  header.writeUInt32BE(width, 0);
  header.writeUInt32BE(height, 4);
  const png = Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', header), chunk('IDAT', deflateSync(rows)), chunk('IEND', Buffer.alloc(0))]);
  return `data:image/png;base64,${png.toString('base64')}`;
}

const create = { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } };

function writePages() {
  const folder = join(stage, 'fit');
  mkdirSync(folder, { recursive: true });
  for (const [shape, size] of Object.entries(sources)) {
    const url = circle(size);
    const images = fits.map((fit) => ({ id: fit, component: 'Image', url, description: fit, fit, variant: 'smallFeature' }));
    const messages = [create,
      { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Row', align: 'start', children: fits }, ...images] } }];
    writeFileSync(join(folder, `${shape}.jsonl`), `${messages.map((message) => JSON.stringify(message)).join('\n')}\n`);
  }
  const faces = Array.from({ length: guests }, (_, index) => ({ id: `face${index}`, component: 'Image', url: circle([radius * 2 + index, radius * 2 + index]), description: `Guest ${index}`, variant: 'avatar' }));
  const page = [create, { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Row', align: 'start', children: faces.map(({ id }) => id) }, ...faces] } }];
  writeFileSync(join(folder, 'guests.jsonl'), `${page.map((message) => JSON.stringify(message)).join('\n')}\n`);
  writeFileSync(join(folder, 'plan.json'), JSON.stringify({ replay: 'replay-sink', protocol: '../protocol.wasm', fonts: '../fonts/fonts.json', shader: '../quad.wgsl',
    core: '../jui.wasm', layout: '../catalogs/manifest.json', packages: '../catalogs/manifest.json' }));
}

async function steadyScreen(session) {
  const deadline = Date.now() + settleLimit;
  let last = '';
  let same = 0;
  while (Date.now() < deadline && same < steadyReads) {
    await sleep(100);
    const shot = (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;
    same = shot === last ? same + 1 : 0;
    last = shot;
  }
  return last;
}

// The red shapes of a screenshot from left to right: columns with red pixels that touch make one shape.
const shapesOf = (shot) => `(async () => {
  const bitmap = await createImageBitmap(await (await fetch('data:image/png;base64,${shot}')).blob());
  const context = new OffscreenCanvas(bitmap.width, bitmap.height).getContext('2d');
  context.drawImage(bitmap, 0, 0);
  const { data, width, height } = context.getImageData(0, 0, bitmap.width, bitmap.height);
  const shapes = [];
  let open = null;
  for (let x = 0; x < width; x++) {
    let [top, bottom] = [height, -1];
    for (let y = 0; y < height; y++) {
      const at = (y * width + x) * 4;
      if (data[at] > 180 && data[at + 1] < 100 && data[at + 2] < 100) [top, bottom] = [Math.min(top, y), Math.max(bottom, y)];
    }
    if (bottom < 0) { open = null; continue; }
    if (!open) { open = { left: x, right: x, top, bottom }; shapes.push(open); }
    [open.right, open.top, open.bottom] = [x, Math.min(open.top, top), Math.max(open.bottom, bottom)];
  }
  return shapes.map((shape) => [shape.right - shape.left + 1, shape.bottom - shape.top + 1]);
})()`;

async function measure(session, port, shape) {
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/scenario.html?plan=fit/plan.json` });
  await until(session, 'window.renderReady ? "x" : null', settleLimit, 'the page');
  const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
  if (opened) throw new Error(opened);
  await evaluate(session, `window.runner.then((runner) => runner.messages("${shape}.jsonl"))`);
  const shot = await steadyScreen(session);
  if (process.env.JUI_FIT_SHOTS) writeFileSync(join(process.env.JUI_FIT_SHOTS, `${shape}${webgl ? '-webgl2' : ''}.png`), Buffer.from(shot, 'base64'));
  return { shapes: await evaluate(session, shapesOf(shot)), errors: await evaluate(session, 'window.runner.then((runner) => runner.errors())') };
}

// What fill draws gives both scales of the box, so no box size is written down here.
function expected(shape, [filledWidth, filledHeight]) {
  const natural = radius * 2;
  const contained = Math.min(filledWidth, filledHeight);
  const covered = Math.max(filledWidth, filledHeight);
  const down = Math.min(natural, contained);
  return { contain: [contained, contained], cover: [covered, covered], fill: shape === 'portrait' ? [covered, contained] : [contained, covered], none: [natural, natural], scaleDown: [down, down] };
}

async function main() {
  writePages();
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  const check = (name, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} image fit ${webgl ? 'WebGL2' : 'WebGPU'}: ${name}${ok ? '' : ` ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 500, height: 200, deviceScaleFactor: 1, mobile: false });
    for (const shape of Object.keys(sources)) {
      const { shapes, errors } = await measure(session, server.address().port, shape);
      check(`a ${shape} source shows five circles`, shapes.length === fits.length, JSON.stringify(shapes));
      const wanted = expected(shape, shapes[fits.indexOf('fill')] ?? [0, 0]);
      for (const [index, fit] of fits.entries()) {
        const seen = shapes[index] ?? [0, 0];
        check(`${shape} ${fit} is ${wanted[fit].join('x')} px`, wanted[fit].every((side, axis) => Math.abs(side - seen[axis]) <= slack), JSON.stringify(seen));
      }
      check(`${shape} fill stretches the circle`, Math.abs((shapes[2]?.[0] ?? 0) - (shapes[2]?.[1] ?? 0)) > slack * 4, JSON.stringify(shapes[2]));
      check(`${shape}: the driver reports no error`, errors.length === 0, JSON.stringify(errors));
    }
    await session.send('Emulation.setDeviceMetricsOverride', { width: 500, height: 200, deviceScaleFactor: 2, mobile: false });
    const { shapes, errors } = await measure(session, server.address().port, 'guests');
    check(`${guests} pictures in a row at scale 2 are all there`, shapes.length === guests && errors.length === 0, JSON.stringify([shapes, errors]));
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
