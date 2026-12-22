// an anchored overlay panel (`sdk_overlay_box` of a Menu, Popover, Select or AutoComplete) is drawn in the popup look (`sdk_box_popup`: the
// theme's popup fill and its `boxShadow`), not a card's, so it stands apart from the card under it (#792); the detail is the look it used.
// The looks lint checks that the popup look casts a shadow or has a fill distinct from a card's in every theme, mode and contrast
export default (detail) => `an anchored overlay panel drawn in box look ${detail}, not the popup look (elevated fill and the theme's shadow)`;
