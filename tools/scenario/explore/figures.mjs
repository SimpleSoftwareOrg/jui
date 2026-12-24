// The number a person reads is the number that was sent (#1543): every property that takes a number from the data model, of every component in every
// catalog, gets ten values. Where 37 stands on the page or in what assistive technology reads, each other number stands there too, whole or in
// a short form (3G for 3,000,000,000), or a dash says that it cannot be shown; a text and null never read as a number. A date that is none never
// reads as 1970. settings.mjs runs it; figures.tsv names what is not cured, with an issue, and such a line is red once it is.
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { Stepper } from './stepper.mjs';
import { pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';

const probe = 37;
const dash = '\u2013';
const most = 2 ** 53;
const tried = [0, -probe, 2 ** 31 - 1, 2 ** 31, 3e9, 1e15, most, 12.5, 'word', null];
const units = { k: 1e3, M: 1e6, G: 1e9, T: 1e12 };
const textDraw = '1';
const decoded = (hex) => (!hex || hex === '-' ? '' : Buffer.from(hex, 'hex').toString());
const path = { '@path': '/figure' };
const forms = [path, [path, path]];

async function textsOf(context, all, component, property, form, value) {
  const base = bases[component.name];
  const stepper = new Stepper(context);
  try {
    const page = pageOf(all, component, { ...base.x, [property.name]: form }, { figure: value });
    const { result } = await stepper.advance([{ scenario: {} }, ...page, { expect: {} }]);
    if (result.applied.refused + result.frameRefused > 0) return null;
    const drawn = result.draws.map((draw) => draw.split(' ')).filter(([kind]) => kind === textDraw).map((draw) => decoded(draw[7]));
    return { drawn, read: [...result.nodes.flatMap((node) => node.texts), ...result.a11yRows.map((row) => row.name)] };
  } catch {
    return null;
  } finally {
    await stepper.close();
  }
}

const figuresIn = (texts) => texts.flatMap((text) => text.match(/\d[\d.,\u00a0\u202f]*[TGMk]?/g) ?? []);
const digits = (figure) => figure.replace(/\D/g, '').replace(/^0+(?=\d)/, '');

function reads(figure, value) {
  const unit = units[figure.at(-1)];
  if (unit) return Math.abs(Number.parseFloat(figure) - Math.abs(value) / unit) <= 0.1;
  const sent = String(Math.abs(value)).replace(/\D/g, '');
  return digits(figure).replace(/0+$/, '') === sent.replace(/0+$/, '') || (!Number.isInteger(value) && [Math.floor(value), Math.ceil(value)].map(String).includes(digits(figure)));
}

const says = (texts, value) => figuresIn(texts).some((figure) => reads(figure, value));

function faultOf(sent, plain, given) {
  const shown = JSON.stringify(sent);
  if (given.some((text) => text.includes(dash))) return null;
  if (typeof sent === 'number') return says(given, sent) ? null : `${shown} reads ${figuresIn(given).join(' ') || 'nothing'}`;
  const others = new Set(figuresIn(plain).filter((figure) => !reads(figure, probe)));
  const wrong = figuresIn(given).filter((figure) => !others.has(figure));
  return wrong.length ? `${shown} reads ${wrong.join(' ')}` : null;
}

async function faultsOf(context, all, component, property) {
  const faults = [];
  for (const form of forms) {
    const plain = await textsOf(context, all, component, property, form, probe);
    if (!plain) continue;
    const places = ['drawn', 'read'].filter((place) => says(plain[place], probe));
    for (const value of tried) {
      const given = await textsOf(context, all, component, property, form, value);
      const said = given ? [...given.drawn, ...given.read].join(' ') : '';
      if (typeof value === 'string' && /\b1970\b/.test(said)) faults.push(`${JSON.stringify(value)} reads 1970`);
      if (!given) continue;
      for (const place of places) {
        const fault = faultOf(value, plain[place], given[place]);
        if (fault) faults.push(`${place}: ${fault}`);
      }
    }
    return { faults, shown: places.length > 0 };
  }
  return { faults, shown: false };
}

const knownOf = (root) => new Set(readFileSync(join(root, 'tools/scenario/figures.tsv'), 'utf8').split('\n').filter((line) => line && !line.startsWith('#')).map((line) => line.split('\t').slice(0, 2).join('.')));

// The lines to print, how many of them fail, and how many properties show a number.
export async function figuresOf(contexts, all) {
  const known = knownOf(contexts[0].root);
  const cases = all.filter(({ name }) => bases[name]).flatMap((component) => component.properties.map((property) => ({ component, property })));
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
