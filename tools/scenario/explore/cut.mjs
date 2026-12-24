// tools/scenario/explore/cut.mjs, rule cut_reads (#1470): a text that is cut on a phone can be read whole. Each opening is shown at touch
// density in windows 360 and 390 wide. A text counts as cut when it was shortened to end in "…", or when it goes on past the edge that its
// component cut it at. For each one a finger pulls sideways from it until nothing moves, a tap, a long press and, after the tap, Arrow Right
// are tried, each from the page as it opened. One of them must show it whole: the same text no longer cut, or a text that begins with what
// stood before the "…" and goes on.
//
// RUNNER=... node cut.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]
//   (default: every scenario, one per distinct opening)
// Writes OUT/cut.json with every text that stays cut and exits 1 on a finding. Known ones stand in `known` below by name with their
// issue; one that no longer stays cut fails too: the change that cures it takes it out. JUI_CUT_STILL (nothing is tried) breaks what is judged, for the self test.
import { mkdirSync, writeFileSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { pool, sdkEnums } from './reach.mjs';
import { argumentsOf, everyOpening, phoneOpening, Sweep } from './swipe.mjs';
import { contextOf } from './twins.mjs';
import { tellStale } from './stale.mjs';

const windows = [[360, 800], [390, 844]];
const pull = 200;
const edge = 8;
const pulls = 40;
const presses = 80;
const batch = 8;
const holdMicroseconds = 700000;
const tapMicroseconds = 60000;
const textsPerComponent = 2;
const nameLetters = 8;
// scenario, component, width and first letters of each text that stays cut: a hint with the whole text is #873
const known = { issue: 873, texts: [
  'demo/issue_picker grid 360 Document',
  'demo/issue_picker grid 360 Speed up',
  'demo/result grid 360 core/a11',
  'demo/result grid 360 core/are',
  'demo/result grid 390 core/a11',
  'demo/result grid 390 core/are',
  'demo/result minus 360 Removed',
  'demo/result minus 390 Removed',
  'demo/result plus 360 Added (',
  'demo/result plus 390 Added (',
  'packages/nav_shares channels 360 Channe',
  'packages/nav_shares channels 390 Channel',
  'packages/pos_narrow l_platter 360 No onion',
  'packages/pos_narrow l_platter 360 Sharing',
  'packages/pos_tiles_narrow t_water 360 Sparklin',
  'packages/pos_tiles_narrow t_water 390 Sparklin',
  'packages/table_autowidth root 360 American',
  'packages/table_autowidth root 390 American',
  'packages/table_export orders 360 Ground f',
  'packages/table_export orders 390 Ground f',
  'packages/table_grid_pair asc_name 360 Product',
  'packages/table_grid_pair asc_name 390 Product',
  'packages/table_path root 360 /srv/fac',
  'packages/table_path root 390 /srv/fac',
] };
const nameOf = (scenario, { id, width, text }) => `${scenario.replace(/^scenarios\/|\.jsonl$/g, '')} ${id} ${width} ${text.slice(0, nameLetters).trim()}`;

const words = (result) => result.draws.filter((line) => line.startsWith('2 ')).map((line) => line.slice(line.lastIndexOf(' ') + 1)).filter((hex) => hex !== '-').map((hex) => Buffer.from(hex, 'hex').toString());
const startOf = (cut) => (cut.numbers[5] > 0 ? cut.text : cut.text.slice(0, -1));

// `whole`: the text stands somewhere and is cut nowhere.
function whole(result, cut) {
  const start = startOf(cut);
  const still = new Set(result.cuts.map(({ text }) => text));
  return words(result).some((text) => !still.has(text) && text.startsWith(start) && (cut.numbers[5] > 0 || text.length > start.length));
}

class Cuts extends Sweep {
  constructor(context, enums, opening, window) {
    super(context, enums, { ...opening, lines: [{ viewport: window }, ...opening.lines.slice(1)] });
    Object.assign(this, { window, tried: 0, stay: [] });
  }

  texts(result) {
    const types = new Map(this.stepper.messages.flatMap((message) => message.updateComponents?.components ?? []).map(({ id, component }) => [id, component]));
    const counts = new Map();
    return result.cuts.flatMap((cut) => {
      const [slot, , left, top, height] = cut.numbers;
      const point = [Math.min(Math.max(left, 0) + edge, this.window[0] - edge), top + Math.floor(height / 2)];
      const count = counts.get(slot) ?? 0;
      if (left >= this.window[0] || point[1] <= edge || point[1] >= this.window[1] - edge || count >= textsPerComponent) return [];
      counts.set(slot, count + 1);
      return [{ ...cut, id: this.idOf(slot), type: types.get(this.idOf(slot)), point }];
    });
  }

  press([x, y], hold) {
    return [this.at({ pointer: ['down', x, y] }, 2000000), this.at({ pointer: ['up', x, y] }, hold), this.check];
  }

  async pulled(cut) {
    let before = await this.start();
    const from = [this.window[0] - 4 * edge, cut.point[1]];
    for (let done = 0; done < pulls; done += 1) {
      const [after] = await this.play(this.swipe(from, [-pull, 0]));
      if (whole(after, cut)) return true;
      if (JSON.stringify(after.draws) === JSON.stringify(before.draws) && JSON.stringify(after.places) === JSON.stringify(before.places)) return false;
      before = after;
    }
    return false;
  }

  async pressed(cut, hold) {
    await this.start();
    return (await this.play(this.press(cut.point, hold))).some((result) => whole(result, cut));
  }

  async keyed(cut) {
    for (let done = 0; done < presses; done += batch) {
      const results = await this.play(Array.from({ length: batch }, () => [{ key: 'ArrowRight' }, this.check]).flat());
      if (results.some((result) => whole(result, cut))) return true;
    }
    return false;
  }

  async reads(cut) {
    if (process.env.JUI_CUT_STILL) return [];
    const ways = [];
    if (await this.pulled(cut)) ways.push('finger');
    if (await this.pressed(cut, holdMicroseconds)) ways.push('long press');
    if (await this.pressed(cut, tapMicroseconds)) ways.push('tap');
    else if (await this.keyed(cut)) ways.push('keys');
    return ways;
  }

  async run() {
    for (const cut of this.texts(await this.start())) {
      this.tried += 1;
      const ways = await this.reads(cut);
      if (ways.length === 0) this.stay.push({ id: cut.id, type: cut.type, text: startOf(cut).slice(0, 40), width: this.window[0] });
    }
  }
}

async function sweep(context, enums, name, file, { matrix }) {
  const found = { name, tried: 0, stay: [], errors: [] };
  for (const window of windows) {
    const runner = new Cuts({ ...context, out: join(context.out, name.replaceAll('/', '_')) }, enums, phoneOpening(file, matrix), window);
    try {
      await runner.run();
    } catch (error) {
      found.errors.push(`not judged at ${window[0]}: ${error.message}`);
    }
    await runner.close();
    found.tried += runner.tried;
    found.stay.push(...runner.stay);
  }
  return found;
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/cut');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, sdkEnums(root), file.replace(`${root}/`, ''), file, options));
  writeFileSync(join(out, 'cut.json'), `${JSON.stringify(results, null, 1)}\n`);
  let judged = 0;
  let bad = 0;
  for (const { name, stay, errors } of results) {
    const fresh = stay.filter((text) => !known.texts.includes(nameOf(name, text)));
    const names = new Set(stay.map((text) => nameOf(name, text)));
    const scenario = `${name.replace(/^scenarios\/|\.jsonl$/g, '')} `;
    const cured = errors.length > 0 ? [] : known.texts.filter((text) => text.startsWith(scenario) && !names.has(text));
    judged += known.texts.filter((text) => names.has(text)).length;
    const red = tellStale(cured.map((text) => `${name}: cut_reads: fixed: remove "${text}" from known in tools/scenario/explore/cut.mjs`));
    for (const { id, type, text, width } of fresh) console.log(`${name}: cut_reads: ${id} (${type}): "${text}" stays cut at ${width} px`);
    for (const error of errors) console.log(`${name}: cut_reads: ${error}`);
    bad += fresh.length + errors.length + red > 0 ? 1 : 0;
  }
  const tried = results.reduce((sum, each) => sum + each.tried, 0);
  const stay = results.reduce((sum, each) => sum + each.stay.length, 0);
  console.log(`cut_reads: ${tried} cut texts tried in ${files.length} openings, ${stay} stay cut; ${bad} fail, known ${judged > 0 ? `#${known.issue} (${judged})` : 'none'}, ${Math.round((Date.now() - started) / 100) / 10} s`);
  process.exit(bad > 0 || tried === 0 ? 1 : 0);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  main().catch((error) => {
    console.error(`cut: ${error.message}`);
    process.exit(2);
  });
}
