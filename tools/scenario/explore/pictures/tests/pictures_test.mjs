import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { chmodSync, existsSync, mkdirSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { mock } from 'node:test';
import { createAgent } from '../../../../../demo/agent/agent.mjs';
import { compileScenario } from '../../../js/compile.mjs';
import { decodePng, readPpm } from '../../../js/png.mjs';
import { loadCatalogs } from '../../../js/catalogs.mjs';
import { loadTable } from '../../../js/records.mjs';
import { Explorer, opening } from '../../explore.mjs';
import { matrixIds, playBeside } from '../../play.mjs';
import {
  PictureWatcher,
  channelLimit,
  comparePictures,
  cpuShareLimit,
  drawKey,
  findingRule,
  formatSummary,
  freshInterval,
  groupTrajectories,
  pixelShareDenominator,
  renderWay,
} from '../pictures.mjs';

const [out] = process.argv.slice(2);
const runner = process.env.RUNNER;
assert.ok(out, 'OUT directory argument is required');
assert.ok(runner, 'RUNNER env var is required');
rmSync(out, { recursive: true, force: true });
mkdirSync(out, { recursive: true });

const root = join(import.meta.dirname, '../../../../..');
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const ids = matrixIds(root, 'ant-light-comfortable');
const cli = join(import.meta.dirname, '../pictures.mjs');

function solidPicture(width, height, shade = 200) {
  return { width, height, rgb: Buffer.alloc(width * height * 3, shade) };
}

function flipBlock(picture, left, top, size) {
  const rgb = Buffer.from(picture.rgb);
  for (let row = top; row < Math.min(top + size, picture.height); row += 1) {
    for (let column = left; column < Math.min(left + size, picture.width); column += 1) {
      rgb[(row * picture.width + column) * 3] ^= 1;
    }
  }
  return { width: picture.width, height: picture.height, rgb };
}

function changePixels(picture, count, delta) {
  const rgb = Buffer.from(picture.rgb);
  for (let pixel = 0; pixel < count; pixel += 1) {
    rgb[pixel * 3] = Math.max(0, Math.min(255, rgb[pixel * 3] + delta));
  }
  return { width: picture.width, height: picture.height, rgb };
}

function fakeTried(draws, digest = 'abcd') {
  return { status: 0, stderr: '', results: [{ draws, digest }] };
}

// Plays with clocks of the test: the time, its timers and the processor time of this process stand still but for the ms that `pass` adds.
async function inTestTime(played) {
  let waited = 1e9;
  let worked = 1e9;
  const clocks = [
    [performance, { now: () => waited }],
    [process, {
      hrtime: Object.assign((since = [0, 0]) => [waited / 1000 - since[0], 0], { bigint: () => BigInt(waited) * 1000000n }),
      uptime: () => waited / 1000,
      cpuUsage: (since) => ({ user: worked * 1000 - (since?.user ?? 0), system: 0 }),
    }],
  ];
  const kept = clocks.flatMap(([owner, fakes]) => Object.keys(fakes).map((name) => [owner, name, Object.getOwnPropertyDescriptor(owner, name)]));
  for (const [owner, fakes] of clocks) Object.assign(owner, fakes);
  mock.timers.enable({ apis: ['setTimeout', 'setInterval', 'Date'], now: waited });
  try {
    return await played((wait, work) => {
      waited += wait + work;
      worked += work;
      mock.timers.tick(wait + work);
    });
  } finally {
    mock.timers.reset();
    for (const [owner, name, own] of kept) {
      delete owner[name];
      if (own) Object.defineProperty(owner, name, own);
    }
  }
}

{
  assert.equal(channelLimit, 1, 'channelLimit is 1 until #2098 is solved');
  assert.equal(pixelShareDenominator, 1000, 'pixelShareDenominator is 1000 until #2098 is solved');
  assert.equal(cpuShareLimit, 0.1, 'cpuShareLimit must be 0.1');
  assert.equal(freshInterval, 50, 'freshInterval must be 50');

  const base = solidPicture(100, 100, 180);
  const oneX = changePixels(base, 10, 1);
  const elevenPixels = changePixels(base, 11, 1);
  const onePixelByOne = changePixels(base, 1, 1);
  const onePixelByTwo = changePixels(base, 1, 2);
  const threeXChannel = changePixels(base, 10, 3);
  const threeXCount = changePixels(base, 30, 1);

  const quietCheck = comparePictures(base, oneX);
  assert.equal(quietCheck.equal, true, 'the_known_letter_effect_is_quiet: 10/10000 pixels by 1 must be quiet');
  assert.equal(quietCheck.largest, 1);
  assert.equal(quietCheck.differing, 10);
  assert.equal(quietCheck.diff, null);

  const elevenCheck = comparePictures(base, elevenPixels);
  assert.equal(elevenCheck.equal, false, 'pixel share edge: 11/10000 pixels by 1 must be found');
  assert.equal(elevenCheck.differing, 11);

  const channelOneCheck = comparePictures(base, onePixelByOne);
  assert.equal(channelOneCheck.equal, true, 'channel edge: delta 1 must be quiet');

  const channelTwoCheck = comparePictures(base, onePixelByTwo);
  assert.equal(channelTwoCheck.equal, false, 'channel edge: delta 2 must be found');
  assert.equal(channelTwoCheck.largest, 2);

  const channelCheck = comparePictures(base, threeXChannel);
  assert.equal(channelCheck.equal, false, 'the_known_letter_effect_is_quiet: 3x channel delta must fail');
  assert.equal(channelCheck.largest, 3);
  assert.ok(channelCheck.diff);

  const countCheck = comparePictures(base, threeXCount);
  assert.equal(countCheck.equal, false, 'the_known_letter_effect_is_quiet: 3x pixel count must fail');
  assert.equal(countCheck.differing, 30);
  assert.ok(countCheck.diff);

  const quietOut = join(out, 'quiet-found');
  const quietWatcher = new PictureWatcher({ table, runner, ids, out: quietOut }, {
    header: { title: 'quiet' },
    freshEvery: 0,
    render: (entry) => Promise.resolve(entry.step === 1 ? base : oneX),
  });
  quietWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['draw 1']));
  quietWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['draw 1']));
  const quietSummary = await quietWatcher.finish();
  assert.equal(quietSummary.compared, 1);
  assert.equal(quietSummary.findings.length, 0, 'the_known_letter_effect_is_quiet: quiet watcher must emit 0 findings');
  assert.equal(existsSync(quietOut), false, 'R5: no finding directory may be written when quiet');

  const loudChannelOut = join(out, 'loud-channel-found');
  const loudChannelWatcher = new PictureWatcher({ table, runner, ids, out: loudChannelOut }, {
    header: { title: 'loud-channel' },
    freshEvery: 0,
    render: (entry) => Promise.resolve(entry.step === 1 ? base : threeXChannel),
  });
  loudChannelWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['draw 1']));
  loudChannelWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['draw 1']));
  const loudChannelSummary = await loudChannelWatcher.finish();
  assert.equal(loudChannelSummary.findings.length, 1, 'the_known_letter_effect_is_quiet: 3x channel delta must report finding');

  const loudCountOut = join(out, 'loud-count-found');
  const loudCountWatcher = new PictureWatcher({ table, runner, ids, out: loudCountOut }, {
    header: { title: 'loud-count' },
    freshEvery: 0,
    render: (entry) => Promise.resolve(entry.step === 1 ? base : threeXCount),
  });
  loudCountWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['draw 1']));
  loudCountWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['draw 1']));
  const loudCountSummary = await loudCountWatcher.finish();
  assert.equal(loudCountSummary.findings.length, 1, 'the_known_letter_effect_is_quiet: 3x pixel count must report finding');
}

