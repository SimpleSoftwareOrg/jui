import { bytesBefore, clock, committed, keyCode, keyPhase, longestText, textPhase } from './main.js';

// The text input of the hidden textarea (docs/web-driver.md): what a keyboard does in it becomes text records. main.js loads this file after
// the first picture; `last` is what the core said of the field before the file was there.
const encoder = new TextEncoder();
const decoder = new TextDecoder();
const letterSize = 16;
const linesEdit = 128;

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

let facesMade = 0;

// The textarea leads (#1199): what the keyboard left in it stays there, and the core gets the piece that differs. Until the core has seen the
// last of those records (`asked`), its answers are older than the textarea and only place it. An obscured field's textarea is emptied.
// `mirror`, `start` and `end` are the text and the selection that the core was told last, or told the page last.
export function createTextInput(textarea, batch, add, life, last) {
  const state = { mirror: '', start: 0, end: 0, asked: 0 };
  // The composition: the text and the selection before it, the word it began on, and what of the text lies before and after it. Until a letter
  // changes, `base` is null.
  let part;
  const masked = textarea.type === 'password';
  const line = { down: 0, key: 0 };
  const families = [];
  // On iOS a textarea breaks lines at each of the blanks at their end.
  textarea.style.cssText += 'font-family:sans-serif;transform-origin:0 0;box-sizing:border-box;font-variant-ligatures:none;text-rendering:geometricPrecision;line-break:auto;-webkit-text-size-adjust:100%';
  const tell = (write) => { add(write); state.asked = batch.sequence; };
  const text = (phase, start, end, string = '') => tell(() => batch.text(clock(), phase, start, end, string));
  const commit = (string) => { if (string) tell(() => committed(batch, clock(), string.slice(0, longestText))); };
  const erase = () => [keyPhase.down, keyPhase.up].forEach((phase) => tell(() => batch.key(clock(), phase, keyCode('Delete'), 0, 0)));
  const at = (units) => bytesBefore(state.mirror, units);
  const write = (value, start, end) => {
    state.writing = true;
    if (textarea.value !== value) [textarea.value, line.moved] = [value, line.down];
    if (textarea.selectionStart !== start || textarea.selectionEnd !== end) textarea.setSelectionRange(start, end);
    state.writing = false;
  };

  // An Android keyboard marks the word at the caret as its composition before anything is typed, and gives it up when the caret moves (#1199).
  // Until a letter changes there is nothing to commit, and the text and the selection go on both ways as without a composition.
  const busy = () => part && (part.base !== null || (!state.writing && textarea.value !== part.before));

  // The browser tells of a new selection only later (`selectionchange`): one that is there already goes to the core first, or this answer would
  // put the old one over it, and the next key would change what the person did not choose (#1394).
  const show = (edit, seen) => {
    state.answered = seen;
    if (!busy()) select();
    if (seen < state.asked || busy()) return;
    const bytes = encoder.encode(edit.text);
    const unit = (offset) => decoder.decode(bytes.subarray(0, offset)).length;
    const [start, end] = [unit(Math.min(edit.start, edit.end)), unit(Math.max(edit.start, edit.end))];
    Object.assign(state, { mirror: edit.text, mirrored: true, start, end });
    if (part) Object.assign(part, { before: edit.text, caret: [start, end] });
    write(edit.text, start, end);
  };

  const showFaces = (editor, faces) => {
    for (const bytes of faces) {
      const face = new FontFace(`jui${facesMade++}`, bytes);
      families.push(face.family);
      document.fonts.add(face);
      life.signal.addEventListener('abort', () => document.fonts.delete(face));
    }
    textarea.style.fontFamily = [...families, 'sans-serif'].join();
    editor.place();
  };

  // Under a finger the browser looks for the word in the textarea (#290), so its letters lie under the drawn ones: the same fonts, and the text
  // begins and wraps where the core's does (`inside`: how far the caret is from there, and the size of the letters, in CSS pixels). The letters
  // stay 16 px and the textarea is made smaller as a whole, because iOS zooms the page in on smaller ones and asks for the font size alone.
  // `caret`: how far it is from the field's left side, or null when no finger edits.
  const layText = (editor, caret, wide, high, { flags, inside: [across, down, size] = [] }) => {
    editor.showFaces ??= (faces) => showFaces(editor, faces);
    const field = caret !== null;
    const zoom = field ? size / letterSize : 1;
    const begin = field ? `${(caret - across) / zoom}px` : '0px';
    const wraps = !field || flags & linesEdit;
    const height = `${high / zoom}px`;
    const width = `${wide / zoom}px`;
    line.laid = field;
    line.down = field ? down / zoom : 0;
    line.next = line.down && [line.down, zoom, width, begin, families].join();
    return { transform: `scale(${zoom})`, width, height, lineHeight: height, whiteSpace: wraps ? 'pre-wrap' : 'pre', textIndent: wraps ? '0px' : begin, padding: wraps ? `0px ${begin}` : '0px' };
  };

  // To scroll makes the browser lay out the page at once: only when the line or the wrap is another, or when the browser has scrolled by itself,
  // as it does for a letter that does not fit and for a handle that is pulled. While no finger edits, the scroll offset is the browser's: an input
  // method opens its window at the browser's caret. What was scrolled to before counts for nothing then.
  const showLine = () => {
    if (!line.laid) line.key = null;
    if (!line.laid || (line.key === line.next && !line.moved)) return;
    textarea.scrollTo(0, line.down);
    Object.assign(line, { key: line.next, moved: false });
  };
  if (!masked) textarea.addEventListener('scroll', () => {
    line.moved = Math.abs(textarea.scrollTop - line.down) + textarea.scrollLeft >= 1;
    if (state.answered >= state.asked) showLine();
  });

  const select = () => {
    const { selectionStart, selectionEnd, selectionDirection } = textarea;
    if (state.writing || document.activeElement !== textarea || (selectionStart === state.start && selectionEnd === state.end)) return;
    [state.start, state.end] = [selectionStart, selectionEnd];
    if (part) part.caret = [selectionStart, selectionEnd];
    const [anchor, caret] = [at(selectionStart), at(selectionEnd)];
    text(textPhase.selection, ...(selectionDirection === 'backward' ? [caret, anchor] : [anchor, caret]));
  };

  const keep = (caret) => {
    if (masked) write('', 0, 0);
    state.mirror = textarea.value;
    state.start = state.end = Math.min(caret, state.mirror.length);
    select();
  };

  // Letters typed at the caret or over the selection go as they are, and a deletion beside a lone caret by its distance from it: they are right
  // even in a text that the agent has just changed. A piece that takes the place of another one goes by its place in the text, as one step
  // to undo.
  const replace = (from, to, piece) => {
    const { start, end } = state;
    const selected = from === start && to === end;
    if (piece) {
      if (!selected) text(to > from ? textPhase.compose_region : textPhase.selection, at(from), at(to));
      return commit(piece);
    }
    if (start === end && from <= start && to >= end) return text(textPhase.delete_surrounding, at(start) - at(from), at(to) - at(end));
    if (!selected) text(textPhase.selection, at(from), at(to));
    return erase();
  };

  // An obscured field leaves nothing behind when it is left or the page goes into the background.
  const forget = () => {
    part = null;
    Object.assign(state, { mirror: '', start: 0, end: 0 });
    write('', 0, 0);
  };

  const settle = (value) => {
    const { before, word, caret: [start, end] } = part;
    let [from, to] = regionOf(before, word, start, end);
    if (!keeps(before, value, from, to)) [from, to] = changedRegion(before, value, start, end);
    [part.base, part.tail] = [from, before.length - to];
    if (to > from) text(textPhase.compose_region, bytesBefore(before, from), bytesBefore(before, to));
  };

  const compose = () => {
    const { value, selectionStart, selectionEnd } = textarea;
    if (part.base === null) settle(value);
    const composed = value.slice(part.base, value.length - part.tail);
    const within = (index) => bytesBefore(composed, index - part.base);
    text(textPhase.preedit, within(selectionStart), within(selectionEnd), composed);
  };

  const type = () => {
    const { value } = textarea;
    const [from, to] = difference(state.mirror, value, state.start, state.end);
    const stop = value.length - (state.mirror.length - to);
    if (value !== state.mirror || state.start !== state.end) replace(from, to, value.slice(from, stop));
    keep(stop);
  };

  document.addEventListener('selectionchange', () => busy() || select(), life);
  textarea.addEventListener('blur', () => {
    state.asked = 0;
    if (masked) forget();
  });
  if (masked) document.addEventListener('visibilitychange', () => document.hidden && forget(), life);
  // A keyboard deletes beside the caret by selecting the letters first; that selection is not the person's, and the core need not hear of it.
  const besideCaret = ({ inputType }) => inputType.startsWith('delete') && state.start === state.end && textarea.selectionStart <= state.start && textarea.selectionEnd >= state.end;
  textarea.addEventListener('beforeinput', (event) => part || besideCaret(event) || select());
  textarea.addEventListener('compositionstart', (event) => {
    select();
    part = { before: textarea.value, word: event.data || '', caret: [textarea.selectionStart, textarea.selectionEnd], base: null, tail: 0 };
  });
  textarea.addEventListener('compositionupdate', (event) => {
    if (part?.base === null) [part.word, part.update] = [part.update ?? part.word, event.data];
  });
  textarea.addEventListener('compositionend', () => {
    const { value } = textarea;
    if (busy()) {
      if (part.base === null) settle(value);
      const composed = value.slice(part.base, value.length - part.tail);
      if (composed) commit(composed);
      else text(textPhase.preedit, 0, 0);
      keep(value.length - part.tail);
    }
    part = null;
  });
  // What a browser or an extension puts into an element that nobody edits is not the person's: it goes away again.
  const edited = () => document.activeElement === textarea && !textarea.readOnly;
  textarea.addEventListener('input', () => (!edited() ? write(state.mirror, state.start, state.end) : part ? compose() : type()));
  // What the element got before this file came was never read: it goes, and the field's text takes its place.
  write('', 0, 0);
  if (last) show(...last);
  return { showEdit: show, ...(masked ? {} : { layText, showLine }), forgetEdit: forget, composing: () => part, mirrors: () => state.mirrored && !part };
}
