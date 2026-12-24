// The number a person reads is the number that was sent (#1543): every property that takes a number from the data model, of every component in every
// catalog, gets ten values. Where 37 stands on the page or in what assistive technology reads, each other number stands there too, whole or in
// a short form (3G for 3,000,000,000), or a dash stands there and the agent is told; a text and null never read as a number, except null where the
// component writes or shows a text: that is the empty field. A text that is no date stands there as it is, or the agent is told. settings.mjs runs it; figures.tsv names what is not cured, with an issue,
// and such a line is red once it is.
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { decodeRecord } from '../js/records.mjs';
import { Stepper } from './stepper.mjs';
import { pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';

const probe = 37;
const dash = '\u2013';
const most = 2 ** 53;
const tried = [0, -probe, 2 ** 31 - 1, 2 ** 31, 3e9, 1e15, most, 12.5, 'word', null];
const units = { k: 1e3, M: 1e6, G: 1e9, T: 1e12 };
const textDraw = '2';
const day = /^\d{4}-\d{2}-\d{2}$/;
const decoded = (hex) => (!hex || hex === '-' ? '' : Buffer.from(hex, 'hex').toString());
// A DataColumn has no property of its own for the numbers: they stand in the grid's rows (`figures` in settings_base.mjs).
const cells = { name: 'cells', ref: 'DynamicNumber' };
const path = { '@path': '/figure' };

async function textsOf(context, all, component, property, form, value) {
  const base = bases[component.name];
  const stepper = new Stepper(context);
  try {
    const page = pageOf(all, component, property === cells ? base.x : { ...base.x, [property.name]: form }, { figure: value, ...base.figures?.(value) });
    const { result } = await stepper.advance([{ scenario: {} }, ...page, { expect: {} }]);
    if (result.applied.refused + result.frameRefused > 0) return null;
    const drawn = result.draws.map((draw) => draw.split(' ')).filter(([kind]) => kind === textDraw).map((draw) => decoded(draw[7]));
    const told = result.records.some((bytes) => decodeRecord(context.table, new Uint8Array(bytes)).kind === 'error');
    return { told, drawn, read: [...result.nodes.flatMap((node) => node.texts), ...result.a11yRows.map((row) => row.name)] };
  } catch {
    return null;
  } finally {
    await stepper.close();
  }
}

const figuresIn = (texts) => texts.flatMap((text) => text.match(/\d(?:[\d.,\u00a0\u202f]|\s(?=\d{3}(?!\d)))*[TGMk]?/g) ?? []);
const digits = (figure) => figure.replace(/\D/g, '').replace(/^0+(?=\d)/, '');

function reads(figure, value) {
  const unit = units[figure.at(-1)];
  if (unit) return Math.abs(Number.parseFloat(figure) - Math.abs(value) / unit) <= 0.1;
  const sent = String(Math.abs(value)).replace(/\D/g, '');
  return digits(figure).replace(/0+$/, '') === sent.replace(/0+$/, '') || (!Number.isInteger(value) && [Math.floor(value), Math.ceil(value)].map(String).includes(digits(figure)));
}

const says = (texts, value) => figuresIn(texts).some((figure) => reads(figure, value));

function faultOf(sent, plain, given, told) {
  const shown = JSON.stringify(sent);
  if (given.some((text) => text.includes(dash))) return told || sent === null ? null : `${shown} reads as a dash and the agent is not told`;
  if (typeof sent === 'number') return says(given, sent) ? null : `${shown} reads ${figuresIn(given).join(' ') || 'nothing'}`;
  const others = new Set(figuresIn(plain).filter((figure) => !reads(figure, probe)));
  const wrong = figuresIn(given).filter((figure) => !others.has(figure));
  return wrong.length ? `${shown} reads ${wrong.join(' ')}` : null;
}

const takesNumber = ({ ref, kind }) => /Number/.test(ref ?? '') || kind === 'dynamic_number';
const heldOf = (component, property) => {
  const base = bases[component.name];
  const at = base.x[property.name]?.['@path'];
  return { empty: at !== undefined || !takesNumber(property), date: day.test(at ? base.data?.[at.slice(1)] : base.x[property.name]) };
};

async function faultsOf(context, all, component, property) {
  const form = /list/i.test(property.ref ?? property.kind) ? [path, path] : path;
  const plain = await textsOf(context, all, component, property, form, probe);
  if (!plain) return { faults: [], shown: false };
  const held = heldOf(component, property);
  const places = ['drawn', 'read'].filter((place) => says(plain[place], probe));
  const faults = [];
  for (const value of tried) {
    const given = await textsOf(context, all, component, property, form, value);
    if (!given || (value === null && held.empty) || (held.date && given.told)) continue;
    if (held.date && typeof value === 'string' && !given.drawn.join(' ').includes(value)) faults.push(`${JSON.stringify(value)} is no date and the agent is not told`);
    faults.push(...places.map((place) => [place, faultOf(value, plain[place], given[place], given.told)]).filter(([, fault]) => fault).map(([place, fault]) => `${place}: ${fault}`));
  }
  return { faults, shown: places.length > 0 };
}

const takesPath = ({ ref, kind }) => /Dynamic|List/.test(ref ?? '') || (kind ?? '').startsWith('dynamic');
const knownOf = (root) => new Set(readFileSync(join(root, 'tools/scenario/figures.tsv'), 'utf8').split('\n').filter((line) => line && !line.startsWith('#')).map((line) => line.split('\t').slice(0, 2).join('.')));

// The lines that fail, and how many of the properties of `chosen` show a number.
export async function figuresOf(contexts, chosen, all) {
  const known = knownOf(contexts[0].root);
  const cases = chosen.filter(({ name }) => bases[name]).flatMap((component) => [...component.properties.filter(takesPath), ...(bases[component.name].figures && component.properties.length ? [cells] : [])].map((property) => ({ component, property })));
  const lines = [];
  let shown = 0;
  let next = 0;
  await Promise.all(contexts.map(async (context) => {
    while (next < cases.length) {
      const { component, property } = cases[next++];
      const name = `${component.name}.${property.name}`;
      const found = await faultsOf(context, all, component, property);
      shown += found.shown ? 1 : 0;
      if (found.faults.length && !known.has(name)) lines.push(`FAIL ${component.pack} ${name}: figures: ${found.faults.join('; ')}`);
      if (!found.faults.length && known.has(name)) lines.push(`FAIL ${component.pack} ${name}: figures: fixed: remove it from figures.tsv`);
    }
  }));
  return { lines: lines.sort(), shown };
}
