// a modal overlay (a Modal, Dialog, Sheet or modal Drawer) tells the core where its panel is (`sdk_overlay_box`) and leaves part of the window
// free, so that the dimmed page stays in sight and a finger has a place beside it to press. Before #1482 the content of a Modal got the whole
// window, whatever its size: it looked like another page
export default () => 'a modal overlay covers the whole window: the page behind it cannot be seen, and there is no place beside it to press';
