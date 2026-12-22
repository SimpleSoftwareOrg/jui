// what a Button's content draws is centred in the Button's box, within 2 px both ways. A Form that placed the child of a Button as if it
// were a field drew the label far left of the centre, in a child box that was itself centred (#887). A label whose box fills the Button
// may be off by one letter: cut with "…" it leaves up to that free at its end. A busy Button is not checked: its spinner and its label are
// centred together
export default (detail) => `the content of a Button is ${detail} px off its centre`;
