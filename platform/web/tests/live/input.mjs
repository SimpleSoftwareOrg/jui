// The input of a live scenario: what a mouse, a finger, keys and the accessibility tree send to the page.
import { evaluate, hangGuard, nextFrames } from '../browser.mjs';
import { pointerUnit, table, cdpModifier, recordModifier, named, mirrorKeys, textPhase, pointerPhase, touchButton, mousePointer, keyDown, desktopScreen, webkit, digestWait } from './config.mjs';

const framesAfterResize = 12; // the record of a new size has reached the core by then

export class LiveInput {
  // The page draws so many frames more.
  goesOn(count = 1) {
    return nextFrames(this.session, count);
  }

  mouse(type, x, y, modifiers = [], extra = {}) {
    this.mixed = this.touch;
    this.mouseAt = [x, y];
    const bits = modifiers.reduce((sum, name) => sum | cdpModifier[name], 0);
    return this.session.send('Input.dispatchMouseEvent', { type, x, y, modifiers: bits, button: 'left', buttons: this.buttons, clickCount: 1, pointerType: 'mouse', ...extra });
  }

  async finger(type, x, y) {
    for (const event of this.fingers.send(type, x, y)) await this.session.send('Input.dispatchTouchEvent', event);
  }

  // What a scenario leaves pressed stays pressed in the browser over the next page, whose first press then never arrives (#1086).
  async release() {
    if (this.touch && this.fingers.held.length) {
      this.buttons = 0;
      await this.finger('touchCancel');
    } else if (this.buttons) {
      const button = this.buttons === 2 ? 'right' : 'left';
      this.buttons = 0;
      await this.mouse('mouseReleased', ...this.mouseAt, [], { button });
    }
  }

  css(...values) {
    return values.map((value) => value / this.scale);
  }

  async pointer(fields) {
    const phase = fields[0];
    if (phase === 'down') await this.press();
    if (phase === 'down' && !this.busy) await this.drawsFirst();
    await this.dispatch([phase, ...this.css(fields[1], fields[2]), ...fields.slice(3)]);
  }

  // Chrome sends no move for a finger that stays (for a mouse it does); the driver's own "still down" (#1125) comes by the page's timers, not by the scenario's clock.
  stay(x, y) {
    const unit = (css) => Math.round(css * this.scale * pointerUnit);
    return this.page(`inject(${JSON.stringify({ pointer: [pointerPhase.move, 0, unit(x), unit(y), 0, 0, this.buttons | touchButton, 0] })})`);
  }

  dispatch([phase, x, y, ...names]) {
    const right = names.includes('right');
    const modifiers = names.filter((name) => name !== 'right');
    if (phase === 'cancel' && this.touch && this.buttons) { this.buttons = 0; return this.finger('touchCancel'); }
    if (phase === 'cancel') return this.cancel();
    if (this.touch && !names.length && (phase !== 'move' || this.buttons)) {
      const nearest = this.fingers.nearest(x, y);
      if (phase === 'move' && x === nearest?.x && y === nearest.y) return this.stay(x, y);
      this.buttons = phase === 'up' && this.fingers.held.length < 2 ? 0 : 1;
      return this.finger({ down: 'touchStart', move: 'touchMove', up: 'touchEnd' }[phase], x, y);
    }
    if (phase === 'down') this.buttons = right ? 2 : 1;
    if (phase === 'up') this.buttons = 0;
    const type = { down: 'mousePressed', up: 'mouseReleased', move: 'mouseMoved' }[phase];
    return this.mouse(type, x, y, modifiers, phase === 'move' && !this.buttons ? { button: 'none' } : right ? { button: 'right' } : {});
  }

  wheel([x, y, deltaY, across = 0], modifiers = 0) {
    const unit = (device) => Math.round(device * pointerUnit);
    return this.page(`inject(${JSON.stringify({ pointer: [pointerPhase.scroll, mousePointer, unit(x), unit(y), unit(across), unit(deltaY), 0, modifiers] })})`);
  }

