// what a Button's content draws is centred in the Button's box, within 2 px both ways. A Form that placed the child of a Button as if it
// were a field drew the label far left of the centre, in a child box that was itself centred (#887). A label whose box fills the Button
// may be off by one letter: cut with "…" it leaves up to that free at its end. A Row or Column of several parts that fills the Button places
// them itself, as an entry of a list does: with large text its parts stand under each other at the start; there its own box is judged sideways, not its words. The icons a Button draws itself, the spinner of a busy one and the arrow of one that opens a Menu, are
// judged together with its label. A borderless Button that is a row of a container with juiRows begins at the start of its box, where the
// words of the other rows begin (#1728): there only its height is judged
export default (detail) => `the content of a Button is ${detail} px off its centre`;
