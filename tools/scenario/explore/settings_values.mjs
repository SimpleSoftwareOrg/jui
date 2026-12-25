// The values settings.mjs tries for a setting: only such as the catalog accepts for it, so that a value of another kind (a number where a date
// stands, read as another setting) never passes for the setting doing something (#1158). A list also gives its fields: `steps` of a StepMap is
// one setting, `steps.wait` another.
const bound = (path) => ({ '@path': path });
export const spare = { id: 'spare', component: 'Text', text: 'Spare' };

const texts = ['Zed', 'two', '/home', '2026-12-23', '2027-06-01', '2026-01-05'];
const numbers = [0, 1, 2, 3, 0.5, 100, 1000, -5];
const isBound = (value) => value !== null && typeof value === 'object' && !Array.isArray(value) && Object.keys(value).some((key) => key === '@path' || key === '@call');
const isText = (value) => typeof value === 'string';
const listOf = (accepts) => (value) => Array.isArray(value) && value.every(accepts);
const always = () => true;

// `accepts` says whether the catalog takes a value, `tried` are values of the kind, `dynamic` takes a path too, `listed` is a closed list of words.
const text = { accepts: isText, tried: texts };
const flag = { accepts: (value) => typeof value === 'boolean', tried: [true, false] };
const number = { accepts: Number.isFinite, tried: numbers };
const child = { accepts: isText, tried: [spare.id] };
const kinds = {
  string: text, boolean: flag, number, weight: number, component_id: child, child,
  dynamic_string: { ...text, dynamic: true }, dynamic_boolean: { ...flag, dynamic: true }, dynamic_number: { ...number, dynamic: true },
  dynamic_string_list: { accepts: listOf(isText), tried: [['two'], ['one', 'two']], dynamic: true },
  number_list: { accepts: listOf((value) => value === null || Number.isFinite(value)), tried: [[9, 1, 4], [2, 2]], dynamic: true },
  dynamic_value: { accepts: always, tried: [...texts, ...numbers, true, false], dynamic: true },
  child_list: { accepts: (value) => listOf(isText)(value) || isText(value?.path) || isText(value?.componentId), tried: [[spare.id]] },
  action: { accepts: (value) => value?.event !== undefined || value?.functionCall !== undefined, tried: [{ event: { name: 'other' } }, { event: { name: 'third' } }] },
  binding: { accepts: isBound, tried: [bound('/text'), bound('/chosen')] },
  array: { accepts: Array.isArray, tried: [] },
};

const snake = (name) => name.replace(/(?<=[a-z])[A-Z]/g, (letter) => `_${letter}`).toLowerCase();
const words = (values, dynamic) => ({ accepts: (value) => values.includes(value), tried: values, listed: values, dynamic });

// The basic catalog names no schema for the entries of its lists.
const basicFields = {
  'Tabs.tabs': { title: 'dynamic_string', child: 'component_id' },
  'ChoicePicker.options': { label: 'dynamic_string', value: 'string' },
};

function within(kind, { minimum = -Infinity, maximum = Infinity, type }) {
  const accepts = (value) => kind.accepts(value) && value >= minimum && value <= maximum && (type !== 'integer' || Number.isInteger(value));
  return { ...kind, accepts, tried: kind.tried.filter(accepts) };
}

function kindOfReference(reference, document) {
  const name = reference.split('/').at(-1);
  const kind = kinds[snake(name)];
  if (kind) return kind;
  const local = reference.startsWith('#/$defs/') ? document.$defs?.[name] : null;
  if (!local) throw new Error(`settings_values.mjs has no values for ${reference}`);
  return kindOfSchema(local, document);
}

// What a schema of a package's catalog accepts.
export function kindOfSchema(schema, document) {
  if (schema.$ref) return kindOfReference(schema.$ref, document);
  if (schema.enum) return words(schema.enum, false);
  const forms = schema.oneOf ?? schema.anyOf;
  if (forms) {
    const isPath = (form) => form.properties?.['@path'] || /\/(DataBinding|FunctionCall)$/.test(form.$ref ?? '');
    const others = forms.filter((form) => !isPath(form));
    if (others.length === 0) return kinds.binding;
    return { ...kindOfSchema(others[0], document), dynamic: others.length < forms.length };
  }
  if (schema.type === 'array') return { ...kinds.array, ...(schema.items?.type === 'string' ? { tried: [['/home'], ['/more', '/home']] } : {}) };
  if (schema.type === 'integer' || schema.type === 'number') return within(number, schema);
  if (schema.type === 'object' && schema.properties?.['@path']) return kinds.binding;
  if (!kinds[schema.type]) throw new Error(`settings_values.mjs has no values for ${JSON.stringify(schema).slice(0, 120)}`);
  return kinds[schema.type];
}

function fieldsOfSchema(schema, document) {
  const items = [schema, ...(schema.oneOf ?? schema.anyOf ?? [])].find((form) => form.items?.properties)?.items.properties ?? {};
  return Object.entries(items).map(([name, each]) => ({ name, kind: kindOfSchema(each, document) }));
}

export function schemaSetting(schema, document) {
  return { takes: kindOfSchema(schema, document), fields: fieldsOfSchema(schema, document) };
}

export function basicSetting(component, { name, kind, values }) {
  if (kind === 'enum' || kind === 'dynamic_enum') return { takes: words(values, kind === 'dynamic_enum'), fields: [] };
  const named = basicFields[`${component}.${name}`];
  if (!kinds[kind] || (kind === 'array' && !named)) throw new Error(`settings_values.mjs has no values for ${component}.${name}, a ${kind}`);
  return { takes: kinds[kind], fields: Object.entries(named ?? {}).map(([field, each]) => ({ name: field, kind: kinds[each] })) };
}

const held = (value, data) => (value?.['@path'] ? value['@path'].split('/').slice(1).reduce((at, part) => at?.[part], data) : value);
const different = (values) => [...new Map(values.map((value) => [JSON.stringify(value), value])).values()];

// The values tried for a setting, the one of its page first: `own` from settings_base.mjs, else those of its kind and, for a list, the list of
// the page shorter and turned round.
export function valuesOf(kind, current, own, data) {
  const list = held(current, data);
  const fromList = Array.isArray(list) && list.length > 1 ? [list.slice(0, -1), [...list].reverse()] : [];
  const all = [...(current === undefined ? [] : [current]), ...(own ?? [...fromList, ...kind.tried, ...(kind.dynamic ? [bound('/text')] : [])])];
  return different(all).filter((value) => (isBound(value) ? kind.dynamic || kind.accepts(value) : kind.accepts(value)));
}

// The pages of a field: the list of the page with the field of one entry changed, or without it, in the property or behind its path.
export function entriesWith(current, data, field) {
  const list = held(current, data);
  if (!Array.isArray(list)) return [];
  return list.slice(0, 3).map((entry, at) => {
    const other = (value) => list.map((each, index) => {
      if (index !== at) return each;
      const { [field.name]: left, ...rest } = each;
      return value === undefined ? rest : { ...rest, [field.name]: value };
    });
    return { without: other(undefined), given: valuesOf(field.kind, entry[field.name], undefined, data).map((value) => [value, other(value)]) };
  });
}
export const pathOf = (value) => (value?.['@path'] ? value['@path'].slice(1) : null);
