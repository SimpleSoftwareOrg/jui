// after a focus-moving input (Tab, Shift+Tab, arrows, Home, End, PageUp, PageDown, an a11y `focus` action) that changed the focus, the
// focused node is not hidden and meets the viewport and every enclosing scroll container. Not checked after wheel or drag scrolls, which
// may leave focus off screen
const reach = ['', 'focused node is hidden', 'focused node is off the viewport', 'focused node is outside its scroll container'];
export default (detail) => reach[detail] ?? `detail ${detail}`;
