// platform/android/serve.mjs [--host ADDRESS] [--port PORT]: the development server the Android app fetches its font chunks from (J17,
// #36). It answers GET /fonts/<name> only for the chunks tools/fonts/chunks/faces.tsv lists, from that directory, with Content-Length and
// Connection: close; everything else is 404. Default 127.0.0.1:8040, which the emulator reaches as 10.0.2.2:8040 (the app's default; a
// phone needs `adb reverse tcp:8040 tcp:8040` and `adb shell setprop debug.jui.server 127.0.0.1:8040`). Node, no dependencies.
import { readFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

const chunks = join(dirname(fileURLToPath(import.meta.url)), '..', '..', 'tools', 'fonts', 'chunks');

function option(name, fallback) {
  const index = process.argv.indexOf(name);
  return index > 0 && index + 1 < process.argv.length ? process.argv[index + 1] : fallback;
}

function pinnedNames() {
  const rows = readFileSync(join(chunks, 'faces.tsv'), 'utf8').trim().split('\n').slice(1);
  return new Set(rows.map((row) => row.split('\t')[0]).filter((name) => /^[a-z0-9-]+-[0-9a-f]{12}\.ttf$/.test(name)));
}

const names = pinnedNames();
const host = option('--host', '127.0.0.1');
const port = Number(option('--port', '8040'));

function answer(response, status, body, type) {
  response.writeHead(status, { 'Content-Type': type, 'Content-Length': body.length, Connection: 'close' });
  response.end(body);
}

const server = createServer((request, response) => {
  const match = /^\/fonts\/([^/?#]+)$/.exec(request.url ?? '');
  const name = match ? match[1] : '';
  if (request.method !== 'GET' || !names.has(name)) {
    console.log(`${request.method} ${request.url} 404`);
    answer(response, 404, Buffer.from('not found\n'), 'text/plain; charset=utf-8');
    return;
  }
  const body = readFileSync(join(chunks, name));
  console.log(`${request.method} ${request.url} 200 ${body.length} bytes`);
  response.setHeader('Cache-Control', 'public, max-age=31536000, immutable');
  answer(response, 200, body, 'font/ttf');
});

server.listen(port, host, () => console.log(`serve: ${names.size} font chunks on http://${host}:${port}/fonts/`));
