// The live runner's WebKit pass (#282): Playwright's WebKit, the closest headless stand-in for iOS Safari on Linux, behind the small
// part of the Chrome DevTools Protocol that scenario_live.mjs speaks. The browser runs in the official Playwright image
// (platform/web/tests/webkit.sh starts it as a server); PLAYWRIGHT_CORE is the matching playwright-core's index.mjs and
// JUI_WEBKIT the server's ws:// endpoint. A context is a mobile one with touch, new for each scenario (about:blank starts one, so
// no mouse or touch state carries over); once the scenario's page is open, a resize keeps the emulated screen (Playwright would
// set it to the viewport).
// What Playwright cannot send to WebKit throws `unsupported`, and the runner lists the scenario as one WebKit cannot play:
// a touch that moves before it lifts (Playwright's touchscreen only taps) and IME composition. Mobile WebKit has no mouse wheel, so the
// runner injects a `scroll` line as the wheel record the driver would have sent.
// Nothing off this machine is fetched: a scenario's placeholder image (example.org) is aborted before it leaves. Answered by the real
// site it fails WebKit's CORS check, and that console error names only the page's own origin, so the runner cannot tell it apart (#569).
const touchTypes = new Set(['touchStart', 'touchMove', 'touchEnd', 'touchCancel']);
const modifierKeys = [[1, 'Alt'], [2, 'Control'], [4, 'Meta'], [8, 'Shift']];
const mouseButtons = { left: 'left', right: 'right', none: 'left' };

export class Unsupported extends Error {}

class WebkitSession {
  constructor(browser) {
    Object.assign(this, { browser, events: [], context: null, page: null, contextKey: '', finger: null });
  }

  async open({ width, height, deviceScaleFactor, screenWidth, screenHeight }, key) {
    if (this.context) await this.context.close();
    const screen = { width: screenWidth ?? width, height: screenHeight ?? height };
    this.context = await this.browser.newContext({ viewport: { width, height }, screen, deviceScaleFactor, isMobile: true, hasTouch: true });
    await this.context.route((url) => /^https?:$/.test(url.protocol) && url.hostname !== '127.0.0.1', (route) => route.abort());
    this.page = await this.context.newPage();
    Object.assign(this, { contextKey: key, navigated: false });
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

  async mouse({ type, x, y, modifiers = 0, button = 'left', deltaX = 0, deltaY = 0 }) {
    await this.modifiers(modifiers, true);
    await this.page.mouse.move(x, y);
    if (type === 'mousePressed') await this.page.mouse.down({ button: mouseButtons[button] });
    if (type === 'mouseReleased') await this.page.mouse.up({ button: mouseButtons[button] });
    await this.modifiers(modifiers, false);
  }

  async touch({ type, touchPoints }) {
    if (type === 'touchStart') this.finger = [touchPoints[0].x, touchPoints[0].y];
    else if (type === 'touchMove') throw new Unsupported('a touch that moves (Playwright WebKit only taps)');
    else if (type === 'touchCancel') throw new Unsupported('a touch cancel');
    else if (this.finger) await this.page.touchscreen.tap(...this.finger);
    if (type !== 'touchStart') this.finger = null;
  }

  async key({ type, key, modifiers = 0 }) {
    if (type !== 'keyUp') {
      await this.modifiers(modifiers, true);
      return this.page.keyboard.down(key);
    }
    await this.page.keyboard.up(key);
    return this.modifiers(modifiers, false);
  }

  async send(method, params = {}) {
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
}

export async function launchWebkit() {
  const { webkit } = await import(process.env.PLAYWRIGHT_CORE);
  const browser = await webkit.connect(process.env.JUI_WEBKIT);
  const session = new WebkitSession(browser);
  return { chrome: { kill: () => browser.close() }, session, version: `WebKit ${browser.version()}` };
}
