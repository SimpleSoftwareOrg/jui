// RUNNER=... node tools/scenario/tests/turn_test.mjs OUT: turned_back (explore/turn.mjs, #1501) compares a page turned while something moves with
// the same page in reduced motion. A Toast whose time runs out meanwhile is no difference; a way that has not come to its end is one, and so is
// a page whose clock stands still.
import { deepStrictEqual, match } from 'node:assert';
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { sweep } from '../explore/press.mjs';
import { sdkEnums } from '../explore/reach.mjs';
import { Turn } from '../explore/turn.mjs';
import { contextOf } from '../explore/twins.mjs';

const root = join(import.meta.dirname, '../../..');
const out = process.argv[2];
mkdirSync(out, { recursive: true });
const matrix = 'ant-light-comfortable';
const context = contextOf(root, { runner: process.env.RUNNER, out, matrix });
const toast = 'scenarios/packages/overlay_toast_held.jsonl';
const button = 'scenarios/basic/motion_replay.jsonl';
const wrong = /the page looks different in the end/;

class HalfWay extends Turn {
  playedEarly(opening, control) {
    return super.playedEarly(opening, control, 0);
  }
}

class Stopped extends Turn {
  timed(motion) {
    const opening = super.timed(motion);
    return motion === 'full' ? opening : { ...opening, header: { ...opening.header, motion } };
  }
}

const judged = async (file, Kind) => (await sweep(context, sdkEnums(root), file, join(root, file), { matrix }, Kind)).findings.join('\n');

deepStrictEqual(await judged(toast, Turn), '', 'a Toast that closes meanwhile');
deepStrictEqual(await judged(button, Turn), '', 'a Button that eases');
match(await judged(button, HalfWay), wrong, 'a way that has not come to its end');
match(await judged(toast, Stopped), wrong, 'a clock that stands still');
console.log('turn_test: ok, a way cut off and a clock that stands still are found');
