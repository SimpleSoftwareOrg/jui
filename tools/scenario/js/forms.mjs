// The form each line of a scenario takes (docs/scenarios.md). Another one was taken apart all the same: {"hover": "delete"} became the point
// ("d", "e"), nothing was hovered, and the picture was stored as the hovered one (#1762).
const numbers = (least, most) => (value) => Array.isArray(value) && value.length >= least && value.length <= most && value.every(Number.isFinite);
const strings = (value) => Array.isArray(value) && value.every((word) => typeof word === 'string');
const object = (value) => typeof value === 'object' && value !== null && !Array.isArray(value);
const text = (value) => typeof value === 'string';
const fields = (known) => (value) => object(value) && Object.entries(known).every(([key, holds]) => value[key] === undefined || holds(value[key]));

const imeKeys = { phase: text, text, start: Number.isFinite, end: Number.isFinite };
const imeForm = (value) => fields(imeKeys)(value) && value.phase !== undefined && Object.keys(value).every((key) => key in imeKeys);

const rowCell = (value) => Array.isArray(value) && value.length <= 2 && (value.length < 1 || Number.isFinite(value[0]) || text(value[0])) && (value.length < 2 || Number.isFinite(value[1]));
const forms = {
  hover: ['[x, y]', numbers(2, 2)],
  scroll: ['[x, y, down] or [x, y, down, across]', numbers(3, 4)],
  viewport: ['[width, height] or [width, height, scale]', numbers(2, 3)],
  pointer: ['["down", x, y, modifier...], also "up", "move" and "cancel"', (value) => Array.isArray(value) && text(value[0]) && value[0] !== 'scroll'
    && numbers(2, 2)(value.slice(1, 3)) && strings(value.slice(3))],
  key: ['"name" or ["name", modifier...]', (value) => text(value) || (strings(value) && value.length > 0)],
  type: ['"text"', text],
  leave: ['true', (value) => value === true],
  frame: ['a wall clock or true', (value) => value === true || Number.isFinite(value)], // true: a frame whose wall clock does not matter, as sweeps write it
  time: ['a number', Number.isFinite],
  refused: ['a number', Number.isFinite],
  bound: ['a number', Number.isFinite],
  ime: ['{"phase": "preedit", "text": "...", "start": 0, "end": 0}', imeForm],
  preferences: ['{"scheme": "dark", "contrast": "high", "motion": "reduced", "textScale": 150, "scroll": "ios"}, or some of them',
    fields({ scheme: text, contrast: text, motion: text, textScale: Number.isFinite, scroll: text })],
  burst: ['[step, ...]', (value) => Array.isArray(value) && value.length > 0 && value.every(object)],
  tap: ['"componentId", ["componentId", item] or ["surfaceId", "componentId", item]', (value) => text(value) || (Array.isArray(value) && value.length > 0 && value.length < 4 && value.some(text))],
  a11y: ['["action", TARGET, argument, [row, column]]', (value) => Array.isArray(value) && text(value[0]) && value.length > 1 && value.length < 5 && Number.isFinite(value[2] ?? 0) && rowCell(value[3] ?? [])],
  agent: ['"start" or "respond"', (value) => value === 'start' || value === 'respond'],
  packages: ['"load"', (value) => value === 'load'],
  expect: ['{...}', object],
  record: ['the name of a kind', text],
};

// What a line may say beside its step. Anything else was read by nobody: a second step in one line did not play, and a misspelled "time" did not count.
const timed = ['time'];
const beside = {
  hover: timed, scroll: timed, viewport: timed, pointer: timed, key: timed, type: timed, leave: timed, frame: ['time', 'jump'], refused: timed, ime: timed,
  preferences: timed, burst: [], tap: timed, a11y: timed, agent: ['actions'], packages: ['bound'], expect: [], record: ['time', 'values'], scenario: [],
};

function checkForms(value) {
  for (const [name, [form, holds]] of Object.entries(forms)) {
    if (value[name] !== undefined && !holds(value[name])) throw new Error(`${name}: ${JSON.stringify(value[name])} is not ${form}`);
  }
}

function checkValues({ kinds }, { record, values = {} }) {
  const known = kinds[record]?.fields.map((field) => field.name).filter((name) => name !== 'time') ?? Object.keys(values);
  const unread = Object.keys(values).filter((name) => !known.includes(name));
  if (unread.length) throw new Error(`record ${record}: nothing reads ${unread.join(', ')} in "values"${unread.includes('time') ? ' (a line has its "time" beside them)' : ''}; known: ${known.join(', ')}`);
}

export function checkForm(table, value) {
  checkForms(value);
  if (value.record !== undefined) checkValues(table, value);
  (value.burst ?? []).forEach((entry) => checkForm(table, entry));
}

// Only for the lines of a file: a sweep gives every line of its own a time.
export function unreadKeys(entries) {
  for (const { line, value } of entries) {
    const unread = value.version !== undefined ? [] : [value, ...(value.burst ?? [])].flatMap(unreadIn);
    if (unread.length) return `line ${line}: ${unread[0]}`;
  }
  return null;
}

function unreadIn(value) {
  const step = Object.keys(value).find((key) => key in beside);
  if (!step) return [`unknown step ${JSON.stringify(value)}`];
  const unread = Object.keys(value).filter((key) => key !== step && !beside[step].includes(key));
  return unread.length ? [`${step}: nothing reads ${unread.join(', ')} beside it; one step a line, known beside it: ${beside[step].join(', ') || 'nothing'}`] : [];
}