{
  const context = { table, runner, ids, out: join(out, 'flip-explore') };
  const startOptions = {
    start: 'till', seed: 1, steps: 20, seconds: null, until: null, matrix: 'ant-light-comfortable',
    viewport: '390x844', scale: 1, textScale: 100, pointer: 'mouse', out: join(out, 'flip-unused'), trace: null, episode: 60, shrinkRuns: 400,
  };
  const { header } = opening(startOptions);
  const flipOut = join(out, 'flip-found');
  let flippedOnce = false;
  let calls = 0;
  const watcher = new PictureWatcher(context, {
    header,
    out: flipOut,
    freshEvery: 0,
    async render(entry, mode) {
      const picture = await renderWay(context, header, entry.steps, mode);
      calls += 1;
      if (calls === 2 && !flippedOnce) {
        flippedOnce = true;
        return flipBlock(picture, 16, 16, 32);
      }
      return picture;
    },
  });
  await new Explorer(context, { ...startOptions, onStep: watcher.onStep }).run();
  const summary = await watcher.finish();
  assert.ok(flippedOnce, 'a_flipped_block_is_found: must reach at least one colliding pair to flip');
  assert.ok(summary.compared >= 1, 'a_flipped_block_is_found: must compare at least one pair');
  assert.equal(summary.findings.length, 1, 'a_flipped_block_is_found: must find exactly the flipped block');
  const finding = summary.findings[0];
  assert.equal(finding.rule, findingRule);
  assert.equal(finding.kind, 'two_ways');
  assert.equal(finding.differing, 32 * 32);
  assert.equal(finding.largest, 1);
  for (const name of ['way-a.jsonl', 'way-b.jsonl', 'picture-a.png', 'picture-b.png', 'diff.png', 'finding.json']) {
    assert.ok(existsSync(join(finding.dir, name)), `a_flipped_block_is_found: missing ${name}`);
  }
  const diff = decodePng(readFileSync(join(finding.dir, 'diff.png')));
  const redAt = (16 * diff.width + 16) * 3;
  assert.deepEqual([...diff.rgb.subarray(redAt, redAt + 3)], [255, 0, 0], 'a_flipped_block_is_found: diff image must mark flipped pixel red');
}

