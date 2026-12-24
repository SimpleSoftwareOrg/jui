// Mouse moves that change nothing draw nothing (#868): on the real core in the plain driver page, ten moves inside one Button leave the driver's
// drawn count as it was, the move that enters the next Button adds one, and the canvas takes the control's CSS cursor. A canvas resized while the
// mouse moves is cleared by the browser, so it must be drawn again, also when the render worker hears of the new size only after the core drew for it and
// together with the next move: the test holds the resize message back and sends it with one. The page's screenshot at the end must equal the one of the same size drawn at rest.
// An Elapsed clock (#655) asks for a frame at the next whole second and draws about once per second, not once per animation frame, with no input.
// Usage: node idle_test.mjs ROOT STAGE PROFILE ICD
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const label = webgl ? 'WebGL2' : 'WebGPU';
const quietReads = 4;
const readGap = 60;
const settleLimit = 15000;
const insideMoves = 10;
const mostEased = 20;
const resizeHeld = 300;
const movePhase = 3;
const pointerUnit = 64;
const tableCatalog = 'io.github.simplesoftwareorg.jui.table.v1';
const clockWindow = 5000;
const clockLeast = 3;
const clockMost = 7;
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} idle ${label}: ${name}${ok ? '' : ` ${detail}`}`);
  failures += ok ? 0 : 1;
}

const button = (id) => [{ id, component: 'Button', child: `${id}_label`, action: { event: { name: id } } }, { id: `${id}_label`, component: 'Text', text: id }];
const content = [
  { version: '1.0', createSurface: { surfaceId: 'idle', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'idle', components: [{ id: 'root', component: 'Column', children: ['first', 'second'] }, ...button('first'), ...button('second')] } },
];
const clockContent = (started) => [
  { version: '1.0', createSurface: { surfaceId: 'clock', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'clock', value: { run: { started } } } },
  { version: '1.0', updateComponents: { surfaceId: 'clock', components: [
    { id: 'root', component: 'Column', children: ['elapsed'] },
    { id: 'elapsed', '@catalogId': tableCatalog, component: 'Statistic', title: 'Elapsed', value: 0, since: { '@path': '/run/started' } },
  ] } },
];

const drawnNow = (session) => evaluate(session, 'window.juiMessages.filter((message) => message.type === "frame").at(-1)?.drawn ?? 0');

async function steady(session, read) {
  const deadline = Date.now() + settleLimit;
  let last = await read(session);
  for (let same = 0; same < quietReads && Date.now() < deadline;) {
    await sleep(readGap);
    const next = await read(session);
    same = next === last ? same + 1 : 0;
    last = next;
  }
  return last;
}

const move = (session, x, y) => session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
const pointed = (session) => evaluate(session, 'document.getElementById("screen").style.cursor || "default"');
const size = (session, width, height) => evaluate(session, `(() => { const { style } = document.getElementById('screen'); style.width = '${width}px'; style.height = '${height}px'; return true; })()`);
const picture = async (session) => (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;
const lateResize = `(() => {
  const post = Worker.prototype.postMessage;
  Worker.prototype.postMessage = function (message, ...rest) {
    if (message?.type !== 'resize' || !window.resizeLate) return post.call(this, message, ...rest);
    setTimeout(() => {
      post.call(this, message, ...rest);
      window.jui.inject((batch) => batch.pointer(Math.round(performance.now() * 1000), ${movePhase}, 1, ...window.moveAt.map((at) => at * ${pointerUnit}), 0, 0, 0, 0));
      window.resizesSent = true;
    }, ${resizeHeld});
  };
})()`;

// Where the pointer goes is read from the buttons themselves, so that the space around the page may change.
const within = (session, name) => evaluate(session, `(() => { const box = [...document.querySelectorAll('[data-jui-a11y] [role=button]')].find((each) => each.textContent === '${name}' || each.ariaLabel === '${name}').getBoundingClientRect(); return [Math.round(box.x) + 9, Math.round(box.y + box.height / 2)]; })()`);

const motion = (session, value) => session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-reduced-motion', value }] });

// A colour eases into its new look: a few pictures for at most a quarter of a second, and then none (#1501).
async function countEase(session) {
  const [left, firstRow] = await within(session, 'first');
  const [other, secondRow] = await within(session, 'second');
  await move(session, left, firstRow);
  const before = await steady(session, drawnNow);
  await move(session, other, secondRow);
  const drawn = await steady(session, drawnNow) - before;
  check('the move into the next Button draws while its colour eases, then rests', drawn > 1 && drawn <= mostEased, `drawn ${drawn}`);
}

async function countDraws(session) {
  await motion(session, 'reduce');
  const [left, firstRow] = await within(session, 'first');
  const [other, secondRow] = await within(session, 'second');
  await move(session, left, firstRow);
  const entered = await steady(session, drawnNow);
  check('a Button shows the pointer', await pointed(session) === 'pointer', await pointed(session));
  for (let step = 1; step <= insideMoves; step++) {
    await move(session, left + step, firstRow);
    await sleep(readGap);
  }
  const inside = await steady(session, drawnNow);
  check(`${insideMoves} moves inside one Button draw nothing`, inside === entered, `drawn ${entered} then ${inside}`);
  await move(session, other + 10, secondRow);
  const next = await steady(session, drawnNow);
  check('the move into the next Button draws once', next === inside + 1, `drawn ${inside} then ${next}`);
  await move(session, 50, 260);
  check('an empty place draws once and shows the default cursor', await steady(session, drawnNow) === next + 1 && await pointed(session) === 'default', await pointed(session));
  await motion(session, 'no-preference');
  await countEase(session);
}

async function resizeWhileMoving(session) {
  // without the window's size the canvas is no longer the page, and there is no space around it: the button is looked for at this size
  await size(session, 300, 280);
  await steady(session, picture);
  const [left, firstRow] = await within(session, 'first');
  await evaluate(session, `window.moveAt = [${left + 1}, ${firstRow}]`);
  await move(session, left, firstRow);
  const resting = await steady(session, picture);
  await size(session, 240, 240);
  const small = await steady(session, picture);
  await evaluate(session, 'window.resizeLate = true');
  await size(session, 300, 280);
  if (await evaluate(session, 'window.jui.inWorker')) await until(session, 'window.resizesSent || null', settleLimit, 'the held resize');
  else await move(session, left + 1, firstRow);
  const moving = await steady(session, picture);
  check('a canvas resized while the mouse moves is drawn again', moving === resting && moving !== small);
}

async function countClock(session, server) {
  await writeFile(join(stage, 'clock.jsonl'), clockContent(Date.now() - 3000).map((message) => `${JSON.stringify(message)}\n`).join(''));
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=clock.jsonl` });
  await until(session, 'window.juiReady ? "x" : null', 20000, 'the clock page');
  await until(session, 'window.juiReady.then(() => true)', 30000, 'the clock');
  await until(session, 'window.juiMessages.some((message) => message.type === "fonts") && window.juiMessages.some((message) => message.type === "streamed") || null', 60000, 'the clock fonts and stream');
  await until(session, 'window.juiMessages.some((message) => message.type === "package" && message.loaded) ? "x" : null', 30000, 'the table package');
  const before = await steady(session, drawnNow);
  await sleep(clockWindow);
  const after = await drawnNow(session);
  const drawn = after - before;
  check('the Elapsed clock draws about one core frame per second', drawn >= clockLeast && drawn <= clockMost, `drawn ${before} then ${after} over ${clockWindow} ms`);
  const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
  check('the clock page reports no error or rejected record', errors === '[]', errors);
}

async function main() {
  await writeFile(join(stage, 'idle.jsonl'), content.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 300, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: lateResize });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=idle.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'the page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, 'window.juiMessages.some((message) => message.type === "fonts") && window.juiMessages.some((message) => message.type === "streamed") || null', 60000, 'fonts and stream');
    await steady(session, drawnNow);
    await countDraws(session);
    await resizeWhileMoving(session);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
    await countClock(session, server);
    const after = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error with the clock', after.length === 0, after.join(' | '));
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
