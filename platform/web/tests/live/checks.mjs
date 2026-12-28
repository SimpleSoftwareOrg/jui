// What a live scenario expects of the page.
import { readFileSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { setTimeout as sleep } from 'node:timers/promises';
import { cursors } from '../../../../tools/scenario/js/check.mjs';
import { evaluate, until } from '../browser.mjs';
import { ownKeysEdit, dayMilliseconds, settleWait, digestWait, nothingDrawn, firstFrameWait, NothingDrawn, settleReads, cssCursor, webkit, slack, numberEdit, maskedEdit, stage } from './config.mjs';
import { subset } from './report.mjs';
import { LiveInput } from './input.mjs';
import { wrongNamesQuery } from './names.mjs';

// The mirror writes a value that no reader says into the name, after it (a group's into the label, a button's into its text): this is the name alone.
const named = '(box) => { const [role, label, value] = ["role", "aria-label", "aria-valuetext"].map((each) => box.getAttribute(each)); '
  + 'const said = label ?? (role === "textbox" ? null : box.textContent); '
  + 'return !["slider", "progressbar"].includes(role) && value && said?.endsWith(" " + value) ? said.slice(0, -value.length - 1) : said; }';

export class LiveChecks extends LiveInput {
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
    // More than one update holds comes in several, a few frames apart: a row can be there again before the end of its old cells is told (#1677).
    const mirrorBy = Date.now() + digestWait;
    let mirror = await this.page('a11y()');
    while (mirror.wrong.length + mirror.roled.length > 0 && Date.now() < mirrorBy) {
      await sleep(25);
      mirror = await this.page('a11y()');
    }
    if (mirror.wrong.length) this.fail(`line ${line}: ${mirror.wrong.length} of ${mirror.nodes} accessibility boxes off their nodes, first ${JSON.stringify(mirror.wrong[0])}`);
    if (mirror.roled.length) this.fail(`line ${line}: ${mirror.roled.length} of ${mirror.nodes} accessibility elements not in their node's role, first ${JSON.stringify(mirror.roled[0])}`);
    await this.namesHold(line);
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
    if (value.cursor) await this.cursorFollows(cssCursor[cursors.indexOf(this.native.pointed[index])], line);
  }

  // Only Chrome says which name it computed.
  async namesHold(line) {
    if (webkit) return;
    const holds = await until(this.session, `${wrongNamesQuery}.length === 0`, digestWait, 'the names').catch(() => false);
    if (holds) return;
    const wrong = await evaluate(this.session, wrongNamesQuery);
    this.fail(`line ${line}: ${wrong.length} that can be pressed or focused without all of its name in Chrome's tree, first ${JSON.stringify(wrong[0])}`);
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
      const boxes = [...document.querySelectorAll('[data-jui-a11y] *')].map((box) => [(${named})(box) || box.textContent, box.getBoundingClientRect()]);
      return wanted.filter(([name, [x, y, width, height]]) => !boxes.some(([text, box]) => text === name && Math.abs(box.left - canvas.left - x) <= 1
        && Math.abs(box.top - canvas.top - y) <= 1 && Math.abs(box.width - width) <= 1 && Math.abs(box.height - height) <= 1)); })(${JSON.stringify(wanted)})`;
    const holds = await until(this.session, `${query}.length === 0`, digestWait, 'a11y boxes').catch(() => false);
    if (!holds) this.fail(`line ${line}: no mirror element named so has the box ${JSON.stringify(await evaluate(this.session, query))}`);
  }

  async keyboardIs(wanted, line) {
    await this.settle();
    const { keyboard, inputMode } = await this.page('focus()');
    const up = !keyboard ? 'none' : inputMode === 'decimal' ? 'number' : 'text';
    if (up !== wanted) this.fail(`line ${line}: the keyboard is ${up}, expected ${wanted}`);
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
    const read = '{ name: (box) => [(' + named + ')(box), box.getAttribute("role") === "textbox" ? null : box.textContent, own(box)], '
      + 'value: (box) => [box.getAttribute("aria-valuetext"), box.getAttribute("role") === "textbox" ? box.textContent : null], description: (box) => [box.getAttribute("aria-description"), '
      + 'box.matches("[role=listitem][aria-posinset]") ? box.textContent.split(", ").slice(1).join(", ") : null] }';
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

  // By a press the driver gives the keys to the new field's element at once; the core's answer, which says what is edited now, comes a frame
  // or more later (#1917). In between the two belong to different fields, so all that is compared is waited for.
  async keyboardFollows(line, counted = true) {
    if (!counted) await this.settle();
    const deadline = Date.now() + digestWait;
    let focus = await this.focusNow();
    while (focusProblems(focus).length && Date.now() < deadline) {
      await sleep(25);
      focus = await this.focusNow();
    }
    this.scroll ??= focus.scroll;
    this.edited += counted && focus.textarea ? 1 : 0;
    const problems = [...focusProblems(focus), String(focus.scroll) !== String(this.scroll) && `the page scrolled to ${focus.scroll}`].filter(Boolean);
    if (problems.length) this.fail(`line ${line}: ${problems.join('; ')}`);
  }

  // A held clock draws nothing by itself, so the picture is asked for.
  async nextPicture(held) {
    if (held) await this.page('frame()');
    await sleep(25);
    return this.page('digest()');
  }

  // No scenario can know the number of a press, for each page takes a random one: the agent answers with that of the last action this page sent.
  async answersThisPage(file) {
    const path = join(stage, 'live', this.name, file);
    const text = readFileSync(path, 'utf8');
    if (!text.includes('"juiAnswered"')) return;
    const press = (await this.sent()).at(-1)?.metadata?.extensions?.org_simplesoftware_jui_press;
    writeFileSync(path, text.replace(/("juiAnswered":\{"press":")[^"]*/g, `$1${press}`));
  }

  async messages(file, line) {
    await this.answersThisPage(file);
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
}

function focusProblems(focus) {
  const wanted = focus.editing && !(focus.flags & ownKeysEdit);
  return [
    focus.keyboard !== wanted && `the keyboard is ${focus.keyboard ? 'up' : 'down'} while ${!focus.editing ? 'nothing edits' : wanted ? 'a text field edits' : 'a component with its own keys edits'}`,
    focus.textarea !== focus.editing && !focus.onMirror && `the hidden textarea ${focus.textarea ? 'has' : 'lacks'} focus`,
    ...(focus.editing && focus.textarea ? editProblems(focus) : []),
  ].filter(Boolean);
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
