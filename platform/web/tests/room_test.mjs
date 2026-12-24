// room_test.mjs STAGE PROFILE ICD: a table that is too long for one message (#1144, #1145), with the shipped protocol and core. The page keeps
// the rows it had and says that something is missing, the agent hears which limit it met and what to do, and the same table in parts takes
// the note away.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { consoleLines, evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const tables = 'io.github.simplesoftwareorg.jui.table.v1';
const fields = ['name', 'place', 'state', 'owner', 'note'];
const results = [];
let failures = 0;

function check(name, ok, detail = '') {
  results.push(`${ok ? 'ok  ' : 'FAIL'} ${name}${ok ? '' : ` ${detail}`}`);
  if (!ok) failures++;
}

const row = (mark) => (unused, index) => Object.fromEntries(fields.map((field) => [field, `${mark} ${index + 1} ${field}`]));
const rows = (count, mark, juiWindow) => ({ version: '1.0', updateDataModel: { surfaceId: 'main', path: '/rows', value: Array.from({ length: count }, row(mark)), juiWindow } });
const page = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  rows(20, 'first'),
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', '@catalogId': tables, component: 'DataGrid', rows: { '@path': '/rows' }, children: fields, '@accessibility': { label: 'Orders' } },
    ...fields.map((field) => ({ id: field, '@catalogId': tables, component: 'DataColumn', field, title: field })),
  ] } },
];
const shown = (text) => `[...document.querySelectorAll('[data-jui-a11y] *')].some((each) => (each.getAttribute('aria-label') ?? '').includes(${JSON.stringify(text)}) || each.textContent.includes(${JSON.stringify(text)}))`;
const note = 'Some content is not shown';

async function play(session, origin, name, messages) {
  writeFileSync(join(stage, 'room', `${name}.jsonl`), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  await session.send('Page.navigate', { url: `${origin}/plain/index.html?debug&adapter=swiftshader&protocol=protocol.wasm&stream=room/${name}.jsonl` });
  await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
  await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
  await until(session, 'window.juiMessages.some(m => m.type === "fonts") && window.juiMessages.some(m => m.type === "streamed") || null', 60000, 'fonts and stream');
}

async function main() {
  mkdirSync(join(stage, 'room'), { recursive: true });
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 900, height: 600, deviceScaleFactor: 1, mobile: false });
    const origin = `http://127.0.0.1:${server.address().port}`;
    await play(session, origin, 'long', [...page, rows(1000, 'second')]);
    await until(session, `(${shown(note)} && document.querySelector('[data-jui-a11y] [role=grid]')) ? "x" : null`, 20000, 'the note and the table');
    check('the page keeps the rows it had', await evaluate(session, `${shown('first 1 name')} && !${shown('second')}`));
    const heard = await evaluate(session, 'JSON.stringify(window.juiMessages)');
    check('the agent hears the limit, its size and the way out', heard.includes('at most 2047 values and 32768 bytes') && heard.includes('juiWindow'), heard.slice(0, 600));
    check('the core refuses no record', !heard.includes('"type":"rejected"'), heard.slice(0, 600));
    await play(session, origin, 'parts', [...page, rows(1000, 'second'), rows(40, 'third', { offset: 0, length: 1000 })]);
    await until(session, `${shown('third 1 name')} || null`, 20000, 'the rows in parts');
    check('the same table in parts takes the note away', !await evaluate(session, shown(note)));
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  console.log(results.join('\n'));
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(results.join('\n')); console.error(error); process.exit(1); });
