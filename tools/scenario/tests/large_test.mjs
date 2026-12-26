// node tools/scenario/tests/large_test.mjs: the judge of explore/large.mjs (large_text_floats, #1987).
import { deepStrictEqual } from 'node:assert';
import { judge } from '../explore/large.mjs';

const at = (left, top, width, text, tall = 40) => ({ left, top, width, tall, text });
const room = { width: 320, line: 40 };
const toast = { texts: ['Booking cancelled', 'Undo'] };
const judged = (drawn, each = toast) => judge(each, drawn, room);

deepStrictEqual(judged([at(56, 0, 200, 'Booking cancelled', 80), at(200, 90, 80, 'Undo')]), []);
deepStrictEqual(judged([at(56, 0, 160, 'Booking …'), at(200, 90, 80, 'Undo')]), [], 'a cut with a whole word');
deepStrictEqual(judged([at(56, 0, 60, 'Boo…'), at(200, 90, 80, 'Undo')]).length, 1, 'no whole word');
deepStrictEqual(judged([at(56, 0, 20, 'Booking cancelled', 600), at(200, 700, 80, 'Undo')]).length, 1, 'a box no word fits into');
deepStrictEqual(judged([at(56, 0, 400, 'Booking cancelled'), at(200, 90, 80, 'Undo')]).length, 1, 'past the window');
deepStrictEqual(judged([at(56, 0, 250, 'Booking cancelled'), at(200, 0, 80, 'Undo')]), ['"Booking cancelled" and "Undo" overlap']);

const chart = { texts: ['Bar'], rows: true };
deepStrictEqual(judged([at(70, 60, 60, 'Bar'), at(200, 60, 60, '4200.00')], chart), []);
deepStrictEqual(judged([at(70, 60, 60, 'Bar'), at(70, 100, 30, '+3')], chart), ['no row with its series and its number']);
console.log('large_test: ok');
