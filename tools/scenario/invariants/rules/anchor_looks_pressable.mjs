// What opens a Menu or a Popover has the look of something one can press (#1483): a Button, or at least a picture, an icon or a box
// beside its words. Bare words look like text, and nobody finds out that they open something. A Button as the anchor is a control of its
// own and never comes here.
export default () => "the anchor of a Menu or Popover is bare text: nothing shows that it can be pressed; use a Button";
