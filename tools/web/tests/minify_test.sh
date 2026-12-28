#!/usr/bin/env bash
# tools/web/tests/minify_test.sh: tools/web/minify.sh is deterministic, shrinks every module, keeps the exports other modules and the page import,
# keeps listed names private and consistent across files, keeps every name under --readable, and refuses a tool of another version.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; failed=1; }

"$root/tools/web/minify.sh" "$root/platform/web/js" "$work/first"
"$root/tools/web/minify.sh" "$root/platform/web/js" "$work/second"
if diff -r "$work/first" "$work/second" > /dev/null; then ok "two runs write the same bytes"; else bad "two runs differ"; fi
"$root/tools/web/minify.sh" --readable "$root/platform/web/js" "$work/readable"
read -r -a parts <<< "$(sed -n 's/^parts="\(.*\)"$/\1/p' "$root/tools/web/minify.sh")"
[ "${#parts[@]}" -gt 0 ] || bad "minify.sh names no parts"
for form in first readable; do
  for name in "${parts[@]}"; do
    if [ ! -e "$work/$form/$name" ] && [ -e "$root/platform/web/js/$name" ]; then ok "$form: $name is inside main.js"; else bad "$form: $name is a file of its own"; fi
  done
  lost=""
  while read -r name; do [ -e "$work/$form/$name" ] || lost="$lost $name"; done < <(grep -ohE '(from|import)[ (]?"\./[a-z_]+\.js"' "$work/$form"/*.js | grep -oE '[a-z_]+\.js' | sort -u)
  if [ -z "$lost" ]; then ok "$form: every module that is imported is there"; else bad "$form: imported and not there:$lost"; fi
done
for file in "$work"/first/*.js; do
  name="$(basename "$file")"
  if [ "$(wc -c < "$file")" -lt "$(wc -c < "$work/readable/$name")" ]; then ok "$name shrinks"; else bad "$name does not shrink"; fi
done
exports() { node --input-type=module -e "const m = await import('$1'); for (const [name, value] of Object.entries(m).sort()) console.log(name, Object.getOwnPropertyNames(value?.prototype ?? {}).sort().join(' '))"; }
for name in main.js; do
  if [ "$(exports "$root/platform/web/js/$name")" = "$(exports "$work/first/$name")" ]; then ok "$name keeps its exports and the members of its classes"; else bad "$name changes an export or a member of an exported class"; fi
done
version="$(sed -n 's/^version="\(.*\)"$/\1/p' "$root/tools/web/minify.sh")"
esbuild="${ESBUILD:-${JUI_TOOLS_CACHE:-$root/buck-out/jui-tools}/esbuild-$version/package/bin/esbuild}"
if node -e '
const fs = require("node:fs");
const path = require("node:path");
const { execFileSync } = require("node:child_process");
const [root, work, esbuild] = process.argv.slice(1);
const pairs = fs.readFileSync(path.join(root, "platform/web/js/own_names.txt"), "utf8").split("\n").filter(Boolean).map((line) => line.split(" "));
const names = pairs.map(([name]) => name);
const errors = [];
const seen = new Set();
for (const name of names) {
  if (!/^[A-Za-z_$][A-Za-z0-9_$]*$/.test(name)) errors.push(`invalid identifier: ${name}`);
  if (seen.has(name)) errors.push(`duplicate name: ${name}`);
  seen.add(name);
}
const shorts = new Set();
for (const [name, short, ...rest] of pairs) {
  if (rest.length || !/^[A-Za-z_$][A-Za-z0-9_$]?$/.test(short ?? "")) errors.push(`not "name short", with a short name of one or two letters: ${name}`);
  else if (shorts.has(short)) errors.push(`short name given twice: ${short}`);
  shorts.add(short);
}
const jsDir = path.join(root, "platform/web/js");
const files = fs.readdirSync(jsDir).filter((file) => file.endsWith(".js")).sort();
const stripped = files.map((file) => fs.readFileSync(path.join(jsDir, file), "utf8").replace(/\/\*[\s\S]*?\*\//g, "").replace(/(^|[^:])\/\/.*$/gm, "$1")).join("\n");
for (const name of seen) {
  const quote = new RegExp(`[\x27"\`]${name}[\x27"\`]`);
  const beforeIn = new RegExp(`[\x27"\`]${name}[\x27"\`]\\s+in\\b`);
  if (beforeIn.test(stripped)) errors.push(`name used before in: ${name}`);
  else if (quote.test(stripped)) errors.push(`name used in string: ${name}`);
}
for (const [name, short] of pairs) {
  const sign = short.replace(/\$/g, "\\$");
  const field = new RegExp(`\\.${sign}(?![\\w$])|(?<![\\w$])${sign}\\s*:|[{,]\\s*${sign}\\s*[,}]`);
  if (field.test(stripped)) errors.push(`short name of ${name} is a field in platform/web/js already: ${short}`);
}
const docs = fs.readFileSync(path.join(root, "docs/web-driver.md"), "utf8");
const codeSpans = [];
const withoutFences = docs.replace(/```[\s\S]*?```/g, (block) => { codeSpans.push(block); return " "; });
for (const match of withoutFences.matchAll(/`([^`\n]+)`/g)) codeSpans.push(match[1]);
const docCode = codeSpans.join("\n");
for (const name of seen) {
  if (new RegExp(`\\b${name}\\b`).test(docCode)) errors.push(`name in docs/web-driver.md: ${name}`);
}
const cachePath = path.join(work, "check-cache.json");
const outDir = path.join(work, "check-out");
fs.mkdirSync(outDir, { recursive: true });
fs.writeFileSync(cachePath, "{}");
const pattern = `^(${[...seen].join("|")})$`;
const entryFiles = files.filter((file) => file !== "records_layout.js");
const external = entryFiles.filter((file) => file !== "main.js").map((file) => `--external:./${file}`);
execFileSync(esbuild, ["--minify", "--format=esm", "--target=es2022", "--legal-comments=none", "--log-level=warning", `--mangle-props=${pattern}`, `--mangle-cache=${cachePath}`, "--bundle", ...external, `--outfile=${path.join(outDir, "main.js")}`, path.join(jsDir, "main.js")]);
execFileSync(esbuild, ["--minify", "--format=esm", "--target=es2022", "--legal-comments=none", "--log-level=warning", `--mangle-props=${pattern}`, `--mangle-cache=${cachePath}`, "--outdir=" + outDir, ...entryFiles.filter((file) => file !== "main.js").map((file) => path.join(jsDir, file))]);
const cache = JSON.parse(fs.readFileSync(cachePath, "utf8"));
for (const name of seen) {
  if (!(name in cache)) errors.push(`unused name: ${name}`);
}
const readable = fs.readFileSync(path.join(work, "readable/main.js"), "utf8") + "\n" + fs.readFileSync(path.join(work, "readable/render_host.js"), "utf8");
for (const sample of ["ownElement", "ringControl", "atlasPage", "inboxUsed", "scheduled"]) {
  if (!readable.includes(sample)) errors.push(`--readable lost name: ${sample}`);
}
if (errors.length) { console.error(errors.join("\n")); process.exit(1); }
' "$root" "$work" "$esbuild"; then ok "own_names.txt passes string, in, docs, used and --readable checks"; else bad "own_names.txt check failed"; fi
read -r first_name first_short second_name second_short < <(head -n 2 "$root/platform/web/js/own_names.txt" | paste -sd' ' -)
mkdir -p "$work/two"
cp "$root/platform/web/js/own_names.txt" "$work/two/"
printf 'export const a = { %s: 1, %s: 2 }; export const useA = (o) => o.%s + o.%s + o.%s + o.%s;\n' "$first_name" "$second_name" "$first_name" "$first_name" "$first_name" "$second_name" > "$work/two/a.js"
printf 'export const b = { %s: 1, %s: 2 }; export const useB = (o) => o.%s + o.%s + o.%s + o.%s;\n' "$second_name" "$first_name" "$second_name" "$second_name" "$second_name" "$first_name" > "$work/two/b.js"
"$root/tools/web/minify.sh" "$work/two" "$work/two-out"
if node -e '
const fs = require("node:fs");
const [aPath, bPath, firstName, firstShort, secondName, secondShort] = process.argv.slice(1);
const pair = (file) => {
  const text = fs.readFileSync(file, "utf8");
  const match = /\{([^:]+):1,([^:]+):2\}/.exec(text);
  if (!match) throw new Error(`unexpected output in ${file}: ${text}`);
  return [match[1], match[2]];
};
const [ax, ay] = pair(aPath);
const [by, bx] = pair(bPath);
if (ax !== firstShort || bx !== firstShort || ay !== secondShort || by !== secondShort) {
  console.error(`not the short names of the list: a(${firstName}=${ax}, ${secondName}=${ay}) b(${firstName}=${bx}, ${secondName}=${by})`);
  process.exit(1);
}
' "$work/two-out/a.js" "$work/two-out/b.js" "$first_name" "$first_short" "$second_name" "$second_short"; then
  ok "a name gets the short name of the list in every file"
else
  bad "a name did not get the short name of the list"
fi
mkdir "$work/agent"
for file in "$root"/demo/agent/*.mjs; do cp "$file" "$work/agent/$(basename "$file" .mjs).js"; done
for folder in "$root/site" "$work/agent"; do
  name="$(basename "$folder")"
  "$root/tools/web/minify.sh" "$folder" "$work/$name-out"
  "$esbuild" --minify --format=esm --target=es2022 --legal-comments=none --log-level=warning --outdir="$work/$name-plain" "$folder"/*.js
  if diff -r "$work/$name-out" "$work/$name-plain" > /dev/null; then ok "$name keeps every property name"; else bad "$name lost a property name"; fi
done
wrong="$work/wrong-esbuild"
printf '#!/usr/bin/env bash\necho 0.0.1\n' > "$wrong"
chmod +x "$wrong"
status=0
ESBUILD="$wrong" "$root/tools/web/minify.sh" "$root/platform/web/js" "$work/refused" > /dev/null 2> "$work/wrong.err" || status=$?
if [ "$status" -eq 1 ] && grep -qF -- "minify: $wrong is not version " "$work/wrong.err" && [ ! -e "$work/refused" ]; then
  ok "wrong esbuild version is refused"
else
  bad "wrong esbuild version was not refused (exit $status, err: $(cat "$work/wrong.err"))"
fi
exit "$failed"
