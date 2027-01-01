// ui_thread_test.mjs ROOT STAGE PROFILE ICD: measures which work runs on the page's main thread using Chrome's trace
// (RunTask, FunctionCall, EventDispatch, UpdateLayoutTree, Layout, FireAnimationFrame, TimerFire; MinorGC/MajorGC printed only)
// and V8 detailed block coverage: (a) at rest, (b) during a drag and a glide on a page full of rows, (c) when a new page of content arrives,
// (d) after a tap, (e) at a finger's first tap into a field, which brings the field's fonts, and (f) for one letter typed there. Every frame is stepped by installClock({ ownFrames: true }) at 1000/60 ms, waiting for workers, messages and GPU work to
// settle; every dispatched touch waits until the page has heard its events before advancing, and each phase checks sent vs heard counts.
// Usage: node --experimental-websocket ui_thread_test.mjs ROOT STAGE PROFILE ICD
import { createServer } from 'node:http';
import { mkdir, writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, installClock, launch, serve, until, webgl } from './browser.mjs';
import { observed } from './stepped.mjs';

const [root, stage, profile, icd] = process.argv.slice(2);
const { catalogId } = await import(join(root, 'demo/agent/till.mjs'));
const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
const rowCount = 400;
const restFrames = 10;
const minGlideFrames = 30;
const maxGlideFrames = 300;
const maxArrivalFrames = 30;
const maxStartFrames = 20;
const maxRestSteps = 300;
const tapFrames = 10;
const dragSteps = 12;
const dragLayoutLimit = dragSteps;
const glideLayoutLimit = 64;
const glideLayoutsBeside = 6; // Chrome decides when it lays out: 59 were seen in 58 frames
const layoutLimitReason = 'packages/overlay/src/anchored.c overlay_context_paint gives closed ContextMenu rows role menu, and platform/web/js/a11y.js overlayRole/urgentNode/apply/upsert/placeEntry/place writes their styles every frame while moving';
const plantedIterations = 100000;
const splitIterations = 60000;
const workBlockLimit = 100000;
const blockLimits = {
  rest: 3,
  drag: 63800,
  glide: 191700,
  arrival: 2510,
  tap: 319,
  field: 266,
  letter: 159,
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
const clockScript = 'jui-test-clock';
const allowedScripts = new Set(['js/main.js', 'js/a11y.js']);
const fieldPhases = new Set(['field', 'letter']);
const forcedLimits = { field: 2, letter: 0 }; // the caret's line comes into view once, and once more in the new fonts; for a letter it stands already
const isAllowed = (script, phase) => allowedScripts.has(script) || (fieldPhases.has(phase) && script === 'js/text_input.js');
const allowedInlineFunctions = new Set(['juiWaitStream']);
const traceCategories = 'devtools.timeline,disabled-by-default-devtools.timeline,blink.user_timing,v8.execute';
const pageWorkNames = new Set([
  'FunctionCall', 'EvaluateScript', 'v8.compile', 'V8.Execute', 'EventDispatch',
  'FireAnimationFrame', 'TimerFire', 'UpdateLayoutTree', 'Layout', 'ParseHTML', 'MajorGC', 'MinorGC',
]);
const topLevelNames = new Set(['RunTask', 'ThreadControllerImpl::RunTask']);
const rowsSelector = '[data-jui-a11y] [role=button]';
// What the page calls by this name of OWNER: the function that the test's clock (installClock) put there. The browser's own one is refused.
const clocked = (name, owner) => `((found) => {
  if (Function.prototype.toString.call(found).includes('[native code]')) throw new Error('the page has the browser\\'s own ${name}, not that of the test');
  return found;
})(${owner}.${name})`;
const firstRowBox = `(() => { const box = document.querySelector(${JSON.stringify(rowsSelector)})?.getBoundingClientRect(); return box ? [box.x + box.width / 2, box.y + box.height / 2] : null; })()`;
const lowestRow = `(() => {
  const rows = [...document.querySelectorAll(${JSON.stringify(rowsSelector)})].map((row) => [row.getBoundingClientRect().bottom, row.getAttribute('aria-label') || row.textContent]);
  return rows.sort(([first], [second]) => second - first)[0]?.[1] ?? 'no row';
})()`;
const checkedEventTypes = [
  'pointerdown', 'touchstart',
  'pointermove', 'touchmove',
  'pointerup', 'pointerleave', 'touchend',
  'pointercancel', 'touchcancel',
  'mousedown', 'mouseup', 'click',
  'contextmenu',
];
const emptySent = () => ({ touchStart: 0, touchMove: 0, touchEnd: 0, tap: false });
function touchWaitFor(type, tap = false) {
  if (type === 'touchStart') return ['pointerdown', 'touchstart'];
  if (type === 'touchMove') return ['pointermove', 'touchmove'];
  if (type === 'touchEnd') {
    return tap ? ['pointerup', 'pointerleave', 'touchend', 'mousedown', 'click'] : ['pointerup', 'pointerleave', 'touchend'];
  }
  throw new Error(`unexpected touch type: ${type}`);
}
// To the browser a second passes between two events of the drag, or it would begin a glide of its own. That one goes by real time, and a tap within
// it only ends it: no mousedown and no click (keyboard_test.mjs).
let seconds = 1;
async function touch(session, clock, type, points, { tap = false, sent } = {}) {
  const waitFor = touchWaitFor(type, tap);
  const before = await clock.events();
  const expected = Object.fromEntries(waitFor.map((name) => [name, (before[name] ?? 0) + 1]));
  if (sent && type === 'touchStart' && sent.contextmenuBefore === undefined) {
    sent.contextmenuBefore = before.contextmenu ?? 0;
  }
  const rejectIf = tap && type === 'touchEnd' ? { type: 'contextmenu', above: sent?.contextmenuBefore ?? before.contextmenu ?? 0 } : null;
  if (sent) {
    sent[type] = (sent[type] ?? 0) + 1;
    if (tap && type === 'touchEnd') sent.tap = true;
  }
  await session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y, id: 1 })), ...(tap ? {} : { timestamp: seconds++ }) });
  await clock.waitEvents(expected, rejectIf);
}
function expectedHeard(sent) {
  return {
    pointerdown: sent.touchStart,
    touchstart: sent.touchStart,
    pointermove: sent.touchMove,
    touchmove: sent.touchMove,
    pointerup: sent.touchEnd,
    pointerleave: sent.touchEnd,
    touchend: sent.touchEnd,
    pointercancel: 0,
    touchcancel: 0,
    mousedown: sent.tap ? sent.touchEnd : 0,
    mouseup: sent.tap ? sent.touchEnd : 0,
    click: sent.tap ? sent.touchEnd : 0,
    contextmenu: 0,
  };
}
function touchCountProblems(touches) {
  const { sent, before, after } = touches;
  const expected = expectedHeard(sent);
  const heard = {};
  const mismatches = [];
  for (const type of checkedEventTypes) {
    const count = (after[type] ?? 0) - (before[type] ?? 0);
    heard[type] = count;
    if (count !== expected[type]) mismatches.push(`${type} heard ${count} instead of ${expected[type]}`);
  }
  const shown = checkedEventTypes.filter((type) => heard[type] || expected[type]).map((type) => `${type}=${heard[type]}`).join(' ') || 'none';
  const summary = `sent start=${sent.touchStart} move=${sent.touchMove} end=${sent.touchEnd}${sent.tap ? ' (tap)' : ''}; heard ${shown}`;
  return { mismatches, summary };
}
function checkTouches(name, touches) {
  const { mismatches, summary } = touchCountProblems(touches);
  if (mismatches.length) check(`${name}: touches sent did not match events heard`, false, `${mismatches.join(', ')}; ${summary}`);
  else check(`${name}: touches sent matched events heard`, true, summary);
}
const isChooseRenderer = (timer) => timer.from === 0 && timer.delay === 10000 && !timer.repeat;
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

