// an input (text field, checkbox, switch, slider, list that opens, group of radios, date) that takes focus and has no path to write to tells
// that it is read-only or disabled: what one does with it is kept nowhere (#1500). It reads the records of the page, not the component's own
// `values`, so a component that forgets them is found. Not seen: a page where another property of the input names a path
export default (detail, { roles }) => `a ${roles[detail] ?? detail} without a path takes input that is kept nowhere, and does not tell that it is read-only`;
