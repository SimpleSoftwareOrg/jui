// The regular expressions of the core are a file of their own, regex.*.wasm, that the core asks for when a check has a pattern (#265). A page with a
// field and a button that take digits only and begin with letters, behind a server that holds the file back or spoils it:
// - while the file is on its way nothing is red and a press acts at once, for the agent judges it too; when it comes the line shows by itself, the
//   button is off, and a right number lets it act again;
// - a file that is not there, or not the one of the manifest: the page works as while it waits, the host is told, and the console has one line;
// - a page without packages gets the file all the same, from the release that its layout names;
// - a page without a pattern does not ask for it.
// With JUI_TIMING it also tells how long after the fields the line shows when every answer of the server takes 150 ms more.
// Usage: node regex_test.mjs STAGE PROFILE ICD
import { createServer } from 'node:http';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const wait = 20000;
const slowMs = 150;
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const told = 'Digits only';
const checks = (pattern) => (pattern ? { '@checks': [{ condition: { '@call': 'regex', args: { value: { '@path': '/table' }, pattern: '^[0-9]+$' } }, message: told }] } : {});
const messages = (pattern) => [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { table: 'A' } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['table', 'open'] },
    { id: 'table', component: 'TextField', label: 'Table', value: { '@path': '/table' }, ...checks(pattern) },
    { id: 'open', component: 'Button', child: 'words', action: { event: { name: 'open', context: { table: { '@path': '/table' } } } }, ...checks(pattern) },
    { id: 'words', component: 'Text', text: 'Open' }] } },
];
const [ok, abi, bounds] = [0, 2, 4];
const isFile = (name) => /^regex\..*\.wasm$/.test(name);
let failures = 0;
let opened = 0;

function check(what, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} regex: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// `fate`: 'held' until the test lets go, 'absent', 'altered', or nothing.
async function server(inner, fate) {
  const state = { asked: 0, sent: [], free: null };
  const held = new Promise((resolve) => { state.free = resolve; });
  const outer = createServer(async (request, response) => {
    if (request.method === 'POST') {
      const parts = [];
      for await (const part of request) parts.push(part);
      state.sent.push(Buffer.concat(parts).toString());
      response.end();
      return;
    }
    if (fate === 'slow') await sleep(slowMs);
    const reply = await fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
    let bytes = Buffer.from(await reply.arrayBuffer());
    let status = reply.status;
    if (isFile(basename(request.url.split('?')[0]))) {
      state.asked++;
      if (fate === 'held') await held;
      if (fate === 'absent') [status, bytes] = [404, Buffer.alloc(0)];
      if (fate === 'altered') bytes = Buffer.concat([bytes, Buffer.from([0, 1, 0])]);
    }
    response.writeHead(status, Object.fromEntries([...reply.headers].filter(([key]) => ['content-type', 'cache-control'].includes(key))));
    response.end(bytes);
  });
  await new Promise((resolve) => outer.listen(0, '127.0.0.1', resolve));
  return { state, outer, port: outer.address().port };
}

const seen = `(() => {
  const field = document.querySelector('[data-jui-a11y] [role=textbox]');
  const button = document.querySelector('[data-jui-a11y] [role=button]');
  if (!field || !button) return null;
  return JSON.stringify({ wrong: field.getAttribute('aria-invalid') === 'true', off: button.getAttribute('aria-disabled') === 'true' });
})()`;

async function page(inner, fate, { file = 'pattern', more = '' } = {}) {
  const { state, outer, port } = await server(inner, fate);
  const { chrome, session } = await launch(`${profile}-${opened++}`, icd);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 360, height: 300, deviceScaleFactor: 1, mobile: false });
  await session.send('Page.navigate', { url: `http://127.0.0.1:${port}/plain/index.html?debug&adapter=swiftshader&line=off&protocol=protocol.wasm&stream=regex/${file}.jsonl&actions=/actions${more}` });
  const becomes = async (wanted) => {
    for (const end = Date.now() + wait; Date.now() < end; await sleep(20)) if (await evaluate(session, seen) === JSON.stringify(wanted)) return true;
    return false;
  };
  const sends = async (count) => {
    for (const end = Date.now() + wait; Date.now() < end && state.sent.length < count; await sleep(20));
    await sleep(200);
    return state.sent.length === count;
  };
  const press = async () => {
    const [x, y] = JSON.parse(await evaluate(session, `(() => { const { x, y, width, height } = document.querySelector('[data-jui-a11y] [role=button]').getBoundingClientRect(); return JSON.stringify([x + width / 2, y + height / 2]); })()`));
    for (const type of ['mousePressed', 'mouseReleased']) await session.send('Input.dispatchMouseEvent', { type, x, y, button: 'left', clickCount: 1 });
  };
  const hears = () => until(session, 'JSON.stringify(window.juiMessages?.find(({ type, catalog }) => type === "package" && catalog === "regex") ?? null).replace("null", "") || null', wait, 'what became of the file').then(JSON.parse);
  return { session, state, becomes, sends, press, hears, now: () => evaluate(session, seen), close: () => { chrome.kill('SIGKILL'); outer.close(); outer.closeAllConnections(); } };
}

const fine = { wrong: false, off: false };
const refused = { wrong: true, off: true };