const fieldText = 'Doors open at nine, the first band plays at ten and the second one after midnight, and the prices of the evening hold until then.';
const fieldPage = [
  { version: '1.0', createSurface: { surfaceId: 'main', catalogId } },
  { version: '1.0', updateDataModel: { surfaceId: 'main', value: { note: fieldText } } },
  { version: '1.0', updateComponents: { surfaceId: 'main', components: [{ id: 'root', component: 'Column', children: ['note'] }, { id: 'note', component: 'TextField', variant: 'longText', label: 'Note', value: { '@path': '/note' } }] } },
].map((message) => `${JSON.stringify(message)}\n`).join('');

function shortUrl(url) {
  if (!url) return '';
  return url.split('?')[0].split('/').slice(-2).join('/');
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

function isClockOnlyDispatch(event, allEvents) {
  if (event.name !== 'EventDispatch') return false;
  const end = event.ts + (event.dur || 0);
  const calls = allEvents.filter((item) => item.name === 'FunctionCall'
    && item.ts >= event.ts
    && (event.dur ? item.ts < end : item.ts === event.ts));
  return calls.length > 0 && calls.every((call) => shortUrl(call.args?.data?.url) === clockScript);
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
    const labels = new Set();
    for (const child of children) {
      if (isClockOnlyDispatch(child, children)) continue;
      if (child.name === 'FunctionCall') {
        const data = child.args?.data || {};
        const script = shortUrl(data.url);
        if (script === clockScript) continue;
        if (!script) {
          if (!allowedInlineFunctions.has(data.functionName)) badCalls.push(labelOf(child));
        } else {
          functionCalls++;
          if (!isAllowed(script, name)) badCalls.push(labelOf(child));
        }
      } else if (child.name === 'EvaluateScript') {
        const url = shortUrl(child.args?.data?.url);
        if (url && url !== clockScript) badEvaluates.push(url);
      }
      const label = labelOf(child);
      labels.add(label);
      counts.set(child.name, (counts.get(child.name) ?? 0) + 1);
      pieces.set(label, (pieces.get(label) ?? 0) + 1);
    }
    if (labels.size) pageTasks.push({ labels: [...labels] });
    else browserTasks.push(task);
  }
  // A layout inside a call of the page: the script asked for something that the browser can only answer after it.
  const calls = threadEvents.filter((event) => event.name === 'FunctionCall' && ![clockScript, ''].includes(shortUrl(event.args?.data?.url)));
  const forced = threadEvents.filter((event) => event.name === 'Layout' && calls.some((call) => event.ts >= call.ts && event.ts < call.ts + (call.dur || 0))).length;
  return {
    name,
    pageTasks,
    browserTasks,
    counts,
    forced,
    functionCalls,
    badCalls: [...new Set(badCalls)],
    badEvaluates,
    pieces: [...pieces.entries()].sort((first, second) => second[1] - first[1]),
  };
}

function summarizeCoverage(scripts, phase) {
  let totalBlockCount = 0;
  let scriptBlockCount = 0;
  let maxBlockCount = 0;
  let maxBlockLabel = '';
  const foreignScripts = new Set();
  for (const script of scripts) {
    const place = shortUrl(script.url || '');
    if (place === clockScript) continue;
    const inAllowed = isAllowed(place, phase);
    const isDemo = /(?:^|\/)demo\.js$/.test(place);
    let hit = false;
    for (const fn of script.functions || []) {
      for (const range of fn.ranges || []) {
        if (range.count > 0) hit = true;
        totalBlockCount += range.count;
        if (inAllowed) scriptBlockCount += range.count;
        if (range.count > maxBlockCount) {
          maxBlockCount = range.count;
          maxBlockLabel = `${fn.functionName || '(anonymous)'} (${place || 'inline'})`;
        }
      }
    }
    if (hit && place && !inAllowed && !isDemo) foreignScripts.add(place);
  }
  return { totalBlockCount, scriptBlockCount, maxBlockCount, maxBlockLabel, foreignScripts: [...foreignScripts] };
}