  // A raw `pointer` record of a wheel: the turn that makes it, with what the `scroll` line cannot say (a modifier).
  turn({ pos_x: x, pos_y: y, delta_x: across = 0, delta_y: deltaY = 0, modifiers = 0 }) {
    const at = [x, y, deltaY, across].map((value) => value / pointerUnit);
    if (webkit || this.scale !== 1) return this.wheel(at, modifiers);
    const names = Object.keys(recordModifier).filter((name) => modifiers & recordModifier[name]);
    return this.mouse('mouseWheel', at[0], at[1], names, { button: 'none', deltaX: at[3], deltaY: at[2] });
  }

  // The `route` record is the way back: the person goes back in the browser, to an entry that the page made
  // (docs/web-driver.md, Host calls).
  async back(route, line) {
    let release;
    const late = new Promise((resolve) => { release = hangGuard(digestWait, () => resolve(false)); });
    const came = await Promise.race([late, evaluate(this.session, `new Promise((resolve) => {
      const own = window.navigation ? navigation.entries()[navigation.currentEntry.index - 1]?.sameDocument : history.state !== null;
      if (!own) return resolve(null);
      addEventListener('popstate', (event) => resolve(event.state ?? decodeURIComponent(location.hash.slice(1))), { once: true });
      return history.back();
    })`)]).finally(release);
    if (came === null) this.fail(`line ${line}: the page made no history entry to go back to`);
    else if (came !== route) this.fail(`line ${line}: the way back led to ${JSON.stringify(came)}, expected ${JSON.stringify(route)}`);
  }

  cancel() {
    return this.page(`inject(${JSON.stringify({ pointer: [pointerPhase.cancel, 0, 0, 0, 0, 0, 0, 0] })})`);
  }

  leave() {
    return this.touch || this.buttons ? this.cancel() : this.mouse('mouseMoved', this.width + 1, 1, [], { button: 'none' });
  }

  // The native runner draws before a press, and a held clock draws nothing by itself.
  drawsFirst() {
    return this.page('frame()');
  }

  async tap() {
    const [x, y] = this.native.taps[this.taps++] ?? [];
    if (x === undefined) throw new Error('tap: the native runner made no such press');
    const [cssX, cssY] = this.css(x / pointerUnit, y / pointerUnit);
    await this.press();
    await this.drawsFirst();
    this.buttons = 1;
    await (this.touch ? this.finger('touchStart', cssX, cssY) : this.mouse('mousePressed', cssX, cssY));
    await this.stays();
    this.buttons = 0;
    await (this.touch ? this.finger('touchEnd', cssX, cssY) : this.mouse('mouseReleased', cssX, cssY));
  }

  stays() {
    return this.goesOn();
  }

  async a11y([name, , argument = 0]) {
    const node = this.native.nodes[this.nodes++];
    this.mirrored ||= name === 'focus';
    await this.session.send('Emulation.setFocusEmulationEnabled', { enabled: true });
    if (name === 'set_value') {
      this.valued = node;
      return undefined;
    }
    const key = mirrorKeys[name] ?? null;
    // no bubbles: in a browser only the focused element gets a key, so one that this node does not answer must not reach the core's focus (#2257)
    return this.mirror(node, `(element) => {
      const key = ${JSON.stringify(key)};
      for (let count = 0; count < ${key ? Math.max(1, argument) : 1}; count++) {
        if (key) element.dispatchEvent(new KeyboardEvent('keydown', { key, bubbles: false, cancelable: true }));
        else if (${JSON.stringify(name)} === 'long_press') element.dispatchEvent(new MouseEvent('contextmenu', { bubbles: true, cancelable: true }));
        else element[${JSON.stringify(name)} === 'focus' ? 'focus' : 'click']();
      }
    }`);
  }

