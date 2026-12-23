// The web atlas path in headless Chrome on SwiftShader: GPU-form MSDF tiles uploaded one writeTexture each into the rgba8unorm page
// must draw the components sheet as the CPU raster draws it from the CPU-form atlas. Usage: node atlas_test.mjs STAGE PROFILE ICD [PPM_DIR]
import { writeFile } from 'node:fs/promises';
import { join } from 'node:path';
import { consoleLines, evaluate, launch, serve, until } from '../browser.mjs';

const [stage, profile, icd, pictures] = process.argv.slice(2);
const channelTolerance = 2;

function picture(path, width, height, rgba) {
  const rgb = Buffer.alloc(width * height * 3);
  for (let pixel = 0; pixel < width * height; pixel++) rgba.slice(pixel * 4, pixel * 4 + 3).forEach((value, channel) => { rgb[pixel * 3 + channel] = value; });
  return writeFile(path, Buffer.concat([Buffer.from(`P6 ${width} ${height} 255\n`), rgb]));
}

async function main() {
  const server = await serve(stage);
  const { chrome, session } = await launch(profile, icd);
  let failures = 0;
  const check = (name, ok, detail = '') => {
    console.log(`${ok ? 'ok  ' : 'FAIL'} atlas: ${name}${ok ? '' : ` ${detail}`}`);
    failures += ok ? 0 : 1;
  };
  try {
    await session.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/plain/atlas/atlas.html` });
    await until(session, 'window.atlasResult ? "x" : null', 20000, 'atlas page');
    const result = JSON.parse(await evaluate(session, 'window.atlasResult.then((r) => JSON.stringify(r))'));
    if (result.error) throw new Error(result.error);
    if (pictures) {
      await picture(join(pictures, 'atlas-webgpu.ppm'), result.width, result.height, result.pixels);
      await picture(join(pictures, 'atlas-raster.ppm'), result.width, result.height, result.expected);
    }
    check('the adapter is SwiftShader', result.adapter.architecture === 'swiftshader', JSON.stringify(result.adapter));
    check('the sheet has ink and uploads one tile per glyph', result.inked && result.tiles > 50, `${result.tiles} tiles`);
    check(`WebGPU from per-tile uploads matches the CPU raster within ${channelTolerance} per channel`, result.largest <= channelTolerance,
      `${result.differing} pixels differ, largest ${result.largest}`);
    const near = (pixel, expected) => pixel.every((value, index) => Math.abs(value - expected[index]) <= channelTolerance);
    check('a picture decodes into its own texture premultiplied', near(result.image.opaque, [0, 128, 255, 255]) && near(result.image.half, [128, 0, 0, 128]),
      JSON.stringify(result.image));
    console.log(`atlas: ${result.instances} instances, ${result.tiles} tiles, ${result.differing} of ${result.width * result.height} pixels differ, largest ${result.largest}`);
    const lines = consoleLines(session).filter((line) => !line.startsWith('info') && !line.startsWith('log'));
    check('no console warning or error', lines.length === 0, lines.join(' | '));
  } finally {
    chrome.kill('SIGTERM');
    server.close();
  }
  process.exit(failures === 0 ? 0 : 1);
}

main().catch((error) => {
  console.error(error);
  process.exit(1);
});
