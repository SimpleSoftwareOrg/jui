const screenGlyphs = [...'ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789абвгдежзийклмнопрс'];
const qualityText = 'Hamburgefonstiv 0123 AVATAR Жълтата дюля Ξεσκεπάζω';
const cellSizes = [12, 14, 16, 24, 28, 32, 48, 64];
const timingSizes = [16, 32, 64];
const timingRuns = 9;
const probeFamilies = ['sans-serif', 'system-ui', 'ui-sans-serif', 'serif', 'monospace', 'DejaVu Sans', 'Liberation Sans',
  'Noto Sans', 'Roboto', 'Arial', 'Helvetica', 'Segoe UI', 'Inter', 'NoSuchFamilyJui'];

const antDesignStack = "-apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, 'Noto Sans', sans-serif, " +
  "'Apple Color Emoji', 'Segoe UI Emoji', 'Segoe UI Symbol', 'Noto Color Emoji'";
const now = () => performance.now();
const median = (values) => [...values].sort((left, right) => left - right)[Math.floor(values.length / 2)];
const evenAbove = (value) => Math.ceil(value / 4) * 4;

function cellGeometry(size) {
  const width = evenAbove(Math.ceil(1.4 * size) + 16);
  const height = evenAbove(Math.ceil(1.5 * size) + 16);
  const originX = 2 * Math.ceil((8 + Math.ceil(0.2 * size)) / 2);
  const originY = 2 * Math.ceil((8 + Math.ceil(1.1 * size)) / 2);
  return { width, height, originX, originY };
}

function context2d(width, height) {
  const canvas = new OffscreenCanvas(width, height);
  const context = canvas.getContext('2d', { willReadFrequently: true });
  context.fillStyle = '#000';
  context.textBaseline = 'alphabetic';
  return context;
}

function drawCell(context, geometry, character) {
  context.clearRect(0, 0, geometry.width, geometry.height);
  context.fillText(character, geometry.originX, geometry.originY);
  return context.getImageData(0, 0, geometry.width, geometry.height).data;
}

function alphaOf(rgba) {
  const alpha = new Uint8Array(rgba.length / 4);
  for (let index = 0; index < alpha.length; index++) alpha[index] = rgba[index * 4 + 3];
  return alpha;
}

function toBase64(bytes) {
  let text = '';
  for (let index = 0; index < bytes.length; index++) text += String.fromCharCode(bytes[index]);
  return btoa(text);
}

function distinct(text) {
  return [...new Set([...text].filter((character) => character !== ' '))];
}

function cells(family, rendering) {
  const result = [];
  for (const size of cellSizes) {
    const geometry = cellGeometry(size);
    const context = context2d(geometry.width, geometry.height);
    context.font = `${size}px ${family}`;
    context.textRendering = rendering;
    const glyphs = distinct(qualityText).map((character) => ({
      codepoint: character.codePointAt(0),
      data: toBase64(alphaOf(drawCell(context, geometry, character))),
    }));
    result.push({ size, ...geometry, glyphs });
  }
  return result;
}

function metricsFields(family) {
  const context = context2d(8, 8);
  context.font = `64px ${family}`;
  const metrics = context.measureText('Hamburg Жд');
  const fields = {};
  for (const key in metrics) fields[key] = typeof metrics[key] === 'number' ? Number(metrics[key].toFixed(3)) : typeof metrics[key];
  const properties = ['letterSpacing', 'wordSpacing', 'fontKerning', 'textRendering', 'fontStretch', 'fontVariantCaps', 'lang',
    'direction', 'shapeText', 'drawElementImage', 'fillTextCluster'];
  const present = Object.fromEntries(properties.map((name) => [name, name in context ? typeof context[name] : 'absent']));
  return { fields, contextProperties: present };
}

function familyProbe() {
  const context = context2d(8, 8);
  const sample = 'Hamburgefonstiv Жълтата 0123';
  const widths = {};
  for (const family of probeFamilies) {
    const generic = ['sans-serif', 'system-ui', 'ui-sans-serif', 'serif', 'monospace'].includes(family);
    context.font = generic ? `64px ${family}` : `64px "${family}"`;
    widths[family] = Number(context.measureText(sample).width.toFixed(3));
  }
  context.font = `64px ${antDesignStack}`;
  widths['Ant Design fontFamily token'] = Number(context.measureText(sample).width.toFixed(3));
  return { sample, widths };
}

