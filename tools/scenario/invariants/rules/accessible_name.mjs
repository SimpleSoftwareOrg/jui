// every visible `button`, `checkbox`, `textbox`, `link`, `tab`, `menuitem`, `radio`, `switch`, `slider` and `image`, and every visible node
// of any role that takes focus (`frame.targets[]`: `tablist`, `menu`, popover `group`, `grid`, ...; #742), has a name: its own text, a
// description (`@accessibility`), or for the name-from-content roles of the web mirror (`button`, `tab`, `menuitem`, `link`) the text of a
// descendant a11y node; a row entry (`sdk_a11y_row`) of these roles has its own text (#757)
export default (detail, { roles }) => `${roles[detail] ?? detail} without an accessible name`;
