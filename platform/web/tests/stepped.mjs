// A page whose frames, timers and clock belong to the test (installClock with ownFrames, browser.mjs): nothing on it goes on by itself, and
// every wait here is for an answer of the page, never for a time. A step is one frame of 1000/60 ms; each comes back when the page, its
// workers, their messages and the graphics chip have done what it caused, so a count of frames is the same on every machine.
import { evaluate, until } from './browser.mjs';

export const frameMs = 1000 / 60;
const quietMs = 1000;
const settleSteps = 3000;
const firstFrames = 60;
const readsMost = 40;
const backFrames = 600; // the pause before a try for new graphics grows with each loss
const realEvery = 20; // so many frames of the test have one of the browser's own beside them: new graphics take it time
const barMs = 3000; // the scroll bar goes some time after the last turn of the wheel

export async function step(clock, count = 1) {
  let state;
  for (let each = 0; each < count; each++) state = await clock.frame();
  return state ?? clock.idle();
}

// Frames until the page has answered: a call into JUI may wait for one.
export async function during(clock, asked) {
  let open = true;
  const answer = asked.finally(() => { open = false; });
  while (open) await clock.frame();
  return answer;
}

// As many frames as fill that time: what would happen in it, happens. While a frame is asked for, the clock must not jump over it: a browser
// that gives none for 40 ms is one that lost it, and JUI goes on without (render_host.js).
export const pass = (clock, milliseconds) => step(clock, Math.ceil(milliseconds / frameMs));

// That time too, with a frame only where one is asked for: from timer to timer. What would happen in it happens as well, for fewer steps.
export async function goOn(clock, milliseconds) {
  const end = await clock.now() + milliseconds;
  for (let state = await clock.idle(); state.now < end; state = await clock.idle()) {
    if (state.pendingRaf) await clock.frame();
    else await clock.advanceTo(Math.min(end, ...state.timers.map(({ due }) => due)));
  }
}

// Until no animation frame is asked for and no timer is due within `quiet` ms. The time jumps to the next timer, frames are given one by one.
export async function settle(clock, { quiet = quietMs } = {}) {
  for (let steps = 0; steps < settleSteps; steps++) {
    const state = await clock.idle();
    const next = Math.min(...state.timers.map((timer) => timer.due));
    if (state.pendingRaf) await clock.frame();
    else if (next <= state.now + quiet) await clock.advanceTo(next);
    else return state;
  }
  throw new Error(`the page does not come to rest in ${settleSteps} steps: ${JSON.stringify(await clock.idle())}`);
}

// Frames until `expression` holds: how many it took, or null after `most`.
export async function framesUntil(session, clock, expression, most) {
  for (let count = 0; count <= most; count++) {
    if (await evaluate(session, expression)) return count;
    if (count < most) await clock.frame();
  }
  return null;
}

// Frames for as long as something on its way over the network has not come: how many says nothing, so nobody is told.
export async function arrives(session, clock, expression) {
  while (!await evaluate(session, expression)) await clock.frame();
}

const atOnce = 6; // so many requests a browser has with one server over HTTP/1.1, the next waits in the browser
const addressOf = (url) => (url.startsWith('http') ? url.slice(new URL(url).origin.length) : url);

