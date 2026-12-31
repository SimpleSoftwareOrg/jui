// A file of the start that fails once or comes late costs a person nothing, and one that never comes is told to the host (#1253). One page that
// shows letters, an icon, a picture and a component of a package with a semibold figure, opened behind a server that spoils files:
// - every file refused the first time, every file 5 s late, every file in drops (longer than a try may be silent, never silent that long):
//   the last picture is the good one;
// - a font answered at the third try only: the page is drawn before, the last picture is the good one, and the replay ring tells it;
// - one file never answered, each in its turn: the host gets a message that names it, the page then asks no more, and without a font it is
//   drawn all the same;
// - a file that is not there (404) is asked for once;
// - a picture refused as often as it is asked for stays grey and comes when the person comes back to the page (#1397).
// - the list of the fonts, a font, a package, signs.js, tile.js, text_input.js and a11y.js refused five times: left alone, also while the page is hidden, and asked for
//   again when the person comes back; five times more at most for each return, and never again after a 404.
// The line of a page that does not start (start_line_test.mjs) is off: here an empty page is empty.
// The files that the page itself imports (main.js and what it imports) are the host's to load, and are not spoiled for the page.
// Timers on the page and in the workers run ten times as fast, and so do the 5 s. Not where the number of tries is counted: there a thread that got no
// turn for 1 s would find the time for the answer over before it sees the answer that has come.
// Usage: node start_files_test.mjs STAGE PROFILE ICD
import { execFileSync } from 'node:child_process';
import { createHash, X509Certificate } from 'node:crypto';
import { createSecureServer } from 'node:http2';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { crc32, deflateSync } from 'node:zlib';
import { evaluate, frames, installClock, launch, serve, until } from './browser.mjs';

const [stage, profile, icd] = process.argv.slice(2);
process.setMaxListeners(0);
const lateMs = 5000;
const drops = 6;
const dropMs = 3000;
const quietMs = 10000;
const firstPauseMs = 500;
const tries = 5;
const beside = 4;
const rest = 60000;
const headerFonts = 152;
const chart = 'io.github.simplesoftwareorg.jui.chart.v1';
const messages = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [
    { id: 'root', component: 'Column', children: ['words', 'sign', 'figure', 'photo'] },
    { id: 'words', component: 'Text', text: 'Letters' },
    { id: 'sign', component: 'Icon', name: 'favorite' },
    { id: 'figure', '@catalogId': chart, component: 'Kpi', label: 'Guests', value: 312 },
    { id: 'photo', component: 'Image', url: 'ORIGIN/start/photo.png', description: 'Photo', variant: 'smallFeature' }] } },
];

const party = [messages[0], { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Text', text: '🎉 Letters' }] } }];

const manifest = JSON.parse(readFileSync(join(stage, 'catalogs/manifest.json'), 'utf8'));
const fonts = JSON.parse(readFileSync(join(stage, 'fonts/fonts.json'), 'utf8'));
const family = fonts.families[fonts.default];
const fontFile = (part) => fonts.files.findIndex((file, index) => family.includes(index) && file.includes(part));
// What the host is told about a file that never comes: a message that names it, or the number of the font.
const named = (name) => (all) => all.some(({ type, error }) => type === 'error' && String(error).includes(name));
const font = (part) => ({ file: fonts.files[fontFile(part)], told: (all) => all.some(({ type, results }) => type === 'fonts' && results.some(({ file, status }) => file === fontFile(part) && status === 'fetch')), drawn: true });
const fontFiles = ['regular-latin', 'semibold-latin', 'icons'].map((part) => fonts.files[fontFile(part)]);
const files = [
  // Without a worker there is nobody to tell it but startJui itself.
  { file: 'render_host.js', told: (all, refused) => refused.includes('render_host.js'), askers: 2 },
  ...['transport.js', 'jui.wasm', 'protocol.wasm', 'quad.wgsl'].map((file) => ({ file, told: named(file) })),
  { file: 'manifest.json', told: named('manifest.json'), askers: 2 },
  { file: 'fonts.json', told: named('fonts.json'), drawn: true },
  font('regular-latin'), font('semibold-latin'), font('icons'),
  { file: manifest.packages.chart, told: (all) => all.some(({ type, catalog, loaded, reason }) => type === 'package' && catalog === chart && !loaded && reason === 'fetch'), drawn: true },
  // The host is not told about a picture: its box stays grey (#1397).
  { file: 'photo.png', drawn: true },
  { file: 'text_input.js', told: named('text_input.js'), drawn: true },
  { file: 'a11y.js', told: named('a11y.js'), drawn: true },
];

// A file without which the page goes on.
const back = [
  ...files.filter(({ file }) => file === 'fonts.json' || file === fontFiles[0] || file === manifest.packages.chart),
  { file: 'signs.js', stream: 'party', told: named('signs.js'), holds: async (session, before) => ![before, ''].includes(await picture(session)) },
  { file: 'tile.js', page: 'quick_tile.html', holds: (session) => evaluate(session, `!!document.getElementById('screen').tile`) },
  { file: 'text_input.js', told: named('text_input.js'), holds: (session) => evaluate(session, `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/text_input.js') && entry.responseStatus === 200)`) },
  { file: 'a11y.js', told: named('a11y.js'), holds: (session) => evaluate(session, `performance.getEntriesByType('resource').some((entry) => entry.name.includes('/a11y.js') && entry.responseStatus === 200)`) },
];

function photo() {
  const chunk = (name, data) => {
    const body = Buffer.concat([Buffer.from(name), data]);
    const [length, sum] = [Buffer.alloc(4), Buffer.alloc(4)];
    length.writeUInt32BE(data.length);
    sum.writeUInt32BE(crc32(body));
    return Buffer.concat([length, body, sum]);
  };
  const head = Buffer.from([0, 0, 0, 40, 0, 0, 0, 40, 8, 2, 0, 0, 0]);
  const rows = Buffer.concat(Array.from({ length: 40 }, () => Buffer.concat([Buffer.from([0]), Buffer.alloc(120, Buffer.from([200, 40, 60]))])));
  return Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', head), chunk('IDAT', deflateSync(rows)), chunk('IEND', Buffer.alloc(0))]);
}

function writePage() {
  const base = join(stage, 'start');
  mkdirSync(base, { recursive: true });
  writeFileSync(join(base, 'page.jsonl'), messages.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(base, 'party.jsonl'), party.map((message) => `${JSON.stringify(message)}\n`).join(''));
  writeFileSync(join(base, 'photo.png'), photo());
  const page = readFileSync(join(stage, 'index.html'), 'utf8');
  const tag = /<script type="module" src="([^"]+)"><\/script>/;
  if (!tag.test(page)) throw new Error('index.html has no module script');
  writeFileSync(join(stage, 'quick_index.html'), page.replace(tag, (whole, source) => `<script type="module">await import('./${source}'); window.juiReady.catch((error) => { window.refusedToStart = String(error); });</script>`));
  writeFileSync(join(stage, 'quick_tile.html'), readFileSync(join(stage, 'quick_index.html'), 'utf8').replace('</style>', 'body{height:3000px}canvas{width:300px;height:300px}</style>'));
}

