// The rule of js/late_change.mjs (#1864): a clock line between the agent's change and a press within 200 ms is refused, everything else is not.
import assert from 'node:assert/strict';
import { lateChange } from '../js/late_change.mjs';

const page = { version: '1.0', updateComponents: { surfaceId: 'main', components: [] } };
const data = { version: '1.0', updateDataModel: { surfaceId: 'main', path: '/a', value: 1 } };
const at = (ms) => ({ frame: 1766000000000 + ms, time: ms * 1000 });
const down = (ms) => ({ pointer: ['down', 9, 9], time: ms * 1000 });
const check = { expect: {} };
const judged = (...values) => lateChange(values.map((value, index) => ({ line: index + 1, value })));
const opening = [page, check, at(1000), check];

for (const press of [down(2400), { tap: 'a', time: 2400000 }, { key: 'Enter', time: 2400000 }, { a11y: ['a', 'press'], time: 2400000 }, { burst: [down(2400)] }]) {
  assert.match(judged(...opening, data, at(2300), check, press), /^line 8: a browser draws line 5 1300 ms before/, JSON.stringify(press));
}
assert.match(judged(...opening, data, at(2300), down(2400)), /^line 7: a browser draws line 5/, 'also without an expect between');
assert.match(judged(...opening, data, at(2300), down(2316)), /^line 7: /);
assert.equal(judged(...opening, at(2300), data, check, down(2400)), null, 'the clock stands before the change');
assert.equal(judged(...opening, data, check, at(2300), check, down(2400)), null, 'the runner drew the change before the clock moved');
assert.equal(judged(...opening, data, at(2300), check, down(2500)), null, 'the change is old enough in both');
assert.equal(judged(...opening, data, at(1050), check, down(1150)), null, 'the change is too young in both');
assert.equal(judged(...opening, data, at(2300), check, data, check, down(2400)), null, 'a later change is too young in both');
assert.equal(judged(data, page, at(2300), check, down(2400)), null, 'the first page has none before it');
assert.equal(judged(...opening, data, at(2300), check, { tap: 'a' }), null, 'a press without a time waits until the page is read');
assert.equal(judged(...opening, data, at(2300), check, { hover: [9, 9], time: 2400000 }, { pointer: ['move', 9, 9], time: 2410000 }), null, 'only a press is judged');
console.log('ok   a change drawn later than in a browser and a press soon after');
