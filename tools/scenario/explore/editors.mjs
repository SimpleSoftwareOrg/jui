// Every field that takes text is the same editor (#1471, #1507): "select all, type X" leaves X and nothing else, and a tap, by mouse or by
// finger, puts the caret where it points. The editors are not listed by hand: each component of each catalog gets its page (settings_base.mjs)
// and Tab goes through it; whoever asks for the platform keyboard is one. One without a line below is red, so is a line whose component asks
// for none. A Keypad draws its own keys and asks for none: digits from the right stay for the till.
//
// late (#1610): three letters are typed, and what the agent then sends back is older: the value after the first letter 40 and 250 ms later, or
// the whole model as it was before the first letter eight seconds later. The next letter goes behind the three, and value and caret are
// those of a run in which nothing came back.
//
// readings (#1799): amounts as people write them, readings.mjs.
//
// RUNNER=... node editors.mjs [--out DIR] [Component ...]
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { loadCatalogs } from '../js/catalogs.mjs';
import { dataValue } from '../js/check.mjs';
import { loadTable } from '../js/records.mjs';
import { matrixIds } from './play.mjs';
import { readingFaults } from './readings.mjs';
import { componentsOf, pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';
import { Stepper } from './stepper.mjs';

// `x`: what its page needs besides settings_base.mjs; `data`: what it holds first; `type`: what a person types; `says`:
// what it then says, if not the same; `path`: where its value is, a filter that binds nothing has none; `known`: the issue of an editor that is none yet, red again once it is one.
const editors = {
  TextField: { data: { text: 'Old words' }, path: 'text', type: 'Zed' },
  AutoComplete: { data: { text: 'Old words' }, path: 'text', type: 'Zed' },
  DateTimeInput: { data: { date: '2026-12-15' }, path: 'date', type: '24.12.2027', says: '2027-12-24' },
  ChoicePicker: { x: { filterable: true }, first: 'o', type: 'Tw' },
  Palette: { data: { open: true, query: 'Old words', rows: [] }, path: 'query', type: 'Zed' },
  MoneyInput: { data: { nothing: 5000 }, path: 'nothing', type: '75' },
};
const tabsMost = 8;
const second = 1000000;
const tapMicroseconds = 50000;
const drawnText = 7;
const letterMicroseconds = 100000;
const frameMicroseconds = 16000;
const letters = 3;
const lates = [{ after: 40000 }, { after: 250000 }, { after: 8000000, whole: true }];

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

async function typed(context, all, component, late) {
  const { path, type, data, x } = editors[component.name];
  const at = `/${path}`;
  const stepper = new Stepper(context);
  const script = [{ scenario: {} }, ...pageOf(all, component, { ...bases[component.name].x, ...x }, data)];
  let time = second;
  const act = async (step, ...lines) => {
    time += step;
    script.push(...lines.map((line) => ({ ...line, time })), { frame: true, time: (time += frameMicroseconds) }, { expect: { data: { [at]: null } } });
    return (await stepper.advance(script)).result;
  };
  try {
    let result = await act(0);
    const model = Object.fromEntries(Object.entries(result.data).map(([key, value]) => [key.slice(1), dataValue(value)]));
    for (let tab = 0; tab < tabsMost && result.keyboard === 'none'; tab++) result = await act(letterMicroseconds, { key: 'Tab' });
    await act(letterMicroseconds, { key: ['a', 'control'] });
    const values = [];
    for (const letter of (type + type).slice(0, letters)) values.push(dataValue((await act(letterMicroseconds, { type: letter })).data[at]));
    if (late) {
      time += late.after;
      const value = late.whole ? { ...data, ...model } : values[0];
      script.push({ frame: true, time }, { version: '1.0', updateDataModel: { surfaceId: 'main', path: late.whole ? '/' : at, value } });
    }
    result = await act(letterMicroseconds, { type: (type + type)[letters] });
    return { values, end: JSON.stringify([dataValue(result.data[at]), result.edit?.selection]) };
  } finally {
    await stepper.close();
  }
}

async function lateFaults(context, all, component) {
  if (!editors[component.name]?.path) return [];
  const calm = await typed(context, all, component, null);
  if (new Set(calm.values).size < letters) return [`late: not judged, ${letters} letters give ${JSON.stringify(calm.values)}`];
  const faults = [];
  for (const late of lates) {
    const { end } = await typed(context, all, component, late);
    if (end !== calm.end) faults.push(`late: ${late.whole ? 'the model of before the first letter' : JSON.stringify(calm.values[0])} came back ${late.after / 1000} ms after ${JSON.stringify(calm.values.at(-1))}: ends as ${end}, without it ${calm.end}`);
  }
  return faults;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const words = process.argv.slice(2);
  const out = words.includes('--out') ? words.splice(words.indexOf('--out'), 2)[1] : process.env.OUT ?? join(root, 'buck-out/editors');
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  mkdirSync(out, { recursive: true });
  const catalogs = loadCatalogs(root);
  const context = { root, runner: process.env.RUNNER, out: join(out, 'play'), ids: matrixIds(root, 'ant-light-comfortable'), table: { ...loadTable(join(root, 'records/records.tsv')), catalogs } };
  const all = componentsOf(catalogs, root);
  const asked = all.filter((each) => words.length === 0 || words.includes(each.name));
  let bad = 0;
  let judged = 0;
  let plays = 0;
  let excused = 0;
  const found = [];
  const fail = (name, what) => { bad += 1; console.log(`FAIL ${name}: editors: ${what}`); };
  for (const component of asked) {
    if (!bases[component.name]) { fail(component.name, 'no page in settings_base.mjs'); continue; }
    const first = await play(context, all, component, 'mouse').catch((error) => ({ edits: true, faults: [`not judged: ${error.message.slice(0, 200)}`] }));
    if (!first.edits && editors[component.name]) fail(component.name, 'has a line in editors.mjs and asks for no keyboard');
    if (!first.edits) continue;
    found.push(component.name);
    const other = editors[component.name] ? await play(context, all, component, 'touch').catch((error) => ({ faults: [`touch not judged: ${error.message.slice(0, 200)}`] })) : { faults: [] };
    const late = await lateFaults(context, all, component).catch((error) => [`late: not judged: ${error.message.slice(0, 200)}`]);
    if (editors[component.name]?.path) judged += 1;
    const read = editors[component.name]?.path ? await readingFaults(context, all, component, editors[component.name]).catch((error) => ({ faults: [`readings: not judged: ${error.message.slice(0, 200)}`], plays: 0, known: [] })) : { faults: [], plays: 0, known: [] };
    plays += read.plays;
    excused += read.known.length;
    for (const line of read.known) console.log(`known ${line}`);
    const faults = [...first.faults, ...(other.faults ?? ['touch: asks for no keyboard']), ...late, ...read.faults];
    const known = editors[component.name]?.known;
    if (known && faults.length > 0) console.log(`known ${component.name}: editors: ${known}: ${faults[0]}`);
    else if (known) fail(component.name, `an editor as the others now: take ${known} out of its line`);
    else for (const fault of faults) fail(component.name, fault);
  }
  console.log(`editors: ${found.length} of ${asked.length} components take text (${found.join(', ')}), an older answer comes back to ${judged} of them, ${plays} amounts written (${excused} known), ${bad} fail`);
  process.exit(bad > 0 || found.length === 0 ? 1 : 0);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
