// an open anchored overlay (menu, popover, select list, suggestions, context menu) lies inside the viewport, its panel box and every focus
// ring drawn in it (#682). The core keeps them there: a panel that does not fit flips to the other side of its anchor (above, or
// right-aligned to it; a context menu around the pointer), else it moves inside with an 8 px margin (the detail is the overflow in pixels)
export default (detail) => `an anchored overlay panel or its focus ring reaches ${detail} px past the viewport`;
