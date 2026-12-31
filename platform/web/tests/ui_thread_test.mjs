// ui_thread_test.mjs ROOT STAGE PROFILE ICD: measures which work runs on the page's main thread using Chrome's trace
// (RunTask, FunctionCall, EventDispatch, UpdateLayoutTree, Layout, FireAnimationFrame, TimerFire, GC):
// (a) at rest, (b) during a drag and a glide on a page full of rows, (c) when a new page of content arrives, (d) after a tap.
// Judges by work instead of milliseconds: only the page's input/a11y scripts may run on the page's thread, with phase-specific event limits,
// no renderer or protocol script, no layout/style recalculation during rest/drag/glide, and no major GC, parse, or compile.
// A planted busy function has to turn the judge red.
// Usage: node --experimental-websocket ui_thread_test.mjs ROOT STAGE PROFILE ICD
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
const plantedIterations = 1000000;
const trials = 3;
const allowedScripts = new Set(['js/main.js', 'js/a11y.js']);
const allowedInlineFunctions = new Set(['juiStepFrame', 'juiTestArrivalWait']);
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
    pieces: sortedPieces,
  };
}

function workProblems(report) {
  const count = (eventName) => report.counts.get(eventName) ?? 0;
  const problems = [];
  if (report.badCalls.length) problems.push(`disallowed calls: ${report.badCalls.join(', ')}`);
  for (const forbidden of ['ParseHTML', 'v8.compile', 'MajorGC']) {
    if (count(forbidden) > 0) problems.push(`${forbidden}=${count(forbidden)}`);
  }
  if (report.name === 'rest') {
    for (const forbidden of ['EventDispatch', 'TimerFire', 'UpdateLayoutTree', 'Layout', 'EvaluateScript', 'MinorGC']) {
      if (count(forbidden) > 0) problems.push(`${forbidden}=${count(forbidden)}`);
    }
    if (report.functionCalls > 0) problems.push(`script calls=${report.functionCalls}`);
  }
  if (report.name === 'drag' || report.name === 'glide') {
    for (const forbidden of ['UpdateLayoutTree', 'Layout']) {
      if (count(forbidden) > 0) problems.push(`${forbidden}=${count(forbidden)}`);
    }
    if (report.functionCalls >= rowCount) problems.push(`script calls=${report.functionCalls} >= rows=${rowCount}`);
  }
  return problems;
}

function printReport(report) {
  const summary = [...report.counts.entries()].map(([name, total]) => `${name}=${total}`).join(' ');
  console.log(`phase ${report.name}: page tasks ${report.pageTasks.length}, script calls ${report.functionCalls}, browser-only ${report.browserTasks.length}${summary ? `, ${summary}` : ''}`);
  for (const [label, total] of report.pieces.slice(0, 20)) {
    console.log(`  ${label}: count=${total}`);
  }
}

async function traceRaw(session, name, action, markInside = false) {
  const from = session.events.length;
  await session.send('Tracing.start', { transferMode: 'ReportEvents', categories: traceCategories });
  if (!markInside) await evaluate(session, `performance.mark(${JSON.stringify(`jui-start-${name}`)}); true`);
  await frames(session, 2);
  await action();
  await frames(session, 2);
  if (!markInside) await evaluate(session, `performance.mark(${JSON.stringify(`jui-end-${name}`)}); true`);
  await session.send('Tracing.end');
  await session.waitEvent('Tracing.tracingComplete', from, `tracing complete for ${name}`);
  const chunkEvents = session.events.splice(from);
  return chunkEvents.filter((event) => event.method === 'Tracing.dataCollected').flatMap((event) => event.params.value || []);
}

async function tracePhase(session, name, action, markInside = false) {
  const collected = await traceRaw(session, name, action, markInside);
  const report = analyzeTrace(collected, name);
  printReport(report);
  return report;
}

const rowsSelector = '[data-jui-a11y] [role=button]';
const firstRowBox = `(() => { const box = document.querySelector(${JSON.stringify(rowsSelector)})?.getBoundingClientRect(); return box ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()`;
const touch = (session, type, points) => session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y, id: 1 })) });

async function waitRest(session) {
  const drawn = 'jui.debug({ command: "trace" }).then(({ frames }) => frames.length)';
  await until(session, async () => {
    if (await evaluate(session, drawn)) return false;
    await frames(session, 5);
    return (await evaluate(session, drawn)) === 0;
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
  const { chrome, session, version } = await launch(profile, icd);
  try {
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/rows.jsonl` });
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

      const rowBefore = await evaluate(session, lowestRow);
      const scrollEvents = await traceRaw(session, 'scroll', async () => {
        await touch(session, 'touchStart', [[195, 700]]);
        for (let step = 1; step <= dragSteps; step++) {
          await touch(session, 'touchMove', [[195, 700 - step * 35]]);
          await frames(session, 1);
        }
        await evaluate(session, 'performance.mark("jui-split-glide"); true');
        await touch(session, 'touchEnd', []);
        await frames(session, glideFrames);
      });
      await waitRest(session);
      const rowAfter = await evaluate(session, lowestRow);
      check(`trial ${trial}: drag and glide moved the rows`, rowAfter !== rowBefore, `${rowBefore} -> ${rowAfter}`);
      console.log(`rows: ${rowBefore} -> ${rowAfter}`);
      const dragReport = analyzeTrace(scrollEvents, 'drag', 'jui-start-scroll', 'jui-split-glide');
      const glideReport = analyzeTrace(scrollEvents, 'glide', 'jui-split-glide', 'jui-end-scroll');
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
      const detail = problems.join('; ') || `${seen[name].map((report) => `${report.functionCalls} script calls`).join(', ')}`;
      console.log(`page thread, ${name}: ${detail}`);
      check(`${name}: page thread runs only allowed input/a11y work across ${trials} trials`, problems.length === 0, detail);
    }

    const plantedReport = await tracePhase(session, 'planted', async () => {
      await evaluate(session, `new Promise((resolve) => {
        function plantedBusy() {
          let total = 0;
          for (let step = 0; step < ${plantedIterations}; step++) total += step;
          resolve(total);
        }
        requestAnimationFrame(plantedBusy);
      })`);
    });
    const plantedProblems = workProblems(plantedReport);
    check('self-test: planted function turns the work judge red', plantedProblems.length > 0, plantedProblems.join('; ') || 'no problem found');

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
