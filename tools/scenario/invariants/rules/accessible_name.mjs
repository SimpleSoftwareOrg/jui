// every visible `button`, `checkbox`, `textbox`, `link`, `tab`, `menuitem`, `radio`, `switch`, `slider`, `image` and `dialog`, and every visible node
// of any role that takes focus (`frame.targets[]`: `tablist`, `menu`, popover `group`, `grid`, ...; #742), has a name: its own text, a
// description (`@accessibility`), or for the name-from-content roles of the web mirror (`button`, `tab`, `menuitem`, `link`) the text of a
// descendant a11y node; a row entry (`sdk_a11y_row`) of these roles, and an `option` or `treeitem` there, has its own text (#757). The words inside a
// `dialog` do not name it: a reader hears "dialog" and no more. An `option` or `treeitem` that is no row entry is judged as a focus stop only
export default (detail, { roles }) => `${roles[detail] ?? detail} without an accessible name`;
