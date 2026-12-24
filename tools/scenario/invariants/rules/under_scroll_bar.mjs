// on the desktop profile, where a container that scrolls shows its bar at rest (#1093), nothing inside it lies in the strip the bar is drawn
// in: the last 8 px across (bar and inset), along the whole box since the thumb travels. What an inner container cuts off is not there; a
// text that the container draws itself counts too, as far as its own clip shows it. Not judged while the bar is hovered or held or the
// container is dragged. The detail is how far the part reaches into the strip, in pixels
export default (detail) => `${detail} px of it lies under the resting scroll bar of its container`;
