// every text draw meets WCAG 1.4.3 against what lies under it: 4.5:1, or 3:1 for large text (24 px, or 19 px strong). The ink is the
// style's resolved colour; the background is the most common colour of the CPU raster in the text's box, or the second most common when the
// most common is the ink itself (docs/scenarios.md, Text contrast)
const textStyles = ['body', 'caption', 'strong', 'inverse', 'placeholder', 'link', 'error', 'borderless', 'code', 'added', 'removed'];
export default (detail) => {
  const kind = Math.floor(detail / 1000);
  const ratio = detail % 1000;
  return `${textStyles[kind >> 1] ?? kind >> 1} text at ${Math.floor(ratio / 10)}.${ratio % 10}:1 on the background under it, under ${kind & 1 ? '3' : '4.5'}:1`;
};
