// The live player with the clock of the test (LIVE_CLOCK=test, config.mjs): the page's time is the scenario's. It goes on only where the scenario has a
// pause, with a frame of a screen of 60 Hz wherever one is asked for, and stands while a file comes, an event is on its way or the page is looked at.
// A wait here is for an answer of the page; only when the page has nothing left to do at this time does the time go on, and by how much is told.
import { evaluate, installClock } from '../browser.mjs';
import { installWebkitClock } from '../webkit.mjs';
import { during, frameMs, realFrame, requests } from '../stepped.mjs';
import { digestWait, fileMs, nothingDrawn, settleReads, webkit } from './config.mjs';
import { Live } from './player.mjs';

const origin = 1766000000000;
const stillMost = 12; // frames without a step of the time: a page that goes on asking for them moves with the time
const holdTimes = [250000, 500000]; // at these the page itself says that a finger is still down (main.js), a millisecond later
const phoneHold = 500000; // at this a phone's browser selects the word under a finger that rests on a field it edits
const rounding = 1e-6;
const timerRound = 1; // a timer of the page counts whole milliseconds, and may come that much after what it waits for
const pageSeconds = 1000; // the browser's own gestures never see the time go back from one page to the next
let pages = 0;

// The files that the page has asked for and the server holds back, for `wait` ms of the page's time. The agent's messages are none of them.
// `changed`: the browser tells of a request before the server has it, so the server tells too.
export class HeldFiles {
  constructor(server, wait = fileMs) {
    Object.assign(this, { now: null, held: [], changed: () => {} });
    const holds = (url) => new Promise((go) => {
      this.held.push({ url, due: this.now + wait, go });
      this.changed();
    });
    this.asked = 0;
    server.before = (url) => {
      if (url.includes('/live/')) return null;
      this.asked++;
      return this.now === null || !wait ? null : holds(url);
    };
  }

  // A page that is left gets what it still waits for.
  endsPage() {
    this.now = null;
    this.held.splice(0).forEach(({ go }) => go());
  }

  next() {
    return Math.min(...this.held.map(({ due }) => due));
  }

  has(address) {
    return this.held.some(({ url }) => url === address.split('?')[0]);
  }

  comes(now) {
    this.now = now;
    const due = this.held.filter((each) => each.due <= now);
    this.held = this.held.filter((each) => each.due > now);
    due.forEach(({ go }) => go());
    return due.length > 0;
  }
}

export async function ownTime(session, server) {
  const clock = await (webkit ? installWebkitClock : installClock)(session, { ownFrames: true, origin, whole: true, lateFiles: fileMs > 0 });
  const files = new HeldFiles(server);
  server.fresh = true; // a page does not find what the page before it left in the browser's cache
  const sent = webkit ? null : await requests(session);
  return { clock, sent, files };
}

// A finger that comes down on the field that is edited is the browser's.
const onField = (x, y) => `document.activeElement?.tagName === 'TEXTAREA' && document.elementFromPoint(${x}, ${y}) === document.activeElement`;
// Headless Chrome selects nothing at a long press. The word is the one that the browser itself finds under the point, also when the nearest
// place for the caret is the one behind it. Between words and past the end of a line there is none. The browser tells
// the page of it in a frame of its own, which the test's time knows nothing of: the answer comes when the page has heard it.
const selectsWord = (x, y) => `(() => {
  const field = document.activeElement;
  const { offset } = document.caretPositionFromPoint(${x}, ${y});
  const word = [...new Intl.Segmenter('en', { granularity: 'word' }).segment(field.value)].find(({ index, segment, isWordLike }) => isWordLike && index <= offset && offset <= index + segment.length);
  const [start, end] = word ? [word.index, word.index + word.segment.length] : [field.selectionStart, field.selectionEnd];
  if (field.selectionStart === start && field.selectionEnd === end) return true;
  const told = new Promise((resolve) => { document.addEventListener('selectionchange', () => resolve(true), { once: true }); });
  HTMLTextAreaElement.prototype.setSelectionRange.call(field, start, end);
  return told;
})()`;

// What only looks at the page: a page at rest is at rest after it.
const looks = new Set(['digest()', 'focus()', 'actions()', 'a11y()', 'busy()', 'adapter()', 'errors()', 'drawn()']);

