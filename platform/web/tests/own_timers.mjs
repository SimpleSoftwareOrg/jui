// The clock and the timers of a test without a browser, in the place of node's while they are installed: the time goes on by the test alone, to
// each timer that is due.
export const time = { origin: 1766000000000, now: 1000 };
export function ownTimers() {
  let [waiting, numbers] = [[], 0];
  const { setTimeout: nodeSet, clearTimeout: nodeClear, performance: nodeClock } = globalThis;
  const clock = { timeOrigin: time.origin, now: () => time.now };
  const after = (delay, call) => { waiting.push({ number: ++numbers, due: time.now + delay, call }); return numbers; };
  const drop = (cleared) => { waiting = waiting.filter(({ number }) => number !== cleared); };
  // A timer that lets the program end (`unref`) is one of node's fetch, for its connections: that one stays node's.
  const timer = (delay, call) => {
    const its = { number: after(delay, call), refresh: () => its.nodes?.refresh() };
    its.unref = () => { drop(its.number); its.nodes ??= nodeSet(call, delay).unref(); };
    return its;
  };
  const install = () => {
    globalThis.setTimeout = (call, delay = 0, ...given) => timer(delay, () => call(...given));
    globalThis.clearTimeout = (cleared) => { drop(cleared?.number); nodeClear(cleared?.nodes); };
    globalThis.performance = clock;
  };
  const restore = () => { Object.assign(globalThis, { setTimeout: nodeSet, clearTimeout: nodeClear, performance: nodeClock }); };
  // The first timer due until `end`: whether there was one.
  const next = (end = Infinity) => {
    const [first] = waiting.filter(({ due }) => due <= end).sort((one, other) => one.due - other.due || one.number - other.number);
    if (!first) return false;
    waiting = waiting.filter((each) => each !== first);
    time.now = Math.max(time.now, first.due);
    first.call();
    return true;
  };
  const run = (milliseconds) => { const end = time.now + milliseconds; while (next(end)); time.now = end; };
  // How long each timer still has.
  const left = () => waiting.map(({ due }) => due - time.now);
  return { install, restore, after, next, run, left };
}
// Whatever a promise has set going is done.
export const turn = () => new Promise((done) => { setImmediate(done); });
