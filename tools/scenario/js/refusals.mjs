import { spawnSync } from 'node:child_process';

function parseRefusal(messages, reply) {
  const at = reply.indexOf(' ');
  const { error } = JSON.parse(reply.slice(at));
  return { line: messages[Number(reply.slice(0, at))].line, text: `${error?.path ?? ''}: ${error?.message ?? reply.slice(at)}` };
}

// What the browser's protocol answers to the messages of a scenario: the runner feeds them to the same C code with the same catalogs.
export function refusalFailures(runner, messages, expected = []) {
  if (!messages.length) return [];
  const input = messages.map(({ message }) => `${JSON.stringify(message)}\n`).join('');
  const run = spawnSync(runner, ['messages'], { input, encoding: 'utf8' });
  if (run.status !== 0) return [`the runner did not check the messages (exit ${run.status}) ${run.stderr.trim()}`];
  const refusals = run.stdout.split('\n').filter((reply) => reply && !reply.includes(' {"page":')).map((reply) => parseRefusal(messages, reply));
  const open = [...expected];
  const failures = [];
  for (const { line, text } of refusals) {
    const at = open.indexOf(text);
    if (at < 0) failures.push(`line ${line}: the browser refuses this message: ${text}`);
    else open.splice(at, 1);
  }
  return [...failures, ...open.map((text) => `refusedMessages: no message is refused with "${text}"`)];
}
