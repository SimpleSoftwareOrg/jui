// The real core (//catalogs/core:wasm, in its window of the shared memory) in headless Chrome on SwiftShader against the native scenario runner. The runner plays a scenario on
// ant-light-comfortable (the web core's default theme) and saves its replay log; this script turns the log into ops (record batches and
// frames), the page replays them into the wasm core with the Ant fonts handed in, and every frame digest must equal the native one.
// The scenario is played up to its last golden, and that frame drawn on WebGPU must match the CPU-raster golden.
// LIVE_CORE=recording plays it on jui.recording.wasm, the core with the replay ring (//catalogs/core:recording), otherwise jui.wasm.
// Each replayed frame is timed (jui_web_frame with its commands, performance.now); JUI_WEB_TIMING=OUT.json writes their median and max
// as a budget record fragment, target web_frame.
// Usage: node core_test.mjs ROOT STAGE PROFILE ICD RUNNER SCENARIO.jsonl [PPM_DIR]
import { spawnSync } from 'node:child_process';
import { mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import { basename, dirname, join } from 'node:path';
import { createAgent } from '../../../../demo/agent/agent.mjs';
import { compileScenario, readScenario, step } from '../../../../tools/scenario/js/compile.mjs';
import { loadTable } from '../../../../tools/scenario/js/records.mjs';
import { loadCatalogs } from '../../../../tools/scenario/js/catalogs.mjs';
import { coreFiles, coreOf } from '../live/core_file.mjs';
import { consoleLines, evaluate, launch, serve, until, webgl } from '../browser.mjs';

const [root, stage, profile, icd, runner, scenarioPath, pictures] = process.argv.slice(2);
const core = coreOf(process.env.LIVE_CORE || undefined);
const headerBytes = 224;
const entryBytes = 8;
const kind = { input: 1, message: 2, frame: 3 };
const recordHeader = 16;
const imageLimit = 2;

function themeIds() {
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  return [matrix.themes.findIndex((theme) => theme.theme === 'ant'), matrix.axes.modes.indexOf('light'), matrix.axes.densities.indexOf('comfortable')];
}

function stepRecords(steps) {
  const view = new DataView(steps.buffer, steps.byteOffset, steps.byteLength);
  const records = [];
  for (let offset = 0; offset + entryBytes <= steps.length;) {
    const [tag, size] = [view.getUint32(offset, true), view.getUint32(offset + 4, true)];
    const payload = steps.subarray(offset + entryBytes, offset + entryBytes + size);
    for (let at = 0; tag === step.records && at + recordHeader <= payload.length;) {
      const length = new DataView(payload.buffer, payload.byteOffset + at).getUint32(0, true);
      records.push({ sequence: new DataView(payload.buffer, payload.byteOffset + at).getUint32(8, true), bytes: payload.subarray(at, at + length) });
      at += length;
    }
    offset += entryBytes + Math.ceil(size / 8) * 8;
  }
  return records;
}

function opsOf(log, records) {
  const view = new DataView(log.buffer, log.byteOffset, log.byteLength);
  const ops = [];
  for (let offset = headerBytes; offset + entryBytes <= log.length;) {
    const [type, length] = [view.getUint32(offset, true), view.getUint32(offset + 4, true)];
    const body = log.subarray(offset + entryBytes, offset + entryBytes + length);
    const words = new DataView(body.buffer, body.byteOffset, body.byteLength);
    if (type === kind.input) ops.push({ records: Buffer.from(body).toString('base64') });
    if (type === kind.message) {
      const [first, count] = [words.getUint32(4, true), words.getUint32(8, true)];
      const picked = records.filter((record) => record.sequence >= first && record.sequence - first < count).map((record) => record.bytes);
      ops.push({ records: Buffer.concat(picked).toString('base64') });
    }
    if (type === kind.frame) ops.push({ frame: words.getBigUint64(0, true).toString(16).padStart(16, '0') });
    offset += entryBytes + Math.ceil(length / 8) * 8;
  }
  return ops;
}

function toLastGolden() {
  const entries = readScenario(scenarioPath);
  const last = entries.findLastIndex((entry) => entry.value.expect?.golden);
  // The replayed core gets no preferences, so it plays full motion, and the runner has to as well (#1501).
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario;
  const own = entries.slice(0, last + 1).filter((entry) => !entry.value.scenario);
  return [{ line: 0, value: { scenario: { ...header, motion: 'full' } } }, ...own];
}

function nativeRun() {
  const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
  const compiled = compileScenario(table, toLastGolden(), createAgent);
  const out = join(stage, 'core', 'native');
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'steps.bin'), compiled.steps);
  const run = spawnSync(runner, [join(out, 'steps.bin'), out, ...themeIds().map(String)], { encoding: 'utf8' });
  if (run.status !== 0) throw new Error(`the native runner stopped (exit ${run.status}): ${run.stderr}`);
  const goldens = compiled.checks.filter((check) => check.expect.golden).map((check) => check.expect.golden);
  return { log: readFileSync(join(out, 'replay.log')), records: stepRecords(compiled.steps), golden: goldens.at(-1) };
}

