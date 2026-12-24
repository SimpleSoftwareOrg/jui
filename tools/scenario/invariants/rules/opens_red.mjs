// a page does not open with a field in red that nobody has touched and that holds nothing: judged until the first press, key, letter or
// action of a screen reader. An empty `textbox`, `combobox` or `date_time`, an unticked `checkbox` or `switch` and a `slider` at 0 are not
// `invalid` then. A value that is there may be wrong from the start, and an error the agent wrote into a FormItem shows at once (#1559)
export default (detail, { roles }) => `an empty ${roles[detail] ?? detail} opens as wrong before anybody has touched the page`;