export class OwnTimeLive extends Live {
  constructor(session, native, name, { clock, sent, files }) {
    super(session, native, name);
    files.endsPage();
    Object.assign(this, { clockOf: clock, requested: sent, files, now: 0, rest: null, pageStart: ++pages * pageSeconds, told: { frames: 0, still: 0, jumps: 0, asked: 0, late: 0, latest: 0 } });
  }

  // What the page says when nothing is under way any more: no message, no request, nothing the browser reads, compiles or draws. It is not asked
  // again while all that was done to it since was to look. `step` does something to the page and brings its state.
  async calm(step = null) {
    const { requested, files, clockOf } = this;
    if (!step && this.rest && this.rest.calls === this.calls() && this.rest.moves === requested?.moves) return this.rest.state;
    for (let ask = step ?? clockOf.idle; ; ask = clockOf.idle) {
      const moves = requested?.moves;
      const state = await ask();
      this.now = state.now;
      this.told.asked++;
      if (requested) {
        const change = new Promise((resolve) => { requested.changed = files.changed = resolve; });
        await requested.heard();
        if (requested.moves !== moves) continue;
        if (!requested.knows(state.workers) || [...requested.addresses(state.workers)].some((address) => !files.has(address))) {
          await change;
          continue;
        }
        if (files.now !== null && files.comes(state.now)) continue;
      }
      // the digest is the core's list of what it draws, the same with a picture and with the grey in its place
      if (state.undrawn && !state.pendingRaf && !this.undrawn) {
        this.undrawn = true;
        this.fail('a picture is there, and the page asked for no frame to draw it');
      }
      this.rest = { calls: this.calls(), moves, state: { ...state, next: Math.min(files.next(), ...state.timers.map(({ due }) => due)) } };
      return this.rest.state;
    }
  }

  // A session that does not count (WebKit's) is asked every time.
  calls() {
    return this.session.calls?.() ?? NaN;
  }

  async looks(read) {
    const { rest } = this;
    const still = rest?.calls === this.calls();
    const answer = await read();
    if (still) rest.calls = this.calls();
    return answer;
  }

  page(call) {
    return looks.has(call) ? this.looks(() => super.page(call)) : super.page(call);
  }

  frameAt(time, before = '') {
    this.told.frames++;
    return this.calm(() => this.clockOf.frame(time, before));
  }

  timeAt(time) {
    this.told.jumps++;
    return this.calm(() => evaluate(this.session, `self.__juiClock.advanceTo(${time}).then(() => self.__juiClock.idle())`));
  }

  opens(answer) {
    return during(this.clockOf, answer);
  }

  // The start: the page is there and has come to rest before its first message, and the scenario's time begins.
  async begins() {
    let state = await this.calm();
    while (state.pendingRaf) state = await this.frameAt(state.now + frameMs);
    this.start = state.now;
    if (!this.timed) this.files.now = state.now; // where the scenario pins the time no file could come
    this.screen = state.now;
  }

  due(clock = this.clock) {
    return this.start + clock / 1000;
  }

  // The frames of the screen come at their own beat, whatever the scenario's steps are.
  nextFrame(now) {
    return this.screen + (Math.floor((now - this.screen) / frameMs + rounding) + 1) * frameMs;
  }

  // The time goes on to `end`: from timer to timer, with each frame of the screen that is asked for.
  async passTo(end) {
    let state = await this.calm();
    while (state.now < end) {
      const next = this.nextFrame(state.now);
      // a scenario that says at which times its frames are has none between them: a glide goes by the steps it is given
      if (state.pendingRaf && this.timed) state = await this.frameAt(end, 'worker');
      else if (state.pendingRaf && next <= end) state = await this.frameAt(next);
      else state = await this.timeAt(Math.min(end, state.pendingRaf ? end : Math.max(state.now, state.next)));
    }
    return state;
  }

  // What is asked for now is drawn now, until the picture stays: a glide goes on asking, and moves only with the time. So the first frame shows all
  // that there is to show; one after it with another picture is an answer a frame late,
  // unless a file came in between (WebKit does not tell of its files: there the server says that one was asked for). Until the first check the page is still coming.
  async drawn() {
    let state = await this.calm();
    const moved = () => this.rest?.moves ?? this.files.asked;
    const files = moved();
    let [last, same] = [null, 0];
    for (let count = 0; state.pendingRaf && same < settleReads - 1 && count < stillMost; count++) {
      this.told.still++;
      state = await this.frameAt(state.now);
      const digest = await this.page('digest()');
      if (count && this.checks && digest !== last && moved() === files) this.frameLate(count);
      same = digest === last ? same + 1 : 0;
      last = digest;
    }
    return state;
  }

