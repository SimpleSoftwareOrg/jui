// tools/scenario/explore/limits_advice.mjs, rule advice_works (#1568), run by limits.mjs: every property whose value is a list, of every component
// of every catalog, gets far more entries than one value holds. The refusal must name how many entries the list has and how many fit, and what it says
// must be true when an agent does it: that many entries are accepted, one more is not, and a list it says to bind with @path is accepted bound. A
// component that names its type after the list is refused before the type is known: then it gives no advice, only the numbers.
import { componentsOf, pageOf } from './settings.mjs';
import { bases } from './settings_base.mjs';

const listKinds = ['array', 'dynamic_string_list'];
const listTypes = ['DynamicStringList', 'NumberList'];
const tooMany = 300;
const countsText = /the list has (\d+) entries, (\d+) fit/;
const bindText = /bind it with @path/;

const holdsList = ({ kind, type, ref }) => listKinds.includes(kind) || type === 'array' || listTypes.includes(ref?.split('/').at(-1));

export function listsOf(catalogs, root) {
  const all = componentsOf(catalogs, root);
  return { all, lists: all.flatMap((component) => component.properties.filter(holdsList).map(({ name }) => ({ component, name }))) };
}

function given(component, name, count) {
  const value = bases[component.name].x[name];
  const known = Array.isArray(value) && value.length > 0 ? value : ['one', 'two'];
  return Array.from({ length: count }, (_, index) => known[index % known.length]);
}

// The messages of the component's page with `value` in the property.
export function pageWith(all, { component, name }, value, { state = {}, typeLast = false } = {}) {
  const lines = pageOf(all, component, { ...bases[component.name].x, [name]: value }, state).filter((line) => line.version);
  const parts = lines.find((line) => line.updateComponents).updateComponents.components;
  const at = parts.findIndex(({ id }) => id === 'x');
  const { component: type, '@catalogId': catalog, ...rest } = parts[at];
  const named = { component: type, ...(catalog ? { '@catalogId': catalog } : {}) };
  parts[at] = typeLast ? { ...rest, ...named } : { ...named, ...rest };
  return lines;
}

// What the protocol says to that page: null, or the refusal.
function refusal(answers, all, list, value, options) {
  return answers(pageWith(all, list, value, options)).find(({ error }) => error)?.error ?? null;
}

export function adviceOf(answers, all, list) {
  const { component, name } = list;
  const place = `${component.name}.${name}`;
  if (!bases[component.name]) return [`${place}: no page in settings_base.mjs`];
  const refused = refusal(answers, all, list, given(component, name, tooMany));
  if (!refused) return [`${place}: ${tooMany} entries are accepted, more than one value holds`];
  const counts = refused.message.match(countsText)?.slice(1).map(Number);
  if (!counts || counts[0] !== tooMany) return [`${place}: the refusal does not say how many of its ${tooMany} entries fit: ${refused.message}`];
  const faults = [];
  const fitting = refusal(answers, all, list, given(component, name, counts[1]));
  if (fitting) faults.push(`${place}: says that ${counts[1]} entries fit, and refuses them: ${fitting.message}`);
  if (!refusal(answers, all, list, given(component, name, counts[1] + 1))) faults.push(`${place}: says that ${counts[1]} entries fit, and takes one more`);
  const bound = refusal(answers, all, list, { '@path': '/advice' }, { state: { advice: given(component, name, tooMany) } });
  if (bindText.test(refused.message) && bound) faults.push(`${place}: says to bind the list with @path, and refuses that: ${bound.message}`);
  if (!bindText.test(refused.message) && !bound) faults.push(`${place}: takes a list bound with @path, and its refusal does not say so`);
  const early = refusal(answers, all, list, given(component, name, tooMany), { typeLast: true });
  if (!early || !countsText.test(early.message) || bindText.test(early.message)) faults.push(`${place}: with its type after the list the refusal says: ${early?.message}`);
  return faults;
}