function layoutLimitOf(report) {
  return report.name === 'drag' ? dragLayoutLimit : Math.min(glideLayoutLimit, (report.frames ?? minGlideFrames) + glideLayoutsBeside);
}

function workProblems(report) {
  const count = (eventName) => report.counts.get(eventName) ?? 0;
  const timerFires = count('TimerFire') + (report.timerFires ?? 0);
  const problems = [];
  if (report.badCalls.length) problems.push(`disallowed calls: ${report.badCalls.join(', ')}`);
  if (report.coverage?.foreignScripts?.length) problems.push(`disallowed scripts: ${report.coverage.foreignScripts.join(', ')}`);
  if (report.badEvaluates.length) problems.push(`EvaluateScript=${report.badEvaluates.length} (${[...new Set(report.badEvaluates)].join(', ')})`);
  for (const forbidden of ['ParseHTML', 'v8.compile']) {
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
    for (const forbidden of ['EventDispatch', 'UpdateLayoutTree', 'Layout']) {
      if (count(forbidden) > 0) problems.push(`${forbidden}=${count(forbidden)}`);
    }
    if (timerFires > 0) problems.push(`TimerFire=${timerFires}`);
    if (report.functionCalls > 0) problems.push(`script calls=${report.functionCalls}`);
  }
  if (report.name === 'drag' || report.name === 'glide') {
    const layoutLimit = layoutLimitOf(report);
    for (const forbidden of ['UpdateLayoutTree', 'Layout']) {
      if (count(forbidden) > layoutLimit) problems.push(`${forbidden}=${count(forbidden)} > ${layoutLimit} (${layoutLimitReason})`);
    }
    if (report.functionCalls >= rowCount) problems.push(`script calls=${report.functionCalls} >= rows=${rowCount}`);
    if (timerFires >= rowCount) problems.push(`TimerFire=${timerFires} >= rows=${rowCount}`);
  }
  if (report.name === 'glide' && (report.frames ?? report.functionCalls) < minGlideFrames) {
    problems.push(`glide too short: frames=${report.frames ?? report.functionCalls} < ${minGlideFrames}`);
  }
  if (report.name === 'arrival') {
    if (count('EventDispatch') > 0) problems.push(`EventDispatch=${count('EventDispatch')}`);
    if (count('UpdateLayoutTree') >= rowCount) problems.push(`UpdateLayoutTree=${count('UpdateLayoutTree')} >= rows=${rowCount}`);
    if (count('Layout') >= rowCount) problems.push(`Layout=${count('Layout')} >= rows=${rowCount}`);
    if (report.functionCalls >= rowCount * 12) problems.push(`script calls=${report.functionCalls} >= ${rowCount * 12}`);
    if (timerFires >= rowCount * 12) problems.push(`TimerFire=${timerFires} >= ${rowCount * 12}`);
  }
  if (report.forced > forcedLimits[report.name]) problems.push(`layouts that the page's script forced=${report.forced} > ${forcedLimits[report.name]}`);
  if (report.name === 'tap') {
    if (count('EventDispatch') > 20) problems.push(`EventDispatch=${count('EventDispatch')} > 20`);
    if (timerFires >= 50) problems.push(`TimerFire=${timerFires} >= 50`);
    if (count('UpdateLayoutTree') > 20) problems.push(`UpdateLayoutTree=${count('UpdateLayoutTree')} > 20`);
    if (count('Layout') > 20) problems.push(`Layout=${count('Layout')} > 20`);
    if (report.functionCalls >= rowCount) problems.push(`script calls=${report.functionCalls} >= rows=${rowCount}`);
  }
  return problems;
}

function printReport(report) {
  const count = (eventName) => report.counts.get(eventName) ?? 0;
  const totalBlock = report.coverage?.totalBlockCount ?? -1;
  const scriptBlock = report.coverage?.scriptBlockCount ?? -1;
  const maxBlock = report.coverage?.maxBlockCount ?? -1;
  const limit = blockLimits[report.name] ?? workBlockLimit;
  const limit10 = totalBlock >= 0 ? Math.ceil(totalBlock * 1.1) : -1;
  const layoutNote = report.name === 'drag' || report.name === 'glide' ? ` layoutLimit=${layoutLimitOf(report)}` : '';
  console.log(`count ui_thread${webgl ? ' gl' : ''}: ${report.name} frames=${report.frames ?? '-'} pageTasks=${report.pageTasks.length} scriptCalls=${report.functionCalls} browserOnly=${report.browserTasks.length} totalBlock=${totalBlock} scriptBlock=${scriptBlock} maxBlock=${maxBlock} UpdateLayoutTree=${count('UpdateLayoutTree')} Layout=${count('Layout')} forced=${report.forced}${layoutNote} EventDispatch=${count('EventDispatch')} TimerFire=${count('TimerFire')} clockTimers=${report.timerFires ?? '-'} MinorGC=${count('MinorGC')} MajorGC=${count('MajorGC')} limit10pct=${limit10} currentLimit=${limit}`);
  for (const [label, total] of report.pieces.slice(0, 10)) console.log(`  ${label}: count=${total}`);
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
      response.end(injectPlantedLoop(await reply.text()));
      return;
    }
    response.end(Buffer.from(await reply.arrayBuffer()));
  });
  return new Promise((resolve) => proxy.listen(0, '127.0.0.1', () => resolve(proxy)));
}

