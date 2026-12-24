import { spawnSync } from 'node:child_process';

function parseRefusal(messages, reply) {
  const at = reply.indexOf(' ');
  const { error } = JSON.parse(reply.slice(at));
  return { line: messages[Number(reply.slice(0, at))].line, text: `${error?.path ?? ''}: ${error?.message ?? reply.slice(at)}` };
}

// The agent is told that a type is not drawn yet (protocol/src/undrawn.c); the message is taken all the same.
export const isUndrawn = (error) => / this type is not drawn yet; /.test(error?.message ?? '');

const notRefused = (text) => `refusedMessages: no message is refused with "${text}"`;

// Each refusal that the header names is taken once: `unnamed` are the refusals it does not name, `open` the names without a refusal.
function compareRefusals(refusals, expected) {
  const open = [...expected];
  const unnamed = refusals.filter(({ text }) => {
    const at = open.indexOf(text);
    if (at >= 0) open.splice(at, 1);
    return at < 0;
  });
  return { unnamed, open };
}

// The same for the errors that the driver reported while a scenario was played live: only the protocol's can be named.
export function liveFailures(errors, expected = []) {
  const told = errors.filter(({ type }) => type === 'protocol-error').map((entry) => {
    const { error } = JSON.parse(entry.json);
    return { entry, text: `${error?.path ?? ''}: ${error?.message ?? ''}` };
  });
  const { unnamed, open } = compareRefusals(told, expected);
  const reported = errors.filter((entry) => entry.type !== 'protocol-error' || unnamed.some((each) => each.entry === entry));
  return [...(reported.length ? [`the driver reported ${JSON.stringify(reported)}`] : []), ...open.map(notRefused)];
}

// What the browser's protocol answers to the messages of a scenario: the runner feeds them to the same C code with the same catalogs.
export function refusalFailures(runner, messages, expected = []) {
  if (!messages.length) return [];
  const input = messages.map(({ message }) => `${JSON.stringify(message)}\n`).join('');
  const run = spawnSync(runner, ['messages'], { input, encoding: 'utf8' });
  if (run.status !== 0) return [`the runner did not check the messages (exit ${run.status}) ${run.stderr.trim()}`];
  const refusals = run.stdout.split('\n').filter((reply) => reply && !reply.includes(' {"page":')).map((reply) => parseRefusal(messages, reply));
  const { unnamed, open } = compareRefusals(refusals, expected);
  return [...unnamed.map(({ line, text }) => `line ${line}: the browser refuses this message: ${text}`), ...open.map(notRefused)];
}