function certificate(folder) {
  mkdirSync(folder, { recursive: true });
  const [key, cert] = [join(folder, 'key.pem'), join(folder, 'cert.pem')];
  execFileSync('openssl', ['req', '-x509', '-newkey', 'rsa:2048', '-nodes', '-days', '1', '-subj', '/CN=127.0.0.1', '-addext', 'subjectAltName=IP:127.0.0.1', '-keyout', key, '-out', cert], { stdio: 'ignore' });
  const tls = { key: readFileSync(key), cert: readFileSync(cert) };
  const spki = new X509Certificate(tls.cert).publicKey.export({ type: 'spki', format: 'der' });
  return { tls, flag: `--ignore-certificate-errors-spki-list=${createHash('sha256').update(spki).digest('base64')}` };
}

const regexAfterKeywords = new Set(['return', 'throw', 'case', 'typeof', 'void', 'delete', 'in', 'instanceof', 'of', 'new', 'yield', 'await', 'else', 'do']);

function skipQuoted(source, start, quote) {
  let index = start + 1;
  while (index < source.length) {
    if (source[index] === '\\') index += 2;
    else if (source[index] === quote) return index + 1;
    else index++;
  }
  return source.length;
}

function skipRegex(source, start) {
  let index = start + 1;
  let inClass = false;
  while (index < source.length) {
    const ch = source[index];
    if (ch === '\\') index += 2;
    else if (ch === '[') { inClass = true; index++; }
    else if (ch === ']') { inClass = false; index++; }
    else if (ch === '/' && !inClass) {
      index++;
      while (index < source.length && /[a-z]/i.test(source[index])) index++;
      return index;
    } else index++;
  }
  return source.length;
}

function findImportArgEnd(source, openParen) {
  const stack = ['('];
  let index = openParen + 1;
  let allowRegex = true;
  let prevChar = '';
  let hasTopComma = false;
  while (index < source.length && stack.length) {
    const ch = source[index];
    if (stack.at(-1) === '`') {
      if (ch === '\\') index += 2;
      else if (ch === '`') { stack.pop(); allowRegex = false; prevChar = '`'; index++; }
      else if (ch === '$' && source[index + 1] === '{') { stack.push('${'); allowRegex = true; prevChar = '{'; index += 2; }
      else index++;
      continue;
    }
    if (/\s/.test(ch)) { index++; continue; }
    if (ch === '\'' || ch === '"') { index = skipQuoted(source, index, ch); allowRegex = false; prevChar = ch; continue; }
    if (ch === '`') { index++; stack.push('`'); prevChar = ch; continue; }
    if (ch === '/' && source[index + 1] === '/') {
      const end = source.indexOf('\n', index + 2);
      index = end < 0 ? source.length : end + 1;
      continue;
    }
    if (ch === '/' && source[index + 1] === '*') {
      const end = source.indexOf('*/', index + 2);
      index = end < 0 ? source.length : end + 2;
      continue;
    }
    if (ch === '/' && allowRegex) { index = skipRegex(source, index); allowRegex = false; prevChar = '/'; continue; }
    if (ch === '(' || ch === '[' || ch === '{') { stack.push(ch); allowRegex = true; prevChar = ch; index++; continue; }
    if (ch === ')' || ch === ']' || ch === '}') {
      stack.pop();
      allowRegex = false;
      prevChar = ch;
      index++;
      if (!stack.length) return { end: index, hasTopComma };
      continue;
    }
    if (ch === ',' && stack.length === 1) hasTopComma = true;
    if (/[A-Za-z_$]/.test(ch)) {
      let end = index + 1;
      while (end < source.length && /[\w$]/.test(source[end])) end++;
      allowRegex = prevChar !== '.' && regexAfterKeywords.has(source.slice(index, end));
      prevChar = source[end - 1];
      index = end;
      continue;
    }
    if (/\d/.test(ch)) {
      let end = index + 1;
      while (end < source.length && /[\w.]/.test(source[end])) end++;
      allowRegex = false;
      prevChar = source[end - 1];
      index = end;
      continue;
    }
    allowRegex = '([,{;:?!=&|^~+-*%<>/'.includes(ch);
    prevChar = ch;
    index++;
  }
  return null;
}

