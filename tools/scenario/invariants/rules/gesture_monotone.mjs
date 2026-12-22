// within one gesture or round trip, an instance's selected, pressed, checked and expanded state each turns on at most once and off at most
// once. A key, text or a11y input, or a new pointer down, starts the count again; pressed changes after pointer moves alone (sliding off a
// button and back) do not count
const states = ['', 'selected', 'pressed', 'checked', 'expanded'];
export default (detail) => `${states[detail] ?? detail} turned on or off twice within one gesture or agent round trip`;