// The requests of a page and its workers that the browser has not ended yet, by the browser's own events. A worker waits at its start until it is
// listened to. To be called before the page is opened; a second page in the same tab is not followed.
export async function requests(session) {
  const [open, workers] = [new Map(), new Map()];
  // `left`: what a worker had asked for when it was ended. The browser may keep the connection, so the server goes on holding its answer.
  const all = { session, moves: 0, changed: () => {}, left: new Set() };
  const told = {
    'Target.attachedToTarget': ({ sessionId, targetInfo: { url } }) => {
      let end;
      const gone = new Promise((resolve) => { end = resolve; });
      workers.set(sessionId, { url, gone, end });
      session.send('Network.enable', {}, sessionId);
      session.send('Runtime.runIfWaitingForDebugger', {}, sessionId);
    },
    'Target.detachedFromTarget': ({ sessionId }) => {
      const { url, end } = workers.get(sessionId);
      workers.delete(sessionId);
      for (const [id, each] of open) {
        if (each.by !== sessionId && each.url !== url) continue;
        open.delete(id);
        all.left.add(addressOf(each.url));
      }
      end();
    },
    // a redirect goes on under the same number
    'Network.requestWillBeSent': ({ requestId, request: { url } }, by) => open.set(requestId, { url, by }),
    'Network.loadingFinished': ({ requestId }) => open.delete(requestId),
    'Network.loadingFailed': ({ requestId }) => open.delete(requestId),
  };
  session.listeners.push(({ method, params, sessionId }) => {
    if (!told[method]) return;
    told[method](params, sessionId);
    all.moves++;
    all.changed();
  });
  // `living`: the scripts of the workers the page has now. One that it ended before its start is told by nobody.
  all.knows = (living) => living.every((script) => [...workers.values()].some(({ url }) => url === script));
  all.addresses = (living) => new Set([...open.values()].filter(({ url, by }) => by || !url.startsWith('blob:') || living.includes(url)).map(({ url }) => addressOf(url)));
  // A worker's events come by a way of their own: what it did before this question is told before its answer.
  all.heard = () => Promise.all([...workers].map(([id, { gone }]) => Promise.race([session.send('Runtime.evaluate', { expression: '0' }, id), gone])));
  await session.send('Network.enable');
  await session.send('Target.setAutoAttach', { autoAttach: true, waitForDebuggerOnStart: true, flatten: true });
  return all;
}

// What a server in front of a page has to say about its answers, when it is late by the page's time: an answer lies between `begins` and `ends`,
// and `quiet` comes when none is being given. `later` and `until` hold one back, `holds` one that never comes: the time goes on without it, for as
// long as the browser waits for it.
export function answers() {
  let [now, running, waits, calm] = [0, 0, [], []];
  const [held, known] = [new Map(), new WeakSet()];
  const all = { moves: 0, changed: () => {} };
  const move = () => { all.moves++; all.changed(); };
  all.begins = () => { running++; move(); };
  all.ends = () => { move(); if (!--running) calm.splice(0).forEach((tell) => tell()); };
  all.holds = (response) => {
    if (response.closed) return;
    held.set(response, response.req.url);
    if (known.has(response)) return;
    known.add(response);
    response.once('close', () => { held.delete(response); move(); });
  };
  all.until = (promise, response) => {
    all.holds(response);
    all.ends();
    return promise.then(() => { held.delete(response); all.begins(); });
  };
  all.later = (milliseconds, response) => { const due = now + milliseconds; return all.until(new Promise((go) => { waits.push({ due, go }); }), response); };
  all.addresses = () => new Set(held.values());
  all.full = () => held.size >= atOnce;
  all.quiet = () => (running ? new Promise((resolve) => { calm.push(resolve); }) : null);
  all.tick = (time) => {
    now = time;
    const due = waits.filter((each) => each.due <= now);
    waits = waits.filter((each) => each.due > now);
    due.forEach(({ go }) => go());
  };
  return all;
}