function wrapDynamicImports(source) {
  let out = '';
  let index = 0;
  let allowRegex = true;
  let prevChar = '';
  const templateBraces = [];
  while (index < source.length) {
    const ch = source[index];
    if (templateBraces.length && templateBraces.at(-1) === 'text') {
      if (ch === '\\') { out += source.slice(index, index + 2); index += 2; continue; }
      if (ch === '`') { out += ch; templateBraces.pop(); allowRegex = false; prevChar = '`'; index++; continue; }
      if (ch === '$' && source[index + 1] === '{') {
        out += '${';
        templateBraces.push(1);
        allowRegex = true;
        prevChar = '{';
        index += 2;
        continue;
      }
      out += ch;
      index++;
      continue;
    }
    if (/\s/.test(ch)) { out += ch; index++; continue; }
    if (ch === '\'' || ch === '"') {
      const end = skipQuoted(source, index, ch);
      out += source.slice(index, end);
      index = end;
      allowRegex = false;
      prevChar = ch;
      continue;
    }
    if (ch === '`') {
      out += ch;
      templateBraces.push('text');
      index++;
      continue;
    }
    if (ch === '/' && source[index + 1] === '/') {
      const end = source.indexOf('\n', index + 2);
      const stop = end < 0 ? source.length : end + 1;
      out += source.slice(index, stop);
      index = stop;
      continue;
    }
    if (ch === '/' && source[index + 1] === '*') {
      const end = source.indexOf('*/', index + 2);
      const stop = end < 0 ? source.length : end + 2;
      out += source.slice(index, stop);
      index = stop;
      continue;
    }
    if (ch === '/' && allowRegex) {
      const end = skipRegex(source, index);
      out += source.slice(index, end);
      index = end;
      allowRegex = false;
      prevChar = '/';
      continue;
    }
    if (ch === '{' && templateBraces.length) {
      templateBraces[templateBraces.length - 1]++;
      out += ch;
      allowRegex = true;
      prevChar = ch;
      index++;
      continue;
    }
    if (ch === '}' && templateBraces.length) {
      templateBraces[templateBraces.length - 1]--;
      if (templateBraces.at(-1) === 0) templateBraces.pop();
      out += ch;
      allowRegex = false;
      prevChar = ch;
      index++;
      continue;
    }
    if (/[A-Za-z_$]/.test(ch)) {
      let end = index + 1;
      while (end < source.length && /[\w$]/.test(source[end])) end++;
      const word = source.slice(index, end);
      if (word === 'import' && prevChar !== '.') {
        let open = end;
        while (open < source.length && /\s/.test(source[open])) open++;
        if (source[open] === '(') {
          const parsed = findImportArgEnd(source, open);
          if (parsed && !parsed.hasTopComma) {
            const arg = wrapDynamicImports(source.slice(open + 1, parsed.end - 1));
            out += `((__juiImportUrl) => self.__juiClock.trackImport(__juiImportUrl, () => import(__juiImportUrl)))(new URL(${arg}, import.meta.url).href)`;
            index = parsed.end;
            allowRegex = false;
            prevChar = ')';
            continue;
          }
        }
      }
      out += word;
      allowRegex = prevChar !== '.' && regexAfterKeywords.has(word);
      prevChar = word.at(-1);
      index = end;
      continue;
    }
    if (/\d/.test(ch)) {
      let end = index + 1;
      while (end < source.length && /[\w.]/.test(source[end])) end++;
      out += source.slice(index, end);
      allowRegex = false;
      prevChar = source[end - 1];
      index = end;
      continue;
    }
    out += ch;
    allowRegex = '([,{;:?!=&|^~+-*%<>/'.includes(ch);
    prevChar = ch;
    index++;
  }
  return out;
}

const scriptLoadedWithoutAlive = new Set(['render_host.js', 'transport.js', 'text_input.js', 'a11y.js']);
const loadFetchedFiles = files.map(({ file }) => file).filter((file) => !scriptLoadedWithoutAlive.has(file));
const loadFetchedSet = new Set(loadFetchedFiles);
const askersOf = (name) => files.find(({ file }) => file === name)?.askers ?? 1;
let tlsInfo;

