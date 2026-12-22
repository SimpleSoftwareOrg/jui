// every `textbox` without `sdk_a11y_multiline` (#270) draws its text on one line inside its field box (the node when it draws no `field`
// box): a text draw that meets the box is one line, inside the box from top to bottom, and inside it across or clipped at its sides; a
// label or supporting text clear of the box may wrap, and one that wraps into the box fails (#344); while it (or any `textbox`, a
// multi-line one too, #696) is edited, its caret lies inside the field, inside the field's clip, and (while the field is on screen, judged
// only in a frame after a key, text input or a focus change, as a browser scrolls a caret into view only then, not after a scroll or a
// reflow, #685) inside the viewport, and the IME caret of `jui_frame_edit_state` equals the drawn caret with the scroll's sub-row rest
// taken off
const oneLine = ['', 'text takes more than one line or leaves the field', 'caret outside the field', 'caret outside the clip',
  'caret outside the viewport', 'IME caret differs from the drawn caret'];
export default (detail) => oneLine[detail] ?? `detail ${detail}`;
