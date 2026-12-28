// A page asks for the packages it uses and for no other: `a_page_without_them_loads_no_byte`, for work, code, track and mark (#1700). A page
// for each of the four holds every part of the other three: those three are asked for once each and load, the fourth is not asked for, and
// the words of the parts are in the accessibility mirror, as text or as the name of an element (a progress bar has a name). A page of Basic alone asks for no package at all, and one page holds all four.
// A frame that the browser never gives the worker does not stop the page: the words of the packages come all the same.
// Each page has a server of its own: a package that the browser keeps from the page before would not be asked for.
// Usage: node packages_asked_test.mjs STAGE PROFILE ICD
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { evaluate, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
const wait = 20000;
const basic = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const nothing = { '@path': '/nothing' };
const parts = {
  work: { StateRow: { title: 'Export', label: 'Needs you' }, Badge: { text: 'New' }, PaceBar: { label: 'Tokens' }, Sparkline: { label: 'Seven days', values: nothing }, TreeList: { label: 'Projects', rows: nothing },
    Palette: { label: 'Find', open: nothing, rows: nothing }, MoveList: { label: 'Order', lists: [{ value: 'now', title: 'Now' }], rows: nothing, change: nothing } },
  code: { DiffView: { label: 'Changes', rows: nothing } },
  track: { Spans: { label: 'Run', rows: nothing, bars: nothing, from: 0, to: 9 }, StepMap: { label: 'Steps', steps: nothing, rows: nothing, marks: nothing } },
  mark: { MarkLayer: { label: 'Page', child: 'inside_one' }, Compare: { label: 'Before and now', labels: nothing, children: ['inside_two', 'inside_three'] } },
};
const names = Object.keys(parts);
const manifest = JSON.parse(readFileSync(join(stage, 'catalogs/manifest.json'), 'utf8'));
const packages = Object.fromEntries(Object.entries(manifest.packages).map(([name, file]) => [file, name]));

function pageOf(packs) {
  const used = packs.flatMap((name) => Object.entries(parts[name]).map(([component, given]) => ({ id: component, '@catalogId': `io.github.simplesoftwareorg.jui.${name}.v1`, component, ...given })));
  const inside = packs.includes('mark') ? ['one', 'two', 'three'].map((each) => ({ id: `inside_${each}`, component: 'Text', text: `Inside ${each}` })) : [];
  const own = { id: 'own', component: 'Text', text: 'Basic' };
  return { shown: ['Basic', ...[...used, ...inside].filter(({ open }) => !open).map(({ text, label }) => text ?? label)],
    messages: [{ version: '1.0', createSurface: { surfaceId: 'main', catalogId: basic } },
      { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['own', ...used.map(({ id }) => id)] }, own, ...used, ...inside] } }] };
}

let failures = 0;
function check(what, ok, detail) {
  console.log(`${ok ? 'ok  ' : 'FAIL'} packages asked: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// In the page before its scripts: its worker never gets the Nth animation frame that it asks for.
const without = (nth) => `(() => {
  const Native = window.Worker;
  const frames = 'let asked = 0; const own = self.requestAnimationFrame?.bind(self); if (own) self.requestAnimationFrame = (call) => (++asked === ${nth} ? 0 : own(call));';
  window.Worker = function (url, options) {
    const parts = ['data:text/javascript,' + encodeURIComponent(frames), String(new URL(url, location.href))];
    return new Native(URL.createObjectURL(new Blob(parts.map((each) => 'import ' + JSON.stringify(each) + ';'), { type: 'text/javascript' })), options);
  };
})();`;

async function play(session, name, packs) {
  const { shown, messages } = pageOf(packs);
  writeFileSync(join(stage, `asked/${name}.jsonl`), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  const server = await serve(stage);
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug&protocol=protocol.wasm&stream=asked/${name}.jsonl&render=worker&adapter=swiftshader` });
  const words = "[...document.querySelectorAll('[data-jui-a11y]')].flatMap((mirror) => [mirror.innerText, ...[...mirror.querySelectorAll('[aria-label]')].map((each) => each.getAttribute('aria-label'))]).join('\\n')";
  await until(session, `${JSON.stringify(shown)}.every((each) => ${words}.includes(each)) || null`, wait, `the words of ${name}`)
    .catch(async (error) => check(`${name}: every part shows its words`, false, `${error.message}; shown ${JSON.stringify(await evaluate(session, words))}`));
  const loaded = JSON.parse(await evaluate(session, "JSON.stringify(window.juiMessages.filter(({ type }) => type === 'package').map(({ catalog, loaded }) => [catalog.split('.').at(-2), loaded]))"));
  const asked = server.requests.map((url) => packages[basename(url.split('?')[0])]).filter(Boolean);
  server.close();
  return { asked, loaded };
}

const same = (one, two) => [...one].sort().join() === [...two].sort().join();

async function main() {
  mkdirSync(join(stage, 'asked'), { recursive: true });
  const { chrome, session } = await launch(profile, icd);
  const none = await play(session, 'basic', []);
  check('a page of Basic alone asks for no package', none.asked.length === 0, none.asked.join());
  for (const name of names) {
    const others = names.filter((each) => each !== name);
    const { asked, loaded } = await play(session, `without_${name}`, others);
    check(`a_page_without_them_loads_no_byte: ${name}`, !asked.includes(name), `asked for ${asked.join()}`);
    check(`a page with all parts of ${others.join(', ')} asks for each once and loads it`, same(asked, others) && same(loaded.filter(([, ok]) => ok).map(([each]) => each), others), `asked for ${asked.join()}, told ${JSON.stringify(loaded)}`);
  }
  const all = await play(session, 'all_four', names);
  check('one page holds all parts of the four and loads each once', same(all.asked, names) && same(all.loaded.filter(([, ok]) => ok).map(([each]) => each), names), `asked for ${all.asked.join()}, told ${JSON.stringify(all.loaded)}`);
  for (const nth of [1, 2]) {
    const { result } = await session.send('Page.addScriptToEvaluateOnNewDocument', { source: without(nth) });
    const { loaded } = await play(session, `without_frame_${nth}`, ['work', 'track', 'mark']);
    check(`a page whose worker never gets frame ${nth} loads its packages`, loaded.length === 3, JSON.stringify(loaded));
    await session.send('Page.removeScriptToEvaluateOnNewDocument', { identifier: result.identifier });
  }
  chrome.kill('SIGKILL');
  console.log(`packages asked: ${names.length + 4} pages, ${failures ? `${failures} checks fail` : 'all checks hold'}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
