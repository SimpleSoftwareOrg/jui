# Web JS minifier (`tools/web/minify.sh`)

```sh
tools/web/minify.sh SRC OUT
```

Runs esbuild (`0.28.2`) on each top-level `SRC/*.js` file (no bundling, no recursion) via stdin and writes `OUT/<basename>`:

```sh
"$ESBUILD" --minify --format=esm --target=es2022 --legal-comments=none --log-level=warning < "$file" > "$out/$(basename "$file")"
```

## Arguments and environment

- `SRC`: input directory containing `.js` files (required; no `nullglob`, so no match passes literal `*.js`).
- `OUT`: output directory (required); created with `mkdir -p` only after the version check passes.
- `JUI_TOOLS_CACHE`: cache base directory for `esbuild-0.28.2`; defaults to `<checkout>/buck-out/jui-tools` (`../..` from `tools/web`). Ignored when `ESBUILD` is non-empty.
- `ESBUILD`: esbuild binary path or command name to run instead of the cached binary.

## Tool source and checks

- **Downloaded** (only when `ESBUILD` is unset/empty and `$cache/package/bin/esbuild` is missing or not executable): fetches `https://registry.npmjs.org/@esbuild/linux-x64/-/linux-x64-0.28.2.tgz` to `$cache/package.tgz` with `curl -fsSL --retry 5 --retry-all-errors`. Checks its base64 SHA-512 (`openssl dgst -sha512 -binary | base64 -w0`) against the pinned integrity string; on mismatch, prints `minify: <url> does not match the pinned SHA-512` to stderr, removes `package.tgz`, and exits `1`. On match, extracts `package/bin/esbuild` into `$cache` (keeping `package.tgz`).
- **Already cached** (`ESBUILD` unset/empty and `$cache/package/bin/esbuild` is executable): reused directly without downloading or checking SHA-512.
- **Provided** (`ESBUILD` set and non-empty): used directly without downloading or checking SHA-512.
- **Version check** (every run, all three paths, before `mkdir -p "$out"`): runs `"$ESBUILD" --version` and requires stdout to equal `0.28.2`; otherwise prints `minify: $ESBUILD is not version 0.28.2` to stderr and exits `1`.

The downloaded package is Linux x86-64 only; other hosts must set `ESBUILD`.

## Minimum browser versions for ES2022

First version of each browser supporting these four ES2022 features targeted by `--target=es2022`:

| Feature | Chrome | Firefox | Safari |
| --- | --- | --- | --- |
| Public class fields | 72 | 75 | 14.1 |
| Private methods | 84 | 90 | 15 |
| Class static blocks | 94 | 93 | 16.4 |
| Top-level `await` | 89 | 89 | 15 |
| All four (lowest) | 94 | 93 | 16.4 |

Safari versions as the source gives them; if the source splits a part (static and instance fields), the later version is taken.

Sources (single web search; no single page covered all four):
- Public class fields: stackoverflow.com (Firefox listed as 69 instance / 75 static)
- Private methods: babeljs.io (Chrome), netlify.app (Firefox, Safari)
- Class static blocks: caniuse.com
- Top-level `await`: caniuse.com (webkit.org notes full spec-compliant module loader support in Safari 27)
