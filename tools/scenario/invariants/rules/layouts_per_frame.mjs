// a frame is laid out at most twice: once, and once more when what it found changes it (a hover, the focus, a List that learns its heights).
// A jump to items nobody has seen may take up to four, but not in two frames running: a page that needs more than two again never settles (#1257, #1289).
export default (detail) => `the page was laid out ${detail} times for one frame; two are allowed, and four for one frame after a jump`;