{
  const sized = comparePictures(solidPicture(10, 10), solidPicture(12, 10));
  assert.equal(sized.skipped, true, 'different sizes must be skipped');
  assert.equal(sized.reason, 'different_sizes');
  const skipWatcher = new PictureWatcher({ table, runner, ids, out: join(out, 'skip-found') }, {
    freshEvery: 0,
    render: (entry) => Promise.resolve(entry.step === 1 ? solidPicture(10, 10) : solidPicture(12, 10)),
  });
  skipWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['draw 1']));
  skipWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['draw 1']));
  const skipSummary = await skipWatcher.finish();
  assert.equal(skipSummary.skipped, 1);
  assert.equal(skipSummary.compared, 0);
  assert.equal(skipSummary.ok, false, 'no_pair_compared_is_red: skipped-only run must not be ok');
}

{
  const freshOut = join(out, 'fresh-found');
  const modes = [];
  const base = solidPicture(100, 100, 210);
  const freshWatcher = new PictureWatcher({ table, runner, ids, out: freshOut }, {
    header: { title: 'fresh' },
    freshEvery: 50,
    render(entry, mode) {
      modes.push(`${entry.step}:${mode}`);
      return Promise.resolve(mode === 'fresh' ? flipBlock(base, 0, 0, 10) : base);
    },
  });
  for (let step = 1; step <= 50; step += 1) {
    freshWatcher.onStep([{ step }, { expect: {} }], fakeTried([`draw ${step}`]));
  }
  const freshSummary = await freshWatcher.finish();
  assert.deepEqual(modes, ['50:history', '50:fresh']);
  assert.equal(freshSummary.compared, 1);
  assert.equal(freshSummary.freshCompared, 1);
  assert.equal(freshSummary.findings.length, 1);
  assert.equal(freshSummary.findings[0].kind, 'fresh_runner');
  assert.equal(freshSummary.findings[0].differing, 100);
  const wayALines = readFileSync(join(freshSummary.findings[0].dir, 'way-a.jsonl'), 'utf8').trim().split('\n').map((line) => JSON.parse(line));
  const wayBLines = readFileSync(join(freshSummary.findings[0].dir, 'way-b.jsonl'), 'utf8').trim().split('\n').map((line) => JSON.parse(line));
  assert.equal('fresh' in wayBLines[0].scenario, false, 'way-b header must not contain unknown key fresh');
  assert.equal(wayALines.slice(1).filter((line) => line.expect?.golden).length, 1);
  assert.equal(wayBLines.slice(1).filter((line) => line.expect?.golden).length, 1);
}

