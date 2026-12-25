// every text a component draws is told to a screen reader by that component, by one it lies in or by a part of its own: its name, value,
// description or one of its rows (#1438). The number in the mark of a step is told as the place of the step, "2 of 4": in its name it would
// be heard twice (#1641). It counts as told only in a list that numbers its items, and only for an item that is told.
// A figure in its short form, 12.3k or 42%, is told by the whole one, 12345.67 or 42.10% (#1639).
// Bullets of a masked field are not judged. The detail is the first four bytes of the text.
// It has no picture: the table below excuses findings the runner has already made, and drawing a picture moves the glyphs of the later ones
export default (detail) => `drawn and not told: a text that begins "${Buffer.from([0, 8, 16, 24].map((at) => (detail >>> at) & 255).filter((byte) => byte)).toString()}"`;

// What is not told yet, by the type of the component that draws it, each line with the issue that says what a blind person misses there.
export const untold = {
  LineChart: 1639,
  BarChart: 1639,
  PieChart: 1639,
  ScatterChart: 1639,
  HeatMap: 1639,
  MoneyInput: 1639,
  DateRangePicker: 1640,
  Select: 1640,
  Calendar: 982,
  ChoicePicker: 982,
  DataPager: 982,
  Keypad: 982,
  Tabs: 982,
  DataGrid: 1405,
};
