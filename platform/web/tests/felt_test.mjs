// The option `felt` (docs/web-driver.md, "How long a person waits"): one message for each answered press, with the times of the finger and of the
// pictures. The answer comes `late` ms after the action, as from a server, in a stream of its own; it changes the page or says only that it is there.
// An error planted in each part of felt.js ends the measuring and nothing else: the press reaches the agent and the same picture is drawn.
// A page without the option asks for no felt.js and says nothing; one whose felt.js is gone works the same and tells no error.
// Usage: node felt_test.mjs STAGE PROFILE ICD
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const wait = 20000;
const held = 150;
const late = 300;
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['press', 'answer'] },
    { id: 'press', component: 'Button', child: 'label', action: { event: { name: 'press' } } },
    { id: 'label', component: 'Text', text: 'Press' },
    { id: 'answer', component: 'Text', text: { '@path': '/answer' } }] } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { answer: 'none yet' } } },
];
// What stands in for the agent: it answers each press after `late` ms with the lines of `answerTo(press)`.
const agent = `window.actions = [];
window.say = (...lines) => jui.protocol.postMessage({ type: 'stream', url: URL.createObjectURL(new Blob(lines.map((line) => JSON.stringify(line) + '\\n'))), tag: 'answer' });
window.answered = (press) => ({ version: '1.0', juiAnswered: { press } });
window.text = (answer) => ({ version: '1.0', updateDataModel: { surfaceId: 'main', path: '/answer', value: answer } });
window.answerTo = null;
window.seen = 0;
setInterval(() => {
  const all = juiMessages.filter(({ type }) => type === 'action').flatMap(({ json }) => json.split('\\n').filter(Boolean).map((line) => JSON.parse(line).action));
  for (const { metadata } of all.slice(seen)) {
    const press = metadata.extensions.org_simplesoftware_jui_press;
    actions.push(press);
    if (answerTo) setTimeout((lines) => say(...lines), ${late}, answerTo(press));
  }
  seen = all.length;
}, 5);
true`;
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} felt${webgl ? ' (WebGL2)' : ''}: ${name}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

const told = async (session) => JSON.parse(await evaluate(session, 'JSON.stringify(juiMessages.filter(({ type }) => type === "felt"))'));
const errors = (session) => evaluate(session, 'JSON.stringify(juiMessages.filter(({ type }) => type === "error" || type === "rejected"))');
const number = (press) => Number(press.split('-')[1]);
const digest = (session) => evaluate(session, 'jui.debug({ command: "digest" }).then(({ digest }) => digest ?? "none")');
const clock = (session) => evaluate(session, 'performance.timeOrigin + performance.now()');