async function spoiler(inner, spoil, tls) {
  let releaseHeld;
  const heldPromise = new Promise((resolve) => { releaseHeld = resolve; });
  const sessions = new Set();
  const state = {
    spoil,
    asked: new Map(),
    retried: new Set(),
    received: new Map(),
    receivedApp: new Map(),
    ended: new Map(),
    endedApp: new Map(),
    totalReceived: 0,
    totalEnded: 0,
    aliveBytes: 0,
    held: true,
    inFlight: 0,
    lateQueue: [],
    releaseHeld: () => { state.held = false; releaseHeld(); },
    flushLate: () => {
      const resumed = state.lateQueue.splice(0);
      state.inFlight += resumed.length;
      for (const resume of resumed) resume();
    },
    park: () => new Promise((resolve) => state.lateQueue.push(resolve)),
  };
  const outer = createSecureServer(tls, async (request, response) => {
    const reqUrl = new URL(request.url, 'https://127.0.0.1');
    const key = reqUrl.pathname + reqUrl.search;
    const pathname = reqUrl.pathname;
    const name = basename(pathname);
    const byPage = request.headers['sec-fetch-dest'] === 'script' && !request.headers.referer?.includes('blob:') && /(quick_)?(index|tile)\.html/.test(request.headers.referer ?? '');
    const track = request.headers['sec-fetch-dest'] !== 'document' && !/(quick_)?(index|tile)\.html$/.test(pathname);
    let endedOnce = false;
    const markEnded = () => {
      if (!track || endedOnce) return;
      endedOnce = true;
      state.ended.set(key, (state.ended.get(key) ?? 0) + 1);
      if (!byPage) state.endedApp.set(key, (state.endedApp.get(key) ?? 0) + 1);
      state.totalEnded++;
    };
    if (track) {
      state.received.set(key, (state.received.get(key) ?? 0) + 1);
      state.totalReceived++;
      if (!byPage) state.receivedApp.set(key, (state.receivedApp.get(key) ?? 0) + 1);
    }
    const times = (state.asked.get(name) ?? 0) + (byPage ? 0 : 1);
    state.asked.set(name, times);
    if (!byPage && name === 'render_host.js' && /\?\d+$/.test(request.url)) state.retried.add(name);
    const fate = byPage ? '' : state.spoil(name, times);
    if (fate === 'never') return;
    if (fate === 'late') await state.park();
    else if (fate === 'refuse') { response.writeHead(503); response.end(); markEnded(); return; }
    else if (fate === 'absent') { response.writeHead(404); response.end(); markEnded(); return; }
    else state.inFlight++;
    try {
      const get = () => fetch(`http://127.0.0.1:${inner.address().port}${request.url}`);
      const reply = await get().catch(get);
      response.writeHead(reply.status, Object.fromEntries([...reply.headers].filter(([key]) => ['content-type', 'cache-control'].includes(key))));
      let bytes = Buffer.from(await reply.arrayBuffer());
      if (name === 'page.jsonl') bytes = Buffer.from(String(bytes).replace('ORIGIN', `https://${request.headers[':authority'] || request.headers.host}`));
      if (reply.ok && pathname.endsWith('.js')) bytes = Buffer.from(wrapDynamicImports(String(bytes)));
      const countAlive = reply.ok && loadFetchedSet.has(name);
      if (fate === 'held' && state.held && bytes.length > 1) {
        if (countAlive) state.aliveBytes += 1;
        response.write(bytes.subarray(0, 1));
        bytes = bytes.subarray(1);
        state.inFlight--;
        await heldPromise;
        state.inFlight++;
      }
      for (let drop = 0; fate === 'drops' && drop < drops; drop++) {
        if (response.destroyed || response.writableEnded || request.aborted) break;
        const chunk = bytes.subarray(Math.floor(bytes.length * drop / drops), Math.floor(bytes.length * (drop + 1) / drops));
        if (countAlive) state.aliveBytes += chunk.length;
        response.write(chunk);
        state.inFlight--;
        await state.park();
      }
      if (!response.destroyed && !response.writableEnded && !request.aborted) {
        if (fate !== 'drops' && countAlive) state.aliveBytes += bytes.length;
        response.end(fate === 'drops' ? '' : bytes);
        markEnded();
      }
    } finally {
      state.inFlight--;
    }
  });
  outer.on('session', (http2Session) => {
    sessions.add(http2Session);
    http2Session.on('error', () => {});
    http2Session.once('close', () => sessions.delete(http2Session));
  });
  const closeOuter = () => {
    for (const http2Session of sessions) http2Session.destroy();
    outer.close();
  };
  await new Promise((resolve) => outer.listen(0, '127.0.0.1', resolve));
  return { state, closeOuter, port: outer.address().port };
}

const told = async (session) => JSON.parse(await evaluate(session, 'JSON.stringify((window.juiMessages ?? []).filter(({ type }) => ["error", "fonts", "package"].includes(type)))'));
const picture = async (session) => (await session.send('Page.captureScreenshot', { format: 'png' })).result?.data ?? '';

// How many fonts the session began with: the replay ring's header names them (JuiReplayHeader, core/replay/replay.h).
const fontsInRing = async (session) => evaluate(session, `window.jui.uploadReplay(false, '').then(({ ring }) => {
  const view = new DataView(ring.buffer ?? ring);
  return [0, 1, 2, 3, 4, 5, 6].filter((slot) => view.getBigUint64(${headerFonts} + 8 * slot, true)).length;
})`);

