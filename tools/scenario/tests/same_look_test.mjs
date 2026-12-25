import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';

import { SameLook } from '../js/same_look.mjs';

// checks: [golden, sameLook]; pictures: for each entry of the matrix, one word for each check, which stands for its picture
function judged(checks, ...pictures) {
  const work = mkdtempSync(join(tmpdir(), 'same_look-'));
  const looks = new SameLook(checks.map(([golden, sameLook], index) => ({ line: index + 1, expect: { golden, sameLook } })));
  pictures.forEach((words, entry) => {
    const out = join(work, `${entry}`);
    mkdirSync(out);
    words.forEach((word, index) => word && writeFileSync(join(out, `check-${index}.ppm`), word));
    looks.judge(out);
  });
  rmSync(work, { recursive: true });
  return looks.failures();
}

test('a new name for the picture before it is a step that changed nothing', () => {
  assert.match(judged([['rest'], ['hover']], ['one', 'one'])[0], /^line 2: golden hover is the picture of rest before it/);
  assert.deepEqual(judged([['rest'], ['hover']], ['one', 'two']), []);
});

test('an expect without a golden between the two hides nothing', () => {
  assert.equal(judged([['rest'], [undefined], ['hover']], ['one', null, 'one']).length, 1);
});

test('one entry of the matrix that changes is a step that did something', () => {
  assert.deepEqual(judged([['rest'], ['hover']], ['one', 'one'], ['one', 'two']), []);
  assert.equal(judged([['rest'], ['hover']], ['one', 'one'], ['two', 'two']).length, 1);
});

test('the same name again says itself that nothing changes', () => {
  assert.deepEqual(judged([['rest'], ['rest']], ['one', 'one']), []);
});

test('"sameLook" says why, and goes when it is no longer so', () => {
  assert.deepEqual(judged([['rest'], ['hover', 'the button is off']], ['one', 'one']), []);
  assert.match(judged([['rest'], ['hover', 'yes']], ['one', 'one'])[0], /says in words why/);
  assert.match(judged([['rest'], ['hover', 'the button is off']], ['one', 'two'])[0], /take "sameLook" away/);
  for (const checks of [[['rest', 'the button is off']], [['rest'], ['rest', 'the button is off']], [['rest'], [undefined, 'the button is off']]]) {
    assert.match(judged(checks, checks.map(() => 'one'))[0], /stands where no golden of another name comes before/);
  }
});
