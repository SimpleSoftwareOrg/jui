// platform/android/serve.mjs [--host ADDRESS] [--port PORT] [--replays DIR]: the development server of the Android app, one port for both of its needs.
// Fonts (J17, #36): GET /fonts/<name> only for the chunks tools/fonts/chunks/faces.tsv lists, from that directory.
// The demo agent (#125): GET /<screen>.jsonl starts a session of demo/agent/agent.mjs and answers its first messages as JSONL;
// POST /<screen>/actions takes one A2UI message from the app: an action gets the agent's answer as JSONL, an error (for example
// CATALOG_NOT_FOUND, #112) is logged and answered with nothing. The extra screen `unlinked` asks for a catalog no app links; the extra
// screen `scripts` shows Basic text in Hebrew, which no chunk covers, so the app's AFontMatcher fallback reaches the core (J17, #181).
// Every answer has Content-Length and Connection: close; everything else is 404. Default 127.0.0.1:8040, which the emulator reaches as
// 10.0.2.2:8040 (the app's default; a phone needs `adb reverse tcp:8040 tcp:8040` and `adb shell setprop debug.jui.server 127.0.0.1:8040`).
// The extra screen `toast` shows a Toast that leaves after 15 s (tests/motion.mjs). The extra screen `scenario_<name>` plays the A2UI
// messages of scenarios/basic/<name>.jsonl, or else of scenarios/packages/<name>.jsonl (its input steps are done by hand or adb).
// POST /<screen>/replay takes the replay ring of the app that records (jui_recording_apk, docs/linux.md, "Replay"): with --replays it is kept as
// DIR/<screen>-<n>.log beside the session's messages so far, DIR/<screen>-<n>.jsonl.
// The app picks the screen with `adb shell setprop debug.jui.screen <screen>` (default gallery). Node, no dependencies.
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { createAgent, respond, screens } from '../../demo/agent/agent.mjs';

const root = join(dirname(fileURLToPath(import.meta.url)), '..', '..');
const chunks = join(root, 'tools', 'fonts', 'chunks');
const unlinkedCatalog = 'https://example.org/catalogs/unlinked/catalog.json';
const bodyLimit = 65536;

function option(name, fallback) {
  const index = process.argv.indexOf(name);
  return index > 0 && index + 1 < process.argv.length ? process.argv[index + 1] : fallback;
}

function pinnedNames() {
  const rows = readFileSync(join(chunks, 'faces.tsv'), 'utf8').trim().split('\n').slice(1);
  return new Set(rows.map((row) => row.split('\t')[0]).filter((name) => /^[a-z0-9-]+-[0-9a-f]{12}\.ttf$/.test(name)));
}

function createUnlinked(surfaceId = 'unlinked') {
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId: unlinkedCatalog } },
        { version: '1.0', updateComponents: { surfaceId, components: [{ id: 'root', component: 'Text', text: 'not linked' }] } },
      ];
    },
    act() {
      return [];
    },
  };
}

const basicCatalog = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const extraScreens = { unlinked: createUnlinked, scripts: createScripts, toast: createToast, picker: createPicker, collapse: createCollapse };

function createPicker(surfaceId = 'picker') {
  const dialog = { id: 'dialog', '@catalogId': 'io.github.simplesoftwareorg.jui.overlay.v1', component: 'Dialog', title: 'Trip', open: { '@path': '/open' }, children: ['stay'] };
  const stay = { id: 'stay', '@catalogId': 'io.github.simplesoftwareorg.jui.form.v1', component: 'DateRangePicker', label: 'Stay', start: { '@path': '/from' }, end: { '@path': '/to' }, open: { '@path': '/stayOpen' } };
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId: basicCatalog } },
        { version: '1.0', updateDataModel: { surfaceId, value: { open: true, stayOpen: false, from: '2026-12-24', to: '2026-12-27' } } },
        { version: '1.0', updateComponents: { surfaceId, components: [{ id: 'root', component: 'Column', children: ['dialog'] }, dialog, stay] } },
      ];
    },
    act() {
      return [];
    },
  };
}

function createCollapse(surfaceId = 'collapse') {
  const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
  const display = 'io.github.simplesoftwareorg.jui.display.v1';
  const form = 'io.github.simplesoftwareorg.jui.form.v1';
  const components = [
    { id: 'root', component: 'Column', children: ['dialog'] },
    { id: 'dialog', '@catalogId': overlay, component: 'Dialog', title: 'Choices', open: { '@path': '/open' }, children: ['body'] },
    { id: 'body', component: 'Column', children: ['tree', 'fixed'] },
    { id: 'tree', '@catalogId': display, component: 'Tree', children: ['folder'] },
    { id: 'folder', '@catalogId': display, component: 'TreeItem', label: 'Folder', key: 'folder', expanded: true, children: ['leaf'] },
    { id: 'leaf', '@catalogId': display, component: 'TreeItem', label: 'Leaf', key: 'leaf' },
    { id: 'fixed', '@catalogId': form, component: 'DateRangePicker', label: 'Fixed', start: '2026-12-10', end: '2026-12-12', open: true },
  ];
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId: basicCatalog } },
        { version: '1.0', updateDataModel: { surfaceId, value: { open: true } } },
        { version: '1.0', updateComponents: { surfaceId, components } },
      ];
    },
    act() {
      return [];
    },
  };
}

function createToast(surfaceId = 'toast') {
  const toast = { id: 'toast', '@catalogId': 'io.github.simplesoftwareorg.jui.overlay.v1', component: 'Toast', message: 'Order 42 sent', open: { '@path': '/open' }, duration: 15000 };
  return {
    start() {
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId: basicCatalog } },
        { version: '1.0', updateDataModel: { surfaceId, value: { open: true } } },
        { version: '1.0', updateComponents: { surfaceId, components: [{ id: 'root', component: 'Column', children: ['title', 'toast'] }, { id: 'title', component: 'Text', text: 'Orders' }, toast] } },
      ];
    },
    act() {
      return [];
    },
  };
}

