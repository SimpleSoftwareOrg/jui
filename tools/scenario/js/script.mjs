// The relation `script`: a scenario that types or filters, once as written and once in Cyrillic. Each Latin letter a person reads or types
// becomes the Cyrillic one of the same place and case (a to а, b to б, ..., z to щ), so the order of the words stays and the letters can be
// told back. What the page is made of (ids, names, paths, enums, formats, addresses) stays as it is.
const letters = 26;
const alphabets = [['a', 'а'], ['A', 'А']].map((pair) => pair.map((letter) => letter.codePointAt(0)));
const shifted = (text, from, to) => text.replace(/\p{L}/gu, (letter) => {
  const code = letter.codePointAt(0);
  const alphabet = alphabets.find((each) => code >= each[from] && code < each[from] + letters);
  return alphabet ? String.fromCodePoint(code - alphabet[from] + alphabet[to]) : letter;
});
const cyrillic = (text) => shifted(text, 0, 1);
const latin = (text) => shifted(text, 1, 0);

const wordKeys = new Set(['label', 'text', 'title', 'description', 'placeholder', 'message', 'value', 'values', 'help', 'extra', 'subtitle', 'content', 'summary', 'caption']);
const comparing = new Set(['equals', 'notEquals', 'contains', 'startsWith', 'endsWith', 'in', 'or', 'and', 'not', 'if']);
const clause = /^(\w+:contains:)(.*)$/s;
const madeOf = /^\S+@\S+$|^(\/|[a-z][a-z0-9+.-]*:\/\/|data:|pattern:|broken:)|^\d{4}-\d\d(-\d\d)?(T|$)|^#[0-9a-f]{3,8}$|^\w+:(asc|desc|eq|ge|le)\b/i;

function words(text) {
  if (text.split(',').some((each) => clause.test(each))) return text.split(',').map((each) => each.replace(clause, (_, head, sought) => head + cyrillic(sought))).join(',');
  return madeOf.test(text) ? text : text.replace(/\$\{[^}]*\}|[^$]+|\$/g, (piece) => (piece.startsWith('${') ? piece : cyrillic(piece)));
}

const pathOf = (value) => value?.['@path'] ?? value?.path;
const leaf = (path) => path.split('/').filter((part) => part && !/^\d+$/.test(part)).at(-1) ?? '';

// The names of the data that a setting reads which is not words (an icon, a colour, a sort), and the names of the pages of a NavHost, which
// its stack in the data holds too. A Modal's content is the id of a component. What an action sends is no setting: a field's words stay words.
function settingsIn(value, key, out) {
  if (Array.isArray(value)) value.forEach((each) => settingsIn(each, key, out));
  else if (value && typeof value === 'object') {
    const path = pathOf(value);
    if (typeof path === 'string' && !wordKeys.has(key) && !['filter', 'children', 'options', 'rows', 'args', 'a', 'b'].includes(key)) out.add(leaf(path));
    (Array.isArray(value.routes) ? value.routes : []).forEach((route) => out.add(`route ${route}`));
    Object.entries(value).filter(([name]) => name !== 'action').forEach(([name, each]) => settingsIn(each, name === 'args' || name === '@path' ? key : name, out));
  }
}

function component(value, key, reads) {
  if (typeof value === 'string') return (wordKeys.has(key) || key === 'filter') && !reads.has(`id ${key} ${value}`) ? words(value) : value;
  if (Array.isArray(value)) return value.map((each) => component(each, key, reads));
  if (!value || typeof value !== 'object') return value;
  if (value['@call']) {
    const args = Object.fromEntries(Object.entries(value.args ?? {}).map(([name, each]) => {
      const spoken = value['@call'] === 'formatString' || comparing.has(value['@call']);
      return [name, component(each, spoken ? 'value' : name === 'value' ? 'raw' : name, reads)];
    }));
    return { ...value, args };
  }
  return Object.fromEntries(Object.entries(value).map(([name, each]) => [name, ['@path', 'path', 'action', 'id', 'component'].includes(name) ? each : component(each, name, reads)]));
}

