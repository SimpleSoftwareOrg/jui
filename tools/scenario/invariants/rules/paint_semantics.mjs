// a `listitem` with `sdk_a11y_has_selected` is `selected` exactly when a `sdk_box_selection` rect of its own covers its own row: the item's
// box down to the first visible nested selectable `listitem` (an open tree folder's selection covers its row, not its children, as Ant and
// Material highlight it)
export default (detail) => (detail ? 'selected but drawn without the selection box' : 'drawn selected but not selected');
