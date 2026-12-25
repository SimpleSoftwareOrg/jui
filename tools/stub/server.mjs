import { chmodSync, unlinkSync } from 'node:fs';
import { createServer } from 'node:net';
import { isAbsolute } from 'node:path';

const catalogId = 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json';
const surfaceId = 'skeleton';
const maxSocketPathBytes = 107;

const socketPath = process.argv[2];
const numberAfter = (option) => (process.argv.length === 5 && process.argv[3] === option && /^[1-9][0-9]*$/.test(process.argv[4]) ? Number(process.argv[4]) : null);
const closeAfter = numberAfter('--close-after');
const enableAfter = numberAfter('--enable-after');
if (!socketPath || (process.argv.length !== 3 && closeAfter === null && enableAfter === null) || !isAbsolute(socketPath) || Buffer.byteLength(socketPath, 'utf8') > maxSocketPathBytes) {
  process.stderr.write(`usage: node tools/stub/server.mjs <absolute-socket-path (at most ${maxSocketPathBytes} bytes)> [--close-after N | --enable-after MS]\n`);
  process.exit(2);
}

const checks = enableAfter !== null ? { checks: [{ condition: { '@path': '/ready' }, message: 'Not ready' }] } : {};

const initialMessages = [
  { version: '1.0', createSurface: { surfaceId, catalogId } },
  {
    version: '1.0',
    updateComponents: {
      surfaceId,
      components: [
        { id: 'root', component: 'Column', children: ['count_text', 'add_button'] },
        { id: 'count_text', component: 'Text', text: { '@call': 'formatString', args: { value: 'Count: ${/count}' } } },
        { id: 'add_button', component: 'Button', child: 'add_label', action: { event: { name: 'add' } }, ...checks },
        { id: 'add_label', component: 'Text', text: 'Add' },
      ],
    },
  },
  { version: '1.0', updateDataModel: { surfaceId, value: { count: 0 } } },
];

const sendLine = (socket, message) => {
  if (!socket.destroyed) socket.write(`${JSON.stringify(message)}\n`);
};

let activeSocket = null;
let shuttingDown = false;

const server = createServer((socket) => {
  if (activeSocket !== null) {
    socket.destroy();
    return;
  }
  activeSocket = socket;
  let count = 0;
  let closing = false;
  let buffer = '';

  for (const message of initialMessages) sendLine(socket, message);
  const enabling = enableAfter !== null ? setTimeout(() => sendLine(socket, { version: '1.0', updateDataModel: { surfaceId, path: '/ready', value: true } }), enableAfter) : null;

  socket.on('data', (chunk) => {
    if (closing) return;
    buffer += chunk.toString('utf8');
    let newline = buffer.indexOf('\n');
    while (newline >= 0) {
      const line = buffer.slice(0, newline).trim();
      buffer = buffer.slice(newline + 1);
      newline = buffer.indexOf('\n');
      if (!line) continue;
      try {
        const message = JSON.parse(line);
        const action = message.action ?? message;
        if (action && action.name === 'add') {
          if (closeAfter !== null && count === closeAfter) {
            closing = true;
            process.stderr.write(`stub: closing after ${closeAfter} adds\n`);
            socket.end();
            return;
          }
          count += 1;
          process.stderr.write(`stub: add -> ${count}\n`);
          sendLine(socket, { version: '1.0', updateDataModel: { surfaceId, path: '/count', value: count } });
        }
      } catch (error) {
        process.stderr.write(`stub: bad line: ${error.message}\n`);
      }
    }
  });

  const release = () => {
    clearTimeout(enabling);
    if (activeSocket === socket) activeSocket = null;
  };
  socket.on('close', release);
  socket.on('error', release);
});

const removeSocket = () => {
  try {
    unlinkSync(socketPath);
  } catch (error) {
    if (error.code !== 'ENOENT') process.stderr.write(`stub: unlink failed: ${error.message}\n`);
  }
};

const shutdown = () => {
  if (shuttingDown) return;
  shuttingDown = true;
  if (activeSocket !== null) activeSocket.destroy();
  server.close(() => {
    removeSocket();
    process.exit(0);
  });
};

process.on('SIGTERM', shutdown);
process.on('SIGINT', shutdown);

const previousUmask = process.umask(0o177);
server.on('error', (error) => {
  process.umask(previousUmask);
  process.stderr.write(`stub: ${error.message}\n`);
  process.exit(1);
});

server.listen(socketPath, () => {
  process.umask(previousUmask);
  chmodSync(socketPath, 0o600);
  process.stdout.write(`${socketPath}\n`);
});
