// RUNNER=... node tools/scenario/tests/motion_test.mjs OUT: motion_expected (explore/motion.mjs, #1501) must see every way to be wrong.
// This test plants the motion: `Planted` plays the real runner with reduced motion, so that the core moves nothing by itself, and draws
// every change of what is painted as an animation from the picture on the screen to the new one. A right one passes; then each fault, planted alone, must fail
// with its own message. Last, changed copies of catalogs/motion.tsv: a gap that is cured, a component without a row, a wrong verdict.
import { deepStrictEqual, match, ok } from 'node:assert';
import { mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { check, contextOf } from '../explore/motion.mjs';
import { readWays, shareAt } from '../explore/motion_course.mjs';
import { backOf } from '../explore/motion_pictures.mjs';
import { nameOf, readTable, tableFindings } from '../explore/motion_table.mjs';
import { componentsOf } from '../explore/hover_table.mjs';
import { Stepper } from '../explore/stepper.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
ok(process.env.RUNNER, 'RUNNER: the scenario runner binary');
mkdirSync(out, { recursive: true });
const plantedMs = 200;
const flickerAt = [60, 80];
const lateMs = 40;
const coarseMs = 40;
const colourFields = [10, 11];
const lastNumber = 17;

const mixed = (from, to, share) => Math.round(from + (to - from) * share);

function mixedColour(from, to, share) {
  const [one, other] = [from, to].map((hex) => (hex.endsWith('00') ? null : hex));
  const byte = (hex, at) => Number.parseInt((hex ?? one ?? other ?? '00000000').slice(at, at + 2), 16);
  const alpha = (hex) => Number.parseInt(hex.slice(6, 8), 16);
  const three = [0, 2, 4].map((at) => mixed(byte(one ?? other, at), byte(other ?? one, at), share));
  return [...three, mixed(alpha(from), alpha(to), share)].map((value) => value.toString(16).padStart(2, '0')).join('');
}

const clear = (fields) => fields.map((field, index) => (colourFields.includes(index) ? `${field.slice(0, 6)}00` : field));

function mixedPaint(from, to, share) {
  return to.map((fields, index) => {
    const start = from[index]?.[1] === fields[1] ? from[index] : clear(fields);
    return fields.map((field, at) => (at < 2 || at >= lastNumber + 1 ? field : colourFields.includes(at) ? mixedColour(start[at], field, share) : String(mixed(Number(start[at]), Number(field), share))));
  });
}

// One animation for the whole page. `fault` names what is wrong with it.
class Planted extends Stepper {
  static fault = null;

  async advance(lines) {
    const known = this.checked ?? 0;
    const answer = await super.advance(lines.map((line, index) => (index === 1 ? { preferences: { motion: 'reduced' } } : line)));
    const times = [];
    let time = 0;
    for (const line of lines) {
      if (typeof line.frame === 'number') time = line.time / 1000;
      if (line.expect) times.push(time);
    }
    const reduced = lines[1].preferences.motion === 'reduced';
    answer.results.forEach((result, index) => this.draw(result, times[known + index], reduced));
    this.checked = times.length;
    return { ...answer, result: answer.results.at(-1) };
  }

  shareAt(time) {
    const age = Planted.fault === 'coarse' ? Math.floor((time - this.since) / coarseMs) * coarseMs : time - this.since;
    const share = Math.min(1, age / plantedMs);
    if (Planted.fault === 'backwards' && share > 0.4 && share < 0.7) return share - 0.35;
    return share;
  }

  draw(result, time, reduced) {
    const { fault } = Planted;
    const target = result.paint ?? [];
    const told = { a11y: result.a11y, nodes: result.nodes };
    if (!this.target) Object.assign(this, { target, from: target, shown: target, since: -plantedMs, told });
    if (JSON.stringify(target) !== JSON.stringify(this.target)) {
      Object.assign(this, { from: fault === 'turned' ? this.target : this.shown, target, since: this.last, before: this.told });
    }
    this.last = time;
    this.told = told;
    const instant = reduced && fault !== 'reduced';
    const share = instant ? 1 : this.shareAt(time);
    const running = share < 1;
    const age = time - this.since;
    this.shown = share === 1 ? target : mixedPaint(this.from, target, share);
    if (fault === 'end' && !instant && this.before) this.shown = this.shown.map((fields, index) => fields.map((field, at) => (index === 0 && colourFields.includes(at) ? mixedColour(field, '000000ff', 0.2 * share) : field)));
    result.paint = fault === 'flickers' && age > flickerAt[0] && age < flickerAt[1] ? this.shown.slice(1) : this.shown;
    if (running && fault === 'half') {
      const areas = target.map((fields, index) => (index < this.from.length ? 0 : Number(fields[4]) * Number(fields[5])));
      const largest = areas.indexOf(Math.max(...areas));
      result.paint = this.shown.map((fields, index) => (index === largest ? target[index] : fields));
    }
    if (running && fault === 'words') result.paint = this.shown.map((fields, index) => (index >= this.from.length && fields[1] === '2' ? target[index] : fields));
    if (running && fault !== 'still') result.wake = { after: 0, cause: 'motion' };
    if (!running && !instant && fault === 'asks' && age < 2 * plantedMs) result.wake = { after: 0, cause: 'motion' };
    if (fault === 'late') {
      this.kept = [...(this.kept ?? []), ...result.actions];
      result.actions = age > lateMs ? this.kept.splice(0) : [];
    }
    if (running && fault === 'waits' && this.before) result.nodes = this.before.nodes;
  }
}

const text = readFileSync(join(root, 'catalogs/motion.tsv'), 'utf8');
const table = readTable(text);
const [columns] = text.split('\n', 1).map((line) => line.split('\t'));

function rowWith(name, changes) {
  const [head, ...lines] = text.trim().split('\n');
  const line = lines.map((each) => each.split('\t')).find((fields) => `${fields[1]}.${fields[2]}` === name);
  ok(line, `the table has no row ${name}`);
  return readTable([head, columns.map((column, index) => changes[column] ?? line[index]).join('\t')].join('\n'));
}

const even = ['ant', 'material'].map((look) => ({ look, kind: 'planted', ms: plantedMs, curve: [0, 0, 1, 1] }));
const own = contextOf(root, { runner: process.env.RUNNER, out: join(out, 'own'), player: Planted });
const planted = { ...contextOf(root, { runner: process.env.RUNNER, out: join(out, 'planted'), player: Planted }), ways: even };
const plain = contextOf(root, { runner: process.env.RUNNER, out: join(out, 'plain') });

async function play(context, fault, name, changes) {
  Planted.fault = fault;
  const { findings, seen } = await check(context, rowWith(name, changes), 2);
  return { findings, seen };
}

async function failsWith(context, fault, name, changes, message) {
  const { findings } = await play(context, fault, name, changes);
  ok(findings.length > 0, `${name}: ${fault ?? JSON.stringify(changes)} passes`);
  for (const finding of findings) match(finding, message, `${name}, ${fault ?? JSON.stringify(changes)}`);
}

const moves = (words) => ({ ant: words, material: words, gap: '-' });
const right = [['Button.hovered', 'colour 200'], ['Slider.set', 'place,size 200'], ['Button.hovered_borderless', 'opacity 200 (colour)'], ['Dialog.opened', 'opacity 200 (place,size,colour)']];
for (const [name, words] of right) {
  const { findings, seen } = await play(planted, null, name, moves(words));
  deepStrictEqual(findings, [], `${name}: a right animation fails`);
  ok(seen.every(({ moved, ms }) => moved.length > 0 && ms > 0 && ms <= plantedMs + 32), `${name}: ${JSON.stringify(seen)}`);
}

const slider = ['Slider.set', moves('place,size 200')];
await failsWith(planted, 'flickers', 'Button.hovered', moves('colour 200'), /: flickers: an item of \w+ goes and comes back$/);
await failsWith(planted, 'backwards', ...slider, /: runs backwards: volume: /);
await failsWith(planted, 'coarse', ...slider, /: coarse: \w+ stands still for \d+ ms on its way: fewer than 30 pictures a second$/);
await failsWith({ ...own, themes: ['ant'] }, null, ...slider, /: course: \w+ is 0\.\d+ of its way beside the look's course for 200 ms$/);
await failsWith(planted, 'asks', ...slider, /: asks: it still wants a frame \d+ ms after its end \(motion\)$/);
await failsWith(planted, 'still', ...slider, /: still: it moves on after 16 ms without asking for a frame/);
await failsWith(planted, 'waits', ...slider, /: waits: what can be pressed, the focus or what a screen reader is told is not the end state/);
await failsWith({ ...planted, themes: ['ant'], out: join(out, 'late') }, 'late', 'Button.released', { ...moves('colour 200'), play: 'hover down up*' }, /: waits: the action is sent later than at the first frame$/);
await failsWith(planted, 'half', 'Dialog.opened', moves('opacity 200 (place,size,colour)'), /: jumps: the largest part of ask stands at once, only smaller ones change their opacity$/);
await failsWith(planted, 'words', 'Dialog.opened', moves('opacity 200 (place,size,colour)'), /: jumps: a part of \w+ stands at once, while the panel under it comes in$/);
await failsWith(planted, 'reduced', ...slider, /: reduced: with reduced motion it still moves: /);
await failsWith({ ...planted, themes: ['ant'], ways: [], out: join(out, 'end') }, 'end', 'Button.hovered', { ...moves('colour 200'), play: 'hover*' }, /: end: its last picture is not the one with reduced motion$/);
await failsWith(planted, null, 'List.first_gone', {}, /: (?:moves: though it should not: .*\(entry\)|long: .*the table says 0|runs backwards: entry: )/);
await failsWith(planted, 'turned', ...slider, /turned round half way, it jumps: volume: /);
await failsWith(planted, null, 'Slider.set', moves('place,size 100'), /: long: it ends after \d+ ms, the table says 100$/);
await failsWith(planted, null, 'Slider.set', moves('jumps'), /: (?:moves: though it should not: .*(?:place|size) \(volume\)|long: .*the table says 0)/);
await failsWith(plain, null, ...slider, /: jumps: place and size should move for 200 ms$/);
await failsWith(planted, null, 'Slider.set', { ...moves('place,size 200'), gap: '#1' }, /: fixed: remove gap #1: it does what the row says$/);
await failsWith(plain, null, 'Text.text_changed', { play: 'data:/words=[]*', probe: 'button#pay' }, /: nothing changes: /);
await failsWith(plain, null, 'Text.text_changed', { probe: 'text#other' }, /: not played: the page text has no component other$/);
deepStrictEqual((await play(plain, null, 'Slider.set', { ...moves('place,size 200'), gap: '#1' })).findings, []);

deepStrictEqual([[245, 248, 255], [255, 240, 122], [249, 245, 234, 238], [249, 227, 238], [122, 170, 130, 204]].map(backOf), [0, 0, 4, 11, 40]);

const [standard] = readWays('look\nant\tcolour\t200\t0.645\t0.045\t0.355\t1\n');
deepStrictEqual([0, 50, 100, 200].map((time) => Math.round(shareAt(standard, time) * 100)), [0, 9, 52, 100]);

const components = componentsOf(plain.table.catalogs);
function tableFailsWith(rows, message) {
  const findings = tableFindings(rows, components);
  ok(findings.some((finding) => message.test(finding)), `no finding ${message}: ${findings.join('; ')}`);
}
deepStrictEqual(tableFindings(table, components), []);
const without = (name, changes) => [...table.filter((row) => nameOf(row) !== name), ...rowWith(name, changes)];
tableFailsWith(table.filter((row) => row.component !== 'Keypad'), /^pos\.Keypad: the component has no row/);
tableFailsWith(without('Divider.none', { component: 'Ruler' }), /^Ruler\.none: no component Ruler in the basic catalog: remove its row/);
tableFailsWith(without('Slider.set', { ant: 'slides 200' }), /^Slider\.set: the ant verdict "slides 200" is not/);
tableFailsWith(without('Slider.set', { material: 'none' }), /^Slider\.set: only a component without a state of its own is none/);
tableFailsWith(without('Slider.set', { gap: 'later' }), /^Slider\.set: the gap "later" is not/);
tableFailsWith(without('Slider.set', { play: 'jump*' }), /^Slider\.set: the play "jump\*" has a step this check does not know/);
tableFailsWith(without('Slider.set', { reason: '' }), /^Slider\.set: it gives no reason/);
tableFailsWith([...table, table[0]], /two rows for one change/);
console.log(`motion_test: ${right.length} right animations pass, every planted fault is found`);
