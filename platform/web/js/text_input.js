import { bytesBefore, clock, committed, keyCode, keyPhase, longestText, textPhase } from './main.js';

// The text input of the hidden textarea (docs/web-driver.md): what a keyboard does in it becomes text records.
const encoder = new TextEncoder();
const decoder = new TextDecoder();

function regionOf(text, word, start, end) {
  for (let at = Math.max(0, end - word.length); word && at <= start; at++) if (text.startsWith(word, at)) return [at, at + word.length];
  return [start, end];
}

const keeps = (before, value, from, to) => value.length >= from + before.length - to && value.startsWith(before.slice(0, from)) && value.endsWith(before.slice(to));

// Two units of a letter outside the basic plane (an emoji) stay together: a piece never begins or ends between them.
const splits = (text, at) => at > 0 && at < text.length && text.codePointAt(at - 1) > 0xffff;
const whole = (text, head, tail) => [head - splits(text, head), text.length - tail + splits(text, text.length - tail)];

// The one piece in which `value` differs from `before`: what lies between the longest equal beginning and the longest equal end, and no less
// than from `start` to `end`.
function changedRegion(before, value, start = Math.min(before.length, value.length), end = 0) {
  let [head, tail] = [0, 0];
  while (head < start && before[head] === value[head]) head++;
  while (tail < Math.min(before.length - Math.max(end, head), value.length - head) && before.at(-1 - tail) === value.at(-1 - tail)) tail++;
  return whole(before, head, tail);
}

// The same, or the selection, where the text around it stayed.
const difference = (before, value, start, end) => (keeps(before, value, start, end) ? [start, end] : changedRegion(before, value));