// The time of a page behind such a server (installClock with `lateFiles`), whose `requests` are `sent`. It goes on only when the browser waits for
// nothing but what the server holds back, so no request lies between the two (what waits in the browser behind `atOnce` others is not on its way).
// A step is a frame while something is to be drawn or has just come, or a jump over the pauses in which nothing happens.
const calmSteps = 10;
const jumpMs = 250;
export function behind(clock, server, sent) {
  let [now, moves, calm] = [0, 0, 0];
  let wake = () => {};
  server.changed = sent.changed = () => wake();
  const moved = () => server.moves + sent.moves;
  // By address, not by number: of two requests for the same file the browser sends the second only when the first has its answer.
  const onlyHeld = (workers) => {
    const [waitedFor, held] = [sent.addresses(workers), server.addresses()];
    return [...held].every((address) => waitedFor.has(address) || sent.left.has(address)) && (server.full() || [...waitedFor].every((address) => held.has(address)));
  };
  const nothingOnItsWay = async () => {
    for (;;) {
      await server.quiet();
      const seen = moved();
      const change = new Promise((resolve) => { wake = resolve; });
      const state = await clock.idle();
      await sent.heard();
      if (moved() !== seen) continue;
      if (sent.knows(state.workers) && onlyHeld(state.workers)) return state;
      await change;
    }
  };
  const step = async () => {
    const { pendingRaf } = await nothingOnItsWay();
    calm = moved() === moves ? calm + 1 : 0;
    moves = moved();
    if (pendingRaf || calm < calmSteps) await clock.frame();
    else await clock.advance(jumpMs);
    now = await clock.now();
    server.tick(now);
    return true;
  };
  // A worker that does not answer any more, or a request that never ends, is told by name.
  const go = () => until(sent.session, step, 'a step of the time of the test');
  return {
    pass: async (milliseconds) => { for (const end = now + milliseconds; now < end;) await go(); },
    // `every`: a question that takes the browser long is asked once in so many steps. `wait` is of the page's time: a red run ends there.
    becomes: async (holds, every = 1, wait = 300000) => {
      for (const end = now + wait; now < end;) {
        if (await holds()) return true;
        for (let steps = 0; steps < every; steps++) await go();
      }
      return holds();
    },
  };
}

// Does `change` to the page and waits until its observers were told of it (ResizeObserver): the browser tells them in frames of its own.
export const observed = (session, change) => evaluate(session, `${change}; new Promise((resolve) => { const { realRaf } = self.__juiClock; realRaf(() => realRaf(() => resolve(true))); })`);
export const realFrame = (session) => observed(session, '');

// That time on a page that scrolls. The browser tells what it scrolled in a frame of its own, which JUI may answer in one of the test's, and the
// other way round.
export async function goOnScrolling(session, clock, milliseconds) {
  await realFrame(session);
  await goOn(clock, milliseconds);
  await realFrame(session);
}

// The browser puts a frame of the worker on the screen in a frame of its own.
export async function picture(session) {
  await realFrame(session);
  return (await session.send('Page.captureScreenshot', { format: 'png' })).result.data;
}

// The picture of a page at rest: two that follow each other are the same.
export async function steady(session, clock) {
  await settle(clock, { quiet: barMs });
  let last = null;
  for (let reads = 0; reads < readsMost; reads++) {
    const next = await picture(session);
    if (next === last) return next;
    last = next;
  }
  throw new Error(`no two equal pictures in ${readsMost} of a page at rest`);
}

// The browser may go on showing the last picture of a device that is gone: only a frame drawn after `seen` says that the page is back.
export const drawn = (session) => evaluate(session, 'window.juiMessages.filter((message) => message.type === "frame").length');

export async function soon(session, clock, happened) {
  for (let frames = 0; frames < backFrames; frames++) {
    if (await happened()) return true;
    if (frames % realEvery === realEvery - 1) await realFrame(session);
    await clock.frame();
  }
  return happened();
}

export async function comesTo(session, clock, wanted, seen) {
  if (!await soon(session, clock, async () => await drawn(session) > seen)) return false;
  for (let reads = 0; reads < readsMost; reads++) {
    if (await steady(session, clock) === wanted) return true;
    await clock.frame();
  }
  return false;
}

export const has = (type) => `window.juiMessages.some((message) => message.type === ${JSON.stringify(type)})`;
// Both workers say `ready`, the protocol worker often first. A page that draws is one whose core has said it.
export const coreReady = `window.juiMessages.some(({ source, type }) => source === 'render' && type === 'ready')`;

// Opens a page of the driver (index.html, demo.js) with a stream, until its first picture stands and the files that come after it are there: the
// accessibility mirror, which has said all it had, and the text input. While files come the time stands still.
// A stream that stays open never says `streamed`, and a file a test holds back never comes: `streamed` and `typing` leave those out.
export async function open(session, clock, url, options) {
  await session.send('Page.navigate', { url });
  await stands(session, clock, options);
}