function makeWrapperRunner(dir, name, logPath, alterAfterCount = 0) {
  const scriptPath = join(dir, name);
  const source = `#!/usr/bin/env node
import { spawnSync } from 'node:child_process';
import { appendFileSync, readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';

const realRunner = ${JSON.stringify(runner)};
const logPath = ${JSON.stringify(logPath)};
const alterAfter = ${alterAfterCount};
const args = process.argv.slice(2);
const outDir = args[1];
const run = spawnSync(realRunner, args, { stdio: 'inherit' });
if (run.status === 0 && outDir) {
  const ppms = readdirSync(outDir)
    .filter((file) => /^check-\\d+\\.ppm$/.test(file))
    .sort((left, right) => Number(left.slice(6, -4)) - Number(right.slice(6, -4)));
  if (logPath) appendFileSync(logPath, JSON.stringify(ppms) + '\\n');
  if (alterAfter > 0) {
    ppms.forEach((file, index) => {
      if (index + 1 <= alterAfter) return;
      const full = join(outDir, file);
      const bytes = readFileSync(full);
      const text = bytes.subarray(0, 32).toString('latin1');
      const match = /^P6\\s+(\\d+)\\s+(\\d+)\\s+255\\s/.exec(text);
      if (!match) return;
      const headerLen = match[0].length;
      const width = Number(match[1]);
      for (let row = 16; row < 48; row += 1) {
        for (let col = 16; col < 48; col += 1) {
          bytes[headerLen + (row * width + col) * 3] ^= 1;
        }
      }
      writeFileSync(full, bytes);
    });
  }
}
process.exit(run.status ?? 1);
`;
  writeFileSync(scriptPath, source);
  chmodSync(scriptPath, 0o755);
  return scriptPath;
}

function readJsonl(path) {
  return readFileSync(path, 'utf8').trim().split('\n').map((line) => JSON.parse(line));
}

{
  const spyDir = join(root, 'buck-out', `pic-spy-${process.pid}`);
  mkdirSync(spyDir, { recursive: true });
  try {
    const logPath = join(spyDir, 'drawn.log');
    const spyRunner = makeWrapperRunner(spyDir, 'spy_runner.mjs', logPath, 0);
    const startOptions = {
      start: 'till', seed: 1, steps: 20, seconds: null, until: null, matrix: 'ant-light-comfortable',
      viewport: '390x844', scale: 1, textScale: 100, pointer: 'mouse', out: join(out, 'spy-unused'), trace: null, episode: 60, shrinkRuns: 400,
    };
    const { header, lines } = opening(startOptions);
    const multiLines = [...lines, { key: 'Tab' }, { expect: {} }, { key: 'Tab' }, { expect: {} }, { key: 'Tab' }, { expect: {} }];
    const spyContext = { table, runner: spyRunner, ids, out: join(spyDir, 'work') };
    await renderWay(spyContext, header, multiLines, 'history');
    await renderWay(spyContext, header, multiLines, 'fresh');
    const recorded = readFileSync(logPath, 'utf8').trim().split('\n').map((line) => JSON.parse(line));
    assert.deepEqual(recorded[0], ['check-0.ppm', 'check-1.ppm', 'check-2.ppm', 'check-3.ppm'], 'renderWay history must mark every check');
    assert.deepEqual(recorded[1], ['check-3.ppm'], 'renderWay fresh must mark only the last check');
  } finally {
    rmSync(spyDir, { recursive: true, force: true });
  }
}

