// The live runner's WebKit pass (#282): Playwright's WebKit, the closest headless stand-in for iOS Safari on Linux, behind the small
// part of the Chrome DevTools Protocol that scenario_live.mjs speaks. The browser runs in the official Playwright image
// (platform/web/tests/webkit.sh starts it as a server); PLAYWRIGHT_CORE is the matching playwright-core's index.mjs and
// JUI_WEBKIT the server's ws:// endpoint. A context is a mobile one with touch, new for each scenario (about:blank starts one, so
// no mouse or touch state carries over); once the scenario's page is open, a resize keeps the emulated screen (Playwright would
// set it to the viewport).
// A finger that comes down and lifts at once is Playwright's tap, a touch of WebKit's own. Playwright's touchscreen only taps, so a finger
// that stays down (the runner does something while it rests) is sent by the page: PointerEvents on the canvas, each at its own time.
// Those are played by WebKit's timers and pictures, not by its gesture code: no touch events, no compatibility mouse events or focus,
// and nothing of the browser's own scrolling.
// A key that is one character outside ASCII (Playwright's WebKit knows US keyboard keys only) is sent by the page as keydown/keyup on
// document.activeElement, carrying the held modifiers; all other keys go through Playwright.
// What Playwright cannot send to WebKit throws `unsupported`, and the runner lists the scenario as one WebKit cannot play: a finger that
// moves (a sent one does not scroll as a real one does) or is cancelled, and IME composition. Mobile WebKit has no mouse wheel, so the
// runner injects a `scroll` line as the wheel record the driver would have sent.
// Nothing off this machine is fetched: a scenario's placeholder image (example.org) is aborted before it leaves. Answered by the real
// site it fails WebKit's CORS check, and that console error names only the page's own origin, so the runner cannot tell it apart (#569).
import { installClock } from './browser.mjs';

const touchTypes = new Set(['touchStart', 'touchMove', 'touchEnd', 'touchCancel']);
const modifierKeys = [[1, 'Alt'], [2, 'Control'], [4, 'Meta'], [8, 'Shift']];
const mouseButtons = { left: 'left', right: 'right', none: 'left' };
const outsideAscii = (key) => typeof key === 'string' && [...key].length === 1 && key.codePointAt(0) > 0x7f;
const sentPointer = 7;
// The driver captures every pointer that comes down, and capture throws for one that the browser does not know.
const captureSent = `const capture = Element.prototype.setPointerCapture;
Element.prototype.setPointerCapture = function (id) { if (id !== ${sentPointer}) capture.call(this, id); };`;

export class Unsupported extends Error {}

class WebkitSession {
  constructor(browser) {
    Object.assign(this, { browser, events: [], context: null, page: null, contextKey: '', finger: null, scripts: [] });
  }

  async open({ width, height, deviceScaleFactor, screenWidth, screenHeight }, key) {
    if (this.context) await this.context.close();
    const screen = { width: screenWidth ?? width, height: screenHeight ?? height };
    this.context = await this.browser.newContext({ viewport: { width, height }, screen, deviceScaleFactor, isMobile: true, hasTouch: true });
    await this.context.route((url) => /^https?:$/.test(url.protocol) && url.hostname !== '127.0.0.1', (route) => route.abort());
    for (const script of [captureSent, ...this.scripts]) await this.context.addInitScript(script);
    this.page = await this.context.newPage();
    Object.assign(this, { contextKey: key, navigated: false, finger: null });
    this.page.on('console', (message) => this.events.push({ method: 'Runtime.consoleAPICalled', params: { type: message.type(), args: [{ value: message.text() }] } }));
    this.page.on('pageerror', (error) => this.events.push({ method: 'Runtime.exceptionThrown', params: { exceptionDetails: { exception: { description: String(error) } } } }));
  }

  async metrics(params) {
    const key = `${params.deviceScaleFactor} ${params.screenWidth} ${params.screenHeight}`;
    if (key !== this.contextKey && !this.navigated) return this.open(params, key);
    const screen = [params.screenWidth ?? params.width, params.screenHeight ?? params.height];
    await this.page.evaluate(([width, height]) => {
      for (const [name, value] of [['width', width], ['height', height]]) Object.defineProperty(window.screen, name, { configurable: true, get: () => value });
    }, screen);
    return this.page.setViewportSize({ width: params.width, height: params.height });
  }

  async navigate(url) {
    if (url.startsWith('about:')) Object.assign(this, { contextKey: '', navigated: false });
    else await this.page.goto(url);
    this.navigated = !url.startsWith('about:');
  }

  async evaluate({ expression }) {
    try {
      return { result: { result: { value: await this.page.evaluate(expression) } } };
    } catch (error) {
      return { result: { exceptionDetails: { text: String(error.message || error) } } };
    }
  }

  async modifiers(bits, press) {
    for (const [bit, key] of modifierKeys) if (bits & bit) await (press ? this.page.keyboard.down(key) : this.page.keyboard.up(key));
  }

