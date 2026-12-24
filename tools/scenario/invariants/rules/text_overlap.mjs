// no two text draws of one component overlap: their boxes, taken without the half leading above and below (the line height less the font
// size of the style), share no pixel. A label and a price drawn on one line, or a chip label wrapping onto the next chip's label, fail
// (#679). A component's text is also compared with those of the components inside it (a DescriptionItem's label with its value, #891),
// where both are on the same layer and seen (a row scrolled out of its List is not, #1389); texts of siblings are not. Text under a card (`sdk_box_card`) that its own component draws
// later is hidden, not overlapped (a chart's hint over its legend, #872)
export default (detail) => `two text draws of one component, or of it and one inside it, overlap by ${Math.floor(detail / 65536)}×${detail % 65536} px`;