{
  const replayExecDir = join(root, 'buck-out', `pic-replay-${process.pid}`);
  const replayDir = join(out, 'replay-history');
  mkdirSync(replayExecDir, { recursive: true });
  mkdirSync(replayDir, { recursive: true });
  try {
    const alteringRunner = makeWrapperRunner(replayExecDir, 'alter_runner.mjs', null, 2);
    const startOptions = {
      start: 'till', seed: 1, steps: 20, seconds: null, until: null, matrix: 'ant-light-comfortable',
      viewport: '390x844', scale: 1, textScale: 100, pointer: 'mouse', out: join(out, 'replay-unused'), trace: null, episode: 60, shrinkRuns: 400,
    };
    const { header, lines } = opening(startOptions);
    const steps = [...lines, { key: 'Tab' }, { expect: {} }, { key: 'Tab' }, { expect: {} }, { key: 'Tab' }, { expect: {} }];
    const replayContext = { table, runner: alteringRunner, ids, out: join(replayDir, 'work') };
    const findOut = join(replayDir, 'found');
    const watcher = new PictureWatcher(replayContext, { header, out: findOut, freshEvery: 1 });
    watcher.onStep(steps, fakeTried(['draw-history']));
    const summary = await watcher.finish();
    assert.equal(summary.findings.length, 1, 'stateful runner must trigger fresh_runner finding');
    const finding = summary.findings[0];
    assert.equal(finding.kind, 'fresh_runner');
    assert.equal(finding.differing, 32 * 32);

    const wayA = readJsonl(join(finding.dir, 'way-a.jsonl'));
    const wayB = readJsonl(join(finding.dir, 'way-b.jsonl'));
    assert.equal('fresh' in wayA[0].scenario, false, 'way-a header must not contain fresh');
    assert.equal('fresh' in wayB[0].scenario, false, 'way-b header must not contain fresh');
    const makeAgent = (screen) => {
      const agent = createAgent(screen);
      return { start: () => agent.start(), act: (action) => agent.act(action) };
    };
    compileScenario(table, wayA.map((value, index) => ({ line: index + 1, value })), makeAgent);
    compileScenario(table, wayB.map((value, index) => ({ line: index + 1, value })), makeAgent);
    assert.equal(wayA.slice(1).filter((line) => line.expect?.golden).length, 4, 'way-a must mark all 4 drawn checks');
    assert.equal(wayB.slice(1).filter((line) => line.expect?.golden).length, 1, 'way-b must mark only the 1 drawn check');

    const replayedA = await renderWay(replayContext, wayA[0].scenario, wayA.slice(1), 'fresh');
    const replayedB = await renderWay(replayContext, wayB[0].scenario, wayB.slice(1), 'fresh');
    const replayedDiff = comparePictures(replayedA, replayedB);
    assert.equal(replayedDiff.equal, false, 'replaying saved ways with renderWay must preserve golden marks and reproduce difference');
    assert.equal(replayedDiff.differing, finding.differing);
    assert.equal(replayedDiff.largest, finding.largest);

    const directDirA = join(replayDir, 'direct-a');
    const directDirB = join(replayDir, 'direct-b');
    const runA = await playBeside({ ...replayContext, out: directDirA }, wayA);
    const runB = await playBeside({ ...replayContext, out: directDirB }, wayB);
    assert.equal(runA.status, 0, `way-a direct play failed: ${runA.stderr}`);
    assert.equal(runB.status, 0, `way-b direct play failed: ${runB.stderr}`);
    const directA = readPpm(readFileSync(join(directDirA, 'check-3.ppm')));
    const directB = readPpm(readFileSync(join(directDirB, 'check-3.ppm')));
    const directDiff = comparePictures(directA, directB);
    assert.equal(directDiff.equal, false, 'playing both saved files directly must reproduce difference');
    assert.equal(directDiff.differing, finding.differing);
    assert.equal(directDiff.largest, finding.largest);
  } finally {
    rmSync(replayExecDir, { recursive: true, force: true });
  }
}

