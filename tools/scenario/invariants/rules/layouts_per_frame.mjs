// a frame is laid out at most twice: once, and once more when what it found changes it (a hover, the focus, a List that learns its heights).
// A jump to items nobody has seen may take up to four, but not in two frames running: a page that needs more than two again never settles (#1257, #1289).
// A key that moves the focus, such as Tab to a row that is not built, may add a second such frame after a jump, not a third. When the last frame of a
// scenario took more than two, the runner draws one more to see whether the page settles.
export default (detail) => `the page was laid out ${detail} times for one frame; two are allowed, and four for one frame after a jump`;
