// an anchored overlay (menu, popover, select list, suggestions, context menu) stands at most one gap from the component that opened it, as
// both are seen, also in a List that is scrolled by part of a row or pulled past its end (#1531); the detail is the top edge of the overlay
export default (detail) => `an anchored overlay with its top at ${detail} px stands away from the component that opened it`;
