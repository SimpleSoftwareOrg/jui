// ui_thread_test.mjs ROOT STAGE PROFILE ICD: measures what runs on the page's main thread at 4x CPU throttling using Chrome's trace
// (RunTask, FunctionCall, EventDispatch, UpdateLayoutTree, Layout, FireAnimationFrame, TimerFire, GC, plus PerformanceObserver longtask):
// (a) at rest, (b) during a drag and a glide on a page full of rows, (c) when a new page of content arrives, (d) after a tap.
// Prints every piece of work (function/event, count, total ms, max ms), long tasks (>= 50 ms) and the longest task per phase.
// Times differ from run to run and from machine to machine, so they are told and only a piece of 50 ms or more is a fault; that nothing touches the page
// while a finger is down is counted in drag_dom_test.mjs. The 50 ms are
// processor time of the page's thread, which a neighbour on the machine cannot lengthen. A planted busy loop has to be a fault.
// Usage: node --experimental-websocket ui_thread_test.mjs ROOT STAGE PROFILE ICD
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
const slowdown = 4;
const limitMs = 4;
const longTaskMs = 50;
const plantedMs = 200;
const rowCount = 400;
const idleMs = 1000;
const slowMs = 10000;
const trials = 3;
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
  const pageTasks = [];
  const browserTasks = [];
  for (const task of topTasks) {
    const taskEnd = task.ts + (task.dur || 0);
    const durMs = (task.dur || 0) / 1000;
    const children = workEvents.filter((event) => event.ts >= task.ts && event.ts < taskEnd);
    if (!children.length) {
      browserTasks.push({ durMs });
      continue;
    }
    const labels = new Set();
    for (const child of children) {
      const label = labelOf(child);
      const childMs = (child.dur || 0) / 1000;
      labels.add(label);
      const prior = pieces.get(label) || { count: 0, totalMs: 0, maxMs: 0 };
      prior.count++;
      prior.totalMs += childMs;
      if (childMs > prior.maxMs) prior.maxMs = childMs;
      pieces.set(label, prior);
    }
    pageTasks.push({ durMs, cpuMs: (task.tdur ?? task.dur ?? 0) / 1000, labels: [...labels] });
  }
  pageTasks.sort((first, second) => second.durMs - first.durMs);
  browserTasks.sort((first, second) => second.durMs - first.durMs);
  const sortedPieces = [...pieces.entries()].sort((first, second) => second[1].maxMs - first[1].maxMs || second[1].totalMs - first[1].totalMs);
  const overBudget = pageTasks.filter((task) => task.durMs > limitMs);
  const overBudgetMs = overBudget.reduce((sum, task) => sum + task.durMs, 0);
  return {
    name,
    pageTasks,
    browserTasks,
    longTasks: pageTasks.filter((task) => task.durMs >= longTaskMs),
    overBudget,
    overBudgetMs,
    longestPageMs: pageTasks[0]?.durMs ?? 0,
    timed: topTasks.some((task) => task.tdur !== undefined),
    longestCpuMs: Math.max(0, ...pageTasks.map((task) => task.cpuMs)),
    longestPageLabels: pageTasks[0]?.labels ?? [],
    longestBrowserMs: browserTasks[0]?.durMs ?? 0,
    pieces: sortedPieces,
  };
}

// The middle one of the trials: the best one may be a glide that a busy machine has cut short, the worst one a neighbour's work.
function middle(reports) {
  const cost = (report) => report.overBudget.length * 1e6 + report.overBudgetMs;
  return reports.toSorted((first, second) => cost(first) - cost(second))[reports.length >> 1];
}

function printReport(report, observedLongTasks) {
  console.log(`phase ${report.name}: page tasks ${report.pageTasks.length}, >${limitMs} ms ${report.overBudget.length} (${report.overBudgetMs.toFixed(2)} ms total), >=${longTaskMs} ms ${report.longTasks.length} (observer ${observedLongTasks.length}), longest page ${report.longestPageMs.toFixed(2)} ms [${report.longestPageLabels.slice(0, 4).join(', ')}], longest browser-only ${report.longestBrowserMs.toFixed(2)} ms`);
  for (const [label, stats] of report.pieces.slice(0, 20)) {
    console.log(`  ${label}: count=${stats.count} total=${stats.totalMs.toFixed(2)} ms max=${stats.maxMs.toFixed(2)} ms`);
  }
}

