// ui_thread_test.mjs ROOT STAGE PROFILE ICD: measures which work runs on the page's main thread using Chrome's trace
// (RunTask, FunctionCall, EventDispatch, UpdateLayoutTree, Layout, FireAnimationFrame, TimerFire, GC) and V8 detailed block coverage:
// (a) at rest, (b) during a drag and a glide on a page full of rows, (c) when a new page of content arrives, (d) after a tap.
// Judges by work instead of milliseconds: only the page's input/a11y scripts may run on the page's thread, with phase-specific event limits,
// summed block counts within each phase limit, no renderer or protocol script, no layout/style recalculation during rest,
// the present 1-per-step/frame layout limit during drag and glide (product fault documented below), and no major GC, parse, or compile.
// A planted 100,000-round loop and split 2x60,000-round loops inside js/main.js have to turn the judge red.
// Usage: node --experimental-websocket ui_thread_test.mjs ROOT STAGE PROFILE ICD
import { createServer } from 'node:http';
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, frames, launch, serve, until, webgl } from './browser.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
const rowCount = 400;
const restFrames = 10;
const glideFrames = 30;
const tapFrames = 10;
const dragSteps = 12;
const dragLayoutLimit = dragSteps;
const glideLayoutLimit = glideFrames + 2;
const layoutLimitReason = 'packages/overlay/src/anchored.c overlay_context_paint gives closed ContextMenu rows role menu, and platform/web/js/a11y.js overlayRole/urgentNode/apply/upsert/placeEntry/place writes their styles every frame while moving';
const plantedIterations = 100000;
const splitIterations = 60000;
const trials = 3;
const maxScrollAttempts = 3;
const workBlockLimit = 100000;
const blockLimits = {
  rest: 50,
  drag: 90000,
  // Measured up to 91,351; the number falls when the closed menus are cured.
  glide: 140000,
  arrival: 3400,
  tap: 7600,
  planted: workBlockLimit,
  split: workBlockLimit,
  empty: workBlockLimit,
};
const pointerDownHook = /\.addEventListener\((['"])pointerdown\1,\s*(?:\([^)]*\)|[A-Za-z_$][\w$]*)\s*=>\s*\{/;
const plantedLoopBody = `
    if (window.__juiPlantLoop) {
      let planted = 0;
      for (let step = 0; step < ${plantedIterations}; step++) { planted = (planted + step) | 0; }
      window.__juiPlantTotal = planted;
    }
    if (window.__juiPlantSplitLoop) {
      let first = 0;
      let second = 0;
      for (let step = 0; step < ${splitIterations}; step++) { first = (first + step) | 0; }
      for (let step = 0; step < ${splitIterations}; step++) { second = (second + step) | 0; }
      window.__juiPlantTotal = (first + second) | 0;
    }`;
const allowedScripts = new Set(['js/main.js', 'js/a11y.js']);
const allowedInlineFunctions = new Set(['juiStepFrame', 'juiTestArrivalWait', 'juiTestTimerDone']);
const timerWatchScript = `(() => {
  const pending = new Set();
  const shadows = new Map();
  const nativeFn = /^\\s*function\\s*\\(\\)\\s*\\{\\s*\\[native code\\]\\s*\\}\\s*$/;
  const realTimeout = self.setTimeout.bind(self);
  const realInterval = self.setInterval.bind(self);
  const realClearTimeout = self.clearTimeout.bind(self);
  const realClearInterval = self.clearInterval.bind(self);
  const dropTimer = (id) => {
    pending.delete(id);
    const shadow = shadows.get(id);
    if (shadow !== undefined) {
      shadows.delete(id);
      realClearTimeout(shadow);
    }
  };
  self.setTimeout = function (callback, delay = 0, ...args) {
    const rawWait = Number(delay);
    const wait = Number.isFinite(rawWait) ? rawWait : 0;
    const id = realTimeout(callback, wait, ...args);
    if (typeof callback !== 'function') return id;
    if (wait === 10000 && nativeFn.test(Function.prototype.toString.call(callback))) return id;
    pending.add(id);
    const shadow = realTimeout(function juiTestTimerDone() {
      if (shadows.get(id) === shadow) {
        pending.delete(id);
        shadows.delete(id);
      }
    }, wait);
    shadows.set(id, shadow);
    return id;
  };
  self.setInterval = function (callback, delay = 0, ...args) {
    const id = realInterval(callback, delay, ...args);
    if (typeof callback !== 'function') return id;
    pending.add(id);
    return id;
  };
  self.clearTimeout = function (id) {
    dropTimer(id);
    return realClearTimeout(id);
  };
  self.clearInterval = function (id) {
    dropTimer(id);
    return realClearInterval(id);
  };
  self.__juiPendingTimers = () => pending.size;
})();`;
const traceCategories = 'devtools.timeline,disabled-by-default-devtools.timeline,blink.user_timing,v8.execute';
const pageWorkNames = new Set([
  'FunctionCall', 'EvaluateScript', 'v8.compile', 'V8.Execute', 'EventDispatch',
  'FireAnimationFrame', 'TimerFire', 'UpdateLayoutTree', 'Layout', 'ParseHTML', 'MajorGC', 'MinorGC',
]);
const topLevelNames = new Set(['RunTask', 'ThreadControllerImpl::RunTask']);
let failures = 0;

function check(name, ok, detail = '') {
  console.log(`${ok ? 'ok  ' : 'FAIL'} ui_thread${webgl ? ' gl' : ''}: ${name}${detail ? ` (${detail})` : ''}`);
  if (!ok) failures++;
}

function makePage(prefix) {
  return [
    { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
    { version: '1.0', updateDataModel: { surfaceId: 'main', value: { rows: Array.from({ length: rowCount }, (_, index) => ({ name: `${prefix} ${index + 1}` })) } } },
    { version: '1.0', updateComponents: { surfaceId: 'main', components: [
      { id: 'root', component: 'List', children: { path: '/rows', componentId: 'row' } },
      { id: 'row', '@catalogId': overlay, component: 'ContextMenu', children: ['open', 'move'] },
      { id: 'open', component: 'Button', child: 'name', action: { event: { name: 'open' } } },
      { id: 'name', component: 'Text', text: { '@path': 'name' } },
      { id: 'move', '@catalogId': overlay, component: 'MenuItem', label: 'Move', action: { event: { name: 'move' } } },
    ] } },
  ].map((message) => `${JSON.stringify(message)}\n`).join('');
}

function shortUrl(url) {
  if (!url) return '';
  const clean = url.split('?')[0];
  const parts = clean.split('/');
  return parts.slice(-2).join('/');
}

function labelOf(event) {
  const data = event.args?.data || {};
  if (event.name === 'FunctionCall') {
    const place = data.url ? `${shortUrl(data.url)}:${data.lineNumber ?? 0}` : 'inline';
    return `${data.functionName || '(anonymous)'} (${place})`;
  }
  if (event.name === 'EventDispatch') return `event:${data.type || 'unknown'}`;
  if (event.name === 'TimerFire') return `timer:${data.timerId ?? '?'}`;
  return event.name;
}

function analyzeTrace(events, name, startMark = `jui-start-${name}`, endMark = `jui-end-${name}`) {
  const startEvent = events.find((event) => event.name === startMark);
  const endEvent = events.find((event) => event.name === endMark);
  if (!startEvent || !endEvent) throw new Error(`missing trace markers for ${name}`);
  const { pid, tid } = startEvent;
  const startTs = startEvent.ts + (startEvent.dur || 0);
  const endTs = endEvent.ts;
  const threadEvents = events.filter((event) => event.pid === pid && event.tid === tid && event.ph === 'X' && event.ts >= startTs && event.ts < endTs);
  const topTasks = threadEvents.filter((event) => topLevelNames.has(event.name));
  const workEvents = threadEvents.filter((event) => pageWorkNames.has(event.name));
  const pieces = new Map();
  const counts = new Map();
  const badCalls = [];
  const badEvaluates = [];
  const pageTasks = [];
  const browserTasks = [];
  let functionCalls = 0;
  for (const task of topTasks) {
    const taskEnd = task.ts + (task.dur || 0);
    const children = workEvents.filter((event) => event.ts >= task.ts && event.ts < taskEnd);
    if (!children.length) {
      browserTasks.push(task);
      continue;
    }
    const labels = new Set();
    for (const child of children) {
      const label = labelOf(child);
      labels.add(label);
      counts.set(child.name, (counts.get(child.name) ?? 0) + 1);
      pieces.set(label, (pieces.get(label) ?? 0) + 1);
      if (child.name === 'FunctionCall') {
        const data = child.args?.data || {};
        const script = shortUrl(data.url);
        if (!script) {
          if (!allowedInlineFunctions.has(data.functionName)) badCalls.push(label);
        } else {
          functionCalls++;
          if (!allowedScripts.has(script)) badCalls.push(label);
        }
      } else if (child.name === 'EvaluateScript') {
        const url = child.args?.data?.url;
        if (url) badEvaluates.push(shortUrl(url));
      }
    }
    pageTasks.push({ labels: [...labels] });
  }
  const sortedPieces = [...pieces.entries()].sort((first, second) => second[1] - first[1]);
  return {
    name,
    pageTasks,
    browserTasks,
    counts,
    functionCalls,
    badCalls: [...new Set(badCalls)],
    badEvaluates,
    pieces: sortedPieces,
  };
}

function loopChecksum(iterations) {
  let total = 0;
  for (let step = 0; step < iterations; step++) total = (total + step) | 0;
  return total;
}

function injectPlantedLoop(source) {
  const matches = source.match(new RegExp(pointerDownHook.source, 'g')) ?? [];
  if (matches.length !== 1) throw new Error(`expected 1 pointerdown hook in js/main.js, found ${matches.length}`);
  return source.replace(pointerDownHook, (match) => `${match}${plantedLoopBody}`);
}

function serveWithPlanted(inner) {
  const proxy = createServer(async (request, response) => {
    const pathname = request.url.split('?')[0];
    const targetPath = pathname.startsWith('/planted/') ? request.url.replace('/planted/', '/plain/') : request.url;
    const reply = await fetch(`http://127.0.0.1:${inner.address().port}${targetPath}`);
    response.writeHead(reply.status, Object.fromEntries([...reply.headers].filter(([key]) => ['content-type', 'cache-control'].includes(key))));
    if (pathname === '/planted/js/main.js') {
      const source = await reply.text();
      response.end(injectPlantedLoop(source));
      return;
    }
    response.end(Buffer.from(await reply.arrayBuffer()));
  });
  return new Promise((resolve) => proxy.listen(0, '127.0.0.1', () => resolve(proxy)));
}

function summarizeCoverage(scripts) {
  let totalBlockCount = 0;
  let scriptBlockCount = 0;
  let maxBlockCount = 0;
  let maxBlockLabel = '';
  for (const script of scripts) {
    const place = shortUrl(script.url || '');
    const inAllowed = allowedScripts.has(place);
    for (const fn of script.functions || []) {
      for (const range of fn.ranges || []) {
        totalBlockCount += range.count;
        if (inAllowed) scriptBlockCount += range.count;
        if (range.count > maxBlockCount) {
          maxBlockCount = range.count;
          maxBlockLabel = `${fn.functionName || '(anonymous)'} (${place || 'inline'})`;
        }
      }
    }
  }
  return { totalBlockCount, scriptBlockCount, maxBlockCount, maxBlockLabel };
}

function workProblems(report) {
  const count = (eventName) => report.counts.get(eventName) ?? 0;
  const problems = [];
  if (report.badCalls.length) problems.push(`disallowed calls: ${report.badCalls.join(', ')}`);
  if (report.badEvaluates.length) problems.push(`EvaluateScript=${report.badEvaluates.length} (${[...new Set(report.badEvaluates)].join(', ')})`);
  for (const forbidden of ['ParseHTML', 'v8.compile', 'MajorGC']) {
    if (count(forbidden) > 0) problems.push(`${forbidden}=${count(forbidden)}`);
  }
  if (!report.coverage) {
    problems.push('missing coverage');
  } else {
    const limit = blockLimits[report.name] ?? workBlockLimit;
    if (report.name === 'rest' && report.coverage.scriptBlockCount > 0) {
      problems.push(`script block count=${report.coverage.scriptBlockCount}`);
    }
    if (report.coverage.totalBlockCount >= limit) {
      problems.push(`block count=${report.coverage.totalBlockCount} >= ${limit} (max=${report.coverage.maxBlockCount} ${report.coverage.maxBlockLabel})`);
    }
  }
  if (report.name === 'rest') {
    for (const forbidden of ['EventDispatch', 'TimerFire', 'UpdateLayoutTree', 'Layout', 'MinorGC']) {
      if (count(forbidden) > 0) problems.push(`${forbidden}=${count(forbidden)}`);
    }
    if (report.functionCalls > 0) problems.push(`script calls=${report.functionCalls}`);
  }
  if (report.name === 'drag' || report.name === 'glide') {
    const layoutLimit = report.name === 'drag' ? dragLayoutLimit : glideLayoutLimit;
    for (const forbidden of ['UpdateLayoutTree', 'Layout']) {
      if (count(forbidden) > layoutLimit) problems.push(`${forbidden}=${count(forbidden)} > ${layoutLimit} (${layoutLimitReason})`);
    }
    if (report.functionCalls >= rowCount) problems.push(`script calls=${report.functionCalls} >= rows=${rowCount}`);
    if (count('TimerFire') >= rowCount) problems.push(`TimerFire=${count('TimerFire')} >= rows=${rowCount}`);
  }
  if (report.name === 'glide' && report.functionCalls < glideFrames) {
    problems.push(`glide too short: script calls=${report.functionCalls} < ${glideFrames}`);
  }
  if (report.name === 'arrival') {
    if (count('EventDispatch') > 0) problems.push(`EventDispatch=${count('EventDispatch')}`);
    if (count('UpdateLayoutTree') >= rowCount) problems.push(`UpdateLayoutTree=${count('UpdateLayoutTree')} >= rows=${rowCount}`);
    if (count('Layout') >= rowCount) problems.push(`Layout=${count('Layout')} >= rows=${rowCount}`);
    if (report.functionCalls >= rowCount * 12) problems.push(`script calls=${report.functionCalls} >= ${rowCount * 12}`);
    if (count('TimerFire') >= rowCount * 12) problems.push(`TimerFire=${count('TimerFire')} >= ${rowCount * 12}`);
  }
  if (report.name === 'tap') {
    if (count('EventDispatch') > 20) problems.push(`EventDispatch=${count('EventDispatch')} > 20`);
    if (count('TimerFire') >= 50) problems.push(`TimerFire=${count('TimerFire')} >= 50`);
    if (count('UpdateLayoutTree') > 20) problems.push(`UpdateLayoutTree=${count('UpdateLayoutTree')} > 20`);
    if (count('Layout') > 20) problems.push(`Layout=${count('Layout')} > 20`);
    if (report.functionCalls >= rowCount) problems.push(`script calls=${report.functionCalls} >= rows=${rowCount}`);
  }
  return problems;
}

function printReport(report) {
  const summary = [...report.counts.entries()].map(([name, total]) => `${name}=${total}`).join(' ');
  const blocks = report.coverage
    ? `, totalBlock=${report.coverage.totalBlockCount}, scriptBlock=${report.coverage.scriptBlockCount}, maxBlock=${report.coverage.maxBlockCount} (${report.coverage.maxBlockLabel})`
    : '';
  console.log(`phase ${report.name}: page tasks ${report.pageTasks.length}, script calls ${report.functionCalls}, browser-only ${report.browserTasks.length}${blocks}${summary ? `, ${summary}` : ''}`);
  for (const [label, total] of report.pieces.slice(0, 20)) {
    console.log(`  ${label}: count=${total}`);
  }
}

async function traceRaw(session, name, action, markInside = false) {
  await session.send('Profiler.takePreciseCoverage');
  const from = session.events.length;
  await session.send('Tracing.start', { transferMode: 'ReportEvents', categories: traceCategories });
  if (!markInside) await evaluate(session, `performance.mark(${JSON.stringify(`jui-start-${name}`)}); true`);
  await frames(session, 2);
  await action();
  await frames(session, 2);
  if (!markInside) await evaluate(session, `performance.mark(${JSON.stringify(`jui-end-${name}`)}); true`);
  await session.send('Tracing.end');
  await session.waitEvent('Tracing.tracingComplete', from, `tracing complete for ${name}`);
  const coverageReply = await session.send('Profiler.takePreciseCoverage');
  const chunkEvents = session.events.splice(from);
  return {
    events: chunkEvents.filter((event) => event.method === 'Tracing.dataCollected').flatMap((event) => event.params.value || []),
    coverage: summarizeCoverage(coverageReply.result?.result || []),
  };
}

async function tracePhase(session, name, action, markInside = false) {
  const { events: collected, coverage } = await traceRaw(session, name, action, markInside);
  const report = { ...analyzeTrace(collected, name), coverage };
  printReport(report);
  return report;
}

const rowsSelector = '[data-jui-a11y] [role=button]';
const firstRowBox = `(() => { const box = document.querySelector(${JSON.stringify(rowsSelector)})?.getBoundingClientRect(); return box ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()`;
const touch = (session, type, points) => session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y, id: 1 })) });