  frameLate(count) {
    if (!this.slow) this.fail(`line ${this.line}: the picture changed again ${count} frames after the first one of the same moment`);
    this.slow = true;
  }

  // Asks, draws what waits, and asks again; then the time goes on, to the next frame or timer. Nothing left to come: the answer stays as it is.
  async becomes(read, holds, limit = digestWait) {
    let state = await this.calm();
    let answer = await this.looks(read);
    if (holds(answer)) return answer;
    state = await this.drawn();
    if (this.pinned()) await this.clockOf.mirror();
    answer = await this.looks(read);
    const [from, end] = [state.now, state.now + (this.pinned() ? 0 : limit)];
    while (!holds(answer) && state.now < end && (state.pendingRaf || state.next < Infinity)) {
      state = await this.passTo(state.pendingRaf ? this.nextFrame(state.now) : Math.min(end, Math.max(state.next, state.now + 1)));
      answer = await this.looks(read);
    }
    this.lateBy(state.now - from, holds(answer));
    return answer;
  }

  // The page itself may wait (own_time.tsv); any other late answer is a page that did not ask for a frame, or too late.
  async lateHolds({ count, by }) {
    const { late, latest } = this.told;
    // the time at rest has passed by now: what the page sent in it, no check after the last one would see
    const more = this.steps?.at(-1).expect ? (await this.sent()).slice(this.seen) : [];
    if (more.length) this.fail(`actions ${JSON.stringify(more)} after the last check, when nobody did anything`);
    if (late > count || latest > by) this.fail(`${late} answers came after their time, the latest by ${latest.toFixed(1)} ms; ${count} may, by ${by} ms (live/own_time.tsv)`);
  }

  lateBy(milliseconds, held) {
    if (!milliseconds) return;
    this.told.late++;
    this.told.latest = Math.max(this.told.latest, milliseconds);
    if (process.env.LIVE_TRACE) console.log(`  line ${this.line}: ${held ? 'came' : 'did not come'} ${milliseconds.toFixed(1)} ms after its time`);
  }

  holds(expression, what, limit = digestWait) {
    return this.becomes(() => evaluate(this.session, expression), Boolean, limit);
  }

  wallNow() {
    return origin + this.now;
  }

  reachDigest(wanted) {
    return this.becomes(() => this.page('digest()'), (digest) => digest === wanted);
  }

  // Under a press, and where the scenario pins the time, everything is looked at in this moment.
  pinned() {
    return this.timed || this.buttons > 0;
  }

  settle() {
    return this.drawn();
  }

  // The time of a step. A page that needed more time than the scenario gave it is behind: the scenario goes on from there.
  async pace(value) {
    const pause = this.gaps.before(value);
    await this.calm();
    if (!this.pinned() && this.now > this.due()) this.start += this.now - this.due();
    this.clock = value.time ?? this.clock + pause;
    if (value.jump) this.start += Math.max(0, this.now - this.due()); // no clock of a browser goes back
    await this.passTo(this.due());
  }

  // In a burst the page is busy: each event has its own time, and the page comes to all of them only then.
  reads(time) {
    this.clock = time;
    return this.clockOf.stamps(this.due());
  }

  async press() {
    this.pressedAt = this.clock;
  }

  drawsFirst() {
    return this.drawn();
  }

  async letGo() {}

  // The debug call redraws and waits for the frame by a timer of 5 ms: the frame is given at once, the answer is read at the end.
  async forces(wall) {
    await evaluate(this.session, `window.owed = [...(window.owed ?? []), window.runner.then((runner) => runner.frame(${wall}))]; true`);
    await this.drawn();
    return this.page('digest()');
  }

  // A page that has asked for every frame it needs shows already what a forced one shows, while the wall clock is the last one yet.
  async frame(wall, line) {
    const { now, next } = await this.drawn();
    const due = next - now <= timerRound;
    if (due && !this.pinned()) await this.passTo(next);
    const asked = await this.page('digest()');
    const forced = this.wall === undefined || (due && this.pinned()) ? asked : await this.forces(this.wall);
    if (asked !== nothingDrawn && asked !== forced) this.fail(`line ${line}: the page asked for no frame, and showed ${asked} where a frame shows ${forced}`);
    this.wall = wall;
    await this.forces(wall);
  }

