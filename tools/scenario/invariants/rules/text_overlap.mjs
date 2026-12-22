// no two text draws of one component overlap: their boxes, taken without the half leading above and below (the line height less the font
// size of the style), share no pixel. A label and a price drawn on one line, or a chip label wrapping onto the next chip's label, fail
// (#679); text of different components is not compared, and text under a card
// (`sdk_box_card`) that the component draws later is hidden, not overlapped (a chart's hint over its legend, #872)
export default (detail) => `two text draws of one component overlap by ${Math.floor(detail / 65536)}×${detail % 65536} px`;