function activeTimers(timers) {
  let skipped = false;
  return timers.filter((timer) => {
    if (!skipped && isChooseRenderer(timer)) { skipped = true; return false; }
    return true;
  });
}

async function waitRest(clock) {
  for (let step = 0; step < maxRestSteps; step++) {
    const state = await clock.idle();
    if (state.pendingRaf) {
      await clock.frame();
      continue;
    }
    const waiting = activeTimers(state.timers);
    if (!waiting.length) return state;
    const soonest = Math.min(...waiting.map((timer) => timer.due));
    if (soonest > state.now) await clock.advanceTo(soonest);
    else await clock.frame();
  }
  throw new Error(`page did not rest in ${maxRestSteps} steps: ${JSON.stringify(await clock.idle())}`);
}

async function openPage(session, clock, url, label, shown = `document.querySelectorAll(${JSON.stringify(rowsSelector)}).length > 1`) {
  await session.send('Page.navigate', { url });
  await until(session, 'window.juiReady ? "x" : null', `${label} page`);
  await until(session, 'window.juiReady.then(() => true)', `${label} jui`);
  await until(session, `window.juiMessages.some((m) => m.source === 'render' && m.type === 'ready') && window.juiMessages.some((m) => m.source === 'render' && m.type === 'fonts') && window.juiMessages.some((m) => m.source === 'protocol' && m.type === 'streamed') || null`, `${label} ready, fonts and stream`);
  for (let step = 0; step < maxStartFrames; step++) {
    await clock.frame();
    if (await evaluate(session, `window.juiMessages.some((m) => m.type === 'drawn')`)) break;
  }
  await until(session, `window.juiMessages.some((m) => m.type === 'drawn') || null`, `${label} first draw`);
  await until(session, `${shown} && window.juiMessages.some((m) => m.type === 'a11y' && m.nodes?.length === 0) || null`, `${label} rows`);
  await evaluate(session, `import(new URL('js/text_input.js', location.href).href).then(() => true)`);
  await waitRest(clock);
}

async function tracePhase(session, clock, name, action) {
  await session.send('Profiler.takePreciseCoverage');
  const from = session.events.length;
  await session.send('Tracing.start', { transferMode: 'ReportEvents', categories: traceCategories });
  await evaluate(session, `performance.mark(${JSON.stringify(`jui-start-${name}`)}); true`);
  const before = await clock.idle();
  const eventsBefore = await clock.events();
  const sent = emptySent();
  const framesRun = await action(sent);
  const after = await clock.idle();
  const eventsAfter = await clock.events();
  await evaluate(session, `performance.mark(${JSON.stringify(`jui-end-${name}`)}); true`);
  await session.send('Tracing.end');
  await session.waitEvent('Tracing.tracingComplete', from, `tracing complete for ${name}`);
  const coverageReply = await session.send('Profiler.takePreciseCoverage');
  const events = session.events.splice(from).filter((event) => event.method === 'Tracing.dataCollected').flatMap((event) => event.params.value || []);
  const report = {
    ...analyzeTrace(events, name),
    coverage: summarizeCoverage(coverageReply.result?.result || [], name),
    frames: framesRun,
    timerFires: after.timerFires - before.timerFires,
    touches: { sent, before: eventsBefore, after: eventsAfter },
  };
  printReport(report);
  return report;
}

