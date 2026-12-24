// The eye of motion.mjs (#1501) on real pictures: while a panel comes in over the page, one pixel in it, where nothing else is drawn, may
// only go one way. A shadow that is as strong as its panel darkens the page under the half clear panel first, and the panel then flashes.
// A scrim darkens the page and the pixel alike, which is no fault: the pixel is measured against the page beside the panel.
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import { readPpm } from '../js/png.mjs';

const spots = 12;
const beside = 3;
// Of 255. Below that nobody sees one picture among others of 16 ms.
const tolerance = 5;
const weights = [0.2126, 0.7152, 0.0722];

const holds = ([left, top, width, height], [across, down]) => across >= left && across < left + width && down >= top && down < top + height;
const boxOf = (vector) => vector.slice(0, 4).map((value) => value / 100);

// The panel, a bare pixel in it and one of the bare page: from what is painted before the change and after it.
export function pixelsOf(first, last, [width, height]) {
  const all = [...last.items].map(([key, vector]) => ({ box: boxOf(vector), alpha: vector[9], comes: !first.items.has(key) }));
  const small = all.filter(({ box }) => box[2] < width || box[3] < height);
  const panel = small.filter(({ comes, alpha }) => comes && alpha > 200).toSorted((one, two) => two.box[2] * two.box[3] - one.box[2] * one.box[3])[0];
  if (!panel) return null;
  const others = small.filter((each) => each !== panel && !(each.alpha < 200 && each.box[2] >= panel.box[2] && each.box[3] >= panel.box[3]));
  const middle = ([across, down]) => Math.hypot(across - spots / 2, down - spots / 2);
  const cells = Array.from({ length: spots * spots }, (_, index) => [index % spots, Math.floor(index / spots)]).toSorted((one, two) => middle(one) - middle(two));
  const points = cells.map((cell) => cell.map((from, axis) => Math.floor(panel.box[axis] + (panel.box[axis + 2] * (from + 0.5)) / spots)));
  const bare = points.find((point) => holds([0, 0, width, height], point) && !others.some(({ box }) => holds(box, point)));
  const corners = [[width - beside, height - beside], [beside, height - beside], [width - beside, beside], [beside, beside]];
  const away = corners.find((point) => !small.some(({ box }) => holds(box, point)));
  return bare && away ? { bare, away } : null;
}

function lightAt({ width, rgb }, [across, down]) {
  const at = (down * width + across) * 3;
  return weights.reduce((sum, weight, channel) => sum + weight * rgb[at + channel], 0);
}

// How far the pixel goes back on its way, in steps of 255.
export function backOf(lights) {
  const back = (sign) => {
    let edge = lights[0] * sign;
    let most = 0;
    for (const light of lights) {
      edge = Math.max(edge, light * sign);
      most = Math.max(most, edge - light * sign);
    }
    return most;
  };
  return Math.min(back(1), back(-1));
}

export function flashOf(folder, checks, pixels) {
  const pictures = checks.map((index) => readPpm(readFileSync(join(folder, `check-${index}.ppm`))));
  const page = lightAt(pictures[0], pixels.away);
  const lights = pictures.map((picture) => (lightAt(picture, pixels.bare) * page) / Math.max(1, lightAt(picture, pixels.away)));
  const back = backOf(lights);
  return back > tolerance ? `flashes: the middle of the panel goes back by ${Math.round(back)} of 255: ${lights.map(Math.round).join(' ')}` : null;
}
