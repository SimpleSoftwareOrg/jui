// while anything has focus, the focused target (the engine's focus, component and template item) has an a11y node that is not hidden, so a
// screen reader always finds it: a virtualised List keeps its focused item built while it scrolls away (#694); the engine keeps this true:
// a focused control that turns disabled keeps the focus and takes no Enter or Space (#1179), a focused control that is hidden, removed,
// closed or popped leaves nothing focused, and Tab goes on from its place, unless its overlay scope returns focus to its opener
// (`focus_return`, #810). An open dialog without a control in it has the focus itself (#1473). When a hidden page is shown again, the focus goes
// back to the control that had it there; its row gone, to the row in its place, and to the list itself when no row is left (#1562)
export default () => 'the focused target has no a11y node that is not hidden';