function runSelfTests(seen, emptyReport, plantedReport, splitReport, plantedTotal, splitTotal) {
  const plantedProblems = workProblems(plantedReport);
  const splitProblems = workProblems(splitReport);
  const emptyProblems = workProblems(emptyReport);
  const expectedPlanted = loopChecksum(plantedIterations);
  const expectedSplit = (loopChecksum(splitIterations) + loopChecksum(splitIterations)) | 0;
  check('self-test: planted 100,000-round loop ran inside js/main.js',
    plantedTotal === expectedPlanted && plantedReport.badCalls.length === 0 && plantedReport.coverage.scriptBlockCount >= plantedIterations,
    JSON.stringify({ total: plantedTotal, expected: expectedPlanted, scriptBlock: plantedReport.coverage.scriptBlockCount }));
  check('self-test: planted 100,000-round loop exceeds the block-count budget',
    plantedProblems.some((problem) => problem.startsWith('block count=')), plantedProblems.join('; ') || 'clean');
  check('self-test: two 60,000-round loops exceed the summed budget with each block below 100,000',
    splitTotal === expectedSplit && splitReport.badCalls.length === 0 && splitReport.coverage.maxBlockCount < workBlockLimit && splitProblems.some((problem) => problem.startsWith('block count=')),
    JSON.stringify({ total: splitTotal, expected: expectedSplit, maxBlock: splitReport.coverage.maxBlockCount, totalBlock: splitReport.coverage.totalBlockCount }));
  check('self-test: unflagged tap stays under the block-count budget',
    !emptyProblems.some((problem) => problem.startsWith('block count=')), emptyProblems.join('; ') || 'clean');
  for (const name of ['rest', 'drag', 'glide', 'arrival', 'tap']) {
    const totalBlockCount = name === 'glide'
      ? seen.glide.coverage.totalBlockCount + plantedReport.coverage.totalBlockCount
      : plantedReport.coverage.totalBlockCount;
    const simulated = { name, frames: seen[name].frames, counts: new Map(), badCalls: [], badEvaluates: [], functionCalls: 0, coverage: { ...plantedReport.coverage, totalBlockCount } };
    check(`self-test: ${name} rejects the planted loop coverage`, workProblems(simulated).some((problem) => problem.startsWith('block count=')), String(totalBlockCount));
  }
  const foreignTrace = analyzeTrace([
    { name: 'jui-start-other', pid: 1, tid: 1, ts: 0, dur: 1 },
    { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 10, dur: 10 },
    { name: 'FunctionCall', pid: 1, tid: 1, ph: 'X', ts: 12, dur: 3, args: { data: { url: 'http://127.0.0.1/plain/js/other.js', functionName: 'extra', lineNumber: 4 } } },
    { name: 'FunctionCall', pid: 1, tid: 1, ph: 'X', ts: 16, dur: 2, args: { data: { url: clockScript, functionName: 'juiClockOnChannel', lineNumber: 1 } } },
    { name: 'jui-end-other', pid: 1, tid: 1, ts: 30, dur: 1 },
  ], 'other');
  const foreignCov = summarizeCoverage([{ url: 'http://127.0.0.1/plain/js/other.js', functions: [{ functionName: 'extra', ranges: [{ count: 1 }] }] }]);
  const foreignCovReport = { name: 'tap', counts: new Map(), badCalls: [], badEvaluates: [], functionCalls: 0, coverage: foreignCov };
  check('self-test: a script of another file is rejected in trace and coverage while the clock is ignored',
    foreignTrace.badCalls.some((label) => label.includes('extra (js/other.js')) && foreignTrace.functionCalls === 1 && workProblems(foreignCovReport).some((problem) => problem.startsWith('disallowed scripts: js/other.js')),
    JSON.stringify({ badCalls: foreignTrace.badCalls, foreignScripts: foreignCov.foreignScripts }));
  const layoutSample = (name, eventName, value, frameCount) => ({
    name,
    frames: frameCount,
    counts: new Map([[eventName, value]]),
    badCalls: [],
    badEvaluates: [],
    functionCalls: frameCount,
    coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'sample', foreignScripts: [] },
  });
  const forcedSample = (name, forced) => workProblems({ ...layoutSample(name, 'Layout', 2, tapFrames), forced }).some((problem) => problem.includes('forced='));
  check('self-test: a layout that the script forces is rejected for a letter, and a third one for the first tap into a field',
    forcedSample('letter', 1) && !forcedSample('letter', 0) && forcedSample('field', 3) && !forcedSample('field', 2));
  check('self-test: a layout too many is rejected for drag and glide',
    workProblems(layoutSample('drag', 'UpdateLayoutTree', dragLayoutLimit, dragSteps)).length === 0
      && workProblems(layoutSample('drag', 'UpdateLayoutTree', dragLayoutLimit + 1, dragSteps)).some((problem) => problem.startsWith('UpdateLayoutTree='))
      && workProblems(layoutSample('drag', 'Layout', dragLayoutLimit + 1, dragSteps)).some((problem) => problem.startsWith('Layout='))
      && workProblems(layoutSample('glide', 'Layout', minGlideFrames + glideLayoutsBeside, minGlideFrames)).length === 0
      && workProblems(layoutSample('glide', 'Layout', minGlideFrames + glideLayoutsBeside + 1, minGlideFrames)).some((problem) => problem.startsWith('Layout='))
      && workProblems(layoutSample('glide', 'Layout', 200, 200)).some((problem) => problem.startsWith(`Layout=200 > ${glideLayoutLimit}`)));
  const gcSample = (name, eventName, value) => ({
    name,
    frames: name === 'glide' ? minGlideFrames : 1,
    counts: new Map([[eventName, value]]),
    badCalls: [],
    badEvaluates: [],
    functionCalls: 0,
    coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'sample', foreignScripts: [] },
  });
  check('self-test: MinorGC and MajorGC are ignored while ParseHTML and v8.compile still fail',
    workProblems(gcSample('rest', 'MinorGC', 1)).length === 0
      && workProblems(gcSample('rest', 'MajorGC', 2)).length === 0
      && workProblems(gcSample('arrival', 'MajorGC', 1)).length === 0
      && workProblems(gcSample('tap', 'MajorGC', 2)).length === 0
      && workProblems(gcSample('tap', 'ParseHTML', 1)).some((problem) => problem.startsWith('ParseHTML=1'))
      && workProblems(gcSample('rest', 'v8.compile', 1)).some((problem) => problem.startsWith('v8.compile=1')));
  const dispatchTrace = analyzeTrace([
    { name: 'jui-start-dispatch', pid: 1, tid: 1, ts: 0, dur: 1 },
    { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 10, dur: 10 },
    { name: 'EventDispatch', pid: 1, tid: 1, ph: 'X', ts: 11, dur: 5, args: { data: { type: 'touchmove' } } },
    { name: 'FunctionCall', pid: 1, tid: 1, ph: 'X', ts: 12, dur: 2, args: { data: { url: clockScript, functionName: 'juiClockOnEvent', lineNumber: 1 } } },
    { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 25, dur: 20 },
    { name: 'EventDispatch', pid: 1, tid: 1, ph: 'X', ts: 26, dur: 15, args: { data: { type: 'pointermove' } } },
    { name: 'FunctionCall', pid: 1, tid: 1, ph: 'X', ts: 27, dur: 2, args: { data: { url: clockScript, functionName: 'juiClockOnEvent', lineNumber: 1 } } },
    { name: 'FunctionCall', pid: 1, tid: 1, ph: 'X', ts: 30, dur: 5, args: { data: { url: 'http://127.0.0.1/plain/js/main.js', functionName: 'move', lineNumber: 1 } } },
    { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 50, dur: 10 },
    { name: 'EventDispatch', pid: 1, tid: 1, ph: 'X', ts: 51, dur: 4, args: { data: { type: 'pointerout' } } },
    { name: 'jui-end-dispatch', pid: 1, tid: 1, ts: 70, dur: 1 },
  ], 'dispatch');
  check('self-test: clock-only EventDispatch is skipped while page and listenerless dispatches count',
    dispatchTrace.counts.get('EventDispatch') === 2 && dispatchTrace.functionCalls === 1 && dispatchTrace.pageTasks.length === 2 && dispatchTrace.browserTasks.length === 1,
    JSON.stringify({ eventDispatch: dispatchTrace.counts.get('EventDispatch'), functionCalls: dispatchTrace.functionCalls, pageTasks: dispatchTrace.pageTasks.length, browserTasks: dispatchTrace.browserTasks.length }));
  const dragSentOk = { touchStart: 1, touchMove: dragSteps, touchEnd: 0, tap: false };
  const dragHeardOk = { pointerdown: 1, touchstart: 1, pointermove: dragSteps, touchmove: dragSteps };
  const dragHeardShort = { pointerdown: 1, touchstart: 1, pointermove: dragSteps - 1, touchmove: dragSteps - 1 };
  const glideHeardLeak = { pointermove: 1, touchmove: 1, pointerup: 1, pointerleave: 1, touchend: 1 };
  check('self-test: touchCountProblems catches missing and leaked events',
    touchCountProblems({ sent: dragSentOk, before: {}, after: dragHeardOk }).mismatches.length === 0
      && touchCountProblems({ sent: dragSentOk, before: {}, after: dragHeardShort }).mismatches.includes(`pointermove heard ${dragSteps - 1} instead of ${dragSteps}`)
      && touchCountProblems({ sent: { touchStart: 0, touchMove: 0, touchEnd: 1, tap: false }, before: {}, after: glideHeardLeak }).mismatches.includes('pointermove heard 1 instead of 0')
      && touchCountProblems({ sent: { touchStart: 1, touchMove: 0, touchEnd: 1, tap: true }, before: {}, after: { pointerdown: 1, touchstart: 1, pointerup: 1, pointerleave: 1, touchend: 1, mousedown: 1, mouseup: 1, click: 1 } }).mismatches.length === 0
      && touchCountProblems({ sent: { touchStart: 1, touchMove: 0, touchEnd: 1, tap: true }, before: {}, after: { pointerdown: 1, touchstart: 1, pointerup: 1, pointerleave: 1, touchend: 1, contextmenu: 1 } }).mismatches.includes('contextmenu heard 1 instead of 0'));
  const timerSample = (name, fired) => ({
    name,
    frames: name === 'glide' ? minGlideFrames : 1,
    counts: new Map(),
    timerFires: fired,
    badCalls: [],
    badEvaluates: [],
    functionCalls: 0,
    coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'sample', foreignScripts: [] },
  });
  check('self-test: stepped clock timerFires trip limits even with trace TimerFire=0',
    workProblems(timerSample('rest', 1)).some((problem) => problem.startsWith('TimerFire=1'))
      && !workProblems(timerSample('drag', rowCount - 1)).some((problem) => problem.startsWith('TimerFire='))
      && workProblems(timerSample('drag', rowCount)).some((problem) => problem.startsWith(`TimerFire=${rowCount}`))
      && workProblems(timerSample('glide', rowCount)).some((problem) => problem.startsWith(`TimerFire=${rowCount}`))
      && !workProblems(timerSample('arrival', rowCount * 12 - 1)).some((problem) => problem.startsWith('TimerFire='))
      && workProblems(timerSample('arrival', rowCount * 12)).some((problem) => problem.startsWith(`TimerFire=${rowCount * 12}`))
      && !workProblems(timerSample('tap', 49)).some((problem) => problem.startsWith('TimerFire='))
      && workProblems(timerSample('tap', 50)).some((problem) => problem.startsWith('TimerFire=50')));
  const evalSample = (url) => ({
    ...analyzeTrace([
      { name: 'jui-start-eval', pid: 1, tid: 1, ts: 0, dur: 1 },
      { name: 'RunTask', pid: 1, tid: 1, ph: 'X', ts: 10, dur: 10 },
      { name: 'EvaluateScript', pid: 1, tid: 1, ph: 'X', ts: 11, dur: 5, args: { data: { url } } },
      { name: 'jui-end-eval', pid: 1, tid: 1, ts: 30, dur: 1 },
    ], 'eval'),
    coverage: { totalBlockCount: 1, scriptBlockCount: 0, maxBlockCount: 1, maxBlockLabel: 'sample', foreignScripts: [] },
  });
  check('self-test: EvaluateScript without url is ignored while EvaluateScript with url is rejected',
    workProblems(evalSample('')).length === 0 && workProblems(evalSample('http://127.0.0.1/plain/js/other.js')).some((problem) => problem.startsWith('EvaluateScript=1 (js/other.js)')));
  const hookForms = [
    "target.addEventListener('pointerdown', (event) => {run();});",
    'target.addEventListener("pointerdown", (event) => {run();});',
    'e.addEventListener("pointerdown",a=>{run();});addEventListener("pointerdown",e.We,{once:!0});',
  ];
  let hookOk = hookForms.every((sample) => (injectPlantedLoop(sample).match(/window\.__juiPlantLoop/g)?.length ?? 0) === 1);
  let missingThrows = false;
  try { injectPlantedLoop('addEventListener("pointerdown",e.We,{once:!0});'); } catch { missingThrows = true; }
  check('self-test: pointerdown hook injects once into raw, readable, and minified main.js', hookOk && missingThrows, JSON.stringify({ hookOk, missingThrows }));
}

