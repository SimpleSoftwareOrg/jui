// while the focus is to be shown (the last input was a key), something on the page is drawn with the look of the focus: a box in its focused
// state or a focus ring. A focus on a control outside the window or outside its scrolled part is not judged. A Modal whose trigger is a Text drew neither (#1884)
export default () => 'the focus is shown by nothing on the page';
