// when only input records arrived since the last frame and they changed the data model (the values under the surface roots) or sent an
// action from a pointer press, the new frame's digest differs. Not checked at `cadence: checks`, where frames are sparse (the runner sets
// `invariant_sparse`)
const reflected = ['', 'the data model changed', 'an action was sent'];
export default (detail) => `${reflected[detail] ?? detail}, but the next frame looks the same`;
