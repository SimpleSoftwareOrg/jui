// RUNNER=... node tools/scenario/tests/hover_test.mjs OUT: hover_expected (explore/hover.mjs, #870) on changed copies of catalogs/hover.tsv.
// The real table is hover.mjs's own run; here every way to be wrong must fail with its message: a component without a row, a row without
// its component, unwanted hover, missing hover, a wrong cursor, parts that react as one, a gap that is fixed, a hint that touch cannot reach, and a probe
// that is not placed, in a gap row too.
import { deepStrictEqual, match, ok } from 'node:assert';
import { mkdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { check, contextOf, sweepScreen } from '../explore/hover.mjs';
import { deadPresses } from '../explore/hover_press.mjs';
import { componentsOf, nameOf, readTable, tableFindings } from '../explore/hover_table.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
mkdirSync(out, { recursive: true });
const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: 'ant-light-comfortable' });
const components = componentsOf(context.table.catalogs);
const [head, ...lines] = readFileSync(join(root, 'catalogs/hover.tsv'), 'utf8').trim().split('\n');
const columns = head.split('\t');

function rowsWith(name, changes) {
  let changed = 0;
  const text = lines.map((line) => {
    const fields = line.split('\t');
    if (`${fields[1]}.${fields[2]}` !== name) return line;
    changed += 1;
    return columns.map((column, index) => changes[column] ?? fields[index]).join('\t');
  });
  ok(changed === 1, `the table has ${changed} rows ${name}`);
  return readTable([head, ...text].join('\n'));
}

async function failsWith(name, changes, message) {
  const rows = rowsWith(name, changes).filter((row) => nameOf(row) === name);
  const { findings } = await check(context, rows, { jobs: 1 });
  ok(findings.length === 1, `${name} with ${JSON.stringify(changes)}: ${findings.length} findings: ${findings.join('; ')}`);
  match(findings[0], message);
}

function tableFailsWith(rows, message) {
  const findings = tableFindings(rows, components);
  ok(findings.some((finding) => message.test(finding)), `no finding ${message}: ${findings.join('; ')}`);
}

const table = readTable([head, ...lines].join('\n'));
deepStrictEqual(tableFindings(table, components), []);
tableFailsWith(table.filter((row) => row.component !== 'Keypad'), /^pos\.Keypad: the component has no row/);
tableFailsWith(rowsWith('Divider.line', { component: 'Ruler' }), /^Ruler\.line: no component Ruler in the basic catalog: remove its row/);
tableFailsWith(rowsWith('Tooltip.anchor', { touch: '-' }), /^Tooltip\.anchor: a hint that only a mouse can reach/);
tableFailsWith(rowsWith('Button.enabled', { probe: '-' }), /^Button\.enabled: it has no probe/);
tableFailsWith(rowsWith('Button.enabled', { gap: 'later' }), /^Button\.enabled: the gap "later" is not/);
tableFailsWith(rowsWith('Button.enabled', { probe: 'gallery#button_default@50,150' }), /^Button\.enabled: the probe .* points outside its component$/);
tableFailsWith([...table, table[0]], /two rows for one part/);

const keypad = 'gallery_pos#pad@16,40;50,40';
await failsWith('Button.enabled', { verdict: 'none' }, /^Button\.enabled \(gallery#button_default@50,50\): unwanted hover: expected none: A press acts; saw feedback$/);
await failsWith('Text.body', { verdict: 'feedback' }, /^Text\.body .*: missing hover: expected feedback: .*; saw none$/);
await failsWith('Text.body', { gap: '#1' }, /^Text\.body .*: fixed: remove gap #1: it does what the row says$/);
await failsWith('Button.enabled', { cursor: 'text' }, /^Button\.enabled .*: wrong cursor: expected text; saw pointer$/);
await failsWith('Tooltip.anchor', { verdict: 'feedback' }, /: wrong hover: expected feedback: .*; saw hint \("Prints the kitchen ticket"\)$/);
await failsWith('TreeItem.row', { probe: 'gallery_display#cola@20,50;80,50' }, /: reacts as one: the points must react separately; .*; saw feedback$/);
await failsWith('Tooltip.anchor', { touch: 'tap', gap: '-' }, /: no touch way: a tap does not show the hint that hover shows, "Prints the kitchen ticket"$/);
await failsWith('Tooltip.anchor', { keyboard: 'arrows' }, /: no keyboard way \(arrows\): it does not give the hint that hover shows/);
await failsWith('Keypad.key', { gap: '#1', probe: keypad.replace('pad', 'nobody') }, /: not placed: the opening has no component nobody$/);
await failsWith('Keypad.key', { gap: '#1', probe: keypad.replace('pad', 'tile_beer') }, /: not placed: tile_beer is a ProductTile, not a Keypad or its child$/);
await failsWith('MenuItem.row', { probe: 'packages/overlay_menu.jsonl#m_edit@50,50' }, /: not placed: m_edit is not on the screen$/);
await failsWith('Kpi.card', { probe: 'packages/package_loading.jsonl:loading#sales@50,50' }, /: not placed: sales is drawn as a placeholder: the runner is older than its catalog$/);
await failsWith('Kpi.card', { probe: 'gallery_other#kpi_revenue@50,50' }, /: not placed: unknown screen gallery_other/);

const { findings } = await sweepScreen(context, 'gallery_pos', rowsWith('ProductTile.enabled', { verdict: 'none' }));
ok(findings.length > 0 && findings.every((finding) => /^gallery_pos: ProductTile \w+: unwanted hover: expected none, every row of ProductTile says none; saw feedback with the pointer at [\d,]+$/.test(finding)), findings.join('; '));
// A part that no row names is found by what a press does where hover shows nothing. A stub stands for an opening with such a part, which
// no demo screen has: a press at 10,10 changes the frame; a component excused by its gap row is left out.
const stub = () => {
  const frame = (draws) => ({ draws, actions: [], places: [[0, 0, 0, 0, 100, 100, 0]] });
  return {
    tree: new Map([['toast', { type: 'Toast' }]]),
    idOf: () => 'toast',
    rest: async () => {},
    play: async () => [frame(['shown']), frame([])],
    close: async () => {},
  };
};
const found = await deadPresses(stub, { screen: 'stub', excused: new Set() }, [[10, 10]]);
deepStrictEqual(found, ['stub: Toast toast item 0: a press at 10,10 acts (the frame changes), but hover shows nothing there and the default cursor']);
deepStrictEqual(await deadPresses(stub, { screen: 'stub', excused: new Set(['Toast']) }, [[10, 10]]), []);
await failsWith('Keypad.key', { platform_keyboard: 'number' }, /: wrong keyboard: a tap asks for none, expected number: /);
console.log('hover_test: ok');
