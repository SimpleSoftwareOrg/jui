// for every scroll container (`frame.scrolls[]`): its box is not longer than the view of the next scroll container around it that runs the
// same way, or its end is reached only by scrolling both and its bar runs out of the outer one (#1126), unless it is no higher than three
// controls (the floor of a weighted part, #1041); and what is seen of its box, cut by the scroll containers around it, meets no later
// sibling of it or of a component around it. A layer of its own (overlay) is judged alone
export default (detail) => (detail > 0 ? `${detail} CSS px longer than the scroll container around it` : 'reaches under a later sibling');
