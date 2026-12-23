import { bytesBefore, clock, committed, longestText, microseconds, textPhase } from './main.js';

// The text input of the hidden textarea (docs/web-driver.md): what a keyboard does in it becomes text records.
const encoder = new TextEncoder();
const decoder = new TextDecoder();

// An Android keyboard marks the word at the caret as its composition before anything is typed, and gives it up when the caret moves (#1199).
// Until a letter changes there is nothing to commit, and the text and the selection go on both ways as without a composition.
export const untouched = (textarea, state) => state.composing && state.base === null && (state.writing || textarea.value === state.before);

export function mirror(textarea, state, edit) {
  const bytes = encoder.encode(edit.text);
  const unit = (offset) => decoder.decode(bytes.subarray(0, offset)).length;
  state.mirror = state.before = edit.text;
  state.mirrored = true;
  state.start = unit(Math.min(edit.start, edit.end));
  state.end = unit(Math.max(edit.start, edit.end));
  state.caret = [state.start, state.end];
  state.writing = true;
  if (textarea.value !== edit.text) textarea.value = edit.text;
  if (textarea.selectionStart !== state.start || textarea.selectionEnd !== state.end) textarea.setSelectionRange(state.start, state.end);
  state.writing = false;
}

function regionOf(text, word, start, end) {
  for (let at = Math.max(0, end - word.length); word && at <= start; at++) if (text.startsWith(word, at)) return [at, at + word.length];
  return [start, end];
}

const keeps = (before, value, from, to) => value.length >= from + before.length - to && value.startsWith(before.slice(0, from)) && value.endsWith(before.slice(to));

function changedRegion(before, value, start, end) {
  let [head, tail] = [0, 0];
  while (head < start && before[head] === value[head]) head++;
  while (tail < before.length - end && tail < value.length - head && before.at(-1 - tail) === value.at(-1 - tail)) tail++;
  return [head, before.length - tail];
}

export function listenText(textarea, input) {
  const { batch, add, state } = input;
  const commit = (event, text) => {
    const kept = text.slice(0, longestText);
    if (kept) add(() => committed(batch, microseconds(event), kept));
  };
  const follow = () => {
    const { selectionStart, selectionEnd, selectionDirection } = textarea;
    if (state.writing || document.activeElement !== textarea || (selectionStart === state.start && selectionEnd === state.end)) return;
    state.caret = [state.start, state.end] = [selectionStart, selectionEnd];
    const [anchor, caret] = [selectionStart, selectionEnd].map((units) => bytesBefore(state.mirror, units));
    add(() => batch.text(clock(), textPhase.selection, ...(selectionDirection === 'backward' ? [caret, anchor] : [anchor, caret]), ''));
  };
  document.addEventListener('selectionchange', () => {
    if (!state.composing || untouched(textarea, state)) follow();
  });
  const restore = () => {
    textarea.value = state.mirror;
    textarea.setSelectionRange(state.start, state.end);
  };
  const settle = (event, value) => {
    const { before, word, caret: [start, end] } = state;
    let [from, to] = regionOf(before, word, start, end);
    if (!keeps(before, value, from, to)) [from, to] = changedRegion(before, value, start, end);
    [state.base, state.tail] = [from, before.length - to];
    if (to > from) add(() => batch.text(microseconds(event), textPhase.compose_region, bytesBefore(before, from), bytesBefore(before, to), ''));
  };
  textarea.addEventListener('compositionstart', (event) => {
    state.composing = true;
    Object.assign(state, { before: textarea.value, word: event.data || '', update: null, caret: [textarea.selectionStart, textarea.selectionEnd], base: null });
  });
  textarea.addEventListener('compositionupdate', (event) => {
    if (state.base === null) [state.word, state.update] = [state.update ?? state.word, event.data];
  });
  textarea.addEventListener('compositionend', (event) => {
    const idle = untouched(textarea, state);
    state.composing = false;
    if (idle) return;
    if (state.base === null) settle(event, textarea.value);
    add(() => batch.text(microseconds(event), textPhase.preedit, 0, 0, ''));
    commit(event, textarea.value.slice(state.base, textarea.value.length - state.tail));
    restore();
  });
  textarea.addEventListener('input', (event) => {
    const { value, selectionStart, selectionEnd } = textarea;
    if (state.composing || event.isComposing) {
      if (state.base === null) settle(event, value);
      const composed = value.slice(state.base, value.length - state.tail);
      const at = (index) => bytesBefore(composed, index - state.base);
      add(() => batch.text(microseconds(event), textPhase.preedit, at(selectionStart), at(selectionEnd), composed));
      return;
    }
    const before = state.mirror;
    let [head, tail] = [state.start, before.length - state.end];
    if (!value.startsWith(before.slice(0, head)) || !value.endsWith(before.slice(state.end)) || value.length < head + tail) {
      [head, tail] = [0, 0];
      add(() => batch.text(microseconds(event), textPhase.selection, 0, encoder.encode(before).length, ''));
    }
    commit(event, value.slice(head, value.length - tail));
    restore();
  });
}