{
  const order = [];
  const base = solidPicture(20, 20, 120);
  const budgetWatcher = new PictureWatcher({ table, runner, ids, out: join(out, 'budget-found') }, {
    freshEvery: 4,
    cpuShare: 0,
    render(entry, mode) {
      order.push(`${entry.step}:${mode}`);
      return Promise.resolve(base);
    },
  });
  budgetWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['k1']));
  budgetWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['k1']));
  budgetWatcher.onStep([{ step: 3 }, { expect: {} }], fakeTried(['k1']));
  budgetWatcher.onStep([{ step: 4 }, { expect: {} }], fakeTried(['k2']));
  budgetWatcher.onStep([{ step: 5 }, { expect: {} }], fakeTried(['k2']));
  const budgetSummary = await budgetWatcher.finish({ exploreCpuMs: 1000, cpuShare: 0 });
  assert.equal(budgetSummary.compared, 2, 'first pair and first fresh frame must always be compared even with 0 budget');
  assert.equal(budgetSummary.freshCompared, 1, 'first fresh frame must be compared even with 0 budget');
  assert.equal(budgetSummary.leftOut, 2, 'further pairs and fresh frames must be left out when budget is spent');
  assert.equal(order.length, 4, 'only the first pair and first fresh frame should render with 0 budget');
  assert.ok(order[2].endsWith(':history') && order[3].endsWith(':fresh'), 'first fresh frame must run right after first pair');
  assert.match(formatSummary(budgetSummary), /2 pairs compared, 2 left out, 0 findings \(1 fresh, 0 skipped, \d+\.\d+% cpu\)/);

  const prioOrder = [];
  const prioWatcher = new PictureWatcher({ table, runner, ids, out: join(out, 'prio-found') }, {
    freshEvery: 3,
    render(entry, mode) {
      prioOrder.push(`${entry.step}:${mode}`);
      return Promise.resolve(base);
    },
  });
  prioWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['k1']));
  prioWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['k1']));
  prioWatcher.onStep([{ step: 3 }, { expect: {} }], fakeTried(['k1']));
  prioWatcher.onStep([{ step: 4 }, { expect: {} }], fakeTried(['k2']));
  prioWatcher.onStep([{ step: 5 }, { expect: {} }], fakeTried(['k2']));
  prioWatcher.onStep([{ step: 6 }, { expect: {} }], fakeTried(['k3']));
  const prioSummary = await prioWatcher.finish();
  assert.equal(prioSummary.compared, 5);
  assert.equal(prioSummary.freshCompared, 2);
  assert.equal(prioSummary.leftOut, 0);
  const firstFreshIndex = prioOrder.findIndex((item) => item.endsWith(':history'));
  const secondFreshIndex = prioOrder.findIndex((item, index) => index > firstFreshIndex && item.endsWith(':history'));
  assert.equal(firstFreshIndex, 2, 'first fresh frame must run immediately after the first two_ways pair');
  assert.ok(secondFreshIndex > firstFreshIndex + 2, 'further fresh frames must run after remaining two_ways pairs');

  const fivePairs = (name, wait, work, exploreCpuMs) => inTestTime((pass) => {
    const watcher = new PictureWatcher({ table, runner, ids, out: join(out, name) }, {
      freshEvery: 0,
      async render() {
        pass(wait, work);
        return base;
      },
    });
    for (let step = 1; step <= 5; step += 1) watcher.onStep([{ step }, { expect: {} }], fakeTried([step < 4 ? 'k1' : 'k2']));
    return watcher.finish({ exploreCpuMs });
  });
  const waitBudgetSummary = await fivePairs('wait-budget-found', 600, 0, 3000);
  assert.equal(waitBudgetSummary.compared, 3, 'waiting render must not spend CPU share');
  assert.equal(waitBudgetSummary.leftOut, 0, 'waiting render must leave no pairs out');

  const steadySummary = await fivePairs('steady-budget-found', 60, 5, 300);
  assert.equal(steadySummary.compared, 3, 'only the processor time a render uses may spend CPU share');
  assert.equal(steadySummary.leftOut, 0, 'a small steady cost must leave no pairs out');

  const childBudgetWatcher = new PictureWatcher({ table, runner, ids, out: join(out, 'child-budget-found') }, {
    freshEvery: 0,
    render() {
      spawnSync(process.execPath, ['-e', 'while (process.cpuUsage().user < 200000) {}']);
      return Promise.resolve(base);
    },
  });
  childBudgetWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['k1']));
  childBudgetWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['k1']));
  childBudgetWatcher.onStep([{ step: 3 }, { expect: {} }], fakeTried(['k1']));
  childBudgetWatcher.onStep([{ step: 4 }, { expect: {} }], fakeTried(['k2']));
  childBudgetWatcher.onStep([{ step: 5 }, { expect: {} }], fakeTried(['k2']));
  const childBudgetSummary = await childBudgetWatcher.finish({ exploreCpuMs: 1500 });
  assert.equal(childBudgetSummary.compared, 1, 'busy child process must spend CPU share');
  assert.equal(childBudgetSummary.leftOut, 2, 'busy child process over share must leave further pairs out');

  const watchBudgetWatcher = new PictureWatcher({ table, runner, ids, out: join(out, 'watch-budget-found') }, {
    freshEvery: 0,
    render: () => Promise.resolve(base),
  });
  watchBudgetWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['k1']));
  watchBudgetWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['k1']));
  watchBudgetWatcher.onStep([{ step: 3 }, { expect: {} }], fakeTried(['k1']));
  watchBudgetWatcher.onStep([{ step: 4 }, { expect: {} }], fakeTried(['k2']));
  watchBudgetWatcher.onStep([{ step: 5 }, { expect: {} }], fakeTried(['k2']));
  watchBudgetWatcher.watchCpuMs = 50;
  const watchBudgetSummary = await watchBudgetWatcher.finish({ exploreCpuMs: 400 });
  assert.equal(watchBudgetSummary.compared, 1, 'watchCpuMs must count toward the CPU share budget');
  assert.equal(watchBudgetSummary.leftOut, 2, 'watchCpuMs over budget must leave further pairs out');
  assert.ok(watchBudgetSummary.cpuSharePercent >= 12.5, 'cpuSharePercent must include watchCpuMs');
}