let opened = 0;
const records = '&replay=none'; // the page loads the core with the ring, and sends the ring nowhere
async function open(inner, spoil, page = 'quick_index.html', more = '', stream = 'page') {
  const { state, closeOuter, port } = await spoiler(inner, spoil, tlsInfo.tls);
  const { chrome, session } = await launch(`${profile}-${opened++}`, icd, [tlsInfo.flag]);
  const clock = await installClock(session);
  await session.send('Emulation.setDeviceMetricsOverride', { width: 360, height: 420, deviceScaleFactor: 1, mobile: false });
  await session.send('Page.navigate', { url: `https://127.0.0.1:${port}/plain/${page}?debug&protocol=protocol.wasm&stream=start/${stream}.jsonl&render=worker&adapter=swiftshader&line=off${more}` });
  return { session, clock, state, asked: state.asked, release: state.releaseHeld, close: () => { chrome.kill('SIGKILL'); closeOuter(); } };
}

// The photo's red anywhere on the page: a picture that is still to come would make a wrong page the good one.
const points = Array.from({ length: 18 * 21 }, (_, index) => [index % 18 * 20 + 10, Math.floor(index / 18) * 20 + 10]);
const photoShown = `jui.debug({ command: "pixels", points: ${JSON.stringify(points)} }).then(({ pixels }) => pixels.some(([red, green, blue]) => red > 180 && green < 60 && blue < 80) || null)`;

async function good(inner) {
  const { session, close } = await open(inner, () => '', undefined, records);
  await until(session, 'window.juiMessages?.some(({ type, loaded }) => type === "package" && loaded) && window.juiMessages.some(({ type }) => type === "fonts") || null', 'the good page');
  await until(session, photoShown, 'the photo');
  let [last, same] = ['', 0];
  await until(session, async () => {
    const now = await picture(session);
    same = now === last ? same + 1 : 0;
    last = now;
    return same >= 5;
  }, 'a steady good picture');
  const all = await told(session);
  const ring = await fontsInRing(session);
  close();
  if (all.some(({ type, results }) => type === 'error' || results?.some(({ status }) => status))) throw new Error(`the good page is not good: ${JSON.stringify(all)}`);
  return { picture: last, fonts: ring };
}

async function becomes(session, holds, what = 'condition') {
  return until(session, holds, what).then(() => true, () => false);
}

async function isQuiescent(clock, state) {
  if (state.inFlight > 0) return false;
  const beforeLate = state.lateQueue.length;
  const beforeRec = state.totalReceived;
  const beforeEnd = state.totalEnded;
  const beforeAlive = state.aliveBytes;
  const net = await clock.netState();
  if (state.inFlight > 0 || state.lateQueue.length !== beforeLate || state.totalReceived !== beforeRec || state.totalEnded !== beforeEnd || state.aliveBytes !== beforeAlive) return false;
  if (net.streamBytes < state.aliveBytes || net.pendingWorkerMessages > 0 || net.pendingPageMessages > 0 || net.pendingWork > 0) return false;
  for (const [url, awaiting] of Object.entries(net.awaiting)) {
    if (awaiting > 0 && (net.started[url] ?? 0) > (state.receivedApp.get(url) ?? 0)) return false;
  }
  for (const [url, ended] of state.ended) {
    const done = (net.settled[url] ?? 0) + (net.aborted[url] ?? 0) + (net.resourceSettled[url] ?? 0);
    if (done < ended) return false;
  }
  for (const [url, ended] of state.endedApp) {
    const importStartedCount = net.importStarted[url] ?? 0;
    if (importStartedCount > 0 && (net.importDone[url] ?? 0) < Math.min(importStartedCount, ended)) return false;
  }
  const settledAgain = await clock.netState();
  return settledAgain.pendingWorkerMessages === 0
    && settledAgain.pendingPageMessages === 0
    && settledAgain.pendingWork === 0
    && settledAgain.totalStarted === net.totalStarted
    && settledAgain.totalSettled === net.totalSettled
    && settledAgain.totalAborted === net.totalAborted
    && settledAgain.totalResourceSettled === net.totalResourceSettled
    && settledAgain.totalImportStarted === net.totalImportStarted
    && settledAgain.totalImportDone === net.totalImportDone
    && settledAgain.totalAwaiting === net.totalAwaiting
    && settledAgain.workers === net.workers
    && settledAgain.streamBytes === net.streamBytes
    && state.inFlight === 0
    && state.lateQueue.length === beforeLate
    && state.totalReceived === beforeRec
    && state.totalEnded === beforeEnd
    && state.aliveBytes === beforeAlive;
}

async function waitQuiescent(session, clock, state, what) {
  return until(session, () => isQuiescent(clock, state), what);
}

async function pumpUntil(session, clock, state, holds, what, stepMs = null) {
  return until(session, async () => {
    if (await holds()) return true;
    if (!await isQuiescent(clock, state)) return holds();
    if (state.lateQueue.length > 0) {
      if (stepMs !== null) await clock.advance(stepMs);
      state.flushLate();
    } else {
      await clock.advanceNext(firstPauseMs);
    }
    return holds();
  }, what).then(() => true, () => false);
}

let failures = 0;
function check(what, ok, detail) {
  console.log(`${ok ? 'ok  ' : 'FAIL'} start files: ${what}${ok ? '' : `: ${detail}`}`);
  failures += ok ? 0 : 1;
}