async function traceRaw(session, name, action) {
  const from = session.events.length;
  await evaluate(session, 'window.juiLongTasks = []; true');
  await session.send('Tracing.start', { transferMode: 'ReportEvents', categories: traceCategories });
  await evaluate(session, `performance.mark(${JSON.stringify(`jui-start-${name}`)}); true`);
  await sleep(20);
  await action();
  await sleep(20);
  await evaluate(session, `performance.mark(${JSON.stringify(`jui-end-${name}`)}); true`);
  await session.send('Tracing.end');
  const deadline = Date.now() + 30000;
  while (Date.now() < deadline) {
    if (session.events.slice(from).some((event) => event.method === 'Tracing.tracingComplete')) break;
    await sleep(25);
  }
  const chunkEvents = session.events.splice(from);
  const collected = chunkEvents.filter((event) => event.method === 'Tracing.dataCollected').flatMap((event) => event.params.value || []);
  const observedLongTasks = await evaluate(session, 'window.juiLongTasks.slice()');
  return { collected, observedLongTasks };
}

async function tracePhase(session, name, action) {
  const { collected, observedLongTasks } = await traceRaw(session, name, action);
  const report = analyzeTrace(collected, name);
  printReport(report, observedLongTasks);
  return report;
}

const rowsSelector = '[data-jui-a11y] [role=button]';
const firstRowBox = `(() => { const box = document.querySelector(${JSON.stringify(rowsSelector)})?.getBoundingClientRect(); return box ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()`;
const touch = (session, type, points) => session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y, id: 1 })) });

async function waitRest(session) {
  const drawn = 'jui.debug({ command: "trace" }).then(({ frames }) => frames.length)';
  for (let now = Date.now(), last = now; now - last < idleMs; now = Date.now()) {
    if (await evaluate(session, drawn)) last = now;
    await sleep(100);
  }
}