async function runScrollTrial(runAttempt, label, maxAttempts = maxScrollAttempts) {
  let last = null;
  for (let attempt = 1; attempt <= maxAttempts; attempt++) {
    last = await runAttempt(attempt);
    if (last.glideReport.functionCalls >= glideFrames) return { ...last, attempts: attempt, ok: true };
    console.log(`${label} attempt ${attempt}/${maxAttempts}: glide did not run (script calls=${last.glideReport.functionCalls} < ${glideFrames}, totalBlock=${last.glideReport.coverage.totalBlockCount})`);
  }
  return { ...last, attempts: maxAttempts, ok: false };
}

async function waitRest(session) {
  const drawn = 'jui.debug({ command: "trace" }).then(({ frames }) => frames.length)';
  const pending = 'self.__juiPendingTimers()';
  await until(session, async () => {
    if (await evaluate(session, pending)) return false;
    if (await evaluate(session, drawn)) return false;
    await frames(session, 5);
    return (await evaluate(session, pending)) === 0 && (await evaluate(session, drawn)) === 0;
  }, 'the page at rest');
}

async function main() {
  await mkdir(join(stage, 'ui_thread'), { recursive: true });
  await writeFile(join(stage, 'ui_thread/rows.jsonl'), makePage('Row'));
  for (let trial = 1; trial <= trials; trial++) {
    await writeFile(join(stage, `ui_thread/rows-${trial}.jsonl`), makePage(`Run${trial}Row`));
    await writeFile(join(stage, `ui_thread/next-${trial}.jsonl`), makePage(`Next${trial}`));
  }
  const server = await serve(stage);
  const proxy = await serveWithPlanted(server);
  const origin = `http://127.0.0.1:${proxy.address().port}`;
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Profiler.enable');
    await session.send('Profiler.startPreciseCoverage', { callCount: true, detailed: true });
    await session.send('Page.addScriptToEvaluateOnNewDocument', { source: timerWatchScript });
    await session.send('Page.navigate', { url: `${origin}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/rows.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 'page');
    await until(session, 'window.juiReady.then(() => true)', 'jui');
    await until(session, `document.querySelectorAll(${JSON.stringify(rowsSelector)}).length > 1 ? "x" : null`, 'rows');
    await waitRest(session);
    const inWorker = await evaluate(session, 'window.jui.inWorker');
    check('renders in a worker', inWorker === true, String(inWorker));
    console.log(`${version} (${webgl ? 'WebGL2' : 'WebGPU'}, inWorker=${inWorker})`);

    const seen = { rest: [], drag: [], glide: [], arrival: [], tap: [] };
    const lowestRow = `(() => {
      const rows = [...document.querySelectorAll(${JSON.stringify(rowsSelector)})].map((row) => [row.getBoundingClientRect().bottom, row.getAttribute('aria-label') || row.textContent]);
      return rows.sort(([first], [second]) => second - first)[0]?.[1] ?? 'no row';
    })()`;
    const waitForPrefix = async (prefix) => {
      await evaluate(session, `window.juiArrival = new Promise((resolve) => {
        const host = document.querySelector('[data-jui-a11y]');
        const hasPrefix = (node) => Boolean(node.textContent?.includes(${JSON.stringify(prefix)}) || node.getAttribute?.('aria-label')?.includes(${JSON.stringify(prefix)}) || node.querySelector?.('[aria-label*=' + ${JSON.stringify(JSON.stringify(prefix))} + ']'));
        function juiTestArrivalWait(records) {
          const hit = records.some((rec) => rec.type === 'attributes'
            ? rec.target.getAttribute?.('aria-label')?.includes(${JSON.stringify(prefix)})
            : rec.type === 'characterData'
              ? rec.target.data?.includes(${JSON.stringify(prefix)})
              : [...rec.addedNodes].some(hasPrefix));
          if (!hit) return;
          observer.disconnect();
          let left = 5;
          function juiStepFrame() { if (--left > 0) requestAnimationFrame(juiStepFrame); else resolve(true); }
          requestAnimationFrame(juiStepFrame);
        }
        const observer = new MutationObserver(juiTestArrivalWait);
        observer.observe(host, { childList: true, subtree: true, characterData: true, attributes: true, attributeFilter: ['aria-label'] });
      }); true`);
    };

    for (let trial = 1; trial <= trials; trial++) {
      console.log(`--- trial ${trial}/${trials} ---`);
      if (trial > 1) {
        await waitForPrefix(`Run${trial}Row `);
        await evaluate(session, `jui.protocol.postMessage({ type: 'stream', url: new URL('ui_thread/rows-${trial}.jsonl', location.href).href, tag: 'rows-${trial}' }); window.juiArrival`);
        await evaluate(session, 'delete window.juiArrival; true');
        await waitRest(session);
      }
      seen.rest.push(await tracePhase(session, 'rest', () => evaluate(session, `new Promise((resolve) => {
        performance.mark('jui-start-rest');
        let left = ${restFrames};
        function juiStepFrame() { if (--left > 0) requestAnimationFrame(juiStepFrame); else { performance.mark('jui-end-rest'); resolve(true); } }
        requestAnimationFrame(juiStepFrame);
      })`), true));

      const scroll = await runScrollTrial(async () => {
        const before = await evaluate(session, lowestRow);
        await session.send('Profiler.takePreciseCoverage');
        const scrollFrom = session.events.length;
        await session.send('Tracing.start', { transferMode: 'ReportEvents', categories: traceCategories });
        await evaluate(session, 'performance.mark("jui-start-scroll"); true');
        await frames(session, 2);
        await touch(session, 'touchStart', [[195, 700]]);
        for (let step = 1; step <= dragSteps; step++) {
          await touch(session, 'touchMove', [[195, 700 - step * 35]]);
          await frames(session, 1);
        }
        await evaluate(session, 'performance.mark("jui-split-glide"); true');
        const dragCoverageReply = await session.send('Profiler.takePreciseCoverage');
        await touch(session, 'touchEnd', []);
        await frames(session, glideFrames);
        await frames(session, 2);
        await evaluate(session, 'performance.mark("jui-end-scroll"); true');
        await session.send('Tracing.end');
        await session.waitEvent('Tracing.tracingComplete', scrollFrom, 'tracing complete for scroll');
        const glideCoverageReply = await session.send('Profiler.takePreciseCoverage');
        const scrollEvents = session.events.splice(scrollFrom).filter((event) => event.method === 'Tracing.dataCollected').flatMap((event) => event.params.value || []);
        await waitRest(session);
        const after = await evaluate(session, lowestRow);
        return {
          rowBefore: before,
          rowAfter: after,
          dragReport: { ...analyzeTrace(scrollEvents, 'drag', 'jui-start-scroll', 'jui-split-glide'), coverage: summarizeCoverage(dragCoverageReply.result?.result || []) },
          glideReport: { ...analyzeTrace(scrollEvents, 'glide', 'jui-split-glide', 'jui-end-scroll'), coverage: summarizeCoverage(glideCoverageReply.result?.result || []) },
        };
      }, `trial ${trial}`);
      const { rowBefore, rowAfter, dragReport, glideReport } = scroll;
      check(`trial ${trial}: glide ran at least ${glideFrames} script calls within ${maxScrollAttempts} attempts`,
        scroll.ok,
        `glide did not run after ${scroll.attempts} attempts (script calls=${glideReport.functionCalls} < ${glideFrames})`);
      check(`trial ${trial}: drag and glide moved the rows`, rowAfter !== rowBefore, `${rowBefore} -> ${rowAfter}`);
      console.log(`rows: ${rowBefore} -> ${rowAfter}`);
      printReport(dragReport);
      printReport(glideReport);
      seen.drag.push(dragReport);
      seen.glide.push(glideReport);

      await waitRest(session);
      await waitForPrefix(`Next${trial} `);
      const arrivalReport = await tracePhase(session, 'arrival', async () => {
        await evaluate(session, `jui.protocol.postMessage({ type: 'stream', url: new URL('ui_thread/next-${trial}.jsonl', location.href).href, tag: 'next-${trial}' }); window.juiArrival`);
      });
      await evaluate(session, 'delete window.juiArrival; true');
      seen.arrival.push(arrivalReport);

      await waitRest(session);
      const point = await evaluate(session, firstRowBox);
      const tapReport = await tracePhase(session, 'tap', async () => {
        await touch(session, 'touchStart', [point]);
        await frames(session, 1);
        await touch(session, 'touchEnd', []);
        await frames(session, tapFrames);
      });
      seen.tap.push(tapReport);
    }

    for (const name of ['rest', 'drag', 'glide', 'arrival', 'tap']) {
      const problems = seen[name].flatMap((report, index) => workProblems(report).map((problem) => `trial ${index + 1}: ${problem}`));
      const totals = seen[name].map((report) => report.coverage.totalBlockCount);
      const maxTotal = Math.max(...totals);
      const suggestedLimit = Math.min(workBlockLimit, Math.ceil(maxTotal * 1.5));
      const layoutNote = name === 'drag' || name === 'glide'
        ? `; layout limit ${name === 'drag' ? dragLayoutLimit : glideLayoutLimit} (${layoutLimitReason})`
        : '';
      const budgetNote = `totalBlock=[${totals.join(', ')}] max=${maxTotal} suggestedLimit=${suggestedLimit}`;
      const detail = problems.length
        ? `${problems.join('; ')}; ${budgetNote}`
        : `${seen[name].map((report) => `${report.functionCalls} script calls, ${report.coverage.totalBlockCount} blocks (max ${report.coverage.maxBlockCount})`).join(', ')}; ${budgetNote}${layoutNote}`;
      console.log(`page thread, ${name}: ${detail}`);
      check(`${name}: page thread runs only allowed input/a11y work across ${trials} trials`, problems.length === 0, detail);
    }

    await session.send('Page.navigate', { url: `${origin}/planted/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/rows.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 'planted page');
    await until(session, 'window.juiReady.then(() => true)', 'planted jui');
    await until(session, `document.querySelectorAll(${JSON.stringify(rowsSelector)}).length > 1 ? "x" : null`, 'planted rows');
    await waitRest(session);
    const plantedPoint = await evaluate(session, firstRowBox);
    const runPlantedTap = async (name, flag) => {
      await evaluate(session, `window.__juiPlantLoop = ${flag === 'single'}; window.__juiPlantSplitLoop = ${flag === 'split'}; window.__juiPlantTotal = 0; true`);
      return tracePhase(session, name, async () => {
        await touch(session, 'touchStart', [plantedPoint]);
        await frames(session, 1);
        await touch(session, 'touchEnd', []);
        await frames(session, tapFrames);
      });
    };
    const emptyReport = await runPlantedTap('empty', 'none');
    await waitRest(session);
    const plantedReport = await runPlantedTap('planted', 'single');
    const plantedTotal = await evaluate(session, 'window.__juiPlantTotal');
    await waitRest(session);
    const splitReport = await runPlantedTap('split', 'split');
    const splitTotal = await evaluate(session, 'window.__juiPlantTotal');
    const plantedProblems = workProblems(plantedReport);
    const splitProblems = workProblems(splitReport);
    const emptyProblems = workProblems(emptyReport);
    const expectedPlanted = loopChecksum(plantedIterations);
    const expectedSplit = (loopChecksum(splitIterations) + loopChecksum(splitIterations)) | 0;
    check('self-test: planted 100,000-round loop ran inside js/main.js',
      plantedTotal === expectedPlanted && plantedReport.badCalls.length === 0 && plantedReport.coverage.scriptBlockCount >= plantedIterations,
      JSON.stringify({ total: plantedTotal, expected: expectedPlanted, badCalls: plantedReport.badCalls, scriptBlock: plantedReport.coverage.scriptBlockCount }));
    check('self-test: planted 100,000-round loop in js/main.js exceeds the block-count budget',
      plantedProblems.some((problem) => problem.startsWith('block count=')), plantedProblems.join('; ') || 'no problem found');
    check('self-test: two 60,000-round loops in js/main.js exceed the summed budget despite each block staying below 100,000',
      splitTotal === expectedSplit && splitReport.badCalls.length === 0 && splitReport.coverage.maxBlockCount < workBlockLimit && splitProblems.some((problem) => problem.startsWith('block count=')),
      JSON.stringify({ total: splitTotal, expected: expectedSplit, maxBlock: splitReport.coverage.maxBlockCount, totalBlock: splitReport.coverage.totalBlockCount, problems: splitProblems }));
    check('self-test: unflagged tap in js/main.js stays under the block-count budget',
      !emptyProblems.some((problem) => problem.startsWith('block count=')), emptyProblems.join('; ') || 'clean');
    const glideMax = Math.max(...seen.glide.map((report) => report.coverage.totalBlockCount));
    for (const name of ['rest', 'drag', 'glide', 'arrival', 'tap']) {
      const totalBlockCount = name === 'glide'
        ? glideMax + plantedReport.coverage.totalBlockCount
        : plantedReport.coverage.totalBlockCount;
      const simulated = { name, counts: new Map(), badCalls: [], badEvaluates: [], functionCalls: 0, coverage: { ...plantedReport.coverage, totalBlockCount } };
      const caught = workProblems(simulated).some((problem) => problem.startsWith('block count='));
      const label = name === 'glide'
        ? 'self-test: glide rejects the measured glide plus the 100,000-round loop'
        : `self-test: ${name} rejects the measured 100,000-round loop coverage from js/main.js`;
      check(label, caught, `${totalBlockCount}`);
    }
    const limitSample = (name, totalBlockCount, functionCalls = name === 'glide' ? glideFrames : 0) => ({
      name,
      counts: new Map(),
      badCalls: [],
      badEvaluates: [],
      functionCalls,
      coverage: { totalBlockCount, scriptBlockCount: 0, maxBlockCount: totalBlockCount, maxBlockLabel: 'sample' },
    });
    const limitChecks = [
      ['rest', 49, 55],
      ['drag', 89999, 95000],
      ['glide', 139999, 140000],
      ['arrival', 3399, 50000],
      ['tap', 7599, 50000],
    ];
    for (const [name, passCount, failCount] of limitChecks) {
      const passProblems = workProblems(limitSample(name, passCount));
      const failProblems = workProblems(limitSample(name, failCount));
      check(`self-test: ${name} enforces block limit ${blockLimits[name]}`,
        passProblems.length === 0 && failProblems.some((problem) => problem.startsWith('block count=')),
        JSON.stringify({ passCount, passProblems, failCount, failProblems }));
    }
    const lostGlideProblems = workProblems(limitSample('glide', 4247, 6));
    const fullGlideProblems = workProblems(limitSample('glide', 4247, glideFrames));
    check('self-test: glide rejects fewer than 30 frames of work',
      lostGlideProblems.some((problem) => problem.startsWith('glide too short:')) && fullGlideProblems.length === 0,
      JSON.stringify({ lostGlideProblems, fullGlideProblems }));
    const retryCalls = [6, glideFrames, 9];
    let retryCount = 0;
    const retried = await runScrollTrial(async () => ({
      glideReport: limitSample('glide', 4247, retryCalls[retryCount++]),
    }), 'self-test retry');
    const failCalls = [6, 12, glideFrames - 1, glideFrames];
    let failCount = 0;
    const exhausted = await runScrollTrial(async () => ({
      glideReport: limitSample('glide', 4247, failCalls[failCount++]),
    }), 'self-test exhausted');
    check('self-test: scroll trial retries short glides up to 3 attempts and fails when all are short',
      retried.ok && retried.attempts === 2 && retryCount === 2 && retried.glideReport.functionCalls === glideFrames
        && !exhausted.ok && exhausted.attempts === maxScrollAttempts && failCount === maxScrollAttempts
        && exhausted.glideReport.functionCalls === glideFrames - 1
        && workProblems(exhausted.glideReport).some((problem) => problem.startsWith('glide too short:')),
      JSON.stringify({ retried: { ok: retried.ok, attempts: retried.attempts, calls: retried.glideReport.functionCalls },
        exhausted: { ok: exhausted.ok, attempts: exhausted.attempts, calls: exhausted.glideReport.functionCalls } }));
    const fakeTimers = new Map();
    const fakeIdQueue = [];
    let nextFakeTimer = 1;
    const timeoutKey = 'setTimeout';
    const intervalKey = 'setInterval';
    const clearTimeoutKey = 'clearTimeout';
    const clearIntervalKey = 'clearInterval';
    const fakeSelf = {
      [timeoutKey](callback, delay, ...args) {
        const id = fakeIdQueue.length ? fakeIdQueue.shift() : nextFakeTimer++;
        fakeTimers.set(id, { callback, delay, args });
        return id;
      },
      [intervalKey](callback, delay, ...args) {
        const id = fakeIdQueue.length ? fakeIdQueue.shift() : nextFakeTimer++;
        fakeTimers.set(id, { callback, delay, args, repeat: true });
        return id;
      },
      [clearTimeoutKey](id) { fakeTimers.delete(id); },
      [clearIntervalKey](id) { fakeTimers.delete(id); },
    };
    new Function('self', timerWatchScript)(fakeSelf);
    const shadowOf = (id, after) => [...fakeTimers.entries()].find(([key, entry]) => key > id && key <= after && entry.callback.name === 'juiTestTimerDone')?.[0];
    const nativeResolve = Promise.resolve.bind();
    const nativeId = fakeSelf[timeoutKey](nativeResolve, 10000, false);
    const pendingAfterNative = fakeSelf.__juiPendingTimers();
    const nativeShadow = shadowOf(nativeId, nextFakeTimer);
    let receivedArgs = '';
    const jsCallback = (first, second) => { receivedArgs = `${first}:${second}`; };
    const jsTimeoutId = fakeSelf[timeoutKey](jsCallback, 501, 'a', 2);
    const jsShadowId = shadowOf(jsTimeoutId, nextFakeTimer);
    const clearedTimeoutId = fakeSelf[timeoutKey](() => {}, 100);
    const clearedShadowId = shadowOf(clearedTimeoutId, nextFakeTimer);
    const intervalCallback = () => {};
    const intervalId = fakeSelf[intervalKey](intervalCallback, 10000);
    const intervalShadow = shadowOf(intervalId, nextFakeTimer);
    const pendingAll = fakeSelf.__juiPendingTimers();
    fakeSelf[clearTimeoutKey](clearedTimeoutId);
    const pendingAfterClear = fakeSelf.__juiPendingTimers();
    const clearedShadowGone = !fakeTimers.has(clearedShadowId);
    const firedTimeout = fakeTimers.get(jsTimeoutId);
    firedTimeout.callback(...firedTimeout.args);
    const pendingAfterTimeoutCallback = fakeSelf.__juiPendingTimers();
    fakeTimers.get(jsShadowId).callback();
    const pendingAfterTimeoutShadow = fakeSelf.__juiPendingTimers();
    const firedInterval = fakeTimers.get(intervalId);
    firedInterval.callback(...firedInterval.args);
    const pendingAfterIntervalFire = fakeSelf.__juiPendingTimers();
    fakeSelf[clearIntervalKey](intervalId);
    const pendingAfterIntervalClear = fakeSelf.__juiPendingTimers();
    const crossId = fakeSelf[timeoutKey](() => {}, 25);
    const crossShadowId = shadowOf(crossId, nextFakeTimer);
    fakeSelf[clearIntervalKey](crossId);
    const crossCleared = fakeSelf.__juiPendingTimers() === 0 && !fakeTimers.has(crossId) && !fakeTimers.has(crossShadowId);
    let delayReads = 0;
    const objectDelay = { valueOf() { delayReads++; return 17; } };
    const objectId = fakeSelf[timeoutKey](() => {}, objectDelay);
    const objectShadowId = shadowOf(objectId, nextFakeTimer);
    const delayOk = delayReads === 1 && fakeTimers.get(objectId)?.delay === 17 && fakeTimers.get(objectShadowId)?.delay === 17;
    fakeSelf[clearTimeoutKey](objectId);
    const nanId = fakeSelf[timeoutKey](() => {}, Number.NaN);
    const nanShadowId = shadowOf(nanId, nextFakeTimer);
    const nanOk = fakeTimers.get(nanId)?.delay === 0 && fakeTimers.get(nanShadowId)?.delay === 0;
    fakeSelf[clearTimeoutKey](nanId);
    const stringTimerCount = fakeTimers.size;
    const stringId = fakeSelf[timeoutKey]('noop()', 5);
    const stringOk = fakeTimers.get(stringId)?.callback === 'noop()' && fakeTimers.size === stringTimerCount + 1 && fakeSelf.__juiPendingTimers() === 0;
    fakeSelf[clearTimeoutKey](stringId);
    const reusedFirstId = fakeSelf[timeoutKey](() => {}, 10);
    const staleShadow = fakeTimers.get(shadowOf(reusedFirstId, nextFakeTimer));
    fakeSelf[clearTimeoutKey](reusedFirstId);
    fakeIdQueue.push(reusedFirstId);
    const reusedSecondId = fakeSelf[timeoutKey](() => {}, 20);
    const reusedShadow = fakeTimers.get(shadowOf(reusedSecondId, nextFakeTimer));
    staleShadow.callback();
    const pendingAfterStaleShadow = fakeSelf.__juiPendingTimers();
    reusedShadow.callback();
    const pendingAfterFreshShadow = fakeSelf.__juiPendingTimers();
    check('self-test: timer watcher keeps real callbacks unwrapped and tracks pending timers with shadow cleanup',
      fakeTimers.get(nativeId)?.callback === nativeResolve && nativeShadow === undefined
        && fakeTimers.get(jsTimeoutId)?.callback === jsCallback && jsShadowId !== undefined
        && fakeTimers.get(intervalId)?.callback === intervalCallback && intervalShadow === undefined
        && receivedArgs === 'a:2' && pendingAfterNative === 0
        && pendingAll === 3 && pendingAfterClear === 2 && clearedShadowGone
        && pendingAfterTimeoutCallback === 2 && pendingAfterTimeoutShadow === 1
        && pendingAfterIntervalFire === 1 && pendingAfterIntervalClear === 0
        && crossCleared && delayOk && nanOk && stringOk
        && pendingAfterStaleShadow === 1 && pendingAfterFreshShadow === 0,
      JSON.stringify({ receivedArgs, nativeShadow, jsShadowId, intervalShadow, pendingAfterNative, pendingAll, pendingAfterClear,
        clearedShadowGone, pendingAfterTimeoutCallback, pendingAfterTimeoutShadow, pendingAfterIntervalFire, pendingAfterIntervalClear,
        crossCleared, delayOk, nanOk, stringOk, pendingAfterStaleShadow, pendingAfterFreshShadow }));
    const timerCallEvents = (url, functionName) => [
      { name: 'jui-start-timer', pid: 1, tid: 1, ts: 0, dur: 1 },
      { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 10, dur: 10 },
      { name: 'TimerFire', pid: 1, tid: 1, ph: 'X', ts: 11, dur: 5, args: { data: { timerId: 1 } } },
      { name: 'FunctionCall', pid: 1, tid: 1, ph: 'X', ts: 12, dur: 3, args: { data: { url, functionName, lineNumber: 4 } } },
      { name: 'jui-end-timer', pid: 1, tid: 1, ts: 30, dur: 1 },
    ];
    const disallowedTimerBase = { ...analyzeTrace(timerCallEvents('http://127.0.0.1/plain/js/other.js', 'smallFn'), 'timer'), coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'smallFn' } };
    const disallowedTimerRejected = ['rest', 'drag', 'glide', 'arrival', 'tap'].every((name) => (
      workProblems({ ...disallowedTimerBase, name }).some((problem) => problem.includes('smallFn (js/other.js:4)'))
    ));
    const oldWrapperTimer = { ...analyzeTrace(timerCallEvents('', 'juiTestTimer'), 'timer'), coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'juiTestTimer' } };
    const oldWrapperRejected = workProblems({ ...oldWrapperTimer, name: 'drag' }).some((problem) => problem.includes('juiTestTimer (inline)'));
    const doneHelperTimer = { ...analyzeTrace(timerCallEvents('', 'juiTestTimerDone'), 'timer'), coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'juiTestTimerDone' } };
    const doneHelperAllowed = workProblems({ ...doneHelperTimer, name: 'drag' }).length === 0;
    check('self-test: timer callbacks from disallowed scripts and juiTestTimer are rejected while juiTestTimerDone is allowed',
      disallowedTimerBase.functionCalls === 1 && disallowedTimerRejected && oldWrapperRejected && doneHelperAllowed,
      JSON.stringify({ functionCalls: disallowedTimerBase.functionCalls, badCalls: disallowedTimerBase.badCalls, disallowedTimerRejected, oldWrapperRejected, doneHelperAllowed }));
    const evalEvents = (url) => [
      { name: 'jui-start-eval', pid: 1, tid: 1, ts: 0, dur: 1 },
      { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 10, dur: 10 },
      { name: 'EvaluateScript', pid: 1, tid: 1, ph: 'X', ts: 11, dur: 5, args: { data: { url } } },
      { name: 'jui-end-eval', pid: 1, tid: 1, ts: 30, dur: 1 },
    ];
    const emptyEval = { ...analyzeTrace(evalEvents(''), 'eval'), coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'inline' } };
    const urlEval = { ...analyzeTrace(evalEvents('http://127.0.0.1/plain/js/other.js'), 'eval'), coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'other' } };
    check('self-test: EvaluateScript without url is ignored while EvaluateScript with url is rejected',
      workProblems(emptyEval).length === 0 && workProblems(urlEval).some((problem) => problem.startsWith('EvaluateScript=1 (js/other.js)')),
      JSON.stringify({ empty: workProblems(emptyEval), url: workProblems(urlEval) }));

    const hookForms = [
      ["target.addEventListener('pointerdown', (event) => {run();});", 'raw'],
      ['target.addEventListener("pointerdown", (event) => {run();});', 'readable'],
      ['e.addEventListener("pointerdown",a=>{run();});addEventListener("pointerdown",e.We,{once:!0});', 'minified'],
    ];
    let hookOk = true;
    for (const [sample] of hookForms) {
      const injected = injectPlantedLoop(sample);
      if ((injected.match(/window\.__juiPlantLoop/g)?.length ?? 0) !== 1) hookOk = false;
    }
    let missingThrows = false;
    try { injectPlantedLoop('addEventListener("pointerdown",e.We,{once:!0});'); } catch { missingThrows = true; }
    check('self-test: pointerdown hook injects once into raw, readable, and minified main.js', hookOk && missingThrows, JSON.stringify({ hookOk, missingThrows }));

    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const complaints = consoleLines(session).filter((text) => !text.startsWith('info') && !text.startsWith('log'));
    check('no console warning or error', complaints.length === 0, complaints.slice(0, 5).join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    proxy.close();
    server.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