  // No frame is given while the events come in, each at its own time; the one after them has them all.
  async burst(entries, line) {
    await this.drawn();
    return super.burst(entries, line);
  }

  async endsBurst(wall) {
    await this.clockOf.stamps(null);
    const kinds = this.page(`still(false, ${wall})`);
    await this.frameAt(Math.max(this.due(), this.now), 'all');
    return kinds;
  }

  async dispatched() {
    await realFrame(this.session);
    return this.calm();
  }

  async mouse(...given) {
    await super.mouse(...given);
    return this.dispatched();
  }

  // The browser tells two taps from a double one, and a tap from a long one, by the times of the events: they are the test's.
  async finger(type, x, y) {
    const timestamp = this.pageStart + this.now / 1000;
    this.moved = type === 'touchMove';
    if (type === 'touchStart') this.browsers = await evaluate(this.session, onField(x, y));
    for (const event of this.fingers.send(type, x, y)) await this.session.send('Input.dispatchTouchEvent', { ...event, timestamp });
    return this.dispatched();
  }

  // The browser takes the press away, and the page hears it as it hears every event: a record alone would leave its timers of the press.
  async cancel() {
    const [clientX, clientY] = this.mouseAt ?? [0, 0];
    const fields = { pointerType: 'mouse', isPrimary: true, pointerId: 1, clientX, clientY, bubbles: true };
    await evaluate(this.session, `document.getElementById('screen').dispatchEvent(new PointerEvent('pointercancel', ${JSON.stringify(fields)}))`);
    return this.calm();
  }

  // That a finger stays is the page's own to tell, by its timers. In a burst the page has no time for them, and of a finger that has moved it says
  // nothing: there the scenario's record goes in.
  async stay(x, y) {
    const held = this.clock - this.pressedAt;
    if (this.browsers) {
      if (held < phoneHold) return this.drawn();
      this.browsers = false;
      await evaluate(this.session, selectsWord(x, y));
      return this.drawn();
    }
    if (this.busy || this.moved) return super.stay(x, y);
    return holdTimes.includes(held) ? this.passTo(this.due() + 1) : this.drawn();
  }

  stays() {
    return this.drawn();
  }

  resized() {
    return this.dispatched();
  }

  async act(step, line) {
    const done = await super.act(step, line);
    await this.calm();
    return done;
  }

  // The agent's messages come whole and at once; a channel that is full is emptied by the frames.
  async messages(file) {
    await this.answersThisPage(file);
    const tag = `own-${file}`;
    await evaluate(this.session, `(() => { const told = ({ data }) => { if (data.type === 'streamed' && data.tag === ${JSON.stringify(tag)}) { window.streamedTag = data.tag; jui.protocol.removeEventListener('message', told); } };
      jui.protocol.addEventListener('message', told);
      jui.protocol.postMessage({ type: 'stream', url: new URL(${JSON.stringify(file)}, new URL(new URLSearchParams(location.search).get('plan'), location.href)).href, tag: ${JSON.stringify(tag)} }); return true; })()`);
    await this.holds(`window.streamedTag === ${JSON.stringify(tag)}`, 'the messages');
    await this.drawn();
    while (this.files.held.length) await this.filesCome();
  }

  async loadPackages(line) {
    await super.loadPackages(line);
    await this.drawn();
    while (this.files.held.length) await this.filesCome();
  }

  // The scenario goes on when the files that it needs are there; what the page shows until then is drawn, frame by frame.
  async filesCome() {
    const from = this.now;
    const { now } = await this.passTo(this.files.next());
    this.start += now - from;
    await this.drawn();
  }

  async quiet() {
    this.files.endsPage();
    await during(this.clockOf, this.page('quiet()'));
    const owed = await evaluate(this.session, 'Promise.all(window.owed ?? [])');
    if (owed.includes(false)) this.fail('the page drew no frame for a frame tick');
  }

  // At rest: what is over after the seconds of the native run, and from there on nothing more.
  async restBegins(restClock) {
    await this.calm();
    await this.passTo(this.now + restClock / 1000);
    return { step: () => this.passTo(this.now + frameMs) };
  }
}

