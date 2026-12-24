// the panel of an overlay (`sdk_overlay_box` of a Menu, Select, AutoComplete, ContextMenu or Dialog) moves with what lies on it: when it is
// opened from a row of a List that is scrolled by part of a row, or pulled past its end, both take the same shift (#1531); the detail is the
// difference in pixels
export default (detail) => `the panel of an overlay is drawn ${detail} px away from what lies on it`;
