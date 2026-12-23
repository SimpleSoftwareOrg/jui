// A2UI scenarios (scenarios/**/*.jsonl, docs/scenarios.md) live in headless Chrome on SwiftShader, through the web driver as a user
// meets it: the agent's messages as JSONL streams through the protocol worker and the protocol wasm, input as DOM events that Chrome
// dispatches (CDP Input: mouse with modifiers, keys, typed text, IME composition) to the driver's canvas and hidden textarea, and the
// real core (//catalogs/core:wasm) with the Ant fonts. The native runner plays the same file first (ant-light-comfortable, the web
// core's default theme); at every `expect` the page must reach the native frame digest, and the actions the protocol worker sends must
// match the expected ones. After every input step and at every `expect` the hidden textarea must be the focused element exactly while
// the core's focused node edits text (the driver's edit state): iOS opens the on-screen keyboard whenever a textarea takes focus in a
// gesture, so a tap on a Button, a list item or any other control must leave it unfocused. A `tap` presses where the native runner pressed. Lines a browser cannot produce from DOM events go in as
// platform records through the driver's inject: `ime` phases other than preedit (delete_surrounding, selection, compose_region),
// `leave` (a pointer cancel) in the touch pass or with a button down, `preferences`, and clipboard chords (Ctrl/Meta + C, X, V: the
// scenario's clipboard is the native one). Any other `leave` moves the mouse off the canvas, as a user does (#867).
// LIVE_TOUCH=1 is the touch pass (#268): a mobile viewport with touch emulation, `tap` and `pointer` lines as CDP touch events (moves
// with no button, wheels and presses with modifiers stay mouse events); a header with `"pointer": "touch"` or `"device": "phone"` is a touch run in both passes. `pointer` and `scroll` lines are device pixels (docs/scenarios.md): positions are divided by the viewport's scale, and a `scroll` at a scale other than 1 goes in as the driver's wheel record (Chrome divides a CDP wheel delta by the scale). In both passes the driver invariants hold after every input step
// and at every `expect`: the keyboard is up (a focused, typeable element) exactly while the core edits text, the textarea sits on the
// caret inside the visual viewport, the page never scrolls, and the textarea's inputMode follows the field (docs/web-driver.md).
// An `expect` with a `cursor` also reads the canvas's CSS cursor.
// An `a11y` line acts on the accessibility mirror's element of the native runner's node, as assistive technology does: click, focus, a key
// (Escape, an arrow, Page Up or Down), contextmenu, or new text (#959). A node under an open modal has no element there, so nothing can act on
// it. After a `focus` the mirror's own text box may hold the browser's focus instead of the hidden textarea.
// At every `expect` each accessibility mirror element's box must be its node's rect over the canvas (nested elements included), and its
// role its node's role in the last update; an `a11y` expectation with a `name` and a `box` needs a mirror element of that name on that box
// (CSS pixels from the canvas's corner).
// Time runs for real but for a pointer sequence: from a press until the first step that is not a `pointer`, `tap` or `frame` line (or
// messages that arrive while a finger or a button is down, which are drawn at the held clock), or
// until the digest of the first `expect` with no button down is compared (a glide would move the picture before it is read), the page's input stamps and frame times read the runner's clock (the scenario time since
// the press, as the native runner counts it), so a press the scenario holds never becomes the core's 500 ms long
// press on a slow runner, one the scenario times (a `move` line at the same place, 500 ms on) becomes one at that step, and the presses of a double or triple
// press stay as far apart as the scenario puts them however slowly the browser answers between them: a `frame` line makes the page
// draw one frame then, as the native runner does, even when nothing else would wake the render loop.
// A scenario with a timed `frame` line ({"frame": wall, "time": µs}) reads the runner's clock from the page's start to its end.
// A scenario whose header says "packages": "late" holds the page's package loads until its {"packages": "load"} line, as the native runner does.
// The page counts as settled (after a `messages` line, and before the keyboard checks of an input step) only once its digest stays the
// same and no package load is in flight or still to be drawn (the debug `busy`: the frame a landing wakes has run): a component's
// package may land after the frames it first draws, and input sent before the component is drawn misses it, as a native run never does.
// LIVE_TRACE=1 prints each step with the digest after it and the DOM pointer events; LIVE_SHOT=LINE saves a screenshot after that line.
// A console warning or error fails the scenario, except one about an off-site URL: a placeholder image on example.org never loads,
// blocked by CORS online and unreachable offline, and the native runner draws it as missing either way.
// Each live scenario's ring, saved as a session, also replays natively through ring_check (RING_CHECK, //tools/scenario:ring_check, #276):
// a frame at every frame the browser drew, every invariant on each (in the touch pass as a touch run, unless the scenario also sent mouse
// events), and a violation fails the scenario with the browser frame, the input before it, and whether the native run shows it too or
// only the browser's cadence does.
// A scenario that live_excluded.tsv names for this pass is played too and must still fail: once it passes, its line is red (a
// `sometimes:` pass may pass or fail, and is counted). No line excuses a hang, and a `sometimes:` line no exception. Any other
// scenario that fails is played twice more and is red only when one of those fails too; else it is named in the job summary. A
// scenario that has not ended after LIVE_LIMIT seconds (300) fails with the line it was at, and the next one gets a new browser.
// After its last line each live scenario must come to rest in the browser too (rest.mjs, #1089): no animation frame and no timer waits in the
// page or a worker, and a second look finds nothing drawn and no message sent since. The last lines say how many were judged.
// Usage: RING_CHECK=... node scenario_live.mjs ROOT STAGE PROFILE ICD RUNNER SCENARIO.jsonl...
import { spawnSync } from 'node:child_process';
import { appendFileSync, cpSync, existsSync, mkdirSync, renameSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { basename, dirname, join, relative } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { createAgent } from '../../../demo/agent/agent.mjs';
import { compileScenario, readScenario } from '../../../tools/scenario/js/compile.mjs';
import { cursors, parseResult } from '../../../tools/scenario/js/check.mjs';
import { loadTable } from '../../../tools/scenario/js/records.mjs';
import { loadCatalogs } from '../../../tools/scenario/js/catalogs.mjs';
import { convertSession } from '../../../tools/scenario/js/from_replay.mjs';
import { checkRing as replayRing, ringOptions } from '../../../tools/scenario/js/ring_check.mjs';
import { readFindings } from '../../../tools/scenario/js/invariants.mjs';
import { parseRest } from '../../../tools/scenario/js/rest.mjs';
import { consoleEvents, consoleLines, evaluate, launch, serve, until, webgl } from './browser.mjs';
import { comeToRest, stayAtRest, watchedPage } from './rest.mjs';
import { launchWebkit, Unsupported } from './webkit.mjs';
import { stagedFontFailures, webFontGap } from './font_gap.mjs';

const ownKeysEdit = 16;
const [root, stage, profile, icd, runner, ...paths] = process.argv.slice(2);
const ringCheck = process.env.RING_CHECK;
const dayMilliseconds = 86400000;
// A real tab would come in front of the page, which then draws no frames for every later scenario of this browser.
const stubOpen = 'window.liveOpened = []; window.open = (url, target, features) => { window.liveOpened.push([url, target, features]); return null; };';
const headerBytes = 224;
const entryBytes = 8;
const inputEntry = 1;
const recordHeader = 16;
const pointerUnit = 64;
const tapSequence = 0x7fffffff;
const stepMicroseconds = 16000;
const offsite = /https?:\/\/(?!127\.0\.0\.1[:/])/;
const sharedImageWarnings = /GL_INVALID_OPERATION: (invalid mailbox name\.|texture is not a shared image|glCopySubTextureCHROMIUM: The destination level of the destination texture must be defined\.)$/;
const ring = { magic: 0x5249554a, headerBytes: 224, fontsAt: 152, fontSlots: 8, droppedAt: 220, frame: 3 };
const settleWait = 2000;
const digestWait = 5000;
const nothingDrawn = 'cbf29ce484222325';
const firstFrameWait = 30000;
// A page that draws nothing costs one wait per scenario, and a build that never draws stops after this many scenarios in a row.
const nothingDrawnRuns = 3;
class NothingDrawn extends Error {}
const settleReads = 3;
const table = { ...loadTable(join(root, 'records/records.tsv')), catalogs: loadCatalogs(root) };
const cdpModifier = { alt: 1, control: 2, meta: 4, shift: 8 };
const recordModifier = { shift: 1, control: 2, alt: 4, meta: 8 };
const named = {
  Enter: 13, Backspace: 8, Tab: 9, Escape: 27, Space: 32, PageUp: 33, PageDown: 34, End: 35, Home: 36, ArrowLeft: 37, ArrowUp: 38,
  ArrowRight: 39, ArrowDown: 40, Insert: 45, Delete: 46, ContextMenu: 93,
};
const cssCursor = ['default', 'pointer', 'text', 'col-resize'];
const mirrorKeys = { increment: 'ArrowUp', decrement: 'ArrowDown', dismiss: 'Escape', scroll_forward: 'PageDown', scroll_backward: 'PageUp' };
const textPhase = { delete_surrounding: 3, selection: 4, compose_region: 5 };
const pointerPhase = { move: 3, cancel: 4, scroll: 5 };
const touchButton = 256;
const mousePointer = 1;
const keyDown = 1;
const webkit = Boolean(process.env.JUI_WEBKIT);
const browserName = webkit ? 'WebKit' : 'Chrome';
const touch = webkit || process.env.LIVE_TOUCH === '1';
const passName = webkit ? 'webkit' : webgl ? 'webgl' : touch ? 'touch' : 'mouse';
const scenarioLimit = Number(process.env.LIVE_LIMIT || 300) * 1000;
const desktopScreen = [1280, 800];
const slack = 1;
const numberEdit = 8;
const maskedEdit = 1;

function liveTheme(path) {
  const header = readScenario(path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const [theme, mode, density] = (header.matrix?.[0] ?? 'ant-light-comfortable').split('-');
  return { theme, mode, density };
}

function themeIds({ theme, mode, density }) {
  const matrix = JSON.parse(readFileSync(join(root, 'theme/matrix.json'), 'utf8'));
  return [matrix.themes.findIndex((entry) => entry.theme === theme), matrix.axes.modes.indexOf(mode), matrix.axes.densities.indexOf(density)];
}

function nativeSteps(log) {
  const view = new DataView(log.buffer, log.byteOffset, log.byteLength);
  const presses = [];
  const nodes = [];
  for (let offset = headerBytes; offset + entryBytes <= log.length;) {
    const [type, length] = [view.getUint32(offset, true), view.getUint32(offset + 4, true)];
    for (let at = offset + entryBytes; type === inputEntry && at + recordHeader <= offset + entryBytes + length;) {
      const size = view.getUint32(at, true);
      if (size < recordHeader) break;
      const stepped = view.getUint32(at + 8, true) >= tapSequence;
      if (stepped && view.getUint32(at + 4, true) === table.kinds.a11y_action.value) nodes.push(view.getUint32(at + 24, true));
      else if (stepped && view.getUint32(at + 24, true) === 1) presses.push([view.getInt32(at + 32, true), view.getInt32(at + 36, true)]);
      at += size;
    }
    offset += entryBytes + Math.ceil(length / 8) * 8;
  }
  return { taps: presses, nodes };
}

function nativeRun(name, path, entries = readScenario(path)) {
  const compiled = compileScenario(table, entries, createAgent, { finger: touch });
  const out = join(stage, 'live', name, 'native');
  rmSync(out, { recursive: true, force: true });
  mkdirSync(out, { recursive: true });
  writeFileSync(join(out, 'steps.bin'), compiled.steps);
  const run = spawnSync(runner, [join(out, 'steps.bin'), out, ...themeIds(liveTheme(path)).map(String)], { encoding: 'utf8' });
  if (run.status !== 0) throw new Error(`the native runner stopped (exit ${run.status}): ${run.stderr}`);
  const digests = compiled.checks.map((check, index) => parseResult(readFileSync(join(out, `check-${index}.txt`), 'utf8')).digest);
  const log = readFileSync(join(out, 'replay.log'));
  const found = nativeSteps(log);
  // The replay log is a ring: a long scenario's first presses have left it by the end. Each tap's press is then the last one of a run
  // that stops at its line.
  if (found.taps.length < compiled.taps.length) {
    found.taps = compiled.taps.map((line) => nativeRun(`${name}.tap`, path, entries.filter((entry) => entry.line <= line)).taps.at(-1));
  }
  return { digests, ...found, log, rest: parseRest(readFileSync(join(out, 'rest.txt'), 'utf8')) };
}

// A timer the core starts on the first frame (a Toast's duration) then counts scenario time, not the time a loaded machine takes.
const timedSteps = (steps) => steps.some((step) => step.frame !== undefined && step.time !== undefined);

function planOf(name, path) {
  const entries = readScenario(path);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const agent = header.agent ? createAgent(header.agent) : null;
  const steps = [];
  let group = [];
  let lastActions = [];
  const flush = () => {
    if (!group.length) return;
    const file = `group-${steps.length}.jsonl`;
    writeFileSync(join(stage, 'live', name, file), `${group.map((message) => JSON.stringify(message)).join('\n')}\n`);
    steps.push({ messages: file });
    group = [];
  };
  for (const { line, value } of entries) {
    if (value.scenario) continue;
    if (value.version !== undefined) group.push(value);
    else if (value.agent !== undefined) group.push(...(value.agent === 'start' ? agent.start() : (value.actions ?? lastActions).flatMap((action) => agent.act(action))));
    else {
      flush();
      if (value.expect) lastActions = value.expect.actions ?? [];
      steps.push({ line, ...value });
    }
  }
  flush();
  const { theme, density } = liveTheme(path);
  const late = header.packages === 'late';
  const timed = timedSteps(steps);
  writeFileSync(join(stage, 'live', name, 'plan.json'), JSON.stringify({ theme, density, late, timed, expectAdapter: webkit ? '' : 'swiftshader', renderIn: webkit ? 'auto' : process.env.LIVE_RENDER_MAIN ? 'main' : 'worker', replay: 'replay-sink', protocol: '../../protocol.wasm', fonts: '../../fonts/fonts.json', shader: '../../quad.wgsl', core: '../../jui.wasm',
    layout: '../../catalogs/manifest.json', packages: '../../catalogs/manifest.json' }));
  return steps;
}

function subset(expected, actual) {
  if (expected === null || typeof expected !== 'object') return expected === actual;
  if (actual === null || typeof actual !== 'object') return false;
  return Object.entries(expected).every(([key, value]) => subset(value, actual[key]));
}

function modeLabel(isTouch) {
  return `${isTouch ? 'touch' : 'mouse'}${webgl ? ', WebGL2' : ''}`;
}

// Checks are counted from 1 as they start; 0 is before the first one.
function placeLabel(check, firstFailed) {
  if (!check) return 'before the first check';
  if (firstFailed === check) return `check ${check}`;
  return `check ${check}, first failing ${firstFailed ? `check ${firstFailed}` : 'before the first check'}`;
}

const summaryOf = ({ name, touch: isTouch, checks, edited, firstFailed, failures, rested }) =>
  ({ name, touch: isTouch, checks, edited, firstFailed, failures, rested });

function failureLine(name, isTouch, check, firstFailed, message) {
  return `scenario ${name}, mode ${modeLabel(isTouch)}, ${placeLabel(check, firstFailed)}: ${message}`;
}

class Live {
  constructor(session, native, name) {
    Object.assign(this, { session, native, name, scale: 1, touch, clock: 0, taps: 0, nodes: 0, checks: 0, seen: 0, opened: 0, buttons: 0, edited: 0, failures: [] });
  }

  fail(message) {
    this.firstFailed ??= this.checks;
    this.failures.push(failureLine(this.name, this.touch, this.checks, this.firstFailed, message));
  }

  page(call) {
    return evaluate(this.session, `window.runner.then((runner) => runner.${call})`);
  }

  async pace(value) {
    const next = value.time ?? this.clock + stepMicroseconds;
    if (value.time !== undefined || next > this.clock) await sleep(Math.max(1, Math.round((next - this.clock) / 1000)));
    this.clock = next;
    if (this.heldFrom !== undefined) await this.page(`hold(${(this.clock - this.heldFrom) / 1000})`);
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

  mouse(type, x, y, modifiers = [], extra = {}) {
    this.mixed = this.touch;
    this.mouseAt = [x, y];
    const bits = modifiers.reduce((sum, name) => sum | cdpModifier[name], 0);
    return this.session.send('Input.dispatchMouseEvent', { type, x, y, modifiers: bits, button: 'left', buttons: this.buttons, clickCount: 1, pointerType: 'mouse', ...extra });
  }

  async finger(type, x, y) {
    const lifted = type === 'touchEnd' || type === 'touchCancel';
    if (lifted && (x !== this.at?.[0] || y !== this.at?.[1])) await this.finger('touchMove', x, y);
    this.at = lifted ? null : [x, y];
    return this.session.send('Input.dispatchTouchEvent', { type, touchPoints: lifted ? [] : [{ x, y, id: 1 }] });
  }

  // What a scenario leaves pressed stays pressed in the browser over the next page, whose first press then never arrives (#1086).
  async release() {
    if (this.touch && this.at) {
      this.buttons = 0;
      await this.finger('touchCancel', ...this.at);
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
    if (phase === 'down') await this.page('frame()');
    await this.dispatch([phase, ...this.css(fields[1], fields[2]), ...fields.slice(3)]);
  }

  // Chrome sends no move for a finger that stays (for a mouse it does); the driver's own "still down" (#1125) comes by the page's timers, not by the scenario's clock.
  stay(x, y) {
    const unit = (css) => Math.round(css * this.scale * pointerUnit);
    return this.page(`inject(${JSON.stringify({ pointer: [pointerPhase.move, 1, unit(x), unit(y), 0, 0, this.buttons | touchButton, 0] })})`);
  }

  dispatch([phase, x, y, ...names]) {
    const right = names.includes('right');
    const modifiers = names.filter((name) => name !== 'right');
    if (phase === 'cancel' && this.touch && this.buttons) { this.buttons = 0; return this.finger('touchCancel', ...(this.at ?? [x, y])); }
    if (phase === 'cancel') return this.cancel();
    if (this.touch && !names.length && (phase !== 'move' || this.buttons)) {
      if (phase === 'move' && x === this.at?.[0] && y === this.at[1]) return this.stay(x, y);
      this.buttons = phase === 'up' ? 0 : 1;
      return this.finger({ down: 'touchStart', move: 'touchMove', up: 'touchEnd' }[phase], x, y);
    }
    if (phase === 'down') this.buttons = right ? 2 : 1;
    if (phase === 'up') this.buttons = 0;
    const type = { down: 'mousePressed', up: 'mouseReleased', move: 'mouseMoved' }[phase];
    return this.mouse(type, x, y, modifiers, phase === 'move' && !this.buttons ? { button: 'none' } : right ? { button: 'right' } : {});
  }

  wheel([x, y, deltaY, across = 0]) {
    const unit = (device) => Math.round(device * pointerUnit);
    return this.page(`inject(${JSON.stringify({ pointer: [pointerPhase.scroll, mousePointer, unit(x), unit(y), unit(across), unit(deltaY), 0, 0] })})`);
  }

  cancel() {
    return this.page(`inject(${JSON.stringify({ pointer: [pointerPhase.cancel, 0, 0, 0, 0, 0, 0, 0] })})`);
  }

  leave() {
    return this.touch || this.buttons ? this.cancel() : this.mouse('mouseMoved', this.width + 1, 1, [], { button: 'none' });
  }

  async tap() {
    const [x, y] = this.native.taps[this.taps++] ?? [];
    if (x === undefined) throw new Error('tap: the native runner made no such press');
    const [cssX, cssY] = this.css(x / pointerUnit, y / pointerUnit);
    await this.press();
    // the native runner draws before a press, and a held clock draws nothing by itself
    await this.page('frame()');
    this.buttons = 1;
    await (this.touch ? this.finger('touchStart', cssX, cssY) : this.mouse('mousePressed', cssX, cssY));
    await sleep(stepMicroseconds / 1000);
    this.buttons = 0;
    await (this.touch ? this.finger('touchEnd', cssX, cssY) : this.mouse('mouseReleased', cssX, cssY));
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
    return this.mirror(node, `(element) => {
      const key = ${JSON.stringify(key)};
      for (let count = 0; count < ${key ? Math.max(1, argument) : 1}; count++) {
        if (key) element.dispatchEvent(new KeyboardEvent('keydown', { key, bubbles: true, cancelable: true }));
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
    await sleep(200);
  }

  async preferences(value) {
    const { scheme = 'light', contrast = 'normal', motion = 'full', textScale = 100, scroll = 'android' } = value;
    const fields = [table.enums[`scheme_${scheme}`], table.enums[`contrast_${contrast}`], table.enums[`motion_${motion}`], textScale, table.enums[`scroll_${scroll}`]];
    return this.page(`inject(${JSON.stringify({ preferences: fields })})`);
  }

  async expect(value, line) {
    const index = this.checks++;
    const wanted = this.native.digests[index];
    await this.firstFrame(line, wanted);
    const deadline = Date.now() + digestWait;
    // A held clock runs nothing, so a wake-up the core asked for never comes by itself: one that still differs after a
    // second gets one frame at the held clock, as a running clock would have given it (the look a press leaves for one frame).
    let nudge = this.heldFrom !== undefined ? Date.now() + 1000 : Infinity;
    let digest = await this.page('digest()');
    while (digest !== wanted && Date.now() < deadline) {
      if (Date.now() >= nudge) {
        nudge = Infinity;
        await this.page('frame()');
      }
      await sleep(25);
      digest = await this.page('digest()');
    }
    if (digest !== wanted) this.fail(`line ${line}: digest ${digest}, native ${wanted}`);
    await this.keyboardFollows(line);
    const mirror = await this.page('a11y()');
    if (mirror.wrong.length) this.fail(`line ${line}: ${mirror.wrong.length} of ${mirror.nodes} accessibility boxes off their nodes, first ${JSON.stringify(mirror.wrong[0])}`);
    if (mirror.roled.length) this.fail(`line ${line}: ${mirror.roled.length} of ${mirror.nodes} accessibility elements not in their node's role, first ${JSON.stringify(mirror.roled[0])}`);
    await this.openedAre(value.opened ?? [], line);
    const expected = value.actions ?? [];
    const actionsBy = Date.now() + digestWait;
    let sent = await this.sent();
    while (sent.length - this.seen < expected.length && Date.now() < actionsBy) {
      await sleep(25);
      sent = await this.sent();
    }
    const fresh = sent.slice(this.seen);
    this.seen = sent.length;
    if (fresh.length !== expected.length || !expected.every((action, at) => subset(action, fresh[at]))) {
      this.fail(`line ${line}: actions ${JSON.stringify(fresh)}, expected ${JSON.stringify(expected)}`);
    }
    const stale = fresh.find((action) => !(Math.abs(Date.parse(action.timestamp) - (this.wall ?? Date.now())) < dayMilliseconds));
    if (stale) this.fail(`line ${line}: action timestamp ${stale.timestamp} is not the wall clock (the frame record's wall is Unix ms)`);
    await this.multilineFollows(value.a11y ?? {}, line);
    await this.attributesFollow(value.a11y ?? {}, line);
    await this.textsFollow(value.a11y ?? {}, line);
    await this.boxesFollow(value.a11y ?? {}, line);
    if (value.keyboard !== undefined) await this.keyboardIs(value.keyboard, line);
    if (value.cursor) await this.cursorFollows(cssCursor[cursors.indexOf(value.cursor)], line);
  }

  // WebKit (the nightly pass) has no stub and opens a real tab, which its context refuses the address of.
  async openedAre(addresses, line) {
    if (webkit) return;
    const wanted = addresses.map((address) => [address, '_blank', 'noopener,noreferrer']);
    const all = () => evaluate(this.session, 'window.liveOpened');
    await until(this.session, `window.liveOpened.length >= ${this.opened + wanted.length}`, wanted.length ? digestWait : 1, 'the opened tabs').catch(() => false);
    const fresh = (await all()).slice(this.opened);
    this.opened += fresh.length;
    if (JSON.stringify(fresh) !== JSON.stringify(wanted)) this.fail(`line ${line}: opened ${JSON.stringify(fresh)}, expected ${JSON.stringify(wanted)}`);
  }

  async boxesFollow(nodes, line) {
    const wanted = Object.values(nodes).filter((node) => node.box && node.name).map(({ name, box }) => [name, box]);
    if (!wanted.length) return;
    const query = `(wanted => { const canvas = document.getElementById('screen').getBoundingClientRect();
      const boxes = [...document.querySelectorAll('[data-jui-a11y] *')].map((box) => [box.getAttribute('aria-label') || box.textContent, box.getBoundingClientRect()]);
      return wanted.filter(([name, [x, y, width, height]]) => !boxes.some(([text, box]) => text === name && Math.abs(box.left - canvas.left - x) <= 1
        && Math.abs(box.top - canvas.top - y) <= 1 && Math.abs(box.width - width) <= 1 && Math.abs(box.height - height) <= 1)); })(${JSON.stringify(wanted)})`;
    const holds = await until(this.session, `${query}.length === 0`, digestWait, 'a11y boxes').catch(() => false);
    if (!holds) this.fail(`line ${line}: no mirror element named so has the box ${JSON.stringify(await evaluate(this.session, query))}`);
  }

  async keyboardIs(wanted, line) {
    await this.settle();
    const { keyboard, inputMode } = await this.page('focus()');
    const up = !keyboard ? 'none' : inputMode === 'decimal' ? 'number' : 'text';
    if (up !== wanted) this.failures.push(`line ${line}: the keyboard is ${up}, expected ${wanted}`);
  }

  async cursorFollows(wanted, line) {
    const query = 'document.getElementById("screen").style.cursor || "default"';
    const holds = await until(this.session, `${query} === "${wanted}"`, digestWait, 'the cursor').catch(() => false);
    if (!holds) this.fail(`line ${line}: the canvas has the cursor ${await evaluate(this.session, query)}, expected ${wanted}`);
  }

  async textsFollow(nodes, line) {
    const wanted = Object.values(nodes).flatMap((node) => ['name', 'value', 'description'].filter((key) => node[key]).map((key) => [key, node[key]]));
    if (!wanted.length) return;
    const own = "(box) => [...box.childNodes].filter((child) => child.nodeType === 3).map((child) => child.data).join('')";
    const read = '{ name: (box) => [box.getAttribute("aria-label"), box.getAttribute("role") === "textbox" ? null : box.textContent, own(box)], '
      + 'value: (box) => [box.getAttribute("aria-valuetext"), box.getAttribute("role") === "textbox" ? box.textContent : null], description: (box) => [box.getAttribute("aria-description")] }';
    const query = `((wanted, read) => { const boxes = [...document.querySelectorAll('[data-jui-a11y] *')];
      return wanted.filter(([key, text]) => !boxes.some((box) => read[key](box).includes(text))); })(${JSON.stringify(wanted)}, ((own) => (${read}))(${own}))`;
    const holds = await until(this.session, `${query}.length === 0`, digestWait, 'a11y texts').catch(() => false);
    if (!holds) this.fail(`line ${line}: no mirror element carries ${JSON.stringify(await evaluate(this.session, query))}`);
  }

  async attributesFollow(nodes, line) {
    const marks = [['busy', 'aria-busy', 'true'], ['readOnly', 'aria-readonly', 'true'], ['protected', 'aria-roledescription', 'protected text']];
    for (const [flag, attribute, text] of marks) {
      const wanted = Object.values(nodes).filter((node) => node.flags?.[flag]).length;
      if (!wanted) continue;
      const query = `document.querySelectorAll('[${attribute}="${text}"]').length`;
      const holds = await until(this.session, `${query} >= ${wanted}`, digestWait, attribute).catch(() => false);
      if (!holds) this.fail(`line ${line}: ${await evaluate(this.session, query)} elements ${attribute}="${text}", expected at least ${wanted}`);
    }
  }

  async multilineFollows(nodes, line) {
    const flags = Object.values(nodes).map((node) => node.flags?.multiline).filter((flag) => flag !== undefined);
    if (!flags.length) return;
    const many = flags.filter(Boolean).length;
    const one = flags.length - many;
    const count = (multiline) => `[...document.querySelectorAll('[role="textbox"]')].filter((box) => (box.getAttribute('aria-multiline') === 'true') === ${multiline}).length`;
    const query = `[${count(true)}, ${count(false)}]`;
    const holds = await until(this.session, `(([m, o]) => m >= ${many} && o >= ${one})(${query})`, digestWait, 'aria-multiline').catch(() => false);
    if (!holds) this.fail(`line ${line}: [multi-line, one-line] textboxes ${JSON.stringify(await evaluate(this.session, query))}, expected at least [${many}, ${one}]`);
  }


  // A page that lost the front (a scenario opened a tab) draws no frames: what follows would fail as a picture that never settles. It
  // counts as a hang: red at once, and the next scenario gets a new browser.
  async inFront(line) {
    if (await evaluate(this.session, 'document.hidden')) throw Object.assign(new Error(`the page went hidden at line ${line}`), { hung: true });
  }

  // The digest of a page that has drawn no frame yet is that of an empty list: a comparison then would read as a wrong picture.
  async firstFrame(line, wanted) {
    if (wanted === nothingDrawn) return;
    const deadline = Date.now() + firstFrameWait;
    let digest = await this.page('digest()');
    while (digest === nothingDrawn && Date.now() < deadline) {
      await sleep(25);
      digest = await this.page('digest()');
    }
    if (digest === nothingDrawn) throw new NothingDrawn(`${line ? `line ${line}: ` : ''}nothing drawn in ${firstFrameWait / 1000} s, so there is no picture to compare`);
  }

  async settle() {
    const deadline = Date.now() + digestWait;
    let [last, same] = [await this.page('digest()'), 0];
    while (same < settleReads && Date.now() < deadline) {
      await sleep(25);
      const digest = await this.page('digest()');
      same = digest === last && !(await this.page('busy()')) ? same + 1 : 0;
      last = digest;
    }
  }

  async focusNow() {
    const focus = await this.page('focus()');
    const onMirror = this.mirrored && await evaluate(this.session, "Boolean(document.activeElement?.closest('[data-jui-a11y]'))");
    return { ...focus, onMirror };
  }

  async keyboardFollows(line, counted = true) {
    if (!counted) await this.settle();
    const deadline = Date.now() + digestWait;
    const wanted = (focus) => focus.editing && !(focus.flags & ownKeysEdit);
    const agrees = (focus) => wanted(focus) === focus.keyboard && (focus.editing === focus.textarea || focus.onMirror);
    let focus = await this.focusNow();
    while (!agrees(focus) && Date.now() < deadline) {
      await sleep(25);
      focus = await this.focusNow();
    }
    this.scroll ??= focus.scroll;
    this.edited += counted && focus.textarea ? 1 : 0;
    const problems = [
      focus.keyboard !== wanted(focus) && `the keyboard is ${focus.keyboard ? 'up' : 'down'} while ${!focus.editing ? 'nothing edits' : wanted(focus) ? 'a text field edits' : 'a component with its own keys edits'}`,
      focus.textarea !== focus.editing && !focus.onMirror && `the hidden textarea ${focus.textarea ? 'has' : 'lacks'} focus`,
      String(focus.scroll) !== String(this.scroll) && `the page scrolled to ${focus.scroll}`,
      ...(focus.editing && focus.textarea ? editProblems(focus) : []),
    ].filter(Boolean);
    if (problems.length) this.fail(`line ${line}: ${problems.join('; ')}`);
  }

  // A held clock draws nothing by itself, so the picture is asked for.
  async nextPicture(held) {
    if (held) await this.page('frame()');
    await sleep(25);
    return this.page('digest()');
  }

  async messages(file, line) {
    const held = !this.timed && this.underPress();
    const before = await this.page('digest()');
    await this.page(`messages(${JSON.stringify(file)})`);
    if (before === nothingDrawn) await this.firstFrame(line, this.native.digests[this.checks]);
    const changedBy = Date.now() + settleWait;
    let digest = await this.page('digest()');
    while (digest === before && Date.now() < changedBy) digest = await this.nextPicture(held);
    for (let same = 0; same < settleReads && Date.now() < changedBy + settleWait; ) {
      const next = await this.nextPicture(held);
      same = next === digest && !(await this.page('busy()')) ? same + 1 : 0;
      digest = next;
    }
  }

  async sent() {
    return (await this.page('actions()')).flatMap((json) => json.split('\n').filter(Boolean).map((text) => JSON.parse(text).action).filter(Boolean));
  }

  async loadPackages(line) {
    if (!(await this.page('packages()'))) this.fail(`line ${line}: no catalog waited for the late load`);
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

function editProblems({ field, caret, visible, flags, inputMode, type, autocomplete }) {
  const [left, top, width, height] = visible;
  const inside = field[0] >= left - slack && field[1] >= top - slack && field[0] + field[2] <= left + width + slack && field[1] + field[3] <= top + height + slack;
  const mode = flags & ownKeysEdit ? 'none' : flags & numberEdit ? 'decimal' : 'text';
  const [wantedType, wantedFill] = flags & maskedEdit ? ['password', 'one-time-code'] : ['textarea', 'off'];
  const row = caret && Math.min(caret[1], top + height - field[3]);
  return [
    (!caret || Math.abs(field[1] - row) > slack || Math.abs(field[3] - Math.max(1, caret[3])) > slack || field[0] > caret[0] + slack
      || field[0] + field[2] < caret[0] + Math.max(1, caret[2]) - slack) && `the textarea at ${field} is not on the caret at ${caret}`,
    !inside && `the textarea at ${field} lies outside the visual viewport ${visible}`,
    inputMode !== mode && `inputMode ${inputMode}, not ${mode}`,
    type !== wantedType && `the element that takes the keys is a ${type}, not a ${wantedType}`,
    autocomplete !== wantedFill && `autocomplete ${autocomplete}, not ${wantedFill}`,
  ];
}

const traceEvents = `for (const type of ['pointerdown', 'pointermove', 'pointerup', 'pointercancel']) document.getElementById('screen')
  .addEventListener(type, (event) => console.log('trace', type, event.pointerType, event.offsetX, event.offsetY, event.buttons, event.timeStamp.toFixed(1)))`;

async function trace(live, step, name) {
  const { session } = live;
  if (process.env.LIVE_TRACE) {
    const events = consoleLines(session).filter((text) => text.includes('trace')).join(' | ');
    console.log(`  line ${step.line ?? '-'} ${JSON.stringify(step).slice(0, 80)} digest ${await live.page('digest()')} ${events}`);
    session.events.length = 0;
  }
  if (process.env.LIVE_SHOT && step.line === Number(process.env.LIVE_SHOT)) {
    const shot = await session.send('Page.captureScreenshot', { format: 'png' });
    writeFileSync(join(stage, 'live', name, 'shot.png'), Buffer.from(shot.result.data, 'base64'));
  }
}

function ringOf(bytes) {
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const header = { magic: view.getUint32(0, true), build: view.getBigUint64(8, true), dropped: view.getUint32(ring.droppedAt, true), fonts: [] };
  for (let slot = 0; slot < ring.fontSlots; slot++) header.fonts.push(view.getBigUint64(ring.fontsAt + slot * 8, true));
  const frames = [];
  let offset = ring.headerBytes;
  while (offset + 8 <= bytes.length) {
    const [kind, length] = [view.getUint32(offset, true), view.getUint32(offset + 4, true)];
    if (offset + 8 + length > bytes.length) break;
    if (kind === ring.frame) frames.push(view.getBigUint64(offset + 8, true).toString(16).padStart(16, '0'));
    offset += 8 + Math.ceil(length / 8) * 8;
  }
  return { ...header, frames, whole: offset === bytes.length };
}

async function checkRing(live, server, name) {
  const answer = await live.page('upload()');
  const body = server.posts.get(`/plain/live/${name}/replay-sink`);
  if (!answer.uploaded || !body || body.length !== answer.bytes) {
    live.fail(`replay upload: ${JSON.stringify(answer)}, ${body ? body.length : 'no'} bytes arrived`);
    return;
  }
  const [web, native] = [ringOf(body), ringOf(live.native.log)];
  const fonts = (header) => header.fonts.filter((digest) => digest !== 0n).map(String).sort().join();
  const last = await live.page('digest()');
  const rest = await restBegins(live);
  const problems = [
    web.magic !== ring.magic && 'magic', !web.whole && 'entries run past the end', web.build !== native.build && 'build differs from native',
    fonts(web) !== fonts(native) && 'font digests differ from native', web.frames.at(-1) !== last && `last frame ${web.frames.at(-1)} is not ${last}`,
    web.dropped === 0 && live.native.digests.some((digest) => !web.frames.includes(digest)) && 'a checked frame is not in the ring',
  ].filter(Boolean);
  if (problems.length) live.fail(`replay ring: ${problems.join(', ')}`);
  else if (web.dropped === 0 && !sessionGap(live)) sessionToScenario(live, body, name);
  return rest;
}

// At rest nothing runs (#1089): the browser rests while the native tools read its ring, so the second look costs little. A scenario that
// holds the clock gets the 20 s of the native check at once.
const restClock = 20000000;
const restLeast = 250;
const wakesOf = ({ native }) => native.rest.next !== null || native.rest.resting.turns > 0;

async function restBegins(live) {
  if (live.heldFrom !== undefined) {
    await live.page(`hold(${(live.clock - live.heldFrom + restClock) / 1000})`);
    await live.page('frame()');
  }
  return comeToRest(live.session, { wakes: wakesOf(live) });
}

async function restHolds(live, rest) {
  if (!rest) return live.fail('at rest: not judged, the replay ring did not arrive');
  for (const problem of await stayAtRest(live.session, rest, { wakes: wakesOf(live), least: restLeast })) live.fail(`at rest: ${problem}`);
  live.rested = true;
  return undefined;
}

function sessionGap(live) {
  const header = readScenario(live.path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  return header.variants?.['cadence.every'] ?? null;
}

function sessionToScenario(live, body, name) {
  const folder = join(stage, 'live', name);
  const read = (file) => readFileSync(join(folder, file), 'utf8').split('\n').filter(Boolean).map((line) => JSON.parse(line));
  const messages = live.steps.filter((step) => step.messages).flatMap((step) => read(step.messages));
  const { theme, mode, density } = liveTheme(live.path);
  const matrix = `${theme}-${mode}-${density}`;
  const bytes = new Uint8Array(Buffer.concat([body, Buffer.from(JSON.stringify({ version: 'live', screen: name, matrix, device: 'desktop' }))]));
  writeFileSync(join(folder, 'session.bin'), bytes);
  const { gaps, frames } = convertSession(table, bytes, { messages, matrix, ids: themeIds(liveTheme(live.path)), runner, out: join(folder, 'from_replay') });
  if (gaps.length) live.fail(`session to scenario (#278): replay gap at ${gaps[0]}; ${gaps.length} of ${frames} frames differ`);
  ringInvariants(live, name);
}

function ringInvariants(live, name) {
  if (!ringCheck) {
    live.fail('RING_CHECK: the ring_check binary is not set');
    return;
  }
  const folder = join(stage, 'live', name);
  const entries = readScenario(live.path);
  const header = entries.find((entry) => entry.value.scenario)?.value.scenario ?? {};
  const { failures } = replayRing({
    table, ringCheck, session: join(folder, 'session.bin'), compiled: compileScenario(table, entries, createAgent), header,
    out: join(folder, 'ring_check'), ids: themeIds(liveTheme(live.path)), options: live.touch && !live.mixed ? ringOptions.touch : 0,
    nativeFindings: readFindings(join(folder, 'native')),
  });
  for (const failure of failures) live.fail(`native invariants over the browser ring (#276): ${failure}`);
}

// A red CI job uploads this folder (.github/workflows/ci.yml): per failed scenario the plan, its messages, the browser's ring
// (session.bin), the picture at the end, the console and the failures.
const failedRoot = join(stage, '..', 'failed');

async function picture(session, name) {
  const shot = await session.send('Page.captureScreenshot', { format: 'png' }).catch(() => null);
  if (shot?.result) writeFileSync(join(stage, 'live', name, 'failed.png'), Buffer.from(shot.result.data, 'base64'));
}

function keep(name, mode, failures, lines) {
  const folder = join(failedRoot, `${name}-${mode}`);
  cpSync(join(stage, 'live', name), folder, { recursive: true });
  writeFileSync(join(folder, 'failures.txt'), `${failures.join('\n')}\n`);
  writeFileSync(join(folder, 'console.txt'), `${lines.join('\n')}\n`);
}

const modeOf = (touch) => `${browserName}-${touch ? 'touch' : 'mouse'}${webgl ? '-webgl2' : ''}`.toLowerCase().replaceAll(' ', '-');

let running = null;

const page = watchedPage(root, stage, 'scenario.html');

async function runOne(session, server, path) {
  const name = basename(path, '.jsonl');
  mkdirSync(join(stage, 'live', name), { recursive: true });
  const native = nativeRun(name, path);
  const steps = planOf(name, path);
  const live = new Live(session, native, name);
  running = live;
  if (timedSteps(steps)) Object.assign(live, { timed: true, heldFrom: 0 });
  const header = readScenario(path).find((entry) => entry.value.scenario)?.value.scenario ?? {};
  live.phone = header.device === 'phone';
  if (live.phone || header.pointer === 'touch') live.touch = true;
  await session.send('Page.navigate', { url: 'about:blank' });
  await live.viewport(steps.find((step) => step.viewport)?.viewport ?? [480, 640]);
  await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/${page}?plan=live/${name}/plan.json` });
  await until(session, 'window.runner ? "x" : null', 20000, 'scenario page');
  const opened = await evaluate(session, 'window.runner.then((runner) => runner.error || "")');
  if (opened) throw new Error(opened);
  const adapter = await live.page('adapter()');
  const backend = webkit ? adapter.vendor === 'webgl2' : webgl === (adapter.vendor === 'webgl2') && /swiftshader/i.test(adapter.architecture);
  if (!backend) live.fail(`backend ${JSON.stringify(adapter)}`);
  await evaluate(session, 'document.getElementById("screen").focus()');
  if (process.env.LIVE_TRACE) await evaluate(session, traceEvents);
  await live.preferences({});
  const first = steps.find((step) => step.viewport);
  for (const step of steps.filter((item) => item !== first)) {
    await live.step(step);
    if (!step.expect && !step.messages && step.frame === undefined) await live.keyboardFollows(step.line, false);
    await trace(live, step, name);
  }
  await live.inFront(steps.at(-1)?.line);
  await live.letGo();
  Object.assign(live, { steps, path });
  await restHolds(live, await checkRing(live, server, name));
  const errors = await live.page('errors()');
  if (errors.length) live.fail(`the driver reported ${JSON.stringify(errors)}`);
  await live.page('quiet()');
  if (live.failures.length) await picture(session, name);
  await live.release();
  await session.send('Page.navigate', { url: 'about:blank' });
  const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log') && !offsite.test(line));
  if (lines.length) live.fail(`console: ${lines.join(' | ')}`);
  const tolerated = webgl ? consoleEvents(session).filter((line) => sharedImageWarnings.test(line)).length : 0;
  if (live.failures.length) keep(name, modeOf(live.touch), live.failures, consoleEvents(session));
  session.events.length = 0;
  return { ...summaryOf(live), tolerated };
}

// scenario (below scenarios/, without .jsonl) to the reason and issue, for the lines that name this pass. A pass written
// `sometimes:PASS` names a difference that comes and goes: such a run is played and may pass or fail, and says which.
function excluded() {
  const lines = readFileSync(join(root, 'platform/web/tests/live_excluded.tsv'), 'utf8').split('\n').slice(1).filter(Boolean);
  const found = lines.map((line) => line.split('\t')).map(([scenario, passes, issue, reason]) => {
    const named = passes.split(',');
    const sometimes = named.includes(`sometimes:${passName}`);
    return sometimes || passes === 'all' || named.includes(passName) ? [scenario, { why: `${issue}: ${reason}`, sometimes }] : null;
  });
  return new Map(found.filter(Boolean));
}

async function within(limit, name, run) {
  let timer;
  const late = new Promise((resolve, reject) => {
    timer = setTimeout(() => reject(Object.assign(new Error(`hung: no end after ${limit / 1000} s, at line ${running?.name === name ? running.line ?? '-' : '-'}`), { hung: true })), limit);
  });
  run.catch(() => {});
  return Promise.race([run, late]).finally(() => clearTimeout(timer));
}

// The job summary of a CI run, when there is one.
function summarize(head, lines) {
  console.log(head);
  if (process.env.GITHUB_STEP_SUMMARY) appendFileSync(process.env.GITHUB_STEP_SUMMARY, `${[head, ...lines.map((line) => `- ${line}`)].join('\n')}\n`);
}

async function main() {
  Object.assign(process.env, webFontGap.native);
  const fontFailures = stagedFontFailures(root, stage);
  for (const failure of fontFailures) console.log(`FAIL ${failureLine('web fonts', touch, 0, 0, failure)}`);
  const server = await serve(stage);
  const open = async () => {
    const browser = await (webkit ? launchWebkit() : launch(profile, icd));
    await browser.session.send('Page.addScriptToEvaluateOnNewDocument', { source: stubOpen });
    return browser;
  };
  let { chrome, session } = await open();
  const excuses = excluded();
  let known = 0;
  const varying = { passed: 0, failed: 0 };
  let failed = fontFailures.length;
  let ran = 0;
  let taken = 0;
  let rested = 0;
  let empty = 0;
  // players side by side share the list: whoever makes the folder of an entry plays it
  const queue = process.env.LIVE_QUEUE;
  const take = (index) => {
    if (!queue) return true;
    try {
      mkdirSync(join(queue, String(index)));
      return true;
    } catch (error) {
      if (error.code !== 'EEXIST') throw error;
      return false;
    }
  };
  const flaky = [];
  try {
    // One run of one scenario in a new page; a hung one leaves a new browser behind.
    const play = async (path) => {
      let outcome;
      try {
        outcome = await within(scenarioLimit, basename(path, '.jsonl'), runOne(session, server, path));
      } catch (error) {
        const hung = Boolean(error.hung);
        const nothing = error instanceof NothingDrawn;
        const failure = nothing || hung ? error.message : String(error.stack || error);
        const name = basename(path, '.jsonl');
        const live = running?.name === name ? running : new Live(null, null, name);
        live.fail(failure);
        if (!hung) await live.release().catch(() => {});
        if (!(error instanceof Unsupported)) {
          if (!hung) await picture(session, name);
          keep(name, modeOf(Boolean(process.env.LIVE_TOUCH)), live.failures, consoleEvents(session));
        }
        outcome = { ...summaryOf(live), hung, thrown: true, nothing, skipped: error instanceof Unsupported && error.message };
        if (hung) {
          chrome.kill('SIGKILL');
          await sleep(1000);
          ({ chrome, session } = await open());
        }
      }
      return outcome;
    };
    for (const [index, path] of paths.entries()) {
      if (!take(index)) continue;
      taken += 1;
      const excuse = excuses.get(relative(join(root, 'scenarios'), path).replace(/\.jsonl$/, ''));
      const sometimes = excuse?.sometimes === true;
      const started = Date.now();
      let outcome = await play(path);
      let once = null;
      // A run that fails by chance must not turn the job red: it is played twice more, and red when either of them fails. What
      // passed both is named in the job summary and its first failure kept. A hang is red at once.
      if (process.env.LIVE_RETRY !== '0' && outcome.failures.length && !outcome.skipped && !outcome.hung && excuse === undefined) {
        const first = outcome;
        // the first run's pictures stay: a later failure is kept beside them, not over them
        const kept = join(failedRoot, `${basename(path, '.jsonl')}-${modeOf(first.touch)}`);
        const aside = `${kept}-first`;
        rmSync(aside, { recursive: true, force: true });
        if (existsSync(kept)) renameSync(kept, aside);
        const reruns = [await play(path), await play(path)];
        const bad = reruns.find((run) => run.failures.length);
        outcome = bad ?? reruns[1];
        if (!bad) once = first;
        // for the nightly, which repeats what is listed (flaky.sh)
        const listed = relative(join(root, 'scenarios'), path).replace(/\.jsonl$/, '');
        const browser = webkit ? 'webkit' : webgl ? 'webgl' : 'chrome';
        const wrong = /digest ([0-9a-f]{16}), native/.exec(first.failures[0])?.[1] ?? '-';
        if (!bad) appendFileSync(join(dirname(failedRoot), 'flaky.tsv'), `${listed}\t${browser}\t${process.env.LIVE_TOUCH ? 1 : 0}\t${wrong}\n`);
      }
      // what the shards are dealt out by (live_seconds.tsv)
      console.log(`time: ${relative(join(root, 'scenarios'), path).replace(/\.jsonl$/, '')} ${((Date.now() - started) / 1000).toFixed(1)} s`);
      if (outcome.skipped) {
        console.log(`skip live scenario ${outcome.name} in ${browserName}: ${outcome.skipped}`);
        continue;
      }
      ran += 1;
      rested += outcome.rested ? 1 : 0;
      const { hung = false, thrown = false } = outcome;
      // No line excuses a hang. A `sometimes:` line excuses a difference only: a run that throws is red.
      const broke = hung || (sometimes && thrown);
      const still = excuse !== undefined && outcome.failures.length > 0 && !broke;
      known += still && !sometimes ? 1 : 0;
      if (sometimes && !broke) varying[outcome.failures.length ? 'failed' : 'passed'] += 1;
      if (still) rmSync(join(failedRoot, `${basename(path, '.jsonl')}-${modeOf(outcome.touch)}`), { recursive: true, force: true });
      failed += broke || (!still && !sometimes && (outcome.failures.length || excuse !== undefined)) ? 1 : 0;
      const summary = `${outcome.failures.length ? 'FAIL' : 'ok  '} live scenario ${outcome.name} in ${browserName}${outcome.touch ? ' by touch' : ''}${webgl ? ' on WebGL2' : ''} (${outcome.checks} checks, ${outcome.edited} with the textarea focused)`;
      const failedAt = outcome.firstFailed ? `first failing check ${outcome.firstFailed}` : 'failed before the first check';
      if (broke) console.log(`${summary.replace(/^ok  /, 'FAIL')}, mode ${modeLabel(outcome.touch)}, ${failedAt}`);
      else if (sometimes) console.log(`ok   live scenario ${outcome.name} in ${browserName}: excluded, fails sometimes (${excuse.why}); ${still ? `failed this time, ${failedAt}` : 'passed this time'}`);
      else if (still) console.log(`ok   live scenario ${outcome.name} in ${browserName}: excluded, still fails (${excuse.why}); ${failedAt}`);
      else if (excuse !== undefined) console.log(`FAIL live scenario ${outcome.name} in ${browserName} passes now: take ${passName} out of its line in platform/web/tests/live_excluded.tsv (${excuse.why})`);
      else console.log(outcome.failures.length ? `${summary}, mode ${modeLabel(outcome.touch)}, ${failedAt}` : summary);
      if (outcome.tolerated) console.log(`  note: ${outcome.tolerated} Chrome shared-image warnings tolerated`);
      for (const failure of still ? outcome.failures.slice(0, 1) : outcome.failures) console.log(`  ${still ? 'excluded: ' : ''}${failure}`);
      if (once) {
        const reason = String(once.failures[0]).split('\n')[0].slice(0, 300);
        flaky.push(`sometimes: ${once.name}, check ${once.firstFailed ?? '-'}, ${browserName}${once.touch ? ' by touch' : ''}${webgl ? ' on WebGL2' : ''}: ${reason}`);
        console.log(`  ${flaky.at(-1)} (passed twice after it)`);
      }
      empty = outcome.nothing && !still ? empty + 1 : 0;
      if (empty === nothingDrawnRuns) {
        console.log(`FAIL live scenarios: nothing drawn in ${empty} scenarios, stopped`);
        break;
      }
    }
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  console.log(`at rest: ${rested} of the ${ran} that ran were judged after their last line`);
  console.log(`live scenarios: ${ran} of ${queue ? taken : paths.length} ran in ${browserName}, ${known} of them excluded by live_excluded.tsv and still failing; of the ones that fail sometimes, ${varying.passed} passed and ${varying.failed} failed`);
  // a player that came when the others had taken everything ran nothing, and that is no failure
  const none = !ran && (!queue || taken > 0);
  if (none) console.log('FAIL live scenarios: none ran');
  summarize(`live scenarios in ${browserName}${process.env.LIVE_TOUCH ? ' by touch' : ''}${webgl ? ' on WebGL2' : ''}: ${flaky.length} of ${ran} failed once and passed twice after`, flaky);
  process.exit(failed || none ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