// The textarea leads (#1199): what the keyboard left in it stays there, and the core gets the piece that differs. Until the core has seen the
// last of those records (`asked`), its answers are older than the textarea and only place it. An obscured field's textarea is emptied.
// `mirror`, `start` and `end` are the text and the selection that the core was told last, or told the page last.
export function createTextInput(textarea, batch, add, life) {
  let mirror = '';
  let mirrored = false;
  let stateStart = 0;
  let stateEnd = 0;
  let asked = 0;
  let writing = false;
  // The composition: the text and the selection before it, the word it began on, and what of the text lies before and after it. Until a letter
  // changes, `partBase` is null.
  let composing = false;
  let partBefore = '';
  let partWord = '';
  let partUpdate;
  let partCaret;
  let partBase = null;
  let partTail = 0;
  const masked = textarea.type === 'password';
  const tell = (write) => { add(write); asked = batch.sequence; };
  const text = (phase, start, end, string = '') => tell(() => batch.text(clock(), phase, start, end, string));
  const commit = (string) => { if (string) tell(() => committed(batch, clock(), string.slice(0, longestText))); };
  const erase = () => [keyPhase.down, keyPhase.up].forEach((phase) => tell(() => batch.key(clock(), phase, keyCode('Delete'), 0, 0)));
  const at = (units) => bytesBefore(mirror, units);
  const write = (value, start, end) => {
    writing = true;
    if (textarea.value !== value) textarea.value = value;
    if (textarea.selectionStart !== start || textarea.selectionEnd !== end) textarea.setSelectionRange(start, end);
    writing = false;
  };

  // An Android keyboard marks the word at the caret as its composition before anything is typed, and gives it up when the caret moves (#1199).
  // Until a letter changes there is nothing to commit, and the text and the selection go on both ways as without a composition.
  const busy = () => composing && (partBase !== null || (!writing && textarea.value !== partBefore));

  // The browser tells of a new selection only later (`selectionchange`): one that is there already goes to the core first, or this answer would
  // put the old one over it, and the next key would change what the person did not choose (#1394).
  const show = (edit, seen) => {
    if (!busy()) select();
    if (seen < asked || busy()) return;
    const bytes = encoder.encode(edit.text);
    const unit = (offset) => decoder.decode(bytes.subarray(0, offset)).length;
    const [start, end] = [unit(Math.min(edit.start, edit.end)), unit(Math.max(edit.start, edit.end))];
    mirror = edit.text;
    mirrored = true;
    stateStart = start;
    stateEnd = end;
    if (composing) { partBefore = edit.text; partCaret = [start, end]; }
    write(edit.text, start, end);
  };

  const select = () => {
    const { selectionStart, selectionEnd, selectionDirection } = textarea;
    if (writing || document.activeElement !== textarea || (selectionStart === stateStart && selectionEnd === stateEnd)) return;
    [stateStart, stateEnd] = [selectionStart, selectionEnd];
    if (composing) partCaret = [selectionStart, selectionEnd];
    const [anchor, caret] = [at(selectionStart), at(selectionEnd)];
    text(textPhase.selection, ...(selectionDirection === 'backward' ? [caret, anchor] : [anchor, caret]));
  };

  const keep = (caret) => {
    if (masked) write('', 0, 0);
    mirror = textarea.value;
    stateStart = stateEnd = Math.min(caret, mirror.length);
    select();
  };

  // Letters typed at the caret or over the selection go as they are, and a deletion beside a lone caret by its distance from it: they are right
  // even in a text that the agent has just changed. A piece that takes the place of another one goes by its place in the text, as one step
  // to undo.
  const replace = (from, to, piece) => {
    const selected = from === stateStart && to === stateEnd;
    if (piece) {
      if (!selected) text(to > from ? textPhase.compose_region : textPhase.selection, at(from), at(to));
      return commit(piece);
    }
    if (stateStart === stateEnd && from <= stateStart && to >= stateEnd) return text(textPhase.delete_surrounding, at(stateStart) - at(from), at(to) - at(stateEnd));
    if (!selected) text(textPhase.selection, at(from), at(to));
    return erase();
  };

  // An obscured field leaves nothing behind when it is left or the page goes into the background.
  const forget = () => {
    composing = false;
    mirror = '';
    stateStart = stateEnd = 0;
    write('', 0, 0);
  };

  const settle = (value) => {
    const [start, end] = partCaret;
    let [from, to] = regionOf(partBefore, partWord, start, end);
    if (!keeps(partBefore, value, from, to)) [from, to] = changedRegion(partBefore, value, start, end);
    [partBase, partTail] = [from, partBefore.length - to];
    if (to > from) text(textPhase.compose_region, bytesBefore(partBefore, from), bytesBefore(partBefore, to));
  };

  const compose = () => {
    const { value, selectionStart, selectionEnd } = textarea;
    if (partBase === null) settle(value);
    const composed = value.slice(partBase, value.length - partTail);
    const within = (index) => bytesBefore(composed, index - partBase);
    text(textPhase.preedit, within(selectionStart), within(selectionEnd), composed);
  };

  const type = () => {
    const { value } = textarea;
    const [from, to] = difference(mirror, value, stateStart, stateEnd);
    const stop = value.length - (mirror.length - to);
    if (value !== mirror || stateStart !== stateEnd) replace(from, to, value.slice(from, stop));
    keep(stop);
  };

  document.addEventListener('selectionchange', () => busy() || select(), life);
  textarea.addEventListener('blur', () => {
    asked = 0;
    if (masked) forget();
  });
  if (masked) document.addEventListener('visibilitychange', () => document.hidden && forget(), life);
  // A keyboard deletes beside the caret by selecting the letters first; that selection is not the person's, and the core need not hear of it.
  const besideCaret = ({ inputType }) => inputType.startsWith('delete') && stateStart === stateEnd && textarea.selectionStart <= stateStart && textarea.selectionEnd >= stateEnd;
  textarea.addEventListener('beforeinput', (event) => composing || besideCaret(event) || select());
  textarea.addEventListener('compositionstart', (event) => {
    select();
    composing = true;
    partBefore = textarea.value;
    partWord = event.data || '';
    partUpdate = undefined;
    partCaret = [textarea.selectionStart, textarea.selectionEnd];
    partBase = null;
    partTail = 0;
  });
  textarea.addEventListener('compositionupdate', (event) => {
    if (composing && partBase === null) [partWord, partUpdate] = [partUpdate ?? partWord, event.data];
  });
  textarea.addEventListener('compositionend', () => {
    const { value } = textarea;
    if (busy()) {
      if (partBase === null) settle(value);
      const composed = value.slice(partBase, value.length - partTail);
      if (composed) commit(composed);
      else text(textPhase.preedit, 0, 0);
      keep(value.length - partTail);
    }
    composing = false;
  });
  // What a browser or an extension puts into an element that nobody edits is not the person's: it goes away again.
  const edited = () => document.activeElement === textarea && !textarea.readOnly;
  textarea.addEventListener('input', () => (!edited() ? write(mirror, stateStart, stateEnd) : composing ? compose() : type()));
  return { show, forget, composing: () => composing, mirrors: () => mirrored && !composing };
}
