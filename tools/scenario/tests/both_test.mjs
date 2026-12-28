// RUNNER=... node tools/scenario/tests/both_test.mjs OUT: explore/both.mjs (both_at_once, #1222, #1280) on a core that is wrong on purpose.
// The page as it is passes. A press that is judged on a picture nobody saw presses the control the text pushed there; a page that stops when
// text comes glides no further; a letter that is lost after the agent's text is missed; and so are another tab after the second action and a page that jumps.
// A List that gets a new item in front is judged item by item: what the new one brings passes, another tab in an old one does not.
// A page with a sorted grid gets the new row in the middle of the window: what is below it stays, and what a finger is on or has tapped does (#1912).
// The row that comes in front of a grid has a key of its own, a number or a text in whatever field `rowKey` names, and the old rows keep theirs.
import { deepStrictEqual, match, strictEqual } from 'node:assert';
import { mkdirSync, writeFileSync } from 'node:fs';
import { basename, join } from 'node:path';
import { Both, changed, fresh } from '../explore/both.mjs';
import { sweep } from '../explore/press.mjs';
import { sdkEnums } from '../explore/reach.mjs';
import { contextOf } from '../explore/twins.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
mkdirSync(out, { recursive: true });
const matrix = 'ant-light-touch';
const context = contextOf(root, { runner: process.env.RUNNER, out, matrix });
const enums = sdkEnums(root);
const surfaceId = 'main';
const rowHeight = 48;
const topPart = 100;
const itemWidth = 78;
const button = (id) => [{ id, component: 'Button', child: `${id}_text`, action: { event: { name: id } } }, { id: `${id}_text`, component: 'Text', text: id }];
const page = (name, top, components, value = { name: 'Ann' }) => {
  const file = join(out, `${name}.jsonl`);
  writeFileSync(file, [
    { scenario: { title: name, matrix: [matrix] } }, { viewport: [320, 400] },
    { version: '1.0', createSurface: { surfaceId, catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
    { version: '1.0', updateDataModel: { surfaceId, value } },
    { version: '1.0', updateComponents: { surfaceId, components: [{ id: 'root', ...top }, ...components] } },
  ].map((line) => `${JSON.stringify(line)}\n`).join(''));
  return file;
};
const list = (...children) => ({ component: 'List', children });
const story = (id, lines) => ({ id, component: 'Text', text: Array(lines).fill('A line of the story.').join('\n') });
const pay = page('pay', list('pay', 'cancel', 'story', 'later', 'rest'), [...['pay', 'cancel', 'later'].flatMap(button), story('story', 12), story('rest', 60)]);
const tabs = page('tabs', list('tabs'), [{ id: 'tabs', component: 'Tabs', tabs: [{ title: 'One', child: 'first' }, { title: 'Two', child: 'second' }, { title: 'Three', child: 'third' }] },
  story('first', 1), story('second', 2), story('third', 3)]);
const items = join(root, 'scenarios/packages/dock_list.jsonl');
const name = page('name', list('name'), [{ id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } }]);

const tableId = 'io.github.simplesoftwareorg.jui.table.v1';
const drinks = (rowKey, keyOf) => page(`drinks_${rowKey}`, { component: 'DataGrid', '@catalogId': tableId, rows: { '@path': '/rows' }, rowKey, children: ['name'] },
  [{ id: 'name', component: 'DataColumn', '@catalogId': tableId, field: 'name', title: 'Drink' }],
  { rows: Array.from({ length: 60 }, (each, index) => ({ [rowKey]: keyOf(index), name: `Rum ${index}` })) });

// Every message is drawn at once, so the press that comes with it finds the new picture.
class Unseen extends Both {
  async play(lines) {
    const at = lines.findIndex(({ pointer }) => pointer?.[0] === 'down');
    if (at < 1 || !lines[at - 1].version) return super.play(lines);
    await super.play([...lines.slice(0, at), this.check]);
    return super.play(lines.slice(at));
  }
}

class Stopped extends Both {
  async flick(shown, surface, text) {
    const pictures = await super.flick(shown, surface, text);
    return text ? pictures.map(() => pictures[0]) : pictures;
  }
}

class LostLetter extends Both {
  async typed(control, shown, between) {
    const run = await super.typed(control, shown, between);
    return run.written.caret === run.before.caret && this.lines.at(-4)?.version ? { ...run, after: run.written } : run;
  }
}

// Nothing comes in front, but the keyboard is one step further.
class Further extends Both {
  async twice(control, shown, first, messages, second) {
    return super.twice(control, shown, messages.length > 0 ? [...first, 'ArrowRight'] : first, [], second);
  }
}

// A new item comes in front of a List, and the one that was pressed opens another tab.
class OtherTab extends Both {
  async twice(control, shown, first, messages, second) {
    return super.twice(control, shown, messages.length > 0 ? [...first, 'ArrowLeft', 'Enter'] : first, messages, second);
  }
}

// The page that is read moves with every message.
class Jumps extends Both {
  travels(pictures) {
    return pictures.length === 2 ? [pictures[1].places.length > 0 ? 7 : 0] : super.travels(pictures);
  }
}

// The row in front takes the key of the first one, so the grid keeps to it and what was read goes down.
class SameKey extends Both {
  rows(surfaceId) {
    const messages = super.rows(surfaceId);
    for (const { updateDataModel: { value } } of messages) value[0].id = value[1].id;
    return messages;
  }
}

// The page keeps its first place when a row comes into the window, so all below the row goes down.
class KeepsTop extends Both {
  async play(lines) {
    const results = await super.play(lines);
    const pressed = this.pressed;
    this.pressed = lines.some(({ pointer }) => pointer);
    if (!lines[0]?.version || !this.loses(pressed)) return results;
    return results.map((result) => this.lost(result));
  }

  lost(result) {
    return { ...result, shifts: result.shifts.map(([across, down]) => [across, down - rowHeight]), places: result.places.map(([slot, item, left, top, ...rest]) => [slot, item, left, top + rowHeight, ...rest]) };
  }

  loses(pressed) {
    return !pressed;
  }
}

// Only what a finger is on or has tapped goes down with it.
class LosesFinger extends KeepsTop {
  loses(pressed) {
    return pressed;
  }
}

// The top of the page stands still, and only what is lower goes down under the finger (#1927).
class LeavesTheTop extends LosesFinger {
  lost(result) {
    const lower = (top) => top >= topPart;
    const shifts = result.shifts.map(([across, down], index) => [across, lower(Number(result.draws[index].split(' ')[2]) - down) ? down - rowHeight : down]);
    return { ...result, shifts, places: result.places.map(([slot, item, left, top, ...rest]) => [slot, item, left, lower(top) ? top + rowHeight : top, ...rest]) };
  }
}

// A List that stands one item on, and its items go on by one more for what a finger is on or has tapped.
class GoesAside extends LosesFinger {
  wheel(control, amount) {
    return [this.at({ scroll: [160, 120, 0, itemWidth] }), ...super.wheel(control, amount)];
  }

  lost(result) {
    return { ...result, shifts: result.shifts.map(([across, down]) => [across - itemWidth, down]), places: result.places.map(([slot, item, left, ...rest]) => [slot, item, left + itemWidth, ...rest]) };
  }
}

// Each sweep has a folder of its own, named after the core and the page.
const judged = (Kind, file) => sweep(context, enums, `${Kind.name}.${basename(file, '.jsonl')}`, file, { matrix }, Kind);
const said = ({ findings, known }) => [...findings, ...known].join('\n');

// The groups are played side by side, for they share nothing but what is read; each to its end, and every one that fails is told.
const groups = {
  async page_and_field() {
    const good = await judged(Both, pay);
    deepStrictEqual(good.findings, []);
    deepStrictEqual([good.pressed, good.glides], [2, 1]);
    match((await judged(Unseen, pay)).findings.join('\n'), /^cancel: press, a finger, front before: another action/m);
    match((await judged(Stopped, pay)).findings.join('\n'), /^root: glide: a page the agent writes into glides 0 px further/m);
    strictEqual((await judged(Both, name)).fields, 1);
    match((await judged(LostLetter, name)).findings.join('\n'), /^name: letters: a text that pushes the field between two letters leaves/m);
    strictEqual(said(await judged(Further, tabs)) === '', false);
    strictEqual(said(await judged(Jumps, pay)) === '', false);
    strictEqual(said(await judged(Both, items)), '');
    match(said(await judged(OtherTab, items)), /^Dock: then, a finger, rows: \["item 0: selected active Alarms",[^\]]*\] instead of \["item 0: selected active Cost",/m);
    deepStrictEqual(fresh([{ id: 0, name: 'Rum', sold: 4 }, { id: 2 }, { id: 1 }]), { id: 3, name: 'new Rum', sold: 4 });
    deepStrictEqual(fresh([{ id: 'a' }, { id: 'new a' }]), { id: 'new new a' });
    deepStrictEqual(fresh([{ code: 7, place: 'x' }], new Set(['code'])), { code: 0, place: 'x' });
    deepStrictEqual(changed({ code: 7, sold: 1 }, new Set(['code'])), { code: 7, sold: 2 });
  },
  async keys_of_rows() {
    const numbered = drinks('id', (index) => index + 1);
    for (const file of [numbered, drinks('code', (index) => 100 + index), drinks('place', (index) => `p${index}`)]) strictEqual(said(await judged(Both, file)), '');
    match(said(await judged(SameKey, numbered)), /^root: held: a finger [^\n]*: new Rum 0 is the first row instead of Rum 0$/m);
  },
  async sorted_grid() {
    // Every drink stands there twice, so only the Button has words that no other line has: the finger goes there.
    const orders = page('orders', { component: 'Column', children: ['grid', 'pay', 'story'] }, [
      { id: 'grid', component: 'DataGrid', '@catalogId': tableId, rows: { '@path': '/rows' }, sort: { '@path': '/sort' }, children: ['name'] },
      { id: 'name', component: 'DataColumn', '@catalogId': tableId, field: 'name', title: 'Drink' }, ...button('pay'), story('story', 40),
    ], { sort: 'name:asc', rows: ['Beer', 'Beer', 'Gin', 'Gin', 'Rum', 'Rum'].map((each, index) => ({ id: index, name: each })) });
    strictEqual(said(await judged(Both, orders)), '');
    const below = 'read: a page scrolled by the wheel, rows: what is below the new entry moves by 48 px';
    strictEqual(said(await judged(KeepsTop, orders)), `grid: ${below}`);
    const finger = ['is on', 'tapped'].map((how) => `read: a finger ${how} "pay" of a page scrolled by the wheel, rows: it moves by 48 px`);
    const held = 'held: a finger is down at the top of the page, rows: what stands there moves by 48 px';
    strictEqual(said(await judged(LosesFinger, orders)), `grid: ${[...finger, held].join('; ')}`);
  },
  async list_on_its_side() {
    // At its very start a List makes room for the new item after a tap, one item on it does not.
    const sides = Array.from({ length: 12 }, (each, index) => `side${index}`);
    const shelf = page('shelf', { component: 'Column', children: ['head', 'sides', 'story'] }, [story('head', 4), { id: 'sides', ...list(...sides), direction: 'horizontal' }, ...sides.flatMap(button), story('story', 40)]);
    const [atStart, further] = [said(await judged(Both, shelf)), said(await judged(GoesAside, shelf))];
    strictEqual(atStart, '');
    strictEqual(further, 'sides: read: a finger is on "side1" of a page scrolled by the wheel, rows: it is gone; read: a finger tapped "side1" of a page scrolled by the wheel, rows: it is gone');
  },
  async top_of_the_page() {
    // At the top of the page too: the first place says nothing about what the finger is on. Without a finger, and after a tap, the List keeps its first
    // item, which is known (#1927).
    const rows = Array.from({ length: 12 }, (each, index) => `row${index}`);
    const pads = page('pads', list('grid', ...rows), [
      { id: 'grid', component: 'DataGrid', '@catalogId': tableId, rows: { '@path': '/rows' }, children: ['name'] },
      { id: 'name', component: 'DataColumn', '@catalogId': tableId, field: 'name', title: 'Drink' }, ...rows.flatMap(button),
    ], { rows: ['Beer', 'Gin'].map((each, index) => ({ id: index, name: each })) });
    deepStrictEqual((await judged(Both, pads)).findings, []);
    const row = ['read: a finger is on "row6" of a page scrolled by the wheel, rows: it moves by 48 px', 'held: a finger is down at the top of the page, rows: "row1" moves by 48 px'];
    deepStrictEqual((await judged(LeavesTheTop, pads)).findings, [`root: ${row.join('; ')}`]);
  },
};
const results = await Promise.allSettled(Object.values(groups).map((play) => play()));
Object.keys(groups).forEach((group, index) => {
  if (results[index].status === 'fulfilled') return;
  console.error(`Error in ${group}:`, results[index].reason);
  process.exitCode = 1;
});