function kerningProbe(family, stbKerning) {
  const context = context2d(8, 8);
  context.font = `64px ${family}`;
  const characters = [...distinct(qualityText), ' '];
  const single = Object.fromEntries(characters.map((character) => [character, context.measureText(character).width]));
  const result = { family, size: 64, pairs: {}, nonzeroNormal: 0, nonzeroNone: 0, checked: 0, differsFromStb: 0, stbNonzero: 0 };
  for (const kerning of ['normal', 'none']) {
    context.fontKerning = kerning;
    for (const first of characters) {
      for (const second of characters) {
        const delta = context.measureText(first + second).width - single[first] - single[second];
        if (kerning === 'normal') {
          result.checked++;
          if (stbKerning) {
            const expected = stbKerning(first, second);
            result.differsFromStb += Math.abs(delta - expected) > 0.02 ? 1 : 0;
            result.stbNonzero += Math.abs(expected) > 0.01 ? 1 : 0;
          }
        }
        if (Math.abs(delta) > 0.01) {
          if (kerning === 'normal') { result.nonzeroNormal++; result.pairs[first + second] = Number(delta.toFixed(3)); }
          else result.nonzeroNone++;
        }
      }
    }
  }
  context.fontKerning = 'normal';

  result.runWidth = Number(context.measureText(qualityText).width.toFixed(3));
  result.sumOfSingles = Number([...qualityText].reduce((total, character) => total + context.measureText(character).width, 0).toFixed(3));
  let pairSum = 0;
  for (let index = 0; index + 1 < qualityText.length; index++) pairSum += result.pairs[qualityText[index] + qualityText[index + 1]] || 0;
  result.sumOfSinglesPlusPairs = Number((result.sumOfSingles + pairSum).toFixed(3));
  return result;
}

function timeCells(family, size) {
  const geometry = cellGeometry(size);
  const context = context2d(geometry.width, geometry.height);
  context.font = `${size}px ${family}`;
  const runs = [];
  for (let run = 0; run < timingRuns; run++) {
    const start = now();
    for (const character of screenGlyphs) drawCell(context, geometry, character);
    runs.push(now() - start);
  }
  return { family, size, glyphs: screenGlyphs.length, firstMs: runs[0], medianMs: median(runs.slice(1)),
    microsecondsPerGlyph: median(runs.slice(1)) * 1000 / screenGlyphs.length };
}

function timeSheet(family, size) {
  const columns = 10;
  const geometry = cellGeometry(size);
  const context = context2d(geometry.width * columns, geometry.height * Math.ceil(screenGlyphs.length / columns));
  context.font = `${size}px ${family}`;
  const runs = [];
  for (let run = 0; run < timingRuns; run++) {
    const start = now();
    context.clearRect(0, 0, context.canvas.width, context.canvas.height);
    screenGlyphs.forEach((character, index) => context.fillText(character, (index % columns) * geometry.width + geometry.originX,
      Math.floor(index / columns) * geometry.height + geometry.originY));
    context.getImageData(0, 0, context.canvas.width, context.canvas.height);
    runs.push(now() - start);
  }
  return { family, size, glyphs: screenGlyphs.length, firstMs: runs[0], medianMs: median(runs.slice(1)) };
}

function timeFields(exports, memory, family, rasterSize, factor) {
  const geometry = cellGeometry(rasterSize);
  const context = context2d(geometry.width, geometry.height);
  context.font = `${rasterSize}px ${family}`;
  const rasters = screenGlyphs.map((character) => alphaOf(drawCell(context, geometry, character)));
  const input = new Uint8Array(memory.buffer, exports.coverage_address(), geometry.width * geometry.height);
  const runs = [];
  let built = 0;
  for (let run = 0; run < timingRuns; run++) {
    const start = now();
    for (const raster of rasters) {
      input.set(raster);
      built += exports.build_field(geometry.width, geometry.height, factor, 4);
    }
    runs.push(now() - start);
  }
  return { family, rasterSize, factor, fieldPixelsPerEm: rasterSize / factor, tile: [geometry.width, geometry.height],
    glyphs: rasters.length, built: built / timingRuns, firstMs: runs[0], medianMs: median(runs.slice(1)),
    microsecondsPerGlyph: median(runs.slice(1)) * 1000 / rasters.length };
}

