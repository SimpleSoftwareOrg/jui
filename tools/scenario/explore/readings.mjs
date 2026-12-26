// The part `readings` of editors.mjs (#1799): amounts as people write them, typed letter by letter and pasted, into every component that takes
// text and into each `variant` of it. A field of text holds what was written. A field that asks for the number keyboard holds the number that
// was meant, or, where a text means none, a paste leaves the old value. Typed letter by letter it may also hold one piece of what was written, never
// two pieces that a refused sign stood between. In both cases it says that something is wrong. A third entry: what is meant when it is typed, where
// only a paste is unclear: a comma that is typed is the point. The first six are those of the issue's table.
// `known`: what a number field does not read yet, by component, amount, way and end; an entry that is no longer met is red.
import { dataValue } from '../js/check.mjs';
import { flagNames } from '../js/invariants.mjs';
import { pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';
import { Stepper } from './stepper.mjs';

const amounts = [['12,5', 12.5], ['12,50 €', 12.5], ['1.234,50', 1234.5], ['1 234,5', 1234.5], ['1/2', null], ['(5,00)', null],
  ['1,234.50', 1234.5], ['1,234', null, 1.234], ['12a5', null], ['-7,25', -7.25]];
const known = { issue: 1799, faults: [
  'MoneyInput "1/2" typed: 1200, and nothing is said',
  'MoneyInput "1/2" pasted: 1200, and nothing is said',
  'MoneyInput "12a5" typed: 12500, and nothing is said',
  'MoneyInput "12a5" pasted: 12500, and nothing is said',
  'MoneyInput "(5,00)" typed: 500, and nothing is said',
  'MoneyInput "(5,00)" pasted: 500, and nothing is said',
] };
const step = 100000;
const tabsMost = 8;
const componentFlags = 3;
const invalid = 1 << flagNames.indexOf('invalid');
const cents = 100;

const numberOf = (value) => (typeof value === 'number' ? value / cents : /^-?\d+(\.\d*)?$/.test(value) ? Number(value) : null);

async function write(context, page, path, amount, pasted) {
  const stepper = new Stepper(context);
  const script = [{ scenario: {} }, ...page];
  let time = 1000000;
  const act = async (...lines) => {
    script.push(...lines.map((line) => ({ ...line, time: (time += step) })), { frame: true, time: (time += step) }, { expect: { data: { [`/${path}`]: null } } });
    return (await stepper.advance(script)).result;
  };
  try {
    let result = await act();
    const old = dataValue(result.data[`/${path}`]);
    for (let tab = 0; tab < tabsMost && result.keyboard === 'none'; tab++) result = await act({ key: 'Tab' });
    await act({ key: ['a', 'control'] });
    for (const piece of pasted ? [amount] : amount) result = await act({ type: piece });
    return { old, value: dataValue(result.data[`/${path}`]), number: result.keyboard === 'number', says: result.a11y.some((component) => component[componentFlags] & invalid) };
  } finally {
    await stepper.close();
  }
}

const pieceOf = (value, amount) => typeof value === 'number' || amount.replaceAll(',', '.').includes(value);

function faultOf({ old, value, number, says }, amount, meant, pasted) {
  const refused = value === old && pasted;
  const end = `${refused ? 'refused' : JSON.stringify(value)}, and ${says ? 'it says so' : 'nothing is said'}`;
  if (!number) return value === amount ? null : end;
  if (numberOf(value) === meant && meant !== null) return null;
  return says && (pasted ? refused && meant === null : value === old || pieceOf(value, amount)) ? null : end;
}

export async function readingFaults(context, all, component, { path, data, x }) {
  const variants = component.properties.find(({ name }) => name === 'variant')?.values ?? [];
  const faults = [];
  const met = [];
  let plays = 0;
  for (const variant of variants.length > 0 ? variants : [undefined]) {
    const given = { ...bases[component.name].x, ...x, ...(variant && { variant }) };
    const page = pageOf(all, component, given, variant === 'number' ? { ...data, [path]: '7' } : data);
    for (const [amount, meant, typed = meant] of amounts) {
      for (const pasted of [false, true]) {
        const fault = faultOf(await write(context, page, path, amount, pasted), amount, pasted ? meant : typed, pasted);
        const line = `${component.name} "${amount}" ${pasted ? 'pasted' : 'typed'}: ${fault}`;
        plays += 1;
        if (fault && known.faults.includes(line)) met.push(line);
        else if (fault) faults.push(`readings: ${variant ? `${variant}: ` : ''}${line}`);
      }
    }
  }
  const stale = known.faults.filter((line) => line.startsWith(`${component.name} `) && !met.includes(line));
  faults.push(...stale.map((line) => `readings: fixed: remove '${line}' from known in tools/scenario/explore/readings.mjs`));
  return { faults, plays, known: met.map((line) => `#${known.issue}: ${line}`) };
}
