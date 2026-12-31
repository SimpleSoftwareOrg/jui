// Mouse moves that change nothing draw nothing (#868): on the real core in the plain driver page, ten moves inside one Button leave the driver's
// drawn count as it was, the move that enters the next Button adds one, and the canvas takes the control's CSS cursor. A canvas resized while the
// mouse moves is cleared by the browser, so it must be drawn again, also when the render worker hears of the new size only after the core drew for it and
// together with the next move: the test holds the resize message back and sends it with one. The page's screenshot at the end must equal the one of the same size drawn at rest.
// An Elapsed clock (#655) asks for a frame at the next whole second and draws once per second, not once per animation frame, with no input.
// The frames and the clock are the test's (stepped.mjs): after each move the page goes on until nothing is asked for any more.
// Usage: node idle_test.mjs ROOT STAGE PROFILE ICD
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, until, webgl } from './browser.mjs';
import { observed, open, pass, settle } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const label = webgl ? 'WebGL2' : 'WebGPU';
const insideMoves = 10;
const mostEased = 13;
const movePhase = 3;
const pointerUnit = 64;
const tableCatalog = 'io.github.simplesoftwareorg.jui.table.v1';
const origin = 1766000000000;
const clockSeconds = 5;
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

async function steady(clock, session, read) {
  await settle(clock);
  return read(session);
}

const move = (session, x, y) => session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x, y });
const pointed = (session) => evaluate(session, 'document.getElementById("screen").style.cursor || "default"');
const size = (session, width, height) => observed(session, `(() => { const { style } = document.getElementById('screen'); style.width = '${width}px'; style.height = '${height}px'; })()`);
const picture = async (session) => (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;
const lateResize = `(() => {
  const post = Worker.prototype.postMessage;
  Worker.prototype.postMessage = function (message, ...rest) {
    if (message?.type !== 'resize' || !window.resizeLate) return post.call(this, message, ...rest);
    window.sendResize = () => {
      post.call(this, message, ...rest);
      window.jui.inject((batch) => batch.pointer(Math.round(self.__juiClock.now() * 1000), ${movePhase}, 1, ...window.moveAt.map((at) => at * ${pointerUnit}), 0, 0, 0, 0));
      window.resizeLate = false;
      return true;
    };
  };
})()`;

// Where the pointer goes is read from the buttons themselves, so that the space around the page may change.
const within = (session, name) => evaluate(session, `(() => { const box = [...document.querySelectorAll('[data-jui-a11y] [role=button]')].find((each) => each.textContent === '${name}' || each.ariaLabel === '${name}').getBoundingClientRect(); return [Math.round(box.x) + 9, Math.round(box.y + box.height / 2)]; })()`);

const motion = (session, value) => session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-reduced-motion', value }] });

// A colour eases into its new look: a few pictures for at most a quarter of a second, and then none (#1501).
async function countEase(session, clock) {
  const [left, firstRow] = await within(session, 'first');
  const [other, secondRow] = await within(session, 'second');
  await move(session, left, firstRow);
  const before = await steady(clock, session, drawnNow);
  await move(session, other, secondRow);
  const drawn = await steady(clock, session, drawnNow) - before;
  check('the move into the next Button draws while its colour eases, then rests', drawn > 1 && drawn <= mostEased, `drawn ${drawn}`);
}

async function countDraws(session, clock) {
  await motion(session, 'reduce');
  const [left, firstRow] = await within(session, 'first');
  const [other, secondRow] = await within(session, 'second');
  await move(session, left, firstRow);
  const entered = await steady(clock, session, drawnNow);
  check('a Button shows the pointer', await pointed(session) === 'pointer', await pointed(session));
  for (let step = 1; step <= insideMoves; step++) {
    await move(session, left + step, firstRow);
    await settle(clock);
  }
  const inside = await steady(clock, session, drawnNow);
  check(`${insideMoves} moves inside one Button draw nothing`, inside === entered, `drawn ${entered} then ${inside}`);
  await move(session, other + 10, secondRow);
  const next = await steady(clock, session, drawnNow);
  check('the move into the next Button draws once', next === inside + 1, `drawn ${inside} then ${next}`);
  await move(session, 50, 260);
  check('an empty place draws once and shows the default cursor', await steady(clock, session, drawnNow) === next + 1 && await pointed(session) === 'default', await pointed(session));
  await motion(session, 'no-preference');
  await countEase(session, clock);
}

async function resizeWhileMoving(session, clock) {
  // without the window's size the canvas is no longer the page, and there is no space around it: the button is looked for at this size
  await size(session, 300, 280);
  await steady(clock, session, picture);
  const [left, firstRow] = await within(session, 'first');
  await evaluate(session, `window.moveAt = [${left + 1}, ${firstRow}]`);
  await move(session, left, firstRow);
  const resting = await steady(clock, session, picture);
  await size(session, 240, 240);
  const small = await steady(clock, session, picture);
  await evaluate(session, 'window.resizeLate = true');
  await size(session, 300, 280);
  if (await evaluate(session, 'window.jui.inWorker')) {
    await settle(clock);
    check('the worker has not heard of the new size', await evaluate(session, 'window.sendResize?.() ?? false') === true);
  } else await move(session, left + 1, firstRow);
  const moving = await steady(clock, session, picture);
  check('a canvas resized while the mouse moves is drawn again', moving === resting && moving !== small);
}

async function countClock(session, clock, server) {
  await writeFile(join(stage, 'clock.jsonl'), clockContent(origin - 3000).map((message) => `${JSON.stringify(message)}\n`).join(''));
  await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=clock.jsonl`, { what: 'the clock page' });
  await until(session, 'window.juiMessages.some((message) => message.type === "package" && message.loaded) ? "x" : null', 'the table package');
  // its next second is always due
  await settle(clock, { quiet: 100 });
  const before = await drawnNow(session);
  await pass(clock, clockSeconds * 1000);
  const drawn = await drawnNow(session) - before;
  check('the Elapsed clock draws one core frame per second', drawn === clockSeconds, `drawn ${drawn} in ${clockSeconds} seconds`);
  const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
  check('the clock page reports no error or rejected record', errors === '[]', errors);
}

async function main() {
  await writeFile(join(stage, 'idle.jsonl'), content.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    const clock = await installClock(session, { ownFrames: true, origin });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 400, height: 300, deviceScaleFactor: 1, mobile: false });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: lateResize });
    await open(session, clock, `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=idle.jsonl`);
    await steady(clock, session, drawnNow);
    await countDraws(session, clock);
    await resizeWhileMoving(session, clock);
    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
    await countClock(session, clock, server);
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
