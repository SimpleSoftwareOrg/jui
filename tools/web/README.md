# Web JS minifier (`tools/web/minify.sh`)

```sh
tools/web/minify.sh [--readable] SRC OUT
```

Runs esbuild `0.28.2` on each `.js` file directly in `SRC` and writes `OUT/<same name>`: one file each, ES modules, target ES2022.
When minifying, it shortens the property names listed in `own_names.txt` of the folder SRC (a name and its short name on each line)
with `--mangle-props`; the list is the `--mangle-cache`, so a name keeps its short name from release to release. See `docs/web-driver.md` for the rule on which names belong on the list.

One exception: `records_layout.js` (`parts` in the script) goes into `main.js`, the only module that loads it, and is not written as a file.
All other imports stay imports, so the worker and import URLs hold.

`--readable`, given first, writes the same files without minifying them and keeps every property name. The page tests use it when `JUI_WEB_MINIFY` is not 1.

## Arguments and environment

- `SRC` (required): the directory with the `.js` files. If it holds none, the script ends with exit code 1 and
  `SRC/*.js: No such file or directory`; an empty `OUT` is there by then.
- `OUT` (required): the output directory. It is made only after the version check has passed.
- `JUI_TOOLS_CACHE`: the folder that holds `esbuild-0.28.2`; by default `buck-out/jui-tools` in this checkout. Not used when `ESBUILD` is set.
- `ESBUILD`: a path or command name of an esbuild to run instead of the cached one.

## Where the tool comes from and what is checked

- **Downloaded**, when `ESBUILD` is unset or empty and the cache has no esbuild that can be run: the npm package `@esbuild/linux-x64`. Its SHA-512
  must be the one pinned in the script; otherwise the package is removed and the script exits with 1.
- **Already in the cache:** used without a download. The SHA-512 is not checked again.
- **Given by `ESBUILD`:** used without a download and without a SHA-512 check.

Whichever it is, on every run `--version` must print `0.28.2`; otherwise the script says `minify: <tool> is not version 0.28.2` and exits with 1.
The package is for Linux x86-64; other hosts must set `ESBUILD`.

## Browsers that read the output

The first version that knows each of these parts of ES2022:

| Part | Chrome | Firefox | Safari, in part | Safari, complete |
| --- | --- | --- | --- | --- |
| Public class fields | 72 | 75 | 14.1 (a) | 16 |
| Private methods | 84 | 90 | | 15 |
| Class static blocks | 94 | 93 | | 16.4 |
| Top-level `await` | 89 | 89 | 15 (b) | 27 |
| **All four** | **94** | **93** | **16.4 (b)** | **27** |

- (a) Parentheses in a field's initial value can cause a `ReferenceError`. Safari 14 knows instance fields only, no static ones.
- (b) Several modules cannot import the same module with a top-level `await` at the same time.

Where the source splits a part (static and instance fields), the later version is taken.
Source: the compatibility tables of MDN, read on 23 December 2026:

- <https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Classes/Public_class_fields#browser_compatibility>
- <https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Classes/Private_elements#browser_compatibility>
- <https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Classes/Static_initialization_blocks#browser_compatibility>
- <https://developer.mozilla.org/en-US/docs/Web/JavaScript/Reference/Operators/await#browser_compatibility>
