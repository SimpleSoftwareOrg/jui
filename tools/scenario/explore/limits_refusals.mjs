// tools/scenario/explore/limits_refusals.mjs, rule refusal_says (#1581), run by limits.mjs: every property of every component of every catalog gets
// values of each wrong kind. A refusal must name the component's id and type, the property, and what it takes, for a property with fixed words all
// of them; and what it says it takes must be taken when an agent sends it (after "a number" the next refusal may give the bound). A value that is
// taken is no fault: another rule judges what it shows. A page of settings_base.mjs that is refused itself fails.
import { pageWith } from './limits_advice.mjs';
import { bases } from './settings_base.mjs';

const wrong = [5, -1, 'no such word', true, null, { nosuch: 1 }, [[1]], [{ nosuch: 1 }]];
const answerText = /^x \((\w+)\): "([^"/]+)[^"]*" is ([^;]+); (.+)$/;
const boundText = /^x \(\w+\): "\w+" is 1; (?:at least|at most|more than|less than) -?[\d.]+$/;
const follows = [
  [/^one of ([^,]+)/, (found) => found[1].replace(/ or \{.*/, '')],
  [/^(?:at least|at most) (-?[\d.]+)/, (found) => Number(found[1])],
  [/^more than (-?[\d.]+)/, (found) => Number(found[1]) + 0.5],
  [/^less than (-?[\d.]+)/, (found) => Number(found[1]) - 0.5],
  [/^a string\b/, () => 'word'],
  [/^a number\b/, () => 1],
  [/^true or false\b/, () => true],
  [/^the id of a component/, () => 'after'],
  [/^a list of component ids/, () => ['after']],
  [/^a list\b/, () => []],
  [/^\{"event"\}/, () => ({ event: { name: 'go' } })],
  [/^\{"@path"\}/, () => ({ '@path': '/refused' })],
];

function followed(expected) {
  for (const [text, value] of follows) {
    const found = expected.match(text);
    if (found) return { value: value(found) };
  }
  return null;
}

const placeOf = ({ component, name }) => `${component.name}.${name}`;

// What the protocol says to each page, all of them in one run of the runner: null, or its first refusal.
function refusalsTo(answers, all, asked) {
  const messages = [];
  const owners = [];
  for (const [index, { place, value }] of asked.entries()) {
    const page = [...pageWith(all, place, value), { version: '1.0', deleteSurface: { surfaceId: 'main' } }];
    messages.push(...page);
    owners.push(...page.map(() => index));
  }
  const said = asked.map(() => null);
  for (const { index, error } of answers(messages)) if (error) said[owners[index]] ??= error.message;
  return said;
}

// The refusal's fault, or the values it says are taken.
function judge(place, message) {
  const [, type, property, is, expected] = message.match(answerText) ?? [];
  if (type !== place.component.name || property !== place.name) return { fault: 'the refusal does not name the component, the property and what it takes' };
  const unsaid = (place.values ?? []).filter((word) => !expected.includes(word));
  if (unsaid.length > 0) return { fault: `the refusal does not name ${unsaid.join(', ')}` };
  const advice = is === 'unknown' ? null : followed(expected);
  return { expected, takes: [...(advice ? [advice.value] : []), ...(expected.endsWith('or {"@path"}') ? [{ '@path': '/refused' }] : [])] };
}

export function refusalsOf(answers, all) {
  const places = all.filter(({ name }) => bases[name]).flatMap((component) => component.properties.map(({ name, values }) => ({ component, name, values })));
  const asked = places.flatMap((place) => [{ place, value: undefined }, ...wrong.map((value) => ({ place, value }))]);
  const said = refusalsTo(answers, all, asked);
  const faults = [];
  const advice = [];
  const judged = new Set();
  for (const [index, { place, value }] of asked.entries()) {
    const message = said[index];
    if (value === undefined && message && !message.includes(`"${place.name}" is missing`)) faults.push(`${placeOf(place)}: its page in settings_base.mjs is refused: ${message}`);
    if (value === undefined || !message || judged.has(`${placeOf(place)} ${message}`)) continue;
    judged.add(`${placeOf(place)} ${message}`);
    const { fault, expected, takes } = judge(place, message);
    if (fault) faults.push(`${placeOf(place)}: ${fault}: ${message}`);
    else advice.push(...takes.map((each) => ({ place, value: each, expected })));
  }
  const again = refusalsTo(answers, all, advice);
  for (const [index, { place, expected }] of advice.entries()) {
    if (expected.startsWith('a number') && boundText.test(again[index] ?? '')) continue;
    if (again[index]?.includes(`"${place.name}`)) faults.push(`${placeOf(place)}: says it takes ${expected}, and refuses that: ${again[index]}`);
  }
  return { properties: places.length, refusals: judged.size, played: advice.length, faults };
}
