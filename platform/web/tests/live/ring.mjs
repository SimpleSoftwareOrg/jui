// The browser's replay ring after a live scenario: uploaded, compared with the native one, replayed; and the page at rest.
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { createAgent } from '../../../../demo/agent/agent.mjs';
import { compileScenario, readScenario } from '../../../../tools/scenario/js/compile.mjs';
import { convertSession } from '../../../../tools/scenario/js/from_replay.mjs';
import { checkRing as replayRing, ringOptions } from '../../../../tools/scenario/js/ring_check.mjs';
import { readFindings } from '../../../../tools/scenario/js/invariants.mjs';
import { comeToRest, stayAtRest } from '../rest.mjs';
import { stage, runner, ringCheck, ring, table, core } from './config.mjs';
import { coreFault } from './core_file.mjs';
import { liveTheme, themeIds } from './native.mjs';

function ringOf(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const header = { magic: view.getUint32(0, true), build: view.getBigUint64(8, true), dropped: view.getUint32(ring.droppedAt, true), fonts: [] };
  for (let slot = 0; slot < ring.fontSlots; slot++) header.fonts.push(view.getBigUint64(ring.fontsAt + slot * 8, true));
  const frames = [];
  let offset = ring.headerBytes;
  while (offset + 8 <= bytes.length) {
    const [kind, length] = [view.getUint32(offset, true), view.getUint32(offset + 4, true)];
    if (offset + 8 + length > bytes.length) break;
    if (kind === ring.frame) frames.push(view.getBigUint64(offset + 8, true).toString(16).padStart(16, '0'));
    offset += 8 + Math.ceil(length / 8) * 8;
  }
  return { ...header, frames, whole: offset === bytes.length };
}

// On the plain core there is no ring to judge: the page only comes to rest.
export async function checkRing(live, server, name) {
  const answer = await live.page('upload()');
  const fault = coreFault(core, answer);
  if (fault) {
    live.fail(fault);
    return;
  }
  live.coreSeen = true;
  if (core === 'plain') return restBegins(live);
  const body = server.posts.get(`/plain/live/${name}/replay-sink`);
  if (!answer.uploaded || !body || body.length !== answer.bytes) {
    live.fail(`replay upload: ${JSON.stringify(answer)}, ${body ? body.length : 'no'} bytes arrived`);
    return;
  }
  const [web, native] = [ringOf(body), ringOf(live.native.log)];
  const fonts = (header) => header.fonts.filter((digest) => digest !== 0n).map(String).sort().join();
  const last = await live.page('digest()');
  const rest = await restBegins(live);
  const problems = [
    web.magic !== ring.magic && 'magic', !web.whole && 'entries run past the end', web.build !== native.build && 'build differs from native',
    fonts(web) !== fonts(native) && 'font digests differ from native', web.frames.at(-1) !== last && `last frame ${web.frames.at(-1)} is not ${last}`,
    web.dropped === 0 && live.native.digests.some((digest) => !web.frames.includes(digest)) && 'a checked frame is not in the ring',
  ].filter(Boolean);
  if (problems.length) live.fail(`replay ring: ${problems.join(', ')}`);
  else if (web.dropped === 0 && !sessionGap(live)) sessionToScenario(live, body, name);
  return rest;
}

// At rest nothing runs (#1089): the browser rests while the native tools read its ring, so the second look costs little. A scenario that
// holds the clock gets the 20 s of the native check at once.
const restClock = 20000000;
const restLeast = 250;
const wakesOf = ({ native }) => native.rest.next !== null || native.rest.resting.turns > 0;

async function restBegins(live) {
  if (live.heldFrom !== undefined) {
    await live.page(`hold(${(live.clock - live.heldFrom + restClock) / 1000})`);
    await live.page('frame()');
  }
  return comeToRest(live.session, { wakes: wakesOf(live) });
}

export async function restHolds(live, rest) {
  if (!rest) return live.fail('at rest: not judged, the page has the wrong core or its replay ring did not arrive');
  for (const problem of await stayAtRest(live.session, rest, { wakes: wakesOf(live), least: restLeast })) live.fail(`at rest: ${problem}`);
  live.rested = true;
  return undefined;
}

function sessionGap(live) {
  const header = readScenario(live.path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  return header.variants?.['cadence.every'] ?? null;
}

function sessionToScenario(live, body, name) {
  const folder = join(stage, 'live', name);
  const read = (file) => readFileSync(join(folder, file), 'utf8').split('\n').filter(Boolean).map((line) => JSON.parse(line));
  const messages = live.steps.filter((step) => step.messages).flatMap((step) => read(step.messages));
  const { theme, mode, density } = liveTheme(live.path);
  const matrix = `${theme}-${mode}-${density}`;
  const bytes = new Uint8Array(Buffer.concat([body, Buffer.from(JSON.stringify({ version: 'live', screen: name, matrix, device: 'desktop' }))]));
  writeFileSync(join(folder, 'session.bin'), bytes);
  const { gaps, frames } = convertSession(table, bytes, { messages, matrix, ids: themeIds(liveTheme(live.path)), runner, out: join(folder, 'from_replay') });
  if (gaps.length) live.fail(`session to scenario (#278): replay gap at ${gaps[0]}; ${gaps.length} of ${frames} frames differ`);
  ringInvariants(live, name);
}

function ringInvariants(live, name) {
  if (!ringCheck) {
    live.fail('RING_CHECK: the ring_check binary is not set');
    return;
  }
  const folder = join(stage, 'live', name);
  const entries = readScenario(live.path);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const { failures } = replayRing({
    table, ringCheck, session: join(folder, 'session.bin'), compiled: compileScenario(table, entries, createAgent), header,
    out: join(folder, 'ring_check'), ids: themeIds(liveTheme(live.path)), options: live.touch && !live.mixed ? ringOptions.touch : 0,
    nativeFindings: readFindings(join(folder, 'native')),
  });
  for (const failure of failures) live.fail(`native invariants over the browser ring (#276): ${failure}`);
}