// The same for a page that somebody else opens, or that starts JUI anew.
export async function stands(session, clock, { what = 'the page', streamed = true, typing = true } = {}) {
  await until(session, 'window.juiReady ? "x" : null', what);
  await until(session, 'window.juiReady.then(() => true)', `${what}: jui`);
  await until(session, `${coreReady} && ${has('fonts')} && ${streamed ? has('streamed') : true} || null`, `${what}: fonts and stream`);
  if (await framesUntil(session, clock, has('drawn'), firstFrames) === null) throw new Error(`${what}: nothing drawn in ${firstFrames} frames`);
  await until(session, `window.juiMessages.some((message) => message.type === 'a11y' && message.nodes?.length === 0) || null`, `${what}: the mirror`);
  if (typing) await evaluate(session, `import(new URL('js/text_input.js', location.href).href).then(() => true)`);
  await clock.idle();
}

// The same for a page of scenario.html that a plan drives, with the messages of its first group. `shows` holds when the accessibility mirror,
// whose file comes over the network, has what the test begins with.
export async function openPlan(session, clock, url, shows) {
  await session.send('Page.navigate', { url });
  await until(session, 'window.runner ? "x" : null', 'the scenario page');
  const refused = await during(clock, evaluate(session, 'window.runner.then((runner) => runner.error || "")'));
  if (refused) throw new Error(refused);
  await during(clock, evaluate(session, 'window.runner.then((runner) => runner.messages("group-0.jsonl")).then(() => true)'));
  await arrives(session, clock, shows);
  await settle(clock);
}

const heard = { touchStart: ['pointerdown', 'touchstart'], touchMove: ['pointermove', 'touchmove'], touchEnd: ['pointerup', 'touchend'], click: ['pointerup', 'touchend', 'click'] };

// One event of a finger; it is over when the page has heard it. `click` is the end of a tap: the click that follows is waited for too.
// `timestamp` (seconds) is the time the browser's own gestures take it to have.
export async function touch(session, clock, type, x, y, timestamp) {
  const before = await clock.events();
  const ends = type === 'touchEnd' || type === 'click';
  await session.send('Input.dispatchTouchEvent', { type: ends ? 'touchEnd' : type, touchPoints: ends ? [] : [{ x, y, id: 1 }], ...(timestamp === undefined ? {} : { timestamp }) });
  await clock.waitEvents(Object.fromEntries(heard[type].map((name) => [name, (before[name] ?? 0) + 1])));
  await clock.idle();
}

// One turn of the wheel, and the frame after it. What the page scrolls by it stands at once in a browser launched with `scrollsAtOnce`.
export const scrollsAtOnce = ['--disable-smooth-scrolling'];
export async function wheel(session, clock, [x, y], down, across = 0) {
  await session.send('Input.dispatchMouseEvent', { type: 'mouseWheel', x, y, deltaX: across, deltaY: down });
  await realFrame(session);
  await clock.frame();
}

// A finger that goes from place to place in eight frames each and rests before it lifts, so that nothing flicks. The browser judges that by the times
// of the events: they are the test's, in seconds. It gives the page the moves in frames of its own, and not every one of them on a page that scrolls.
const swipeMoves = 8;
const restMs = 100;
export async function swipe(session, clock, [first, ...places], held = 0) {
  const send = async (type, points) => {
    await session.send('Input.dispatchTouchEvent', { type, touchPoints: points.map(([x, y]) => ({ x, y, id: 1 })), timestamp: 1 + await clock.now() / 1000 });
    await realFrame(session);
    await clock.idle();
  };
  await send('touchStart', [first]);
  await goOn(clock, held);
  let from = first;
  for (const to of places) {
    for (let move = 1; move <= swipeMoves; move++) {
      await send('touchMove', [from.map((side, index) => side + (to[index] - side) * move / swipeMoves)]);
      await clock.frame();
    }
    from = to;
  }
  await goOn(clock, restMs);
  await send('touchEnd', []);
}

// A finger that lifts at its place after `held` ms.
export async function tap(session, clock, x, y, held = 100) {
  await touch(session, clock, 'touchStart', x, y);
  await pass(clock, held);
  await touch(session, clock, 'click');
}
