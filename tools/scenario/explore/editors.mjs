// Every field that takes text is the same editor (#1471, #1507): "select all, type X" leaves X and nothing else, and a tap, by mouse or by
// finger, puts the caret where it points. The editors are not listed by hand: each component of each catalog gets its page (settings_base.mjs)
// and Tab goes through it; whoever asks for the platform keyboard is one. One without a line below is red, so is a line whose component asks
// for none. A Keypad draws its own keys and asks for none: digits from the right stay for the till.
//
// RUNNER=... node editors.mjs [--out DIR] [Component ...]
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { loadTable } from '../js/records.mjs';
import { matrixIds } from './play.mjs';
import { componentsOf, pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';
import { Stepper } from './stepper.mjs';

// `x`: what its page needs besides settings_base.mjs; `data`: what it holds first; `type`: what a person types; `says`:
// what it then says, if not the same; `known`: the issue of an editor that is none yet, red again once it is one.
const editors = {
  TextField: { data: { text: 'Old words' }, type: 'Zed' },
  AutoComplete: { data: { text: 'Old words' }, type: 'Zed' },
  DateTimeInput: { data: { date: '2026-12-15' }, type: '24.12.2027', says: '2027-12-24' },
  ChoicePicker: { x: { filterable: true }, first: 'o', type: 'Tw', known: '#1513' },
  MoneyInput: { data: { nothing: 5000 }, type: '75' },
};
const tabsMost = 8;
const second = 1000000;
const tapMicroseconds = 50000;
const drawnText = 7;

function textsOf(result) {
  return result.draws.map((line) => line.split(' ')).filter((words) => words[drawnText] !== '-')
    .map((words) => ({ left: Number(words[1]), top: Number(words[2]), width: Number(words[3]), height: Number(words[4]), text: Buffer.from(words[drawnText], 'hex').toString() }));
}

async function play(context, all, component, hand) {
  const line = editors[component.name];
  const page = pageOf(all, component, { ...bases[component.name].x, ...line?.x }, line?.data);
  const script = [{ scenario: hand === 'touch' ? { pointer: 'touch' } : {} }, ...page, { expect: {} }];
  const stepper = new Stepper(context);
  let time = second;
  const act = async (...inputs) => {
    for (const input of inputs) script.push({ ...input, time: (time += second) });
    script.push({ expect: {} });
    return (await stepper.advance(script)).result;
  };
  const tap = (across, down) => {
    script.push({ pointer: ['down', across, down], time: (time += second) }, { pointer: ['up', across, down], time: time + tapMicroseconds });
    return act({ frame: true });
  };
  const edits = (result) => result.keyboard !== 'none' && stepper.names.components[result.focus?.[0]]?.componentId === 'x';
  try {
    let result = (await stepper.advance(script)).result;
    for (let tab = 0; tab < tabsMost && !edits(result); tab++) result = await act({ key: 'Tab' });
    if (!edits(result)) return { edits: false };
    if (!line) return { edits: true, faults: ['takes text and has no line in editors.mjs'] };
    if (line.first) await act({ type: line.first });
    result = await act({ key: ['a', 'control'] }, { type: line.type });
    const wanted = line.says ?? line.type;
    const said = textsOf(result).find((each) => each.text === wanted);
    if (!said) return { edits: true, faults: [`${hand}: select all, type ${line.type}: it says ${textsOf(result).map((each) => each.text).join(' | ')}`] };
    const faults = [];
    const middle = Math.floor(said.top + said.height / 2);
    for (const [where, across, place] of [['end', said.left + said.width - 1, wanted.length], ['start', said.left + 1, 0]]) {
      const { edit } = await tap(across, middle);
      if (edit?.selection[0] !== place || edit.selection[1] !== place) faults.push(`${hand}: a tap at the ${where} of the text puts the caret at ${edit?.selection.join() ?? 'nowhere'}, not at ${place}`);
    }
    return { edits: true, faults };
  } finally {
    await stepper.close();
  }
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const words = process.argv.slice(2);
  const out = words.includes('--out') ? words.splice(words.indexOf('--out'), 2)[1] : process.env.OUT ?? join(root, 'buck-out/editors');
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  mkdirSync(out, { recursive: true });
  const catalogs = loadCatalogs(root);
  const context = { root, runner: process.env.RUNNER, out, ids: matrixIds(root, 'ant-light-comfortable'), table: { ...loadTable(join(root, 'records/records.tsv')), catalogs } };
  const all = componentsOf(catalogs, root);
  const asked = all.filter((each) => words.length === 0 || words.includes(each.name));
  let bad = 0;
  const found = [];
  const fail = (name, what) => { bad += 1; console.log(`FAIL ${name}: editors: ${what}`); };
  for (const component of asked) {
    if (!bases[component.name]) { fail(component.name, 'no page in settings_base.mjs'); continue; }
    const first = await play(context, all, component, 'mouse').catch((error) => ({ edits: true, faults: [`not judged: ${error.message.slice(0, 200)}`] }));
    if (!first.edits && editors[component.name]) fail(component.name, 'has a line in editors.mjs and asks for no keyboard');
    if (!first.edits) continue;
    found.push(component.name);
    const other = editors[component.name] ? await play(context, all, component, 'touch').catch((error) => ({ faults: [`touch not judged: ${error.message.slice(0, 200)}`] })) : { faults: [] };
    const faults = [...first.faults, ...(other.faults ?? ['touch: asks for no keyboard'])];
    const known = editors[component.name]?.known;
    if (known && faults.length > 0) console.log(`known ${component.name}: editors: ${known}: ${faults[0]}`);
    else if (known) fail(component.name, `an editor as the others now: take ${known} out of its line`);
    else for (const fault of faults) fail(component.name, fault);
  }
  console.log(`editors: ${found.length} of ${asked.length} components take text (${found.join(', ')}), ${bad} fail`);
  process.exit(bad > 0 || found.length === 0 ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
