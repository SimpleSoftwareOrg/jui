// tools/scenario/explore/over.mjs, rule under_a_toast (#1561): a Toast opens over every opening in a small phone's window (320 x 480), and no
// control in sight loses its middle to it. A control that a finger can drag away may lie under it.
//
// JUI_TOAST_LOW=1 (self_test.sh) judges it as if it stood at the bottom.
//
// RUNNER=... node over.mjs [--matrix ant-light-touch] [--jobs N] [--out DIR] [SCENARIO.jsonl ...]   (default: every distinct opening)
// Where the controls that do not move leave no free place in the lower half of the window, the Toast stays at the bottom
// (docs/catalogs/overlay.md); such an opening is no finding. The last line says how much was judged; nothing at all fails. Exits 1 on a finding.
import { mkdirSync } from 'node:fs';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { Both } from './both.mjs';
import { sweep } from './press.mjs';
import { pool, sdkEnums } from './reach.mjs';
import { argumentsOf, everyOpening, viewport } from './swipe.mjs';
import { contextOf } from './twins.mjs';

const toastId = 'over-toast';
const none = 4294967295;
const step = 60;
const gap = 12;
let crowded = 0;
const version = '1.0';
const toast = { id: toastId, component: 'Toast', '@catalogId': 'io.github.simplesoftwareorg.jui.overlay.v1', message: 'Saved', open: true, duration: 0 };

class Over extends Both {
  over() {
    const surfaceId = this.stepper.names.components.find(Boolean)?.surfaceId;
    const root = this.root(surfaceId);
    return root && [{ version, updateComponents: { surfaceId, components: [{ ...root, children: [...root.children, toastId] }, toast] } }];
  }

  idOf(slot) {
    return this.stepper.names.components[slot]?.componentId;
  }

  // A finger presses it, so it is no row that its list cuts off, and dragging it does not move it.
  async stays({ slot, item, point }) {
    const at = ({ places }) => places.filter(([own, each]) => own === slot && each === item).join();
    const rest = await this.fresh('touch', 0);
    const [down] = await this.play([this.at({ pointer: ['down', ...point] }), this.check]);
    if (down.pressed[0] !== slot) return false;
    for (const amount of [-step, step]) {
      await this.fresh('touch', 0);
      if ((await this.play([...this.swipe(point, [0, amount]), this.check])).some((each) => at(each) !== at(rest))) return false;
    }
    return true;
  }

  async fixed(controls) {
    const found = [];
    for (const control of controls) if (await this.stays(control)) found.push(control);
    return found;
  }

  async run() {
    const rest = await this.fresh('touch', 0);
    this.messages = this.stepper.messages;
    const messages = rest.modal === none ? this.over() : null;
    if (!messages) return;
    const shown = (await this.play([...messages, this.check])).at(-1);
    const box = shown.places.find(([slot]) => this.idOf(slot) === toastId)?.slice(2, 6);
    if (!box) return;
    this.pressed += 1;
    const [left, , width, height] = box;
    const top = process.env.JUI_TOAST_LOW ? viewport[1] - gap - height : box[1];
    const types = this.components(messages[0].updateComponents.surfaceId);
    const beside = rest.places.map(([slot, item, x, y, across, down, hidden]) => ({ slot, item, hidden, y, down, id: this.idOf(slot), point: [x + Math.floor(across / 2), y + Math.floor(down / 2)] }))
      .filter(({ id, hidden, point: [x] }) => types.get(id)?.component !== 'Toast' && hidden === 0 && x >= left && x < left + width);
    const within = (from) => ({ point: [, y] }) => y >= from && y < from + height;
    const under = await this.fixed(beside.filter(within(top)));
    if (under.length === 0) return;
    const lower = await this.fixed(beside.filter(({ point: [, middle] }) => middle > viewport[1] / 2 - height && middle < viewport[1]));
    const free = Array.from({ length: viewport[1] / 2 - gap }, (unused, index) => viewport[1] - gap - height - index).some((from) => !lower.some(({ y, down }) => y < from + height && y + down > from));
    if (!free) crowded += 1;
    else for (const { id, point } of under) this.note({ id, type: '' }, `its middle ${point} lies under the Toast ${box}`, 'toast:');
  }
}

async function main() {
  const root = join(fileURLToPath(import.meta.url), '../../../..');
  const options = argumentsOf(process.argv.slice(2));
  if (!process.env.RUNNER) throw new Error('RUNNER: the scenario runner binary (tools/scenario/run.sh builds it)');
  const out = options.out ?? process.env.OUT ?? join(root, 'buck-out/over');
  mkdirSync(out, { recursive: true });
  const context = contextOf(root, { runner: process.env.RUNNER, out, matrix: options.matrix });
  const enums = sdkEnums(root);
  const files = options.files.length ? options.files : everyOpening(root, options.matrix);
  const started = Date.now();
  const results = await pool(files, options.jobs, (file) => sweep(context, enums, file.replace(`${root}/`, ''), file, options, Over));
  for (const { name, findings } of results) for (const finding of findings) console.log(`${name}: under_a_toast: ${finding}`);
  const judged = results.reduce((total, each) => total + each.pressed, 0);
  const bad = results.filter((each) => each.findings.length > 0).length;
  console.log(`under_a_toast: a Toast over ${judged} of ${files.length} openings, ${crowded} without a free place; ${bad} fail, ${((Date.now() - started) / 1000).toFixed(1)} s`);
  process.exit(bad > 0 || judged === 0 ? 1 : 0);
}

main().catch((error) => {
  console.error(`under_a_toast: ${error.message}`);
  process.exit(2);
});
