// tools/scenario/smooth_known.tsv: the jumps that JUI has today, each with its issue. A strong change that is not in it is a finding; a line
// whose jump is gone is told as fixed (stale.mjs).
import { readFileSync } from 'node:fs';
import { bands } from './smooth_judge.mjs';

// What a person does while a page is read: here a jump is red. The own steps of a scenario are listed only.
export const judged = ['wheel', 'finger', 'mouse'];

const causeOf = ({ pass, cause }) => (cause === 'after the wheel' ? 'wheel' : cause ?? pass);
const kindOf = ({ type, part, what }) => `${type} ${part} ${what}`;
const nameOf = (kind, cause, page) => [kind, cause, page].join('\t');

// Where the cause belongs to the part and not to the page, one line stands for all pages: a new page with a Tooltip is then known by itself.
const every = '*';

export function knownIn(text) {
  const found = text.split('\n').filter((line) => line && !line.startsWith('#')).flatMap((line) => {
    const [kind = '', cause, issue = '', pages = '', reason = ''] = line.split('\t');
    if (!kind || !judged.includes(cause) || !/^#\d+$/.test(issue) || !pages || !reason) throw new Error(`smooth_known.tsv: "${line}" is not component and change, cause (${judged.join(', ')}), #issue, pages, reason`);
    if (pages !== every && pages.includes(every)) throw new Error(`smooth_known.tsv: "${line}": ${every} stands alone, or name the pages`);
    return pages.split(',').map((page) => ({ kind, cause, issue, page }));
  });
  const names = found.map(({ kind, cause, page }) => nameOf(kind, cause, page));
  const twice = names.find((name, at) => names.indexOf(name) !== at);
  if (twice) throw new Error(`smooth_known.tsv: listed twice: ${twice.replaceAll('\t', ', ')}`);
  return found;
}

export const readKnown = (path) => knownIn(readFileSync(path, 'utf8'));

const showing = (side) => (side ? `${side.box.join(',')}${side.fill ? ` #${side.fill}` : ''}` : 'nothing');

// `results` are the pages played, `passes` the ways they were played: only what was played can be new or gone. A line for every page is gone
// when `whole`, all the pages, have none that needs it.
export function verdictOf(results, known, passes, whole = false) {
  const strong = results.flatMap(({ findings }) => findings).filter(({ pass, pull }) => judged.includes(pass) && pull >= bands.fail);
  const listed = new Set(known.map(({ kind, cause, page }) => nameOf(kind, cause, page)));
  const seen = new Map();
  for (const finding of strong) {
    const name = nameOf(kindOf(finding), causeOf(finding), finding.page);
    const one = seen.get(name);
    if (!one || finding.pull > one.pull) seen.set(name, finding);
  }
  const others = [...seen].filter(([name]) => !listed.has(name)).map(([name, finding]) => [nameOf(kindOf(finding), causeOf(finding), every), finding]);
  const everywhere = new Set(others.map(([name]) => name));
  const fresh = others.filter(([name]) => !listed.has(name)).map(([, finding]) => finding).toSorted((one, two) => two.pull - one.pull)
    .map((finding) => `nothing_jumps: ${finding.page} ${finding.id ?? ''}: ${kindOf(finding)} (${causeOf(finding)}), ${finding.pull} of 100 in picture ${finding.picture}: ${showing(finding.from)} -> ${showing(finding.to)}`);
  const played = new Set(results.filter(({ errors }) => errors.length === 0).map(({ name }) => name));
  const left = (name, page) => (page === every ? whole && played.size === results.length && !everywhere.has(name) : played.has(page) && !seen.has(name));
  const gone = known.filter(({ kind, cause, page }) => passes.includes(cause) && left(nameOf(kind, cause, page), page))
    .map(({ kind, cause, issue, page }) => `nothing_jumps: fixed: remove ${page === every ? 'the line for every page' : page} from "${kind}", ${cause} (${issue}) in tools/scenario/smooth_known.tsv`);
  return { fresh, gone, known: seen.size - fresh.length };
}
