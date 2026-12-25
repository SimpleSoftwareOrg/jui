// One live scenario on its page, step by step (../scenario_live.mjs).
import { setTimeout as sleep } from 'node:timers/promises';
import { evaluate } from '../browser.mjs';
import { Pace } from '../../../../tools/scenario/js/pace.mjs';
import { webkit, touch } from './config.mjs';
import { failureLine } from './report.mjs';
import { LiveChecks } from './checks.mjs';
import { StillFails } from './excuse.mjs';
import { Fingers } from './fingers.mjs';

// What may wait in real time while nothing is pressed: the 250 ms render_host.js waits for the next part of a message and the browser's
// 300 ms for a double tap. The timers of a press (main.js, stillDown) end with it, and the core's own wake-ups read the held clock.
const longestUnpressed = 500000;

export class Live extends LiveChecks {
  constructor(session, native, name) {
    super();
    Object.assign(this, { session, native, name, scale: 1, touch, clock: 0, gaps: new Pace(), taps: 0, nodes: 0, checks: 0, seen: 0, opened: 0, buttons: 0, edited: 0, failures: [], fingers: new Fingers(), excused: false });
  }

  fail(message) {
    this.firstFailed ??= this.checks;
    this.failures.push(failureLine(this.name, this.touch, this.checks, this.firstFailed, message));
    if (this.excused) throw new StillFails(message);
  }

  page(call) {
    return evaluate(this.session, `window.runner.then((runner) => runner.${call})`);
  }

  async pace(value) {
    const pause = this.gaps.before(value);
    const next = value.time ?? this.clock + pause;
    if (value.time !== undefined || next > this.clock) await sleep(Math.max(1, Math.round(this.slept(next - this.clock) / 1000)));
    this.clock = next;
    if (this.heldFrom !== undefined) await this.page(`hold(${(this.clock - this.heldFrom) / 1000})`);
  }

  // How much of a gap in the scenario passes in real time. While the clock is held the page reads the scenario's time, in the worker
  // too, and a gap is a jump of it at its end, as before: the sleep draws nothing either way. Under a finger or a button that is down,
  // on a released clock and on a page that says why ("realtime") all of the gap passes.
  slept(microseconds) {
    if (this.heldFrom === undefined || this.buttons || this.realtime) return microseconds;
    return Math.min(microseconds, longestUnpressed);
  }

  async press() {
    if (this.heldFrom !== undefined) return;
    this.heldFrom = this.clock;
    await this.page('hold(0)');
  }

  async letGo() {
    if (this.heldFrom === undefined || this.timed) return;
    this.heldFrom = undefined;
    // LIVE_LAG=ms: a player behind the scenario, as on a slow runner or through Playwright, when it lets the clock go.
    if (process.env.LIVE_LAG) await sleep(Number(process.env.LIVE_LAG));
    await this.page('hold(null)');
  }

  async frame(wall, line) {
    this.wall = wall;
    if (!(await this.page(`frame(${wall})`))) this.fail(`line ${line}: the page drew no frame for the frame tick`);
  }

  keepsHold(step) {
    return step.pointer !== undefined || step.tap !== undefined || step.frame !== undefined || step.expect !== undefined || (step.messages !== undefined && this.underPress());
  }

  // Under a finger or a button that is down the clock stays held while a message arrives: on a slow machine the wait for the still
  // picture would make a tap a long press (#1280).
  underPress() {
    return this.heldFrom !== undefined && Boolean(this.buttons);
  }

  async step(step) {
    this.line = step.line ?? this.line;
    if (!this.keepsHold(step)) await this.letGo();
    if (step.messages) this.gaps.message();
    if (step.messages) return this.messages(step.messages, step.line);
    if (step.expect) {
      // The clock goes on only after the digest is compared: a glide would move the picture before it is read (#1188).
      await this.expect(step.expect, step.line).finally(() => this.inFront(step.line));
      return this.buttons === 0 ? this.letGo() : undefined;
    }
    if (step.packages) return this.loadPackages(step.line);
    await this.pace(step);
    if (step.viewport) return this.viewport(step.viewport);
    if (step.pointer) return this.pointer(step.pointer);
    if (step.hover) return this.mouse('mouseMoved', step.hover[0], step.hover[1], [], { button: 'none' });
    if (step.leave) return this.leave();
    if (step.scroll && (webkit || this.scale !== 1)) return this.wheel(step.scroll);
    if (step.scroll) return this.mouse('mouseWheel', step.scroll[0], step.scroll[1], [], { button: 'none', deltaX: step.scroll[3] ?? 0, deltaY: step.scroll[2] });
    if (step.tap !== undefined) return this.tap();
    if (step.a11y) return this.a11y(step.a11y);
    if (step.key !== undefined) return this.key(step.key);
    if (step.type !== undefined) return this.type(step.type);
    if (step.ime) return this.ime(step.ime);
    if (step.preferences) return this.preferences(step.preferences);
    if (step.frame !== undefined) return this.frame(step.frame, step.line);
    throw new Error(`line ${step.line}: unknown step ${JSON.stringify(step)}`);
  }
}