function data(value, key, settings) {
  if (typeof value === 'string') return settings.has(key) || settings.has(`route ${value}`) ? value : words(value);
  if (Array.isArray(value)) return value.map((each) => data(each, key, settings));
  if (!value || typeof value !== 'object') return value;
  return Object.fromEntries(Object.entries(value).map(([name, each]) => [name, data(each, name, settings)]));
}

const lettersIn = (text) => typeof text === 'string' && /[a-z]/i.test(text);

export function typesOrFilters(entries) {
  return entries.some(({ value }) => lettersIn(value.type) || lettersIn(value.ime?.text) || /:contains:/.test(JSON.stringify(value)));
}

export function inCyrillic(entries) {
  const settings = new Set();
  for (const { value } of entries) settingsIn(value.updateComponents?.components, '', settings);
  const ids = entries.flatMap(({ value }) => value.updateComponents?.components ?? []).map(({ id }) => `id content ${id}`);
  ids.forEach((id) => settings.add(id));
  return entries.map(({ line, value }) => {
    if (value.updateComponents) {
      const update = value.updateComponents;
      return { line, value: { ...value, updateComponents: { ...update, components: update.components.map((each) => component(each, '', settings)) } } };
    }
    if (value.updateDataModel) return { line, value: { ...value, updateDataModel: { ...value.updateDataModel, value: data(value.updateDataModel.value, leaf(value.updateDataModel.path ?? ''), settings) } } };
    if (typeof value.type === 'string') return { line, value: { ...value, type: cyrillic(value.type) } };
    if (value.ime?.text) {
      const at = (bytes) => Buffer.byteLength(cyrillic(Buffer.from(value.ime.text).subarray(0, bytes).toString()));
      const { text, start = 0, end = 0 } = value.ime;
      return { line, value: { ...value, ime: { ...value.ime, text: cyrillic(text), start: at(start), end: at(end) } } };
    }
    return { line, value };
  });
}

const spoken = (held) => (held?.kind === 'string' ? { ...held, value: Buffer.from(held.value, 'hex').toString() } : held);

const textRecord = '2';
// The words drawn, but not those of a field: its value is in the data, and a long one is cut where the width of the letters ends it.
function drawnWords({ draws, owners, nodes }) {
  const fields = new Set(nodes.filter(({ texts }) => texts[1]).map(({ numbers }) => numbers[0]));
  const texts = draws.filter((_, index) => !fields.has(owners[index])).map((draw) => draw.split(' ')).filter(([kind]) => kind === textRecord);
  return texts.map((record) => (record[7] === '-' ? '' : Buffer.from(record[7], 'hex').toString())).join('').replace(/\s/g, '');
}

function heard({ result, names }) {
  const kept = { actions: result.shown, data: Object.fromEntries(Object.entries(result.data).map(([path, held]) => [path, spoken(held)])), focus: [names.components[result.focus[0]]?.componentId ?? result.focus[0], result.focus[1]], rows: result.a11yRows.map((row) => row.name), tree: result.nodes.map(({ numbers }) => numbers.slice(0, 2).join(' ')), drawn: [drawnWords(result)] };
  return JSON.parse(latin(JSON.stringify(kept)));
}

// The letters told back, the same actions, data, focus, rows, tree of components and drawn words. Where a line breaks differs with the width of the letters.
export function wordsDifference(one, two) {
  if (!one.result || !two.result) return 'no result';
  const [from, to] = [heard(one), heard(two)];
  for (const what of Object.keys(from)) {
    const parts = new Set([...Object.keys(from[what]), ...Object.keys(to[what])]);
    const part = [...parts].find((key) => JSON.stringify(from[what][key]) !== JSON.stringify(to[what][key]));
    if (part !== undefined) return `${what} ${part}: ${JSON.stringify(from[what][part]) ?? '(none)'} against ${JSON.stringify(to[what][part]) ?? '(none)'}`;
  }
  return null;
}