async function main() {
  let running;
  setTimeout(() => { console.error(`timed out; unanswered: ${running?.unanswered() ?? 'Chrome not started'}`); process.exit(2); }, 240000).unref();
  await mkdir(join(stage, 'ui_thread'), { recursive: true });
  await writeFile(join(stage, 'ui_thread/rows.jsonl'), makePage('Row'));
  for (let trial = 1; trial <= trials; trial++) {
    await writeFile(join(stage, `ui_thread/rows-${trial}.jsonl`), makePage(`Run${trial}Row`));
    await writeFile(join(stage, `ui_thread/next-${trial}.jsonl`), makePage(`Next${trial}`));
  }
  const server = await serve(stage);
  const { chrome, session, version } = await launch(profile, icd);
  running = session;
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/rows.jsonl` });
    await until(session, 'window.juiReady ? "x" : null', 20000, 'page');
    await until(session, 'window.juiReady.then(() => true)', 30000, 'jui');
    await until(session, `document.querySelectorAll(${JSON.stringify(rowsSelector)}).length > 1 ? "x" : null`, 60000, 'rows');
    await waitRest(session);
    const inWorker = await evaluate(session, 'window.jui.inWorker');
    console.log(`${version} (${webgl ? 'WebGL2' : 'WebGPU'}, inWorker=${inWorker}, slowdown=${slowdown}x)`);
    await evaluate(session, `window.juiLongTasks = [];
      new PerformanceObserver((list) => {
        for (const entry of list.getEntries()) window.juiLongTasks.push({ name: entry.name, start: entry.startTime, dur: entry.duration });
      }).observe({ type: 'longtask', buffered: false }); true`);
    await session.send('Emulation.setCPUThrottlingRate', { rate: slowdown });

    const seen = { rest: [], drag: [], glide: [], arrival: [], tap: [] };
    // The lowest row of the mirror: the highest may be the one that was tapped, which stays there as long as it has the focus.
    const lowestRow = `(() => {
      const rows = [...document.querySelectorAll(${JSON.stringify(rowsSelector)})].map((row) => [row.getBoundingClientRect().bottom, row.getAttribute('aria-label') || row.textContent]);
      return rows.sort(([first], [second]) => second - first)[0]?.[1] ?? 'no row';
    })()`;
    const waitForPrefix = async (prefix) => {
      await evaluate(session, `window.juiArrival = new Promise((resolve, reject) => {
        const host = document.querySelector('[data-jui-a11y]');
        const hasPrefix = (node) => Boolean(node.textContent?.includes(${JSON.stringify(prefix)}) || node.getAttribute?.('aria-label')?.includes(${JSON.stringify(prefix)}) || node.querySelector?.('[aria-label*=' + ${JSON.stringify(JSON.stringify(prefix))} + ']'));
        const timer = setTimeout(() => { observer.disconnect(); reject(new Error('timeout waiting for ' + ${JSON.stringify(prefix)})); }, ${slowMs});
        const observer = new MutationObserver((records) => {
          const hit = records.some((rec) => rec.type === 'attributes'
            ? rec.target.getAttribute?.('aria-label')?.includes(${JSON.stringify(prefix)})
            : rec.type === 'characterData'
              ? rec.target.data?.includes(${JSON.stringify(prefix)})
              : [...rec.addedNodes].some(hasPrefix));
          if (!hit) return;
          clearTimeout(timer);
          observer.disconnect();
          setTimeout(() => resolve(true), 400);
        });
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
      seen.rest.push(await tracePhase(session, 'rest', () => sleep(idleMs)));

      const rowBefore = await evaluate(session, lowestRow);
      const { collected: scrollEvents, observedLongTasks: scrollLong } = await traceRaw(session, 'scroll', async () => {
        await touch(session, 'touchStart', [[195, 700]]);
        for (let step = 1; step <= 12; step++) {
          await touch(session, 'touchMove', [[195, 700 - step * 35]]);
          await sleep(16);
        }
        await evaluate(session, 'performance.mark("jui-split-glide"); true');
        await touch(session, 'touchEnd', []);
        await sleep(1200);
      });
      await waitRest(session); // the text for screen readers follows when the page stands still
      const rowAfter = await evaluate(session, lowestRow);
      check(`trial ${trial}: drag and glide moved the rows`, rowAfter !== rowBefore, `${rowBefore} -> ${rowAfter}`);
      console.log(`rows: ${rowBefore} -> ${rowAfter}`);
      const dragReport = analyzeTrace(scrollEvents, 'drag', 'jui-start-scroll', 'jui-split-glide');
      const glideReport = analyzeTrace(scrollEvents, 'glide', 'jui-split-glide', 'jui-end-scroll');
      printReport(dragReport, scrollLong);
      printReport(glideReport, scrollLong);
      seen.drag.push(dragReport);
      seen.glide.push(glideReport);

      await waitRest(session);
      await waitForPrefix(`Next${trial} `);
      const arrivalReport = await tracePhase(session, 'arrival', async () => {
        await evaluate(session, `jui.protocol.postMessage({ type: 'stream', url: new URL('ui_thread/next-${trial}.jsonl', location.href).href, tag: 'next-${trial}' }); window.juiArrival`);
      });
      await evaluate(session, 'delete window.juiArrival; true');
      seen.arrival.push(arrivalReport);

      const tapReport = await tracePhase(session, 'tap', async () => {
        const point = await evaluate(session, firstRowBox);
        await touch(session, 'touchStart', [point]);
        await sleep(30);
        await touch(session, 'touchEnd', []);
        await sleep(400);
      });
      seen.tap.push(tapReport);
    }

    for (const name of ['rest', 'drag', 'glide', 'arrival', 'tap']) {
      const report = middle(seen[name]);
      const detail = `${report.overBudget.length} pieces over ${limitMs} ms, ${report.overBudgetMs.toFixed(1)} ms in all, the longest ${report.longestPageMs.toFixed(1)} ms, of processor time ${report.longestCpuMs.toFixed(1)} ms [${report.longestPageLabels.slice(0, 3).join(', ')}]`;
      console.log(`page thread, ${name}: ${detail}`);
      check(`${name}: no piece of ${longTaskMs} ms of processor time in the middle one of ${trials} trials`, report.longestCpuMs < longTaskMs, detail);
    }

    const plantedReport = await tracePhase(session, 'planted', async () => {
      await evaluate(session, `setTimeout(function plantedBusy() { const end = performance.now() + ${plantedMs}; while (performance.now() < end); }, 10); true`);
      await sleep(120);
    });
    check(`self-test: planted ${plantedMs} ms task turns the judge red`, plantedReport.timed && plantedReport.longestCpuMs >= longTaskMs, `longest ${plantedReport.longestCpuMs.toFixed(2)} ms of processor time`);

    const errors = await evaluate(session, 'JSON.stringify(window.juiMessages.filter((message) => message.type === "error" || message.type === "rejected"))');
    check('no error or rejected record', errors === '[]', errors);
    const complaints = consoleLines(session).filter((text) => !text.startsWith('info') && !text.startsWith('log'));
    check('no console warning or error', complaints.length === 0, complaints.slice(0, 5).join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
    session.close();
  }
  process.exit(failures ? 1 : 0);
}

main().catch((error) => { console.error(error); process.exit(1); });