function viewportOf() {
  const line = readScenario(scenarioPath).find((entry) => entry.value.viewport);
  return line ? line.value.viewport.slice(0, 2) : [480, 640];
}

function writeOps() {
  const native = nativeRun();
  const name = basename(scenarioPath, '.jsonl');
  const golden = join(dirname(scenarioPath), 'goldens', `${name}.${native.golden}.ant-light-comfortable.png`);
  mkdirSync(join(stage, 'core'), { recursive: true });
  writeFileSync(join(stage, 'core', 'golden.png'), readFileSync(golden));
  const ops = { ops: opsOf(native.log, native.records), size: viewportOf(), golden: 'golden.png' };
  writeFileSync(join(stage, 'core', 'ops.json'), JSON.stringify(ops));
  return ops;
}

function picture(path, width, height, rgba) {
  const rgb = Buffer.alloc(width * height * 3);
  for (let pixel = 0; pixel < width * height; pixel++) for (let channel = 0; channel < 3; channel++) rgb[pixel * 3 + channel] = rgba[pixel * 4 + channel];
  writeFileSync(path, Buffer.concat([Buffer.from(`P6 ${width} ${height} 255\n`), rgb]));
}

function timing(frames) {
  const micros = frames.map((frame) => Math.round(frame.ms * 1000)).sort((first, second) => first - second);
  const record = { target: 'web_frame', scenario: basename(scenarioPath, '.jsonl'), frames: micros.length,
    frame_us_median: micros[micros.length >> 1], frame_us_max: micros.at(-1) };
  console.log(`core frame time: median ${record.frame_us_median} us, max ${record.frame_us_max} us over ${record.frames} frames`);
  if (process.env.JUI_WEB_TIMING && !webgl) writeFileSync(process.env.JUI_WEB_TIMING, `${JSON.stringify(record)}\n`);
}

async function main() {
  const ops = writeOps();
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  const check = (name, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} core: ${name}${ok ? '' : ` ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  try {
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/core/core.html?ops=ops.json&core=${coreFiles[core]}${webgl ? '&gl' : ''}` });
    await until(session, 'window.coreResult ? "x" : null', 20000, 'core page');
    const result = JSON.parse(await evaluate(session, 'window.coreResult.then((r) => JSON.stringify(r))'));
    if (result.error) throw new Error(result.error);
    const [width, height] = ops.size;
    const backend = webgl ? 'WebGL2' : 'WebGPU';
    if (pictures) picture(join(pictures, `core-${backend.toLowerCase()}.ppm`), width, height, Buffer.from(result.pixels, 'base64'));
    const wrong = result.frames.filter((frame) => frame.expected !== frame.actual);
    check(`the core is ${coreFiles[core]} (${core})`, result.rings === (core === 'recording'), `it has ${result.rings ? 'a' : 'no'} replay ring`);
    check(`the ${backend} adapter is SwiftShader`, /swiftshader/i.test(result.adapter.architecture), JSON.stringify(result.adapter));
    check('the Ant fonts are handed into the font window', result.fonts.length === 7 && result.fonts.every((font) => font.status === 0), JSON.stringify(result.fonts));
    check('the core takes every record', result.refused === 0 && result.errors.length === 0, `${result.refused} refused ${JSON.stringify(result.errors)}`);
    check(`all ${result.frames.length} frame digests equal the native runner's`, result.frames.length > 0 && wrong.length === 0, JSON.stringify(wrong.slice(0, 3)));
    check('no frame draws before the glyphs it shows are in the atlas', result.late === 0, `${result.late} glyph tiles uploaded after a frame drew`);
    check(`the last frame on ${backend} matches the CPU golden within ${imageLimit}`, result.image.largest <= imageLimit, JSON.stringify(result.image));
    console.log(`core (${backend}): ${result.frames.length} frames, ${result.rounds} glyph rounds, image ${JSON.stringify(result.image)}`);
    timing(result.frames);
    const readback = (line) => line.includes('GL Driver Message (OpenGL, Performance') && line.includes('ReadPixels');
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log') && !readback(line));
    check('no console warning or error (the driver\'s hint on the test\'s own pixel read aside)', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