// A file that is not there. Without the core nothing is drawn, so this page is also what an empty one looks like.
async function absent(inner) {
  const { session, asked, close } = await open(inner, (name) => (name === 'jui.wasm' ? 'absent' : ''), 'index.html');
  const heard = await becomes(session, async () => named('jui.wasm')(await told(session)), 'jui.wasm absent');
  check('a file that is not there: the host is told', heard, JSON.stringify(await told(session)));
  check('a file that is not there: asked for once', asked.get('jui.wasm') === 1, `asked ${asked.get('jui.wasm')} times`);
  check('a page that records nothing does not ask for the recording core', !asked.has('jui.recording.wasm'), `${asked.get('jui.recording.wasm')} times`);
  const empty = await picture(session);
  close();
  return empty;
}

// A host that asks for a recording and does not ship its core: the page says which file is missing, and does not go on without a ring.
async function noRecording(inner, empty) {
  const { session, asked, close } = await open(inner, (name) => (name === 'jui.recording.wasm' ? 'absent' : ''), 'index.html', records);
  const heard = await becomes(session, async () => named('jui.recording.wasm')(await told(session)), 'jui.recording.wasm absent');
  check('the recording core is not there: the host is told its name', heard, JSON.stringify(await told(session)));
  check('the recording core is not there: the page does not start on the plain one', !asked.has('jui.wasm') && await picture(session) === empty, JSON.stringify([...asked]));
  close();
}

const spoiled = (name) => files.some(({ file }) => file === name);

async function heals(inner, wanted, what, spoil, stepMs = null, checkedFiles = null) {
  const { session, clock, state, asked, close } = await open(inner, (name, times) => (spoiled(name) ? spoil(times) : ''));
  const same = await pumpUntil(session, clock, state, async () => await picture(session) === wanted, what, stepMs);
  check(`${what}: the good picture in the end`, same, `asked ${JSON.stringify([...asked].filter(([name]) => spoiled(name)))}, told ${JSON.stringify(await told(session)).slice(0, 400)}`);
  if (checkedFiles) {
    const retried = checkedFiles.filter((name) => state.retried.has(name) || (asked.get(name) ?? 0) > askersOf(name)).map((name) => [name, asked.get(name)]);
    check(`${what}: no checked file is retried`, retried.length === 0, JSON.stringify(retried));
  }
  close();
}

async function never(inner, empty, { file, told: hears, drawn, askers = 1 }) {
  const { session, clock, state, asked, close } = await open(inner, (name) => (name === file ? 'never' : ''));
  if (hears) {
    const heard = await pumpUntil(session, clock, state, async () => hears(await told(session), await evaluate(session, 'window.refusedToStart ?? ""')), `${file} told`);
    check(`${file} never answered: the host is told`, heard, JSON.stringify(await told(session)).slice(0, 300));
  }
  if (drawn) check(`${file} never answered: the rest of the page is drawn`, await pumpUntil(session, clock, state, async () => ![empty, ''].includes(await picture(session)), `${file} drawn`), 'the page stays empty');
  const enough = await pumpUntil(session, clock, state, async () => (asked.get(file) ?? 0) >= tries, `${file} tries`);
  await waitQuiescent(session, clock, state, `${file} settled`);
  await clock.advance(rest);
  await frames(session, 5);
  check(`${file} never answered: asked for ${tries} times`, enough && asked.get(file) <= tries * askers, `${asked.get(file)} times`);
  close();
}

// A picture that is not there is asked for once. One refused as often as it is asked for stays grey, and comes when the person comes back.
async function photoLater(inner, wanted) {
  const gone = await open(inner, (name) => (name === 'photo.png' ? 'absent' : ''), 'index.html');
  await becomes(gone.session, async () => gone.asked.get('photo.png') > 0, 'absent photo asked');
  await waitQuiescent(gone.session, gone.clock, gone.state, 'absent photo settled');
  await gone.clock.advance(rest);
  await frames(gone.session, 5);
  check('a picture that is not there: asked for once', gone.asked.get('photo.png') === 1, `${gone.asked.get('photo.png')} times`);
  gone.close();
  const { session, clock, state, asked, close } = await open(inner, (name, times) => (name === 'photo.png' && times <= tries ? 'refuse' : ''), 'index.html');
  await pumpUntil(session, clock, state, async () => (asked.get('photo.png') ?? 0) >= tries, 'photo refused five times');
  await waitQuiescent(session, clock, state, 'photo refused settled');
  await clock.advance(rest);
  await frames(session, 5);
  check('a picture refused five times: grey, and not asked for again', asked.get('photo.png') === tries && await picture(session) !== wanted, `${asked.get('photo.png')} times`);
  await evaluate(session, 'dispatchEvent(new Event("visibilitychange"))');
  check('a picture refused five times: it comes when the person comes back', await becomes(session, async () => await picture(session) === wanted, 'photo back'), `${asked.get('photo.png')} times`);
  close();
}

// What was refused five times is left alone, also while the page is hidden, and asked for again when the person comes back (#1253).
const turn = (session, hidden) => evaluate(session, `Object.defineProperty(document, 'hidden', { configurable: true, value: ${hidden} }); dispatchEvent(new Event('visibilitychange'))`);

