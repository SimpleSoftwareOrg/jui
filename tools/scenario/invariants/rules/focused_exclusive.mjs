// at most one instance draws the focused variant, and at most one a11y node is focused (focus derived as `core/a11y` does: the node is a
// target and its row and item are the focus)
export default (detail) => `${detail} instances draw or hold focus`;