async function open(session, server, options) {
  const from = server.requests.length;
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&packages=catalogs/felt.json&stream=felt.jsonl${options}` });
  await until(session, 'window.juiReady ? "x" : null', wait, 'the page');
  await until(session, 'juiReady.then(() => true)', wait, 'jui');
  await until(session, 'document.querySelector("[data-jui-a11y] [role=button]") ? "x" : null', wait, 'the button');
  await evaluate(session, agent);
  await sleep(500);
  return () => server.requests.slice(from).filter((url) => /\/felt\.js(\?|$)/.test(url)).length;
}

async function mouse(session, hold = held) {
  const at = JSON.parse(await evaluate(session, `(({ x, y, width, height }) => JSON.stringify({ x: x + width / 2, y: y + height / 2 }))(document.querySelector('[data-jui-a11y] [role=button]').getBoundingClientRect())`));
  const put = (type) => session.send('Input.dispatchMouseEvent', { type, ...at, button: 'left', buttons: type === 'mousePressed' ? 1 : 0, clickCount: 1 });
  await put('mousePressed');
  await sleep(hold);
  await put('mouseReleased');
}

const shows = (session, answer, most = wait) => until(session, `document.querySelector('[data-jui-a11y]').textContent.includes(${JSON.stringify(answer)}) || null`, most, answer);
const count = (session, all) => until(session, `juiMessages.filter(({ type }) => type === 'felt').length >= ${all} || null`, wait, `${all} times`);
const sent = (session, all) => until(session, `actions.length >= ${all} || null`, wait, `${all} actions`);

async function oneAnswer(session) {
  await evaluate(session, 'answerTo = (press) => [text("changed"), answered(press)]; true');
  const before = await clock(session);
  await mouse(session);
  await count(session, 1);
  const after = await clock(session);
  const [{ input, down, up, reacted, drawn }, ...more] = await told(session);
  const detail = JSON.stringify({ input, before, down, reacted, up, drawn, after });
  const [press] = JSON.parse(await evaluate(session, 'JSON.stringify(actions)'));
  check('the number is that of the action', !more.length && input === number(press), `${press} ${detail}`);
  check('all times are on the page\'s clock', before - 1 <= down && drawn <= after + 1, detail);
  check('the finger comes first, then the first picture', down < up && down <= reacted && up - down >= held - 20, detail);
  check('the first picture does not wait for the lift or the answer', reacted < up, detail);
  check('the picture with the answer is later than the answer', drawn - up >= late, detail);
  await shows(session, 'changed');
}

async function nothingChanges(session) {
  await evaluate(session, 'answerTo = (press) => [answered(press)]; true');
  await mouse(session, 20);
  await count(session, 2);
  const [, { up, drawn }] = await told(session);
  check('an answer that changes nothing counts too', drawn - up >= late, JSON.stringify({ up, drawn }));
}

async function byKey(session) {
  for (const type of ['rawKeyDown', 'keyUp']) await session.send('Input.dispatchKeyEvent', { type, key: 'Enter', code: 'Enter', windowsVirtualKeyCode: 13 });
  await count(session, 3);
  const { input, down, up, reacted, drawn } = (await told(session))[2];
  const press = await evaluate(session, 'actions.at(-1)');
  check('a key counts from its own press', input === number(press) && down <= up && down <= reacted && drawn - down >= late && drawn - down < wait, JSON.stringify({ press, input, down, up, reacted, drawn }));
}

async function lateAnswers(session) {
  await evaluate(session, 'answerTo = null; true');
  await mouse(session, 20);
  await sent(session, 4);
  await mouse(session, 20);
  await sent(session, 5);
  await sleep(late);
  check('without an answer nothing is told', (await told(session)).length === 3);
  await evaluate(session, 'say(text("second"), answered(actions[4])); true');
  await count(session, 4);
  await evaluate(session, 'say(text("first, late"), answered(actions[3]), answered("00000000000000ff-7")); true');
  await shows(session, 'first, late');
  await sleep(late);
  const all = await told(session);
  const second = number(await evaluate(session, 'actions[4]'));
  check('the answer to a later press ends the wait for the one before', all.length === 4 && all[3].input === second, JSON.stringify(all.map(({ input }) => input)));
}

async function answeredPage(session) {
  await evaluate(session, 'answerTo = (press) => [text("changed"), answered(press)]; true');
  await mouse(session);
  await shows(session, 'changed');
  await sleep(1000);
}

// `part` of felt.js, as it ships or readable, throws at its first call.
function planted(source, part) {
  const [head, ...more] = source.split(new RegExp(`(?<=\\b${part}\\(\\w*\\)\\s*\\{)`));
  if (more.length !== 1) throw new Error(`felt.js has no one place that is ${part}`);
  return `${head}throw Error('planted');${more[0]}`;
}

async function errorsInside(session, server, wanted) {
  const file = join(stage, 'js/felt.js');
  const source = readFileSync(file, 'utf8');
  try {
    for (const part of ['hear', 'sent', 'drawn']) {
      writeFileSync(file, planted(source, part));
      const lines = consoleLines(session).length;
      const asked = await open(session, server, '&felt');
      const works = await answeredPage(session).then(() => true, () => false);
      const second = works && await mouse(session).then(() => sent(session, 2)).then(() => true, () => false);
      const all = `${await evaluate(session, 'actions.length')} actions, ${(await told(session)).length} times, errors ${await errors(session)}`;
      check(`an error in ${part}: both presses reach the agent and the answer is drawn`, asked() === 1 && works && second, all);
      check(`an error in ${part}: the last picture is the same, no time and no error is told`, await digest(session) === wanted && !(await told(session)).length && await errors(session) === '[]', all);
      // Only a page that draws itself has its console here; a worker has one of its own.
      const ended = consoleLines(session).slice(lines).filter((line) => line.includes('felt ended'));
      check(`an error in ${part}: one line in the console`, ended.length === 1 || (!webgl && !ended.length), ended.join(' | '));
    }
  } finally {
    writeFileSync(file, source);
  }
}

async function main() {
  writeFileSync(join(stage, 'felt.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  // The answers are blob: addresses, to which nothing may be added: a list without the catalogs to tell the agent, as on the site (site/build.sh).
  const { supportedCatalogIds: _, ...list } = JSON.parse(readFileSync(join(stage, 'catalogs/manifest.json'), 'utf8'));
  writeFileSync(join(stage, 'catalogs/felt.json'), JSON.stringify(list));
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 640, height: 400, deviceScaleFactor: 1, mobile: false });
    await session.send('Emulation.setEmulatedMedia', { features: [{ name: 'prefers-reduced-motion', value: 'reduce' }] });
    const plain = await open(session, server, '');
    await answeredPage(session);
    const wanted = await digest(session);
    check('a page without the option asks for no felt.js and tells nothing', plain() === 0 && !(await told(session)).length, `${plain()} requests`);
    const measured = await open(session, server, '&felt');
    await answeredPage(session);
    check('with it the last picture is the same', await digest(session) === wanted && wanted !== 'none', wanted);
    check('one request for felt.js', measured() === 1, `${measured()}`);
    await open(session, server, '&felt');
    await oneAnswer(session);
    await nothingChanges(session);
    await byKey(session);
    await lateAnswers(session);
    check('no error', await errors(session) === '[]', await errors(session));
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no line in the console', !lines.length, lines.join(' | '));
    await errorsInside(session, server, wanted);
    server.absent = /\/felt\.js$/;
    const gone = await open(session, server, '&felt');
    await answeredPage(session);
    check('without its file the page works and tells no error', gone() >= 1 && await errors(session) === '[]' && !(await told(session)).length, await errors(session));
    check('and its last picture is the same', await digest(session) === wanted);
  } finally {
    chrome.kill('SIGKILL');
    server.close();
  }
  process.exit(failures ? 1 : 0);
}

await main();