  // Modifiers go down before a press and stay down until its release, as a person holds them: a second keydown after the press would turn
  // the focus ring of a selection on again, which neither Chrome's protocol nor the native runner does (#1164).
  async mouse({ type, x, y, modifiers = 0, button = 'left', deltaX = 0, deltaY = 0 }) {
    const held = this.held ?? 0;
    if (!held) await this.modifiers(modifiers, true);
    // where the scenario rested the mouse it presses and lifts without another move, as Chrome's protocol and the native runner do (#1164)
    if (type === 'mouseMoved' || x !== this.rest?.[0] || y !== this.rest?.[1]) await this.page.mouse.move(x, y);
    this.rest = type === 'mouseMoved' ? [x, y] : this.rest;
    if (type === 'mousePressed') await this.page.mouse.down({ button: mouseButtons[button] });
    if (type === 'mouseReleased') await this.page.mouse.up({ button: mouseButtons[button] });
    this.held = type === 'mousePressed' ? modifiers : type === 'mouseReleased' ? 0 : held;
    if (!this.held) await this.modifiers(held || modifiers, false);
  }

  // One event of the finger that the page sends.
  async pointer(type, [x, y]) {
    const fields = { pointerType: 'touch', pointerId: sentPointer, isPrimary: true, clientX: x, clientY: y, button: 0, buttons: type === 'pointerup' ? 0 : 1,
      bubbles: true, cancelable: true, composed: true };
    await this.page.evaluate(([name, init]) => { document.getElementById('screen').dispatchEvent(new PointerEvent(name, init)); }, [type, fields]);
  }

  // The finger that is down goes to the page, once: from then on the page sends it until it lifts.
  async hold() {
    if (this.finger.sent) return;
    this.finger.sent = true;
    await this.pointer('pointerdown', this.finger.at);
  }

  async touch({ type, touchPoints }) {
    if (type === 'touchMove') throw new Unsupported('a touch that moves (Playwright WebKit only taps)');
    if (type === 'touchCancel') throw new Unsupported('a touch cancel');
    if (type === 'touchStart') this.finger = { at: [touchPoints[0].x, touchPoints[0].y], sent: false };
    else if (this.finger) {
      await (this.finger.sent ? this.pointer('pointerup', this.finger.at) : this.page.touchscreen.tap(...this.finger.at));
      this.finger = null;
    }
  }

  // One key outside ASCII that the page sends.
  async sendKey(type, key, modifiers) {
    const fields = { key, altKey: Boolean(modifiers & 1), ctrlKey: Boolean(modifiers & 2), metaKey: Boolean(modifiers & 4), shiftKey: Boolean(modifiers & 8),
      bubbles: true, cancelable: true, composed: true };
    await this.page.evaluate(([name, init]) => { document.activeElement?.dispatchEvent(new KeyboardEvent(name, init)); }, [type, fields]);
  }

  async key({ type, key, modifiers = 0 }) {
    const sent = outsideAscii(key);
    if (type !== 'keyUp') {
      await this.modifiers(modifiers, true);
      return sent ? this.sendKey('keydown', key, modifiers) : this.page.keyboard.down(key);
    }
    await (sent ? this.sendKey('keyup', key, modifiers) : this.page.keyboard.up(key));
    return this.modifiers(modifiers, false);
  }

  async send(method, params = {}) {
    // whatever the runner asks of the page while a finger is down happens under it
    if (this.finger && method === 'Runtime.evaluate') await this.hold();
    if (method === 'Emulation.setDeviceMetricsOverride') return this.metrics(params);
    if (method === 'Runtime.evaluate') return this.evaluate(params);
    if (method === 'Page.navigate') return this.navigate(params.url);
    if (method === 'Page.captureScreenshot') return { result: { data: (await this.page.screenshot()).toString('base64') } };
    if (method === 'Input.dispatchMouseEvent') return this.mouse(params);
    if (method === 'Input.dispatchTouchEvent' && touchTypes.has(params.type)) return this.touch(params);
    if (method === 'Input.dispatchKeyEvent') return this.key(params);
    if (method === 'Input.insertText') return this.page.keyboard.insertText(params.text);
    if (method === 'Input.imeSetComposition') throw new Unsupported('IME composition');
    return {};
  }

  // In every page from here on, also in the contexts to come.
  async script(source) {
    this.scripts.push(source);
    await this.context?.addInitScript(source);
  }
}

// The test's clock (browser.mjs): Playwright's context takes the scripts of a page, and this session none.
export function installWebkitClock(session, options) {
  const scripts = { send: (method, params) => (method === 'Page.addScriptToEvaluateOnNewDocument' ? session.script(params.source) : session.send(method, params)) };
  return installClock(scripts, options);
}

// WebKit's own tap: over when the page has heard its click.
export async function tapWebkit(session, clock, x, y) {
  const { click = 0 } = await clock.events();
  await session.page.touchscreen.tap(x, y);
  await clock.waitEvents({ click: click + 1 });
  await clock.idle();
}

export async function launchWebkit() {
  const { webkit } = await import(process.env.PLAYWRIGHT_CORE);
  const browser = await webkit.connect(process.env.JUI_WEBKIT);
  const session = new WebkitSession(browser);
  return { chrome: { kill: () => browser.close() }, session, version: `WebKit ${browser.version()}` };
}
