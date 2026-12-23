// RUNNER=... node tools/scenario/tests/press_test.mjs OUT: explore/press.mjs (hold_acts, tap_stays, #1230) on presses that are wrong on
// purpose. The page as it is passes. A hold whose lift the core never gets fails for the Button and the CheckBox, not for the ContextMenu,
// whose hold opened the menu before the lift; and a control that stands elsewhere after a tap fails.
import { deepStrictEqual, match, strictEqual } from 'node:assert';
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { Press, sweep } from '../explore/press.mjs';
import { sdkEnums } from '../explore/reach.mjs';
import { contextOf } from '../explore/twins.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
mkdirSync(out, { recursive: true });
const matrix = 'ant-light-touch';
const context = contextOf(root, { runner: process.env.RUNNER, out, matrix });
const enums = sdkEnums(root);
const overlay = 'io.github.simplesoftwareorg.jui.overlay.v1';
const surfaceId = 'main';
const file = join(out, 'page.jsonl');
writeFileSync(file, [
  { scenario: { title: 'press', matrix: [matrix] } }, { viewport: [320, 400] },
  { version: '1.0', createSurface: { surfaceId, catalogId: 'https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json' } },
  { version: '1.0', updateDataModel: { surfaceId, value: { agree: false } } },
  { version: '1.0', updateComponents: { surfaceId, components: [
    { id: 'root', component: 'Column', children: ['pay', 'agree', 'more'] },
    { id: 'pay', component: 'Button', child: 'pay_text', action: { event: { name: 'pay' } } },
    { id: 'pay_text', component: 'Text', text: 'Pay' },
    { id: 'agree', component: 'CheckBox', label: 'Agree', value: { '@path': '/agree' } },
    { id: 'more', '@catalogId': overlay, component: 'ContextMenu', children: ['row', 'copy'] },
    { id: 'row', component: 'CheckBox', label: 'Row', value: false },
    { id: 'copy', '@catalogId': overlay, component: 'MenuItem', label: 'Copy', action: { event: { name: 'copy' } } },
  ] } },
].map((line) => `${JSON.stringify(line)}\n`).join(''));

class LostLift extends Press {
  linesOf(control, held) {
    const lines = super.linesOf(control, held);
    return held ? lines.map((line) => (line.pointer?.[0] === 'up' ? { ...line, pointer: ['cancel', ...line.pointer.slice(1)] } : line)) : lines;
  }
}

class Shifted extends Press {
  moved(control, before, after) {
    return super.moved(control, before, { ...after, places: after.places.map(([slot, item, left, top, ...rest]) => [slot, item, left, top + 5, ...rest]) });
  }
}

const judged = (Kind) => sweep(context, enums, Kind.name, file, { matrix }, Kind);
const good = await judged(Press);
deepStrictEqual(good.findings, []);
strictEqual(good.pressed, 3);
const lost = await judged(LostLift);
strictEqual(lost.findings.length, 2, lost.findings.join('\n'));
match(lost.findings[0], /^pay: hold_acts: a press of 700 ms by a finger leaves another action than a tap; hold_acts: .* by a mouse/);
match(lost.findings[1], /^agree: hold_acts: a press of 700 ms by a finger leaves another data/);
match((await judged(Shifted)).findings.join('\n'), /pay: tap_stays: after a tap by a finger it moves by 0, 5 px/);