async function comesBack(inner, wanted, { file, page, stream, told: hears, holds = async (session) => await picture(session) === wanted }) {
  const { session, clock, state, asked, close } = await open(inner, (name, times) => (name === file && times <= tries ? 'refuse' : ''), page, '', stream);
  if (page) await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 100, y: 100 });
  await pumpUntil(session, clock, state, async () => (asked.get(file) ?? 0) >= tries, `${file} refused five times`);
  if (hears) check(`${file} refused five times: the host is told`, await pumpUntil(session, clock, state, async () => hears(await told(session)), `${file} told`), JSON.stringify(await told(session)).slice(0, 300));
  await waitQuiescent(session, clock, state, `${file} refused settled`);
  await clock.advance(rest);
  await frames(session, 5);
  const before = await picture(session);
  await turn(session, true);
  await waitQuiescent(session, clock, state, `${file} hidden settled`);
  await clock.advance(rest);
  await frames(session, 5);
  check(`${file} refused five times: left alone, and while the page is hidden`, asked.get(file) === tries && !await holds(session, before), `asked ${asked.get(file)} times`);
  await turn(session, false);
  if (page) await session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 100, y: 900 }).then(() => session.send('Input.dispatchMouseEvent', { type: 'mouseMoved', x: 110, y: 110 }));
  check(`${file} refused five times: it comes when the person comes back`, await becomes(session, () => holds(session, before), `${file} back`) && asked.get(file) === tries + 1, `asked ${asked.get(file)} times, told ${JSON.stringify(await told(session)).slice(0, 400)}`);
  close();
}

// One that is gone is asked for once, however often the person comes back; one that goes on being refused five times for each return.
async function staysAway(inner, { file, told: hears }) {
  for (const [fate, first, second] of [['absent', 1, 1], ['refuse', tries, 2 * tries]]) {
    const { session, clock, state, asked, close } = await open(inner, (name) => (name === file ? fate : ''));
    await pumpUntil(session, clock, state, async () => (asked.get(file) ?? 0) >= first && hears(await told(session)), `${file} ${fate} first`);
    await waitQuiescent(session, clock, state, `${file} ${fate} first settled`);
    await clock.advance(rest);
    await frames(session, 5);
    const before = asked.get(file);
    await turn(session, false);
    await pumpUntil(session, clock, state, async () => (asked.get(file) ?? 0) >= second, `${file} ${fate} second`);
    await waitQuiescent(session, clock, state, `${file} ${fate} second settled`);
    await clock.advance(rest);
    await frames(session, 5);
    check(`${file} ${fate === 'absent' ? 'is not there' : 'is refused for ever'}: asked for ${first} and, after a return, ${second} times in all`, before === first && asked.get(file) === second, `${before}, then ${asked.get(file)}`);
    close();
  }
}

async function thirdTry(inner, wanted, empty) {
  const [text] = fontFiles;
  const { session, clock, state, asked, release, close } = await open(inner, (name, times) => (name !== text ? '' : times < 3 ? 'never' : 'held'), undefined, records);
  await until(session, async () => (asked.get(text) ?? 0) >= 1, 'font try 1');
  await waitQuiescent(session, clock, state, 'font try 1 settled');
  await clock.advance(quietMs);
  await waitQuiescent(session, clock, state, 'font try 1 aborted');
  await clock.advance(firstPauseMs);
  await until(session, async () => (asked.get(text) ?? 0) >= 2, 'font try 2');
  await waitQuiescent(session, clock, state, 'font try 2 settled');
  await clock.advance(quietMs);
  await waitQuiescent(session, clock, state, 'font try 2 aborted');
  await clock.advance(firstPauseMs * 2);
  await until(session, async () => (asked.get(text) ?? 0) >= 3, 'font try 3');
  check('a font at the third try: the page is drawn before', await becomes(session, async () => ![empty, wanted, ''].includes(await picture(session)), 'page drawn before font'), 'empty');
  release();
  check('a font at the third try: the good picture in the end', await becomes(session, async () => await picture(session) === wanted, 'good picture after font'), JSON.stringify(await told(session)));
  const kept = await fontsInRing(session);
  check('a font at the third try: the ring tells it', kept === 6, `${kept} of 7`);
  close();
}

