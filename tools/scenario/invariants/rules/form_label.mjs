// a FormItem's label stands beside its field only where it takes at most a quarter of the form, else above it. A label of 120 px in a form
// of a phone left the field two thirds of it and cut the values (#1367)
export default (detail) => `a label beside its field takes ${detail} px, more than a quarter of the form`;