{
  const twoWayExecDir = join(root, 'buck-out', `pic-two-ways-${process.pid}`);
  const twoWayDir = join(out, 'two-ways-history');
  mkdirSync(twoWayExecDir, { recursive: true });
  mkdirSync(twoWayDir, { recursive: true });
  try {
    const alteringRunner = makeWrapperRunner(twoWayExecDir, 'alter_after_1.mjs', null, 1);
    const startOptions = {
      start: 'till', seed: 1, steps: 20, seconds: null, until: null, matrix: 'ant-light-comfortable',
      viewport: '390x844', scale: 1, textScale: 100, pointer: 'mouse', out: join(twoWayDir, 'unused'), trace: null, episode: 60, shrinkRuns: 400,
    };
    const { header, lines } = opening(startOptions);
    const firstSteps = lines;
    const secondSteps = [...lines, { key: 'Escape' }, { expect: {} }];
    const twoWayContext = { table, runner: alteringRunner, ids, out: join(twoWayDir, 'work') };
    const findOut = join(twoWayDir, 'found');
    const watcher = new PictureWatcher(twoWayContext, { header, out: findOut, freshEvery: 0 });
    watcher.onStep(firstSteps, fakeTried(['same-screen']));
    watcher.onStep(secondSteps, fakeTried(['same-screen']));
    const summary = await watcher.finish();
    assert.equal(summary.compared, 1);
    assert.equal(summary.findings.length, 1, 'two_ways pair with alterAfter 1 must report one finding');
    const finding = summary.findings[0];
    assert.equal(finding.kind, 'two_ways');
    assert.equal(finding.differing, 32 * 32);

    const wayA = readJsonl(join(finding.dir, 'way-a.jsonl'));
    const wayB = readJsonl(join(finding.dir, 'way-b.jsonl'));
    assert.equal(wayA.slice(1).filter((line) => line.expect?.golden).length, 1, 'way-a must mark 1 check');
    assert.equal(wayB.slice(1).filter((line) => line.expect?.golden).length, 2, 'way-b must mark 2 checks');

    const directDirA = join(twoWayDir, 'direct-a');
    const directDirB = join(twoWayDir, 'direct-b');
    const runA = await playBeside({ ...twoWayContext, out: directDirA }, wayA);
    const runB = await playBeside({ ...twoWayContext, out: directDirB }, wayB);
    assert.equal(runA.status, 0, `way-a direct play failed: ${runA.stderr}`);
    assert.equal(runB.status, 0, `way-b direct play failed: ${runB.stderr}`);
    const directA = readPpm(readFileSync(join(directDirA, 'check-0.ppm')));
    const directB = readPpm(readFileSync(join(directDirB, 'check-1.ppm')));
    const directDiff = comparePictures(directA, directB);
    assert.equal(directDiff.equal, false, 'playing both saved two_ways files directly must reproduce difference');
    assert.equal(directDiff.differing, finding.differing);
    assert.equal(directDiff.largest, finding.largest);
  } finally {
    rmSync(twoWayExecDir, { recursive: true, force: true });
  }
}

{
  const freshBudgetExecDir = join(root, 'buck-out', `pic-fresh-budget-${process.pid}`);
  const freshBudgetDir = join(out, 'fresh-budget-history');
  mkdirSync(freshBudgetExecDir, { recursive: true });
  mkdirSync(freshBudgetDir, { recursive: true });
  try {
    const alteringRunner = makeWrapperRunner(freshBudgetExecDir, 'alter_after_2.mjs', null, 2);
    const startOptions = {
      start: 'till', seed: 1, steps: 20, seconds: null, until: null, matrix: 'ant-light-comfortable',
      viewport: '390x844', scale: 1, textScale: 100, pointer: 'mouse', out: join(freshBudgetDir, 'unused'), trace: null, episode: 60, shrinkRuns: 400,
    };
    const { header, lines } = opening(startOptions);
    const firstSteps = lines;
    const secondSteps = [...lines, { key: 'Escape' }, { expect: {} }];
    const thirdSteps = [...lines, { key: 'Escape' }, { expect: {} }, { key: 'Escape' }, { expect: {} }];
    const fourthSteps = [...lines, { key: 'Escape' }, { key: 'Escape' }, { expect: {} }];
    const ctx = { table, runner: alteringRunner, ids, out: join(freshBudgetDir, 'work') };
    const findOut = join(freshBudgetDir, 'found');
    const watcher = new PictureWatcher(ctx, { header, out: findOut, freshEvery: 3 });
    watcher.onStep(firstSteps, fakeTried(['same-screen']));
    watcher.onStep(secondSteps, fakeTried(['same-screen']));
    watcher.onStep(thirdSteps, fakeTried(['fresh-screen']));
    watcher.onStep(fourthSteps, fakeTried(['same-screen']));
    const summary = await watcher.finish({ exploreCpuMs: 1 });
    assert.equal(summary.compared, 2, 'first pair and first fresh frame must both run under tight budget');
    assert.equal(summary.freshCompared, 1, 'first fresh frame must run even under tight budget');
    assert.equal(summary.leftOut, 1, 'further pairs must be left out under tight budget');
    assert.equal(summary.findings.length, 1, 'trace after the second picture must be found through PictureWatcher with a budget');
    assert.equal(summary.findings[0].kind, 'fresh_runner');
    assert.equal(summary.findings[0].differing, 32 * 32);
  } finally {
    rmSync(freshBudgetExecDir, { recursive: true, force: true });
  }
}

