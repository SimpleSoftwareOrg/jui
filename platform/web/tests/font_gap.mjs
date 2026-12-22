// The one known font gap of the web page (#883; docs/web-driver.md, Fonts). `chunks` are the shipped chunks the page does not load, by the name
// before the content hash, and nothing else: the native runner that scenario_live.mjs compares the page with leaves out exactly these
// (`native`, read in tools/scenario/fonts/fonts.c), so any other chunk the page misses still differs from native. The entry goes when
// the page loads them: fontGapFailures then fails every live run until it is removed here and in fonts.c.
import { readFileSync, readdirSync } from 'node:fs';
import { join } from 'node:path';

export const webFontGap = {
  chunks: ['noto-sans-mono-regular-latin', 'noto-sans-mono-regular-cyrillic'],
  native: { JUI_WEB_FONT_GAP: '1' },
  issue: 883,
  reason: 'the 160 KiB font window holds one family and has no room for the monospaced face',
};

const chunkName = (file) => file.replace(/-[0-9a-f]{12}\.ttf$/, '');

export function fontGapFailures(shipped, manifest, gap = webFontGap) {
  const handed = new Set(Object.values(manifest.families).flat().map((file) => chunkName(manifest.files[file] ?? '')));
  const names = shipped.map(chunkName);
  return [
    ...names.filter((name) => !handed.has(name) && !gap.chunks.includes(name)).map((name) => `the web page loads no ${name}, and font_gap.mjs does not name it`),
    ...gap.chunks.filter((name) => handed.has(name)).map((name) => `the web page loads ${name} now: remove it from font_gap.mjs`),
    ...gap.chunks.filter((name) => !names.includes(name)).map((name) => `font_gap.mjs names ${name}, which is not shipped`),
  ];
}

export function stagedFontFailures(root, stage) {
  const shipped = readdirSync(join(root, 'tools/fonts/chunks')).filter((file) => file.endsWith('.ttf'));
  return fontGapFailures(shipped, JSON.parse(readFileSync(join(stage, 'fonts/fonts.json'), 'utf8')));
}