  mirror(node, act) {
    return evaluate(this.session, `((element) => { if (element) (${act})(element); return Boolean(element); })(document.getElementById('jui-node-${node}'))`);
  }

  async key(value) {
    const [name, ...words] = Array.isArray(value) ? value : [value];
    const modifiers = words.filter((word) => word !== 'held');
    if (modifiers.some((modifier) => modifier === 'control' || modifier === 'meta') && ['c', 'x', 'v'].includes(name.toLowerCase())) {
      const bits = modifiers.reduce((sum, modifier) => sum | recordModifier[modifier], 0);
      return this.page(`inject(${JSON.stringify({ key: [keyDown, name.codePointAt(0), bits, 0] })})`);
    }
    const key = name === 'Space' ? ' ' : name;
    const code = named[name] ?? (key.length === 1 ? key.toUpperCase().charCodeAt(0) : 0);
    const bits = modifiers.reduce((sum, modifier) => sum | cdpModifier[modifier], 0);
    const event = { key, windowsVirtualKeyCode: code, nativeVirtualKeyCode: code, modifiers: bits, code: /^[a-z]$/i.test(key) ? `Key${key.toUpperCase()}` : name };
    await this.session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', ...event });
    for (let repeat = 0; words.includes('held') && repeat < 2; repeat++) {
      await this.session.send('Input.dispatchKeyEvent', { type: 'rawKeyDown', autoRepeat: true, ...event });
    }
    return this.session.send('Input.dispatchKeyEvent', { type: 'keyUp', ...event });
  }

  async type(text) {
    if (this.valued !== undefined) {
      const node = this.valued;
      this.valued = undefined;
      return this.mirror(node, `(element) => { element.textContent = ${JSON.stringify(text)}; element.dispatchEvent(new InputEvent('input', { bubbles: true })); }`);
    }
    if ((await this.page('focus()')).textarea) return this.session.send('Input.insertText', { text });
    for (const key of text) {
      await this.session.send('Input.dispatchKeyEvent', { type: 'keyDown', key, text: key });
      await this.session.send('Input.dispatchKeyEvent', { type: 'keyUp', key });
    }
    return undefined;
  }

  async ime({ phase, text = '', start = 0, end = 0 }) {
    if (phase !== 'preedit') return this.page(`inject(${JSON.stringify({ text: [textPhase[phase], start, end, text] })})`);
    const units = (bytes) => new TextDecoder().decode(new TextEncoder().encode(text).subarray(0, bytes)).length;
    if (!text) return this.session.send('Input.imeSetComposition', { text: '', selectionStart: 0, selectionEnd: 0 });
    return this.session.send('Input.imeSetComposition', { text, selectionStart: units(start), selectionEnd: units(end) });
  }

  async viewport([width, height, scale = 1]) {
    this.scale = scale;
    this.width = width;
    const screen = this.phone ? { screenWidth: width, screenHeight: height } : { screenWidth: Math.max(width, desktopScreen[0]), screenHeight: Math.max(height, desktopScreen[1]) };
    await this.session.send('Emulation.setDeviceMetricsOverride', { width, height, deviceScaleFactor: scale, mobile: this.touch, ...screen });
    // headless Chrome tells a media query of a new pixel ratio only when it renders; a screenshot makes it
    await this.session.send('Page.captureScreenshot', { format: 'png' });
    if (this.touch) await this.session.send('Emulation.setTouchEmulationEnabled', { enabled: true, maxTouchPoints: 5 });
    await this.resized();
  }

  resized() {
    return this.goesOn(framesAfterResize);
  }

  async preferences(value) {
    const { scheme = 'light', contrast = 'normal', motion = this.motion, textScale = 100, scroll = 'android' } = value;
    const fields = [table.enums[`scheme_${scheme}`], table.enums[`contrast_${contrast}`], table.enums[`motion_${motion}`], textScale, table.enums[`scroll_${scroll}`]];
    return this.page(`inject(${JSON.stringify({ preferences: fields })})`);
  }
}
