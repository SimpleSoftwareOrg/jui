// a `listitem` with `sdk_a11y_has_selected` is `selected` exactly when a `sdk_box_selection` rect of its own covers its own row: the item's
// box down to the first visible nested selectable `listitem` (an open tree folder's selection covers its row, not its children, as Ant and
// Material highlight it). The box that a `radio` draws (its own, or that of an accessible row) is round in the theme of the frame, and that of
// a `checkbox` is not: a person tells "pick one" from "pick several" by the shape (#1365)
const said = ['drawn selected but not selected', 'selected but drawn without the selection box',
  'a radio button drawn as a square box', 'a check box drawn round, as a radio button'];
export default (detail) => said[detail] ?? `shape ${detail}`;
