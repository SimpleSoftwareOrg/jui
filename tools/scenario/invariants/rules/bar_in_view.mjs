// what is painted of a scroll bar (thumb and track, the last boxes of a frame's picture) lies in the view of every scroll container around the
// one it belongs to, as the content of that one does (#1151). A layer of its own (overlay) is judged alone. The detail is how far the bar
// reaches out, in pixels
export default (detail) => `${detail} px of its scroll bar are painted outside the scroll containers around it`;
