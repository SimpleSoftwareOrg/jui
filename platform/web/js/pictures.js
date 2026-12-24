// Pictures (docs/images.md): what the browser decodes gets the size and the part that are shown. The render worker loads this file with the first
// picture of a page; it imports nothing, since the worker's own script may have come under another name (`query` in main.js).
const areaShift = 16;
const areaMask = 0xffff;
const fitBits = 3;
const fitMask = (1 << fitBits) - 1;
const fits = { contain: 1, cover: 2, none: 4, scaleDown: 5 };
const bitmapOptions = { resizeQuality: 'high', premultiplyAlpha: 'premultiply', colorSpaceConversion: 'none' };

function scaleOf(fit, width, height, source, perPixel) {
  const contained = Math.min(width / source.width, height / source.height);
  if (fit === fits.contain) return contained;
  if (fit === fits.cover) return Math.max(width / source.width, height / source.height);
  return fit === fits.none ? perPixel : Math.min(perPixel, contained);
}

// One side of a picture: `length` texels are wanted, the source has `own`, `scale` texels for each of its pixels. The texture never has more
// texels than the source gives it; a picture smaller than its place stands in the middle, of a larger one the middle is taken.
function sideOf(length, own, scale) {
  const least = Math.min(scale, 1);
  const side = Math.max(Math.round(length / Math.max(scale, 1)), 1);
  const shown = Math.min(side, own * least);
  const taken = Math.max(shown / least, 1);
  return { side, at: Math.floor((side - shown) / 2), from: (own - taken) / 2, taken, texels: Math.max(Math.round(shown), 1) };
}

export async function decodePicture(blob, width, height, fit = 0, perPixel = 1) {
  const source = await createImageBitmap(blob, bitmapOptions);
  const scale = fit && scaleOf(fit, width, height, source, perPixel);
  const across = sideOf(width, source.width, scale || width / source.width);
  const down = sideOf(height, source.height, scale || height / source.height);
  const bitmap = await createImageBitmap(source, across.from, down.from, across.taken, down.taken, { ...bitmapOptions, resizeWidth: across.texels, resizeHeight: down.texels });
  source.close();
  return { bitmap, left: across.at, top: down.at, width: across.side, height: down.side };
}

// Every file is fetched at once, but at most two are decoded at a time: a photo of 12 megapixels is 46 MiB until it has its size.
const decoding = [Promise.resolve(), Promise.resolve()];

// 1 when the picture is decoded, 0 when nobody wants it any more: what `jui_web_image_ready` is told.
export function show(state, blob, number, size, placement) {
  const [width, height] = [size & areaMask, size >>> areaShift];
  const [fit, boxWidth] = [placement & fitMask, placement >>> fitBits];
  const lane = number % decoding.length;
  return decoding[lane] = decoding[lane].catch(() => {}).then(async () => {
    if (!state.wanted.has(number)) return 0;
    const picture = await decodePicture(blob, width, height, fit, width / Math.max(boxWidth, 1));
    if (state.wanted.has(number)) state.driver.writePicture(state.gpu, number, picture);
    picture.bitmap.close();
    return 1;
  });
}