async function checkQuiescenceSelfTest() {
  const sample = [
    "import('./start_line.js');",
    'import("./felt.js");',
    'import(`./${name}${query(asks++)}`);',
    'import(new URL(name + query(asks++), import.meta.url));',
    "obj.import('./skip.js');",
    "const text = \"import('./in_string.js')\";",
    "const pattern = /['\"]/;",
    "const url = import.meta.url;",
  ].join('\n');
  const wrapped = wrapDynamicImports(sample);
  const wrapCount = (wrapped.match(/self\.__juiClock\.trackImport\(/g) ?? []).length;
  check('self-test: wrapDynamicImports wraps only dynamic import() calls',
    wrapCount === 4 && wrapped.includes("obj.import('./skip.js')") && wrapped.includes("const text = \"import('./in_string.js')\"") && wrapped.includes('import.meta.url'),
    `wrapCount=${wrapCount}`);

  const baseNet = (overrides = {}) => ({
    started: {},
    awaiting: {},
    settled: {},
    aborted: {},
    resourceSettled: {},
    importStarted: {},
    importDone: {},
    streamBytes: 0,
    pendingWorkerMessages: 0,
    pendingPageMessages: 0,
    pendingWork: 0,
    totalStarted: 0,
    totalAwaiting: 0,
    totalSettled: 0,
    totalAborted: 0,
    totalResourceSettled: 0,
    totalImportStarted: 0,
    totalImportDone: 0,
    workers: 1,
    ...overrides,
  });
  const baseState = (overrides = {}) => ({
    inFlight: 0,
    lateQueue: [],
    receivedApp: new Map(),
    ended: new Map(),
    endedApp: new Map(),
    totalReceived: 0,
    totalEnded: 0,
    aliveBytes: 0,
    ...overrides,
  });
  const clockOf = (net) => ({ netState: async () => net });

  const workerUrl = '/plain/js/render_host.js?1';
  const fetchUrl = '/plain/start/photo.png';
  const importUrl = '/plain/js/text_input.js?0';
  const unendedWorker = await isQuiescent(clockOf(baseNet()), baseState({ ended: new Map([[workerUrl, 1]]), totalEnded: 1 }));
  const terminatedWorker = await isQuiescent(clockOf(baseNet({ aborted: { [workerUrl]: 1 }, totalAborted: 1 })), baseState({ ended: new Map([[workerUrl, 1]]), totalEnded: 1 }));
  const abortedFetch = await isQuiescent(clockOf(baseNet({ aborted: { [fetchUrl]: 1 }, totalAborted: 1 })), baseState({ ended: new Map([[fetchUrl, 1]]), totalEnded: 1 }));
  check('self-test: isQuiescent waits for unfinished ends and accepts aborted fetch/terminated worker',
    !unendedWorker && terminatedWorker && abortedFetch,
    JSON.stringify({ unendedWorker, terminatedWorker, abortedFetch }));

  const pageMsgWait = await isQuiescent(clockOf(baseNet({ pendingPageMessages: 1 })), baseState());
  const asyncWorkWait = await isQuiescent(clockOf(baseNet({ pendingWork: 1 })), baseState());
  const importInTransit = await isQuiescent(clockOf(baseNet({
    started: { [importUrl]: 1 },
    awaiting: { [importUrl]: 1 },
    importStarted: { [importUrl]: 1 },
    totalStarted: 1,
    totalAwaiting: 1,
    totalImportStarted: 1,
  })), baseState());
  const importParked = await isQuiescent(clockOf(baseNet({
    started: { [importUrl]: 1 },
    awaiting: { [importUrl]: 1 },
    importStarted: { [importUrl]: 1 },
    totalStarted: 1,
    totalAwaiting: 1,
    totalImportStarted: 1,
  })), baseState({ receivedApp: new Map([[importUrl, 1]]), totalReceived: 1 }));
  const importResolving = await isQuiescent(clockOf(baseNet({
    started: { [importUrl]: 1 },
    resourceSettled: { [importUrl]: 1 },
    importStarted: { [importUrl]: 1 },
    totalStarted: 1,
    totalResourceSettled: 1,
    totalImportStarted: 1,
  })), baseState({ receivedApp: new Map([[importUrl, 1]]), ended: new Map([[importUrl, 1]]), endedApp: new Map([[importUrl, 1]]), totalReceived: 1, totalEnded: 1 }));
  const importSettled = await isQuiescent(clockOf(baseNet({
    started: { [importUrl]: 1 },
    resourceSettled: { [importUrl]: 1 },
    importStarted: { [importUrl]: 1 },
    importDone: { [importUrl]: 1 },
    totalStarted: 1,
    totalResourceSettled: 1,
    totalImportStarted: 1,
    totalImportDone: 1,
  })), baseState({ receivedApp: new Map([[importUrl, 1]]), ended: new Map([[importUrl, 1]]), endedApp: new Map([[importUrl, 1]]), totalReceived: 1, totalEnded: 1 }));
  check('self-test: isQuiescent tracks worker replies, async work, and dynamic import lifecycle',
    !pageMsgWait && !asyncWorkWait && !importInTransit && importParked && !importResolving && importSettled,
    JSON.stringify({ pageMsgWait, asyncWorkWait, importInTransit, importParked, importResolving, importSettled }));

  const renderEntry = files.find(({ file }) => file === 'render_host.js');
  check('self-test: render_host.js allows two concurrent askers',
    renderEntry?.askers === 2 && askersOf('render_host.js') === 2 && (renderEntry?.askers ?? 1) * tries === 10,
    JSON.stringify({ entry: renderEntry?.askers, askersOf: askersOf('render_host.js') }));
}

async function main() {
  await checkQuiescenceSelfTest();
  writePage();
  tlsInfo = certificate(join(stage, 'start'));
  const inner = await serve(stage);
  const { picture: wanted, fonts: whole } = await good(inner);
  check('the ring of the good page names every font', whole === 7, `${whole} of 7`);
  const empty = await absent(inner);
  const pages = [
    () => heals(inner, wanted, 'every file refused the first time', (times) => (times === 1 ? 'refuse' : '')),
    () => heals(inner, wanted, 'every file late', () => 'late', lateMs, files.map(({ file }) => file)),
    () => heals(inner, wanted, 'every file in drops', () => 'drops', dropMs, loadFetchedFiles),
    () => thirdTry(inner, wanted, empty),
    () => photoLater(inner, wanted),
    () => noRecording(inner, empty),
    ...back.map((file) => () => comesBack(inner, wanted, file)),
    ...back.slice(0, 3).map((file) => () => staysAway(inner, file)),
    ...files.map((file) => () => never(inner, empty, file)),
  ];
  // Most of the time is waiting: some pages stand side by side, each with a server of its own.
  await Promise.all(Array.from({ length: beside }, async () => { while (pages.length) await pages.shift()(); }));
  inner.close();
  console.log(`start files: ${files.length} files, ${failures ? `${failures} checks fail` : 'all checks hold'}`);
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
