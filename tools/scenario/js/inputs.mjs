// The properties an input writes and does not work without a path for: with a fixed value it is read-only, with a path it is not (#1500), so a page
// that gives them a path is another page. `SdkComponent.value` in the core, and what a component decides itself: the Calendar's day, the
// size of a DataPager's page, which is offered only with a path. explore/fixed.mjs presses every component and fails when a line is missing or stale.
export const needsPath = {
  TextField: ['value'], CheckBox: ['value'], Slider: ['value'], DateTimeInput: ['value'], ChoicePicker: ['value'],
  Select: ['value'], AutoComplete: ['value'], MoneyInput: ['value'], Calendar: ['value'], DateRangePicker: ['end'],
  Keypad: ['value'], CartLine: ['quantity'], DataPager: ['page', 'pageSize'],
  WhenInput: ['value'],
};
