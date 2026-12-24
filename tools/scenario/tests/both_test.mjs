// RUNNER=... node tools/scenario/tests/both_test.mjs OUT: explore/both.mjs (both_at_once, #1222, #1280) on a core that is wrong on purpose.
// The page as it is passes. A press that is judged on a picture nobody saw presses the control the text pushed there; a page that stops when
// text comes glides no further; a letter that is lost after the agent's text is missed; and so are another tab after the second action and a page that jumps.
// A List that gets a new item in front is judged item by item: what the new one brings passes, another tab in an old one does not.
import { deepStrictEqual, match, strictEqual } from 'node:assert';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { Both } from '../explore/both.mjs';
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
const button = (id) => [{ id, component: 'Button', child: `${id}_text`, action: { event: { name: id } } }, { id: `${id}_text`, component: 'Text', text: id }];
const page = (name, children, components) => {
  const file = join(out, `${name}.jsonl`);
  writeFileSync(file, [
    { scenario: { title: name, matrix: [matrix] } }, { viewport: [320, 400] },
    { version: '1.0', createSurface: { surfaceId, catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
    { version: '1.0', updateDataModel: { surfaceId, value: { name: 'Ann' } } },
    { version: '1.0', updateComponents: { surfaceId, components: [{ id: 'root', component: 'List', children }, ...components] } },
  ].map((line) => `${JSON.stringify(line)}\n`).join(''));
  return file;
};
const story = (id, lines) => ({ id, component: 'Text', text: Array(lines).fill('A line of the story.').join('\n') });
const pay = page('pay', ['pay', 'cancel', 'story', 'later', 'rest'], [...['pay', 'cancel', 'later'].flatMap(button), story('story', 12), story('rest', 60)]);
const tabs = page('tabs', ['tabs'], [{ id: 'tabs', component: 'Tabs', tabs: [{ title: 'One', child: 'first' }, { title: 'Two', child: 'second' }, { title: 'Three', child: 'third' }] },
  story('first', 1), story('second', 2), story('third', 3)]);
const items = join(root, 'scenarios/packages/dock_list.jsonl');
const name = page('name', ['name'], [{ id: 'name', component: 'TextField', label: 'Name', value: { '@path': '/name' } }]);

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

const judged = (Kind, file) => sweep(context, enums, `${Kind.name}`, file, { matrix }, Kind);
const good = await judged(Both, pay);
deepStrictEqual(good.findings, []);
deepStrictEqual([good.pressed, good.glides], [2, 1]);
match((await judged(Unseen, pay)).findings.join('\n'), /^cancel: press, a finger, front before: another action/m);
match((await judged(Stopped, pay)).findings.join('\n'), /^root: glide: a page the agent writes into glides 0 px further/m);
strictEqual((await judged(Both, name)).fields, 1);
match((await judged(LostLetter, name)).findings.join('\n'), /^name: letters: a text that pushes the field between two letters leaves/m);
const said = ({ findings, known }) => [...findings, ...known].join('\n');
strictEqual(said(await judged(Further, tabs)) === '', false);
strictEqual(said(await judged(Jumps, pay)) === '', false);
strictEqual(said(await judged(Both, items)), '');
match(said(await judged(OtherTab, items)), /^Dock: then, a finger, rows: \["item 0: selected active Alarms",[^\]]*\] instead of \["item 0: selected active Cost",/m);