function createScripts(surfaceId = 'scripts') {
  return {
    start() {
      const components = [
        { id: 'root', component: 'Column', children: ['latin', 'hebrew'] },
        { id: 'latin', component: 'Text', text: 'Latin, Кирилица, Ελληνικά' },
        { id: 'hebrew', component: 'Text', text: 'שלום עולם' },
      ];
      return [
        { version: '1.0', createSurface: { surfaceId, catalogId: basicCatalog } },
        { version: '1.0', updateComponents: { surfaceId, components } },
      ];
    },
    act() {
      return [];
    },
  };
}

function createScenario(screen) {
  const name = screen.slice('scenario_'.length);
  const path = ['basic', 'packages'].map((group) => join(root, 'scenarios', group, `${name}.jsonl`)).find(existsSync);
  if (!/^[a-z0-9_]+$/.test(name) || !path) return null;
  const messages = readFileSync(path, 'utf8').trim().split('\n').map((line) => JSON.parse(line)).filter((message) => message.version);
  return () => ({ start: () => messages, act: () => [] });
}

const names = pinnedNames();
const host = option('--host', '127.0.0.1');
const port = Number(option('--port', '8040'));
const replays = option('--replays', null);
const sessions = new Map();
const lines = (messages) => messages.map((message) => `${JSON.stringify(message)}\n`).join('');

function answer(response, status, body, type) {
  response.writeHead(status, { 'Content-Type': type, 'Content-Length': body.length, Connection: 'close' });
  response.end(body);
}

function font(request, response, name) {
  if (!names.has(name)) return false;
  const body = readFileSync(join(chunks, name));
  console.log(`${request.method} ${request.url} 200 ${body.length} bytes`);
  response.setHeader('Cache-Control', 'public, max-age=31536000, immutable');
  answer(response, 200, body, 'font/ttf');
  return true;
}

function start(request, response, screen) {
  const scenario = screen.startsWith('scenario_') ? createScenario(screen) : null;
  if (!screens[screen] && !extraScreens[screen] && !scenario) return false;
  const agent = scenario ? scenario() : extraScreens[screen] ? extraScreens[screen]() : createAgent(screen);
  const first = lines(agent.start());
  sessions.set(screen, { agent, transcript: [first], replays: sessions.get(screen)?.replays ?? 0 });
  const body = Buffer.from(first);
  console.log(`${request.method} ${request.url} 200 session started, ${body.length} bytes`);
  answer(response, 200, body, 'application/jsonl');
  return true;
}

function reply(response, screen, text) {
  const message = JSON.parse(text);
  if (message.error) {
    console.log(`${screen}: error from the app ${JSON.stringify(message.error)}`);
    answer(response, 200, Buffer.alloc(0), 'application/jsonl');
    return;
  }
  const session = sessions.get(screen);
  const messages = lines(respond(session.agent, message));
  session.transcript.push(messages);
  const body = Buffer.from(messages);
  console.log(`${screen}: action ${text.trim()} answered with ${body.length} bytes`);
  answer(response, 200, body, 'application/jsonl');
}

function act(request, response, screen) {
  if (!sessions.has(screen)) return false;
  let text = '';
  request.on('data', (chunk) => {
    text += chunk;
    if (text.length > bodyLimit) request.destroy();
  });
  request.on('end', () => {
    try {
      reply(response, screen, text);
    } catch (error) {
      console.log(`${screen}: refused ${error.message}`);
      answer(response, 400, Buffer.from(`${error.message}\n`), 'text/plain; charset=utf-8');
    }
  });
  return true;
}

function keep(request, response, screen) {
  const session = sessions.get(screen);
  if (!session) return false;
  const chunks = [];
  request.on('data', (chunk) => chunks.push(chunk));
  request.on('end', () => {
    const body = Buffer.concat(chunks);
    const name = `${screen}-${++session.replays}`;
    if (replays) {
      writeFileSync(join(replays, `${name}.log`), body);
      writeFileSync(join(replays, `${name}.jsonl`), session.transcript.join(''));
    }
    console.log(`${screen}: replay ring ${name}, ${body.length} bytes, ${replays ? 'kept' : 'not kept (no --replays)'}`);
    answer(response, 200, Buffer.alloc(0), 'text/plain; charset=utf-8');
  });
  return true;
}

function route(request, response) {
  const path = (request.url ?? '').split('?')[0];
  const fonts = /^\/fonts\/([^/#]+)$/.exec(path);
  const stream = /^\/(\w+)\.jsonl$/.exec(path);
  const actions = /^\/(\w+)\/actions$/.exec(path);
  if (request.method === 'GET' && fonts) return font(request, response, fonts[1]);
  if (request.method === 'GET' && stream) return start(request, response, stream[1]);
  const replay = /^\/(\w+)\/replay$/.exec(path);
  if (request.method === 'POST' && actions) return act(request, response, actions[1]);
  if (request.method === 'POST' && replay) return keep(request, response, replay[1]);
  return false;
}

const server = createServer((request, response) => {
  if (!route(request, response)) {
    console.log(`${request.method} ${request.url} 404`);
    answer(response, 404, Buffer.from('not found\n'), 'text/plain; charset=utf-8');
  }
});

server.listen(port, host, () =>
  console.log(`serve: ${names.size} font chunks on http://${host}:${port}/fonts/, agent screens ${[...Object.keys(screens), ...Object.keys(extraScreens)].map((name) => `/${name}.jsonl`).join(', ')}`));
