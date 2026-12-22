// while anything has focus, the focused target (the engine's focus, component and template item) has an a11y node that is not hidden, so a
// screen reader always finds it: a virtualised List keeps its focused item built while it scrolls away (#694); the engine keeps this true:
// a focused control that turns disabled or hidden hands focus to the next stop in reading order (else the previous one), a focused control
// that is removed, closed or popped leaves nothing focused unless its overlay scope returns focus to its opener (`focus_return`), as
// browsers do with a removed or disabled element (#810)
export default () => 'the focused target has no a11y node that is not hidden';
