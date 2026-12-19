import { writeFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { join } from 'node:path';
import { createInterface } from 'node:readline';
import { createAgent, respond, screens } from './agent.mjs';

const usage = `usage:
  node demo/agent/server.mjs [--port 8040] [--replays DIR]
                                                    HTTP: GET /<screen>.jsonl starts a session, POST /<screen>/actions answers an action,
                                                    POST /<screen>/replay takes a client's replay ring: with --replays it writes
                                                    DIR/<screen>-<n>.log and the session's messages so far as DIR/<screen>-<n>.jsonl
  node demo/agent/server.mjs --stdio <screen>       stdio: the screen's messages, then one answer per action line on stdin
  node demo/agent/server.mjs --dump <screen>        the screen's first messages as JSONL
screens: ${Object.keys(screens).join(', ')}`;

const lines = (messages) => messages.map((message) => `${JSON.stringify(message)}\n`).join('');
const headers = {
  'access-control-allow-origin': '*',
  'access-control-allow-headers': 'content-type',
  'cross-origin-resource-policy': 'cross-origin',
  'cache-control': 'no-store',
};

function readBody(request, done) {
  const chunks = [];
  request.on('data', (chunk) => chunks.push(chunk));
  request.on('end', () => done(Buffer.concat(chunks)));
}

function keepReplay(directory, screen, session, body) {
  session.replays = (session.replays || 0) + 1;
  const name = `${screen}-${session.replays}`;
  if (directory) {
    writeFileSync(join(directory, `${name}.log`), body);
    writeFileSync(join(directory, `${name}.jsonl`), session.transcript.join(''));
  }
  console.log(`${screen}: replay ring ${name}, ${body.length} bytes, ${session.transcript.length} messages`);
}

function serve(port, directory) {
  const sessions = new Map();
  const server = createServer((request, response) => {
    const url = new URL(request.url, 'http://localhost');
    const stream = /^\/(\w+)\.jsonl$/.exec(url.pathname);
    const actions = /^\/(\w+)\/actions$/.exec(url.pathname);
    const replay = /^\/(\w+)\/replay$/.exec(url.pathname);
    if (request.method === 'OPTIONS') return response.writeHead(204, headers).end();
    if (request.method === 'GET' && stream && screens[stream[1]]) {
      const agent = createAgent(stream[1]);
      const first = lines(agent.start());
      sessions.set(stream[1], { agent, transcript: [first] });
      return response.writeHead(200, { ...headers, 'content-type': 'application/jsonl' }).end(first);
    }
    if (request.method === 'POST' && replay && sessions.has(replay[1])) {
      readBody(request, (body) => {
        keepReplay(directory, replay[1], sessions.get(replay[1]), body);
        response.writeHead(200, { ...headers, 'content-type': 'text/plain' }).end('kept\n');
      });
      return undefined;
    }
    if (request.method === 'POST' && actions && sessions.has(actions[1])) {
      let body = '';
      request.on('data', (chunk) => (body += chunk));
      request.on('end', () => {
        try {
          const session = sessions.get(actions[1]);
          const answer = lines(respond(session.agent, JSON.parse(body)));
          session.transcript.push(answer);
          console.log(`${actions[1]}: ${body.trim()}`);
          response.writeHead(200, { ...headers, 'content-type': 'application/jsonl' }).end(answer);
        } catch (error) {
          response.writeHead(400, headers).end(`${error.message}\n`);
        }
      });
      return undefined;
    }
    return response.writeHead(404, headers).end(`${usage}\n`);
  });
  server.listen(port, '127.0.0.1', () => console.log(`demo agent on http://127.0.0.1:${port}/ (${Object.keys(screens).map((name) => `/${name}.jsonl`).join(', ')})`));
}

function stdio(screen) {
  const agent = createAgent(screen);
  process.stdout.write(lines(agent.start()));
  const input = createInterface({ input: process.stdin });
  input.on('line', (line) => {
    if (line.trim() === '') return;
    try {
      process.stdout.write(lines(respond(agent, JSON.parse(line))));
    } catch (error) {
      process.stderr.write(`demo agent: ${error.message}\n`);
    }
  });
}

const argv = process.argv.slice(2);
if (argv[0] === '--stdio') stdio(argv[1]);
else if (argv[0] === '--dump') process.stdout.write(lines(createAgent(argv[1]).start()));
else if (argv.length === 0 || argv[0] === '--port' || argv[0] === '--replays') {
  const value = (name) => (argv.indexOf(name) >= 0 ? argv[argv.indexOf(name) + 1] : undefined);
  serve(Number(value('--port') ?? 8040), value('--replays'));
}
else {
  console.error(usage);
  process.exit(2);
}
