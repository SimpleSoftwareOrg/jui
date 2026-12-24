// for every entry of the accessibility tree, as a platform gets it: its box is what is seen of the component, row or cell, cut by the scroll
// containers around it (#1448). A box that reaches further lies over what stands beside the container: a finger of a screen reader meets the
// wrong entry, and the browser does not focus a field under it inside the tap. An entry wholly out of view has no size and stays in the tree,
// where a screen reader finds it and scrolls to it; one that is seen has a size. Entries of one component that its container names several
// times share an identity: the box has to be that of one of them
export default (detail) => (detail > 0 ? `its box reaches ${detail} device px out of what is seen of it` : 'is seen, and its box has no size');
