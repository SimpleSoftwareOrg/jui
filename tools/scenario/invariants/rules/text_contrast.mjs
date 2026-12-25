// every text draw meets WCAG 1.4.3 against what lies under it: 4.5:1, or 3:1 for large text (24 px, or 19 px strong). The ink is the
// style's resolved colour; the background is the most common colour of the CPU raster in the text's box, or the second most common when the
// most common is the ink itself.
// The frame-level companion of the looks lint (//tools/looks:looks_test, #274). The runner rasterises with its own CPU drawing and glyph atlas, so the
// goldens never see these extra rasters, and only the rows of text it has not judged yet. It draws them in bands of at most 4,194,304 pixels, as it
// does the picture of a check, so a frame may be of any height; it may be 3,840 pixels wide. A text that cannot be drawn fails as
// `contrast_unchecked`, and a picture that cannot be drawn fails with its size and the reason. A verdict is kept per look: the text style, the kind
// and style of every other draw that meets the text's box, the theme tokens and the scale. A look judged once is not rastered again, and a failing
// look is still reported for each new component that shows it. Not judged: disabled text (a disabled box or a11y node at or above it), text over an
// image or under a modal scrim, and text that leaves no ink in its box (clipped or covered). Placeholder text is judged as text, as in the looks
// lint. Excused for Ant in normal contrast only (#525): exact colorTextLightSolid on colorPrimary/colorPrimaryHover (#1677ff/#4096ff light,
// #3c89e8 dark) and exact colorLink (#1677ff light, #1668dc dark) on its page, container, popup or hover fill. The detail names the style and the ratio found.
const textStyles = ['body', 'caption', 'strong', 'inverse', 'placeholder', 'link', 'error', 'borderless', 'code', 'added', 'removed'];
export default (detail) => {
  const kind = Math.floor(detail / 1000);
  const ratio = detail % 1000;
  return `${textStyles[kind >> 1] ?? kind >> 1} text at ${Math.floor(ratio / 10)}.${ratio % 10}:1 on the background under it, under ${kind & 1 ? '3' : '4.5'}:1`;
};
