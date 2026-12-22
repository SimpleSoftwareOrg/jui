// every text draw that text_contrast has not judged yet can be judged: the frame is at most 3,840 pixels wide, it could be drawn, and one
// text is no higher than a band of the raster. A frame of any height is drawn in bands (docs/scenarios.md, Text contrast)
export default (detail) => `${detail} texts of this frame could not be drawn, so their contrast is not checked`;
