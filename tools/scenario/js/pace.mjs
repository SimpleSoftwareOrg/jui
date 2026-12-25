// The time between two steps of a scenario that name none. The compiler (compile.mjs) and the browser's player
// (platform/web/tests/live/player.mjs) both ask here, so that a press has the same time in the runner and in a browser.
export const stepMicroseconds = 16000;
// A person looks at what the agent sent before a finger comes down: the core judges a finger by the picture of 200 ms before it (#1284).
export const readMicroseconds = 250000;
// Those 200 ms (jui_shown_us in core/frame/shown.h).
export const seenMicroseconds = 200000;

export class Pace {
  news = false;

  message() {
    this.news = true;
  }

  before(value) {
    const lands = value.tap !== undefined || value.pointer?.[0] === 'down';
    const pause = lands && this.news ? readMicroseconds : stepMicroseconds;
    this.news &&= !lands;
    return pause;
  }
}