{
  const jobsCli = spawnSync(process.execPath, [
    cli, '--start', 'till', '--jobs', '2',
  ], { encoding: 'utf8', env: { ...process.env, RUNNER: runner, OUT: join(out, 'jobs-cli-work') } });
  assert.notEqual(jobsCli.status, 0, '--jobs option must be rejected as unknown');
  assert.match(jobsCli.stderr, /--jobs: unknown option/);
}

{
  const shortWay = { way: 'short', steps: [{ viewport: [10, 10] }, { expect: {} }] };
  const longWay = { way: 'long', steps: [{ viewport: [10, 10] }, { expect: {} }, { key: 'Tab' }, { expect: {} }] };
  const otherWay = { way: 'other', steps: [{ viewport: [10, 10] }, { expect: {} }, { key: 'Escape' }, { expect: {} }] };
  const groups = groupTrajectories([shortWay, longWay, otherWay]);
  assert.equal(groups.length, 2, 'groupTrajectories must fold prefix way into longer trajectory');
  assert.equal(groups[0].wanted.length, 2);

  const keyA = drawKey(['draw 1'], { digest: 'd1', paint: [['0', '0', '100']], clear: 'ffffffff', scrolls: [] }, [{ viewport: [390, 844] }]);
  const keyB = drawKey(['draw 1'], { digest: 'd1', paint: [['0', '0', '200']], clear: 'ffffffff', scrolls: [] }, [{ viewport: [390, 844] }]);
  assert.notEqual(keyA, keyB, 'drawKey must distinguish frames whose paint list differs');
}

{
  const zeroWatcher = new PictureWatcher({ table, runner, ids, out: join(out, 'zero-found') }, { freshEvery: 0 });
  zeroWatcher.onStep([{ step: 1 }, { expect: {} }], fakeTried(['draw 1']));
  zeroWatcher.onStep([{ step: 2 }, { expect: {} }], fakeTried(['draw 2']));
  const zeroSummary = await zeroWatcher.finish();
  assert.equal(zeroSummary.compared, 0);
  assert.equal(zeroSummary.ok, false);
  assert.match(formatSummary(zeroSummary), /0 pairs compared/);

  const zeroCli = spawnSync(process.execPath, [
    cli, '--start', 'till', '--seed', '1', '--steps', '1', '--fresh-every', '0', '--out', join(out, 'zero-cli-found'),
  ], { encoding: 'utf8', env: { ...process.env, RUNNER: runner, OUT: join(out, 'zero-cli-work') } });
  assert.equal(zeroCli.status, 1, `no_pair_compared_is_red: CLI exited ${zeroCli.status}, stderr: ${zeroCli.stderr}`);
  assert.match(`${zeroCli.stdout}\n${zeroCli.stderr}`, /0 pairs compared/);
}

{
  const cleanOut = join(out, 'cli-clean-found');
  const cleanCli = spawnSync(process.execPath, [
    cli, '--start', 'till', '--seed', '1', '--steps', '30', '--fresh-every', '10', '--out', cleanOut,
  ], { encoding: 'utf8', env: { ...process.env, RUNNER: runner, OUT: join(out, 'cli-clean-work') } });
  assert.equal(cleanCli.status, 0, `clean CLI run failed: ${cleanCli.stdout}\n${cleanCli.stderr}`);
  const lastLine = cleanCli.stdout.trim().split('\n').at(-1);
  assert.match(lastLine, /^pictures: [1-9]\d* pairs compared, \d+ left out, 0 findings \(\d+ fresh, 0 skipped, \d+\.\d+% cpu\)$/);
  assert.equal(existsSync(cleanOut), false, 'R5: clean CLI run must write no finding directory');
}

console.log('pictures_test: ok');
