// a text drawn in the hole of a donut stays inside it, corners included (1 px of slack; the box is taken
// without the half leading above and below, as in text_overlap); a card drawn later over the donut is not compared.
// A total at 200 % text ran over the ring (#906)
export default (detail) => `a text ${detail} px wide in a donut's hole runs over the ring`;