async function main() {
  await mkdir(join(stage, 'ui_thread'), { recursive: true });
  await writeFile(join(stage, 'ui_thread/rows.jsonl'), makePage('Row'));
  await writeFile(join(stage, 'ui_thread/next.jsonl'), makePage('Next'));
  await writeFile(join(stage, 'ui_thread/field.jsonl'), fieldPage);
  const server = await serve(stage);
  const proxy = await serveWithPlanted(server);
  const origin = `http://127.0.0.1:${proxy.address().port}`;
  const { chrome, session, version } = await launch(profile, icd);
  try {
    const clock = await installClock(session, { ownFrames: true });
    await session.send('Emulation.setDeviceMetricsOverride', { width: 390, height: 844, deviceScaleFactor: 1, mobile: true, screenWidth: 390, screenHeight: 844 });
    await session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await session.send('Profiler.enable');
    await session.send('Profiler.startPreciseCoverage', { callCount: true, detailed: true });
    await openPage(session, clock, `${origin}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/rows.jsonl`, 'main');
    const inWorker = await evaluate(session, 'window.jui.inWorker');
    check('renders in a worker', inWorker === true, String(inWorker));
    console.log(`${version} (${webgl ? 'WebGL2' : 'WebGPU'}, inWorker=${inWorker})`);

    // What the start changed on the page is laid out before the rest begins, not in the first frame Chrome finds for it.
    await observed(session, 'document.body.offsetHeight');
    const restReport = await tracePhase(session, clock, 'rest', async () => {
      for (let step = 0; step < restFrames; step++) await clock.frame();
      return restFrames;
    });

    const rowBefore = await evaluate(session, lowestRow);
    await session.send('Profiler.takePreciseCoverage');
    const scrollFrom = session.events.length;
    await session.send('Tracing.start', { transferMode: 'ReportEvents', categories: traceCategories });
    await evaluate(session, 'performance.mark("jui-start-scroll"); true');
    const dragBefore = await clock.idle();
    const dragEventsBefore = await clock.events();
    const dragSent = emptySent();
    await touch(session, clock, 'touchStart', [[195, 700]], { sent: dragSent });
    let dragAfter = dragBefore;
    for (let step = 1; step <= dragSteps; step++) {
      await touch(session, clock, 'touchMove', [[195, 700 - step * 35]], { sent: dragSent });
      dragAfter = await clock.frame();
    }
    await evaluate(session, 'performance.mark("jui-split-glide"); true');
    const dragEventsAfter = await clock.events();
    const dragCoverageReply = await session.send('Profiler.takePreciseCoverage');
    const glideSent = emptySent();
    await touch(session, clock, 'touchEnd', [], { sent: glideSent });
    let glideCount = 0;
    let glidePending = 1;
    let glideAfter = dragAfter;
    while (glideCount < maxGlideFrames) {
      glideAfter = await clock.frame();
      glideCount++;
      glidePending = glideAfter.pendingRaf;
      if (!glidePending) break;
    }
    await evaluate(session, 'performance.mark("jui-end-scroll"); true');
    const glideEventsAfter = await clock.events();
    await session.send('Tracing.end');
    await session.waitEvent('Tracing.tracingComplete', scrollFrom, 'tracing complete for scroll');
    const glideCoverageReply = await session.send('Profiler.takePreciseCoverage');
    const scrollEvents = session.events.splice(scrollFrom).filter((event) => event.method === 'Tracing.dataCollected').flatMap((event) => event.params.value || []);
    const dragReport = {
      ...analyzeTrace(scrollEvents, 'drag', 'jui-start-scroll', 'jui-split-glide'),
      coverage: summarizeCoverage(dragCoverageReply.result?.result || []),
      frames: dragSteps,
      timerFires: dragAfter.timerFires - dragBefore.timerFires,
      touches: { sent: dragSent, before: dragEventsBefore, after: dragEventsAfter },
    };
    const glideReport = {
      ...analyzeTrace(scrollEvents, 'glide', 'jui-split-glide', 'jui-end-scroll'),
      coverage: summarizeCoverage(glideCoverageReply.result?.result || []),
      frames: glideCount,
      timerFires: glideAfter.timerFires - dragAfter.timerFires,
      touches: { sent: glideSent, before: dragEventsAfter, after: glideEventsAfter },
    };
    printReport(dragReport);
    printReport(glideReport);
    const rowAfter = await evaluate(session, lowestRow);
    check('glide came to rest', glidePending === 0, `frames=${glideCount}, pendingRaf=${glidePending}`);
    check('drag and glide moved the rows', rowAfter !== rowBefore, `${rowBefore} -> ${rowAfter}`);

    await waitRest(clock);
    await evaluate(session, `window.__juiStreamed = new Promise((resolve) => {
      function juiWaitStream(event) {
        if (event.data?.type === 'streamed' && event.data.tag === 'next') {
          jui.protocol.removeEventListener('message', juiWaitStream);
          resolve(true);
        }
      }
      jui.protocol.addEventListener('message', juiWaitStream);
    }); true`);
    const arrivalReport = await tracePhase(session, clock, 'arrival', async () => {
      await evaluate(session, `jui.protocol.postMessage({ type: 'stream', url: new URL('ui_thread/next.jsonl', location.href).href, tag: 'next' }); window.__juiStreamed`);
      let count = 0;
      while (count < maxArrivalFrames) {
        const state = await clock.frame();
        count++;
        if (!state.pendingRaf) break;
      }
      return count;
    });
    await evaluate(session, 'delete window.__juiStreamed; true');
    const arrivalHasNext = await evaluate(session, `[...document.querySelectorAll(${JSON.stringify(rowsSelector)})].some((row) => (row.getAttribute('aria-label') || row.textContent).includes('Next '))`);
    check('arrival updated the rows', arrivalHasNext === true, String(arrivalHasNext));

    await waitRest(clock);
    const point = await evaluate(session, firstRowBox);
    const tapReport = await tracePhase(session, clock, 'tap', async (sent) => {
      await touch(session, clock, 'touchStart', [point], { tap: true, sent });
      await clock.frame();
      await touch(session, clock, 'touchEnd', [], { tap: true, sent });
      for (let step = 0; step < tapFrames; step++) await clock.frame();
      return tapFrames + 1;
    });

    const seen = { rest: restReport, drag: dragReport, glide: glideReport, arrival: arrivalReport, tap: tapReport };
    for (const name of ['rest', 'drag', 'glide', 'arrival', 'tap']) {
      const problems = workProblems(seen[name]);
      check(`${name}: page thread runs only allowed input/a11y work`, problems.length === 0, problems.join('; ') || `frames=${seen[name].frames}, totalBlock=${seen[name].coverage.totalBlockCount}`);
      checkTouches(name, seen[name].touches);
    }

    await openPage(session, clock, `${origin}/plain/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/field.jsonl`, 'field', `document.querySelector('[role=textbox]')`);
    const fontsBefore = await evaluate(session, 'document.fonts.size');
    const fieldPoint = await evaluate(session, `(({ x, y, width, height }) => [x + width / 2, y + height - 20])(document.querySelector('[role=textbox]').getBoundingClientRect())`);
    const fieldReport = await tracePhase(session, clock, 'field', async (sent) => {
      await touch(session, clock, 'touchStart', [fieldPoint], { tap: true, sent });
      await clock.frame();
      await touch(session, clock, 'touchEnd', [], { tap: true, sent });
      for (let step = 0; step < tapFrames; step++) await clock.frame();
      return tapFrames + 1;
    });
    const fontsAfter = await evaluate(session, '[...document.fonts].map(({ status }) => status).join()');
    check('the fonts of the field come with the first tap of a finger, not with the page', fontsBefore === 0 && fontsAfter === 'loaded,loaded,loaded', `${fontsBefore} -> ${fontsAfter}`);
    await waitRest(clock);
    await evaluate(session, `((area) => { self.scrolls = 0; area.scrollTo = function (...to) { self.scrolls++; Element.prototype.scrollTo.apply(this, to); }; })(document.querySelector('textarea'));\n//# sourceURL=${clockScript}`);
    const letterReport = await tracePhase(session, clock, 'letter', async () => {
      await session.send('Input.insertText', { text: 'a' });
      for (let step = 0; step < tapFrames; step++) await clock.frame();
      return tapFrames;
    });
    const typed = await evaluate(session, `document.querySelector('textarea').value`);
    check('the letter reached the field', typed.length === fieldText.length + 1, typed);
    // A scroll lays the page out at once when something has changed before it, so it is counted itself and not only what it cost here.
    const scrolls = await evaluate(session, 'self.scrolls');
    check('a letter that changes neither the line nor the wrap scrolls nothing', scrolls === 0, `${scrolls} scrolls, ${letterReport.forced} forced layouts`);
    for (const report of [fieldReport, letterReport]) {
      const problems = workProblems(report);
      check(`${report.name}: page thread runs only allowed input/a11y work`, problems.length === 0, problems.join('; ') || `frames=${report.frames}, totalBlock=${report.coverage.totalBlockCount}`);
      checkTouches(report.name, report.touches);
    }

    await openPage(session, clock, `${origin}/planted/index.html?debug${webgl ? '' : '&adapter=swiftshader'}&protocol=protocol.wasm&stream=ui_thread/rows.jsonl`, 'planted');
    const plantedPoint = await evaluate(session, firstRowBox);
    const runPlantedTap = async (name, flag) => {
      await waitRest(clock);
      await evaluate(session, `window.__juiPlantLoop = ${flag === 'single'}; window.__juiPlantSplitLoop = ${flag === 'split'}; window.__juiPlantTotal = 0; true`);
      return tracePhase(session, clock, name, async (sent) => {
        await touch(session, clock, 'touchStart', [plantedPoint], { tap: true, sent });
        await clock.frame();
        await touch(session, clock, 'touchEnd', [], { tap: true, sent });
        for (let step = 0; step < tapFrames; step++) await clock.frame();
        return tapFrames + 1;
      });
    };
    const emptyReport = await runPlantedTap('empty', 'none');
    const plantedReport = await runPlantedTap('planted', 'single');
    const plantedTotal = await evaluate(session, 'window.__juiPlantTotal');
    const splitReport = await runPlantedTap('split', 'split');
    const splitTotal = await evaluate(session, 'window.__juiPlantTotal');
    for (const report of [emptyReport, plantedReport, splitReport]) checkTouches(report.name, report.touches);
    runSelfTests(seen, emptyReport, plantedReport, splitReport, plantedTotal, splitTotal);

    await waitRest(clock);
    const timerStart = (await clock.idle()).timerFires;
    await evaluate(session, `{ const timer = ${clocked('setTimeout', 'self')}; timer(() => {}, 0); timer(() => {}, 10); } true`);
    const timerAfterImmediate = (await clock.idle()).timerFires;
    const timerAfterFrame = (await clock.frame()).timerFires;
    check('self-test: stepped clock counts immediate and delayed timers',
      timerAfterImmediate - timerStart === 1 && timerAfterFrame - timerAfterImmediate === 1,
      JSON.stringify({ immediate: timerAfterImmediate - timerStart, delayed: timerAfterFrame - timerAfterImmediate }));
    const a11yStamps = await evaluate(session, `(() => {
      const stamp = ${clocked('now', 'performance')};
      const readA11y = new Function('stamp', 'return [stamp(), stamp()];\\n//# sourceURL=http://127.0.0.1/plain/js/a11y.js');
      const readMain = new Function('stamp', 'return [stamp(), stamp()];\\n//# sourceURL=http://127.0.0.1/plain/js/main.js');
      return { a11y: readA11y(stamp), main: readMain(stamp), now: self.__juiClock.now() };
    })()`);
    check('self-test: the time of the page advances by 0.25 for a11y.js and stays frozen for main.js',
      a11yStamps.a11y[1] - a11yStamps.a11y[0] === 0.25
        && a11yStamps.main[0] === a11yStamps.now
        && a11yStamps.main[1] === a11yStamps.now,
      JSON.stringify(a11yStamps));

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
