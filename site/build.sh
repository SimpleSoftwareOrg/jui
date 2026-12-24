#!/usr/bin/env bash
# site/build.sh OUT: the static demo site (GitHub Pages, .github/workflows/pages.yml) in OUT. Builds the web release for
# toolchains//:wasm32_release (the core //catalogs/core:wasm, the one with the replay ring for "Save session", //catalogs/core:recording, the protocol wasm, the package release with its manifest), then lays out
# beside site/'s page: the minified driver (tools/web/minify.sh), the font chunks (tools/fonts/web_fonts.sh), the shaders (quad.wgsl, and quad.glsl for the WebGL2 fallback), the demo agent
# (demo/agent as .js, run in the page: no server), every scenario of scenarios/ with an index, and version.json with the commit. With
# RUNNER (the linux scenario runner) it also bundles scenarios/found/ for findings.html (tools/scenario/explore/bundle.mjs, #281).
# catalogs/site.json is the release manifest without supportedCatalogIds: the page streams blob: URLs, which the protocol worker must not
# extend with the a2uiRendererCapabilities query (docs/web-driver.md).
# BUCK2 is the Buck2 client (default gate/tools/buck2), BUCK2_CONFIG its config file (default .github/ci/local.buckconfig), BUCK2_JOBS
# its -j (default 4). Run from anywhere; needs node for the scenario index.
set -euo pipefail
out="${1:?give the output directory}"
root="$(cd "$(dirname "$0")/.." && pwd)"
cd "$root"
buck2="${BUCK2:-gate/tools/buck2}"
targets=(//catalogs/core:wasm //catalogs/core:recording //platform/web/protocol:protocol //catalogs:release)
listing="$("$buck2" build --config-file "${BUCK2_CONFIG:-.github/ci/local.buckconfig}" -j "${BUCK2_JOBS:-4}" --console simple --show-full-output \
  --target-platforms toolchains//:wasm32_release "${targets[@]}")"
output() { awk -v label="jui$1" '$1 == label { print $2 }' <<< "$listing"; }
rm -rf "$out"
mkdir -p "$out/js" "$out/catalogs" "$out/agent" "$out/scenarios"
cp "$(output //catalogs/core:wasm)" "$out/jui.wasm"
cp "$(output //catalogs/core:recording)" "$out/jui.recording.wasm"
cp "$(output //platform/web/protocol:protocol)" "$out/protocol.wasm"
cp "$(output //catalogs:release)"/* "$out/catalogs/"
tools/packages/release_check.sh "$out/catalogs"
cp render/shaders/quad.wgsl platform/web/gl/quad.glsl "$out/"
tools/fonts/web_fonts.sh "$out/fonts"
tools/web/minify.sh platform/web/js "$out/js"
tools/web/minify.sh platform/web/protocol "$out/js"
tools/packages/release_check.sh "$out/catalogs" "$out/js"
rm -f "$out/js/debug.js"
cp site/index.html site/site.css site/findings.html site/findings.css "$out/"
tools/web/minify.sh site "$out"
agent="$out.agent" && rm -rf "$agent" && mkdir -p "$agent"
for name in agent gallery issues packages packages_input packages_view rows till; do sed "s/\.mjs';\$/.js';/" "demo/agent/$name.mjs" > "$agent/$name.js"; done
tools/web/minify.sh "$agent" "$out/agent"
rm -rf "$agent"
for group in basic packages demo found; do
  mkdir -p "$out/scenarios/$group"
  cp scenarios/"$group"/*.jsonl "$out/scenarios/$group/"
done
node -e '
const { readFileSync, readdirSync, writeFileSync } = require("node:fs");
const base = process.argv[1];
const list = [];
for (const group of ["basic", "packages", "demo", "found"]) {
  for (const file of readdirSync(`${base}/${group}`).filter((name) => name.endsWith(".jsonl")).sort()) {
    const first = readFileSync(`${base}/${group}/${file}`, "utf8").split("\n").find((line) => line.includes("\"scenario\""));
    list.push({ path: `${group}/${file.slice(0, -6)}`, title: first ? JSON.parse(first).scenario.title ?? "" : "" });
  }
}
writeFileSync(`${base}/index.json`, JSON.stringify(list));
' "$out/scenarios"
node -e '
const { readFileSync, writeFileSync } = require("node:fs");
const { supportedCatalogIds, ...rest } = JSON.parse(readFileSync(process.argv[1], "utf8"));
writeFileSync(process.argv[2], JSON.stringify(rest));
' "$out/catalogs/manifest.json" "$out/catalogs/site.json"
if [ -n "${RUNNER:-}" ]; then
  BUILD="${GITHUB_SHA:-$(git rev-parse HEAD)}" WORK="$out.findings" node tools/scenario/explore/bundle.mjs "$out/findings"
  rm -rf "$out.findings"
fi
printf '{"sha": "%s"}\n' "${GITHUB_SHA:-$(git rev-parse HEAD)}" > "$out/version.json"
touch "$out/.nojekyll"
echo "site: $(find "$out" -type f | wc -l) files, $(du -sk "$out" | cut -f1) KiB in $out"
