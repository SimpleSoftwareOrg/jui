// only with the runner option `invariant_reach` (the `textScale` and `opening` variants): every target that is not hidden lies
// wholly inside the viewport, or inside a scroll container that runs along the axis in which it is cut
export default (detail) => `${detail === 1 ? 'partly' : 'wholly'} outside the viewport, and no scroll container holds it`;
