// tools/scenario/tests/ux_test.mjs OUT (RUNNER=...): the LLM explorer's tool surface (ux.mjs, #280) end to end on the till screen. A session
// starts, steps by a tap on a tree handle and by keys, and two sessions with the same lines print the same output and keep the same
// digests; shot writes a PNG of the viewport's size, facts names the draws of a node; save writes a finding that verify replays three
// times; a hover step says what the mouse changes and prints the component's rows of catalogs/hover.tsv; a session whose digests are not those of its replay is refused, and so is a saved finding whose frames moved on the same build.
import { spawnSync } from 'node:child_process';
import { cpSync, existsSync, mkdirSync, readFileSync, readdirSync, rmSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { decodePng } from '../js/png.mjs';

const [out] = process.argv.slice(2);
const root = join(import.meta.dirname, '../../..');
const tool = join(root, 'tools/scenario/explore/ux.mjs');
const failures = [];
const expect = (ok, text) => {
  if (!ok) failures.push(text);
};

function ux(...words) {
  const run = spawnSync(process.execPath, [tool, ...words], { encoding: 'utf8', env: { ...process.env, OUT: join(out, 'verify') } });
  return { code: run.status, text: `${run.stdout}${run.stderr}` };
}

function session(name) {
  const directory = join(out, name);
  const started = ux('start', directory, '--start', 'till', '--charter', 'tools/scenario/explore/charters/till-iphone.json', '--scale', '1');
  const tapped = ux('step', directory, '{"tap": "product[0]"}');
  const keyed = ux('step', directory, '{"key": "Tab"}', '{"key": "Tab"}');
  return { directory, started, tapped, keyed };
}

mkdirSync(out, { recursive: true });
for (const name of readdirSync(out)) rmSync(join(out, name), { recursive: true, force: true });
const one = session('one');
const two = session('two');
expect(one.started.code === 0 && one.started.text.includes('button "Pay" #pay:Button'), `start does not print the till's tree:\n${one.started.text}`);
expect(one.started.text.includes('charter till-iphone:') && one.started.text.includes('violations: none'), 'start does not print the charter and the opening\'s violations');
expect(one.tapped.text.includes('action add from #product context {"id":"beer"}') && one.tapped.text.includes('/total 0 → 4.5'),
  `a tap on #product[0] does not show its action and data change:\n${one.tapped.text}`);
expect(one.tapped.text.includes('+ text "1 × Beer 0.5 l" #line_name[0]:Text'), 'the tree diff misses the new order line');
expect(one.keyed.text.includes('focus: #product[0] → #product[2]'), `two Tabs do not move focus to #product[2]:\n${one.keyed.text}`);
const phone = join(out, 'phone');
ux('start', phone, '--start', 'till', '--charter', 'tools/scenario/explore/charters/till-iphone.json');
const sixth = ux('step', phone, '{"tap": "product[5]"}');
expect(sixth.text.includes('action add from #product context {"id":"entry"}'), `at scale 3 a tap on #product[5] does not add the sixth product:\n${sixth.text}`);
for (const key of ['started', 'tapped', 'keyed']) expect(one[key].text.replaceAll('/one', '/two') === two[key].text, `${key}: two sessions print other output`);
const linesOf = (name) => readFileSync(join(out, name, 'session.jsonl'), 'utf8');
expect(linesOf('one') === linesOf('two'), 'two sessions keep other lines');
const meta = JSON.parse(readFileSync(join(one.directory, 'meta.json'), 'utf8'));
expect(meta.digests.length === 4 && meta.digests.every(Boolean), `the session keeps ${meta.digests.length} digests, not 4`);
const inputs = linesOf('one').trim().split('\n').map((line) => JSON.parse(line)).filter((line) => line.pointer || line.key || line.viewport || line.frame);
expect(inputs.every((line) => Number.isInteger(line.time)), 'an input line of the session has no "time"');
expect(ux('step', one.directory, '{"tap": "#nothing[3]"}').code === 2, 'a tap on a handle that is not in the tree does not fail');
const shot = ux('shot', one.directory, '--out', join(out, 'shot.png'));
const picture = existsSync(join(out, 'shot.png')) ? decodePng(readFileSync(join(out, 'shot.png'))) : null;
expect(shot.code === 0 && picture?.width === 390 && picture?.height === 844, `shot does not write the raster of the viewport:\n${shot.text}`);
const facts = ux('facts', one.directory, 'pay');
expect(facts.code === 0 && facts.text.includes('rect') && facts.text.includes('button_primary') && facts.text.includes('"Pay"'), `facts of #pay miss its draws:\n${facts.text}`);
const darkScaled = join(out, 'dark_scaled');
ux('start', darkScaled, '--start', 'gallery_form', '--matrix', 'ant-dark-comfortable', '--text-scale', '150');
const darkPreferences = linesOf('dark_scaled').trim().split('\n').map((line) => JSON.parse(line)).findLast((line) => line.preferences)?.preferences;
expect(darkPreferences?.scheme === 'dark' && darkPreferences?.textScale === 150, `a text scale in a dark entry leaves the scheme out: ${JSON.stringify(darkPreferences)}`);
const darkRoot = ux('facts', darkScaled, 'root');
expect(darkRoot.text.includes('#141414') && !darkRoot.text.includes('#ffffff'), `a dark entry at text scale 150 does not draw the dark surface:\n${darkRoot.text}`);
const overlay = join(out, 'overlay');
ux('start', overlay, '--start', 'gallery_overlay');
const held = ux('step', overlay, '{"tap": "context_target", "hold": 800}');
expect(held.text.includes('~ #context flags "collapsed" → "expanded"') && held.text.includes('menuitem "Print bill" #context_print'), `a held tap does not open the ContextMenu:\n${held.text}`);
const table = join(out, 'table');
ux('start', table, '--start', 'gallery_table');
const paged = ux('step', table, '{"tap": ["pager"]}');
expect(paged.code === 0 && paged.text.includes('action page from #pager'), `the array tap ["pager"] does not send page:\n${paged.text}`);
const itemed = ux('step', table, '{"tap": ["product", 0]}');
expect(itemed.code === 2 && itemed.text.includes('["surfaceId", "componentId", item]') && itemed.text.includes('surfaces: gallery_table'), `an unknown array tap does not name its forms and surfaces:\n${itemed.text}`);
const till = ux('step', one.directory, '{"tap": ["product", 1]}');
expect(till.text.includes('action add from #product'), `the array tap ["product", 1] does not add a product:\n${till.text}`);
const form = join(out, 'form');
ux('start', form, '--start', 'gallery_form', '--viewport', '390x844', '--scale', '2', '--pointer', 'touch');
ux('step', form, '{"scroll": [195, 400, 1200]}');
const scrolled = ux('facts', form, 'booking_send');
const [, nodeRect] = /Button (\d+,\d+ \d+x\d+)/.exec(scrolled.text) ?? [];
expect(nodeRect && scrolled.text.includes(`rect ${nodeRect} button_primary`), `facts after a scroll draws the button somewhere else than its node (${nodeRect}):\n${scrolled.text}`);
const chart = join(out, 'chart');
ux('start', chart, '--start', 'gallery_chart');
const donut = ux('save', chart, '--title', 'donut', '--class', 'copy', '--rationale', 'x', '--check', '{"expect": {"a11y": {"donut": {"role": "img"}}}}', '--kind', 'expect', '--node', 'donut',
  '--out', join(out, 'donut'));
expect(donut.code === 0 && donut.text.includes('PieChart|chart'), `save --node donut does not name the chart type:\n${donut.text}`);
const area = join(out, 'area');
ux('start', area, '--start', 'form', '--viewport', '390x844', '--scale', '2');
expect(readFileSync(join(area, 'session.jsonl'), 'utf8').startsWith('{"viewport":[390,844,2]'), 'an area start ignores --viewport and --scale');
const grid = join(out, 'grid');
ux('start', grid, '--start', 'scenarios/packages/table_select.jsonl');
const picked = ux('step', grid, '{"tap": ["root"]}');
expect(picked.text.includes('~ #root@3 +active'), `a step that moves a grid row's flags prints no row line:\n${picked.text}`);
const hovered = join(out, 'hovered');
ux('start', hovered, '--start', 'till');
ux('step', hovered, '{"tap": "product[0]"}', '{"leave": true}');
const tile = ux('step', hovered, '{"hover": "product[0]"}');
expect(tile.code === 0 && /hover: feedback on product; cursor pointer\n {2}hover_row: \w+ (ProductTile|Button) /.test(tile.text), `a hover on a product names no feedback and no row:\n${tile.text}`);
const left = ux('step', hovered, '{"leave": true}');
const kept = JSON.parse(readFileSync(join(hovered, 'meta.json'), 'utf8')).digests;
expect(left.code === 0 && kept.at(-1) === kept.at(-4), `the pointer leaving does not bring back the frame from before: ${kept.join(' ')}`);
const words = ux('step', hovered, '{"hover": "line_name[0]", "at": [10, 50]}');
expect(words.code === 0 && words.text.includes('hover: nothing; cursor default'), `a hover on a Text does not print nothing:\n${words.text}`);
const overlays = join(out, 'overlays');
ux('start', overlays, '--start', 'gallery_overlay', '--viewport', '390x300');
const anchor = ux('step', overlays, '{"hover": "pop_anchor"}');
expect(anchor.code === 0 && anchor.text.includes('hover_row: basic Button '), `a hover on a Popover's anchor does not print the row of its Button:\n${anchor.text}`);
const far = ux('step', overlays, '{"hover": "dialog_open"}');
expect(far.code !== 0 && /outside the viewport \d+x\d+: scroll to it first/.test(far.text), `a hover outside the viewport is not refused:\n${far.text}`);
const chartered = ux('charter', 'tools/scenario/explore/charters/hover-expectations.json');
expect(chartered.code === 0 && chartered.text.includes('charter hover-expectations:') && chartered.text.includes('  hover: Hover expectation;'), `the hover charter does not print its class:\n${chartered.text}`);
const proposed = ux('save', hovered, '--title', 'x', '--class', 'hover', '--rationale', 'x', '--kind', 'predicate', '--check', 'hover_row: basic Text text none - - -: x',
  '--out', join(out, 'proposed'));
const record2 = proposed.code === 0 ? ux('dedupe', join(out, 'proposed')).text : '';
expect(record2.startsWith('hover|predicate:hover_row|'), `a hover_row predicate is not saved with its own signature:\n${proposed.text}${record2}`);
const found = join(out, 'found');
const saved = ux('save', one.directory, '--title', 'Till: one order line cannot be removed', '--class', 'flow', '--rationale', 'only Clear undoes a wrong tap',
  '--check', '{"expect": {"a11y": {"line_name": {"role": "button"}}}}', '--kind', 'expect', '--node', 'line_name[0]', '--out', found);
expect(saved.code === 0 && existsSync(join(found, 'flow-text-1.jsonl')) && existsSync(join(found, 'flow-text-1.png')), `save writes no finding:\n${saved.text}`);
const scenario = readFileSync(join(found, 'flow-text-1.jsonl'), 'utf8').trim().split('\n').map((line) => JSON.parse(line));
expect(scenario[0].scenario?.ux?.class === 'flow' && scenario[0].scenario.ux.charter === 'till-iphone' && scenario[0].scenario.ux.check.kind === 'expect',
  'the finding\'s header misses its class, charter or check');
expect(ux('verify', join(found, 'flow-text-1.jsonl')).code === 0, 'a saved finding does not verify');
expect(ux('dedupe', found).text.startsWith('flow|expect:a11y.line_name.role|Text|basic  1:'), 'dedupe does not group the finding by its signature');
const records = join(out, 'records');
mkdirSync(records, { recursive: true });
const checks = { 'trap.json': '{"expect": {"focus": {"after": "Tab from the last focusable", "is": "button_default"}}}',
  'feedback.json': '{"expect": {"a11y": {"booking_send": {"after": "press", "status_or_invalid": true}}}}' };
for (const [name, text] of Object.entries(checks)) writeFileSync(join(records, name), JSON.stringify({ class: 'flow', check: { kind: 'expect', text }, type: 'Button', catalog: 'basic' }));
const signed = ux('signature', join(records, 'trap.json'), join(records, 'feedback.json')).text.split('\n').map((line) => line.split('  ')[0]);
expect(signed[0] !== signed[1] && signed[1] === 'flow|expect:a11y.booking_send.after+a11y.booking_send.status_or_invalid|Button|basic',
  `two expect findings on one component type share a signature:\n${signed.join('\n')}`);
const unnamed = ux('save', one.directory, '--title', 'x', '--class', 'layout', '--rationale', 'x', '--kind', 'predicate', '--check', 'every label sits on its baseline',
  '--out', join(out, 'unnamed'));
expect(unnamed.code === 1 && unnamed.text.includes('refused: a predicate check starts with its name'), `a predicate without a name: prefix is saved:\n${unnamed.text}`);
const loose = ux('save', one.directory, '--title', 'x', '--class', 'flow', '--rationale', 'x', '--kind', 'expect', '--check', 'the pay button gets focus', '--out', join(out, 'loose'));
expect(loose.code === 1 && loose.text.includes('refused: an expect check is a scenario line'), `an expect check that is not an expect line is saved:\n${loose.text}`);
cpSync(one.directory, join(out, 'tampered'), { recursive: true });
const tampered = JSON.parse(readFileSync(join(out, 'tampered', 'meta.json'), 'utf8'));
tampered.digests[2] = '0000000000000000';
writeFileSync(join(out, 'tampered', 'meta.json'), JSON.stringify(tampered));
const refused = ux('save', join(out, 'tampered'), '--title', 'x', '--class', 'flow', '--rationale', 'x', '--out', join(out, 'refused'));
expect(refused.code === 1 && refused.text.includes('refused: the replay differs from the explored session at check 2'), `a session that does not replay is saved:\n${refused.text}`);
expect(!existsSync(join(out, 'refused')) || readdirSync(join(out, 'refused')).length === 0, 'a refused finding wrote files');
const record = JSON.parse(readFileSync(join(found, 'flow-text-1.json'), 'utf8'));
writeFileSync(join(found, 'flow-text-1.json'), JSON.stringify({ ...record, digests: record.digests.map((digest, index) => (index === 3 ? '0000000000000000' : digest)) }));
expect(ux('verify', join(found, 'flow-text-1.jsonl')).code === 1, 'a finding whose frames moved on the same build verifies');
for (const failure of failures) console.error(`ux_test: ${failure}`);
console.log(`ux_test: ${failures.length ? `${failures.length} failures` : 'start, step, shot, facts, save, verify and the refusals hold'}`);
process.exit(failures.length ? 1 : 0);
