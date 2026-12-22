// two of the last 64 frames with one picture digest (`jui_draw_digest`, by which a host skips the draw of an idle pointer move, #868) have
// the same render instances (only the place of a glyph or image in the atlas does not count)
export default () => 'two frames with one picture digest (jui_draw_digest) draw different pictures: a pointer move between them would draw nothing';
