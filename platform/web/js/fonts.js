// Hands the theme family's font chunks into the core's font window (docs/web-driver.md, "Fonts"): fetches every chunk at once, then
// copies them in the manifest's order (Latin first) with jui_web_font_reserve / _commit. Resolves to one { file, status } per chunk:
// status 0 committed, 1 nothing reserved, 2 not a font the core reads, 'refused' no room or already present, 'fetch' not served.
const refused = 'refused';

async function fetchBytes(url) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(`font ${url}: ${response.status}`);
  return new Uint8Array(await response.arrayBuffer());
}

function handOne(state, file, bytes) {
  const exports = state.exports;
  const address = exports.jui_web_font_reserve(file, bytes.length);
  if (!address) return { file, status: refused };
  new Uint8Array(state.memory.buffer, address, bytes.length).set(bytes);
  return { file, status: exports.jui_web_font_commit(file) };
}

export async function handFonts(state, config) {
  if (!config.fonts || !state.exports.jui_web_font_reserve) return [];
  const base = new URL(config.fonts, self.location.href);
  const manifest = await (await fetch(base)).json();
  const files = manifest.families[config.fontFamily || manifest.default] || [];
  const loads = files.map((file) => fetchBytes(new URL(manifest.files[file], base)).catch(() => null));
  const results = [];
  for (let index = 0; index < files.length; index++) {
    const bytes = await loads[index];
    results.push(bytes ? handOne(state, files[index], bytes) : { file: files[index], status: 'fetch' });
  }
  return results;
}
