// Signs in colour (docs/web-driver.md): the browser draws an emoji with the fonts of the system into its place in the glyph atlas. A sign wider
// than its place is made narrower, one the font draws as nothing gets a box. Where the font has no colours the sign is grey, so it is seen on
// light and on dark.
import { bytesOf, textOf, wake } from './render_host.js';

const side = 48;
const pitch = 51;
const inRow = 10;
const firstRow = 512;
const head = 4;
const margin = 1;
const size = 38;
const texelBytes = 4;
const opaque = 255;
const frame = [6, 6, 36, 36];
const pen = new OffscreenCanvas(side, side).getContext('2d', { willReadFrequently: true });
Object.assign(pen, { font: `${size}px emoji, sans-serif`, fillStyle: '#888', strokeStyle: '#888', lineWidth: 2, textAlign: 'center', textBaseline: 'middle' });

function paint(state, place, text) {
  pen.clearRect(0, 0, side, side);
  pen.fillText(text, side / 2, side / 2, side - 2 * margin);
  let { data } = pen.getImageData(0, 0, side, side);
  if (!data.some(Boolean)) {
    pen.strokeRect(...frame);
    ({ data } = pen.getImageData(0, 0, side, side));
  }
  const premultiplied = data.map((value, index) => ((index + 1) % texelBytes ? value * data[index | (texelBytes - 1)] / opaque : value));
  state.driver.writeAtlasTile(state.gpu, premultiplied, (place % inRow) * pitch, firstRow + Math.floor(place / inRow) * pitch, side, side, side * texelBytes);
}

// New signs one after the other: the place, the length (a byte each, then two of nothing) and the letters.
function sign(state, [pointer, length]) {
  for (let at = pointer; at < pointer + length;) {
    const [place, letters] = bytesOf(state, at, head);
    paint(state, place, textOf(state, at + head, letters));
    at += head + letters;
  }
}

// The page of the atlas grows to `height` and keeps its letters. A page without a sign keeps the smaller one.
function grow({ driver, gpu }, height) {
  const { atlasPage: atlas, device, gl } = gpu;
  const { width, height: rows } = atlas;
  gpu.atlasPage = null;
  if (gl) {
    const from = gl.createFramebuffer();
    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, from);
    gl.framebufferTexture2D(gl.READ_FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, atlas, 0);
    driver.writeAtlas(gpu, null, width, height);
    gl.copyTexSubImage2D(gl.TEXTURE_2D, 0, 0, 0, 0, 0, width, rows);
    gl.deleteFramebuffer(from);
    gl.deleteTexture(atlas);
    return;
  }
  driver.writeAtlas(gpu, null, width, height);
  const encoder = device.createCommandEncoder();
  encoder.copyTextureToTexture({ texture: atlas }, { texture: gpu.atlasPage }, [width, rows]);
  device.queue.submit([encoder.finish()]);
  atlas.destroy();
}

export function open(state) {
  grow(state, state.exports.jui_web_signs_ready());
  state.signHandler = sign;
  wake(state);
}