async function late(inner) {
  const it = await page(inner, 'held');
  check('on its way: nothing is wrong yet', await it.becomes(fine), await it.now());
  for (const end = Date.now() + wait; Date.now() < end && !it.state.asked; await sleep(20));
  check('on its way: the page has asked for it, before anybody typed', it.state.asked === 1, `${it.state.asked} times`);
  await it.press();
  check('on its way: a press acts at once', await it.sends(1), `${it.state.sent.length} sent`);
  it.state.free();
  check('it has come: the value is wrong and the button off, by themselves', await it.becomes(refused), await it.now());
  check('it has come: the host is told', (await it.hears()).loaded === true, JSON.stringify(await it.hears()));
  await it.press();
  check('it has come: a press does nothing', await it.sends(1), `${it.state.sent.length} sent`);
  const field = JSON.parse(await evaluate(it.session, `(() => { const { x, y, width, height } = document.querySelector('[data-jui-a11y] [role=textbox]').getBoundingClientRect(); return JSON.stringify([x + width / 2, y + height / 2]); })()`));
  for (const type of ['mousePressed', 'mouseReleased']) await it.session.send('Input.dispatchMouseEvent', { type, x: field[0], y: field[1], button: 'left', clickCount: 1 });
  for (const key of ['Home', 'Delete']) for (const type of ['rawKeyDown', 'keyUp']) await it.session.send('Input.dispatchKeyEvent', { type, key, code: key, windowsVirtualKeyCode: key === 'Home' ? 36 : 46 });
  await it.session.send('Input.insertText', { text: '17' });
  check('a right number is fine again', await it.becomes(fine), await it.now());
  await it.press();
  check('and the button acts', await it.sends(2) && it.state.sent[1].includes('17'), JSON.stringify(it.state.sent.slice(1)));
  check('asked for once in all', it.state.asked === 1, `${it.state.asked} times`);
  it.close();
}

async function spoiled(inner, fate, reason) {
  const it = await page(inner, fate);
  const heard = await it.hears();
  check(`${fate}: the host is told`, heard.loaded === false && heard.reason === reason, JSON.stringify(heard));
  check(`${fate}: the value passes`, await it.becomes(fine), await it.now());
  await it.press();
  check(`${fate}: the button acts`, await it.sends(1), `${it.state.sent.length} sent`);
  const lines = consoleLines(it.session).filter((line) => line.includes('regex is not loaded'));
  check(`${fate}: the console has one line`, lines.length === 1, JSON.stringify(consoleLines(it.session)));
  it.close();
}

async function withoutPackages(inner) {
  const it = await page(inner, '', { more: '&packages=' });
  check('a page without packages judges patterns too', await it.becomes(refused), await it.now());
  it.close();
}

async function withoutPattern(inner) {
  const it = await page(inner, '', { file: 'plain' });
  check('a page without a pattern', await it.becomes(fine), await it.now());
  await it.press();
  check('does not ask for the file', await it.sends(1) && it.state.asked === 0, `${it.state.asked} times`);
  it.close();
}

// The core itself, without a page: what the file says of itself (a mark, then the function) is taken only whole and in the file's own window.
function parts() {
  const { layout } = JSON.parse(readFileSync(join(stage, 'catalogs', 'manifest.json')));
  const { slot, memoryFirst } = layout.windows.find(({ name }) => name === 'regex');
  const module = new WebAssembly.Module(readFileSync(join(stage, 'jui.wasm')));
  const memory = new WebAssembly.Memory({ initial: layout.memoryPages, maximum: layout.memoryPages });
  const table = new WebAssembly.Table({ initial: layout.tableSlots, maximum: layout.tableSlots, element: 'anyfunc' });
  const env = { memory, __indirect_function_table: table };
  const imports = Object.fromEntries(WebAssembly.Module.imports(module).map(({ name, kind }) => [name, kind === 'function' ? () => 0 : env[name]]));
  const { jui_web_package_register: register } = new WebAssembly.Instance(module, { env: imports }).exports;
  const words = new Uint32Array(memory.buffer);
  const says = (first, second) => { words.set([first, second], memoryFirst / 4); return register(slot, memoryFirst); };
  const mark = 0x52454758;
  check('the core refuses a part without its function', says(mark, 0) === abi, says(mark, 0));
  check('the core refuses a part with another mark', says(1, 1) === abi, says(1, 1));
  check('the core refuses a part outside its window', register(slot, memoryFirst - 8) === bounds);
  check('the core takes a whole one', says(mark, 1) === ok, says(mark, 1));
}

async function timing(inner) {
  const it = await page(inner, 'slow');
  const both = await until(it.session, `(() => {
    const state = ${seen};
    if (!state) return null;
    const { wrong } = JSON.parse(state);
    window.firstSeen ??= performance.now();
    return wrong ? JSON.stringify([window.firstSeen, performance.now()]) : null;
  })()`, wait, 'the wrong value told').then(JSON.parse);
  console.log(`time: with answers ${slowMs} ms late the fields stand after ${Math.round(both[0])} ms, the wrong value is told ${Math.round(both[1] - both[0])} ms later`);
  it.close();
}

mkdirSync(join(stage, 'regex'), { recursive: true });
for (const [name, pattern] of [['pattern', true], ['plain', false]]) writeFileSync(join(stage, 'regex', `${name}.jsonl`), messages(pattern).map((message) => `${JSON.stringify(message)}\n`).join(''));
const inner = await serve(stage);
try {
  parts();
  await late(inner);
  await spoiled(inner, 'absent', 'fetch');
  await spoiled(inner, 'altered', 'integrity');
  await withoutPackages(inner);
  await withoutPattern(inner);
  if (process.env.JUI_TIMING) await timing(inner);
} finally {
  inner.close();
}
console.log(`regex: ${failures ? `${failures} checks fail` : 'all checks hold'}`);
process.exit(failures ? 1 : 0);