function timeStb(exports, memory, fontBytes) {
  new Uint8Array(memory.buffer, exports.font_address(), fontBytes.byteLength).set(new Uint8Array(fontBytes));
  const openStart = now();
  const opened = exports.font_open();
  const openMs = now() - openStart;
  const rows = [];
  for (const size of timingSizes) {
    const runs = [];
    let area = 0;
    for (let run = 0; run < timingRuns; run++) {
      const start = now();
      for (const character of screenGlyphs) area += exports.glyph_rasterise(character.codePointAt(0), size);
      runs.push(now() - start);
    }
    rows.push({ size, glyphs: screenGlyphs.length, firstMs: runs[0], medianMs: median(runs.slice(1)),
      microsecondsPerGlyph: median(runs.slice(1)) * 1000 / screenGlyphs.length, area: area / timingRuns });
  }
  return { opened, openMs, rows, arenaPeakBytes: exports.arena_peak_bytes() };
}

function timeMeasureText(family) {
  const context = context2d(8, 8);
  context.font = `16px ${family}`;
  const calls = 4000;
  const start = now();
  let total = 0;
  for (let index = 0; index < calls; index++) total += context.measureText(screenGlyphs[index % screenGlyphs.length]).width;
  return { family, calls, microsecondsPerCall: (now() - start) * 1000 / calls, total: Math.round(total) };
}

async function decompressionFormats() {
  const formats = {};
  for (const format of ['gzip', 'deflate', 'deflate-raw', 'brotli', 'zstd']) {
    try { new DecompressionStream(format); formats[format] = true; } catch { formats[format] = false; }
  }
  return formats;
}

function workerFeatures() {
  let lineSegmenter = false;
  try { new Intl.Segmenter('bg', { granularity: 'line' }); lineSegmenter = true; } catch { lineSegmenter = false; }
  return {
    fontsInWorker: typeof self.fonts,
    fontFaceInWorker: typeof FontFace,
    queryLocalFontsInWorker: typeof self.queryLocalFonts,
    elementImageInWorker: typeof self.ElementImage,
    segmenter: typeof Intl.Segmenter,
    graphemeSegments: typeof Intl.Segmenter === 'function' ? [...new Intl.Segmenter('bg', { granularity: 'grapheme' }).segment('Й́ж')].length : null,
    lineSegmenter,
    crossOriginIsolated: self.crossOriginIsolated,
    timerStepProbe: (() => { let smallest = Infinity; let previous = now(); for (let index = 0; index < 20000; index++) { const value = now(); if (value > previous) { smallest = Math.min(smallest, value - previous); previous = value; } } return smallest; })(),
  };
}

self.onmessage = async ({ data }) => {
  const { fontBytes, wasmBytes } = data;
  const loadStart = now();
  const face = new FontFace('JuiNoto', fontBytes.slice(0));
  await face.load();
  self.fonts.add(face);
  const fontLoadMs = now() - loadStart;
  const { instance } = await WebAssembly.instantiate(wasmBytes, {});
  const { exports } = instance;
  const families = ['JuiNoto', 'sans-serif', 'system-ui'];
  new Uint8Array(exports.memory.buffer, exports.font_address(), fontBytes.byteLength).set(new Uint8Array(fontBytes));
  exports.font_open();
  const stbKerning = (first, second) => exports.kern_advance(first.codePointAt(0), second.codePointAt(0), 64);
  const result = {
    fontLoadMs,
    features: workerFeatures(),
    decompression: await decompressionFormats(),
    families: familyProbe(),
    metrics: Object.fromEntries(families.slice(0, 2).map((family) => [family, metricsFields(family)])),
    kerning: [kerningProbe('JuiNoto', stbKerning), kerningProbe('sans-serif'), kerningProbe('system-ui')],
    timing: {
      cells: families.slice(0, 2).flatMap((family) => timingSizes.map((size) => timeCells(family, size))),
      sheets: families.slice(0, 2).flatMap((family) => timingSizes.map((size) => timeSheet(family, size))),
      fields: [timeFields(exports, exports.memory, 'JuiNoto', 32, 1), timeFields(exports, exports.memory, 'JuiNoto', 64, 2),
        timeFields(exports, exports.memory, 'sans-serif', 64, 2)],
      stb: timeStb(exports, exports.memory, fontBytes),
      measureText: families.slice(0, 2).map(timeMeasureText),
      scratchBytes: exports.scratch_bytes(),
    },
    cells: { JuiNoto: cells('JuiNoto', 'auto'), 'JuiNoto-geometricPrecision': cells('JuiNoto', 'geometricPrecision'),
      'system-ui': cells('system-ui', 'auto') },
  };
  self.postMessage(result);
};
