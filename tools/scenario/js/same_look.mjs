import { existsSync, readFileSync } from 'node:fs';
import { join } from 'node:path';

// A golden of a new name whose picture is, byte for byte and in every entry of the matrix, the one before it in its scenario: the steps between
// changed nothing a person sees. That is a step that missed (#1762), or it is meant, and "sameLook" says why.
export class SameLook {
  constructor(checks) {
    this.pairs = [];
    let before = null;
    checks.forEach(({ line, expect }, index) => {
      if (!expect.golden) return;
      if (before && before.golden !== expect.golden) this.pairs.push({ line, index, golden: expect.golden, before, why: expect.sameLook, judged: 0, same: 0 });
      before = { index, golden: expect.golden };
    });
    this.lost = checks.filter(({ expect }) => expect.sameLook !== undefined && !this.pairs.some((pair) => pair.golden === expect.golden && pair.why === expect.sameLook));
  }

  judge(out) {
    for (const pair of this.pairs) {
      const [before, now] = [pair.before.index, pair.index].map((index) => join(out, `check-${index}.ppm`));
      if (!existsSync(before) || !existsSync(now)) continue;
      pair.judged += 1;
      pair.same += readFileSync(before).equals(readFileSync(now)) ? 1 : 0;
    }
  }

  failures() {
    return [...this.lost.map(({ line }) => `line ${line}: "sameLook" stands where no golden of another name comes before`), ...this.pairs.flatMap(failureOf)];
  }
}

function failureOf({ line, golden, before, why, judged, same }) {
  const all = judged > 0 && same === judged;
  if (why === undefined) return all ? [`line ${line}: golden ${golden} is the picture of ${before.golden} before it: the steps between changed nothing. Correct them, or say why it looks the same: "sameLook": "..."`] : [];
  if (!(why?.length >= 10)) return [`line ${line}: "sameLook" says in words why nothing changes`];
  return judged > 0 && !all ? [`line ${line}: golden ${golden} no longer looks like ${before.golden} before it: take "sameLook" away`] : [];
}
