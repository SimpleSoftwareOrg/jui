# Reference values of Ant Design

`ant-6.7.4-light.tsv` and `ant-6.7.4-dark.tsv` hold the slots of `theme/slots.txt` as Ant Design's own code resolves them for the default seed
(`extract.mjs` runs `themes/default` or `themes/dark`, then `util/alias`, and quantises to RGBA8 and whole pixels exactly as the resolver
does). `tools/tokens/tests/tokens_test.sh` holds the resolver to them, and to the four seeds of `tools/tokens/tests/cases`.

Pinned upstream sources (npm, all MIT; the SHA-512 is the registry's `dist.integrity`):

| Package | Version | integrity |
|---|---|---|
| `antd` | 6.7.4 | `sha512-M0NVtaZBAweChBV8425omB+2paBnLHE0n/T8ONzVUKEtdz1EZHnWRV2WCH1tIv1GbR6GSOt6xt/cFrG7kJA6MA==` |
| `@ant-design/colors` | 8.0.1 | `sha512-foPVl0+SWIslGUtD/xBr1p9U4AKzPhNYEseXYRRo5QSzGACYZrQbe11AYJbYfAWnWSpGBx6JjBmSeugUsD9vqQ==` |
| `@ant-design/fast-color` | 3.0.0 | `sha512-eqvpP7xEDm2S7dUzl5srEQCBTXZMmY3ekf97zI+M2DHOYyKdJGH0qua0JACHTqbkRnD/KHFQP9J1uMJ/XWVzzA==` |
| `@material/material-color-utilities` | 0.4.0 (Apache-2.0) | `sha512-dlq6VExJReb8dhjj3a/yTigr3ncNwoFmL5Iy2ENtbDX03EmNeOEdZ+vsaGrj7RTuO+mB7L58II4LCsl4NpM8uw==` |
| `@babel/runtime` | 7.28.4 | `sha512-Q/N6JNWvIvPnLDvjlE1OUBLPQHH6l3CltCEsHIujp45zQUSSh8K+gHnaEX45yAT1nyngnINhvWtzN+Nb9D8RAQ==` |

To regenerate (needs Node, not part of CI): unpack the four tarballs into a `node_modules` (`antd`, `@ant-design/colors`,
`@ant-design/fast-color`, `@babel/runtime`) and run `MODE=light node extract.mjs <node_modules> theme/slots.txt`, and `MODE=dark` for dark;
`SEED='{"colorPrimary":"#00b96b"}'` overrides seed tokens.

Variants of the Ant references: `ant-6.7.4-<mode>-compact.tsv` (`DENSITY=compact`: antd's compact algorithm over the default or dark one),
`-touch.tsv` (`SEED='{"fontSize":16,"controlHeight":48}'`), `-scale200.tsv` (`SCALE=200`: font size scaled, control height grown by the extra
font size) and `-compact-scale150.tsv`. The slots Ant does not define are not in them.

Material: `hct-grid.tsv` (`node hct-grid.mjs <path to index.js of the library>`) and `material-roles.tsv` (`node material.mjs <index.js> '#6750a4'
light 0`, one run per source colour, mode and contrast level 0 or 1; the columns are seed, mode, contrast, role, RGB). The npm package imports
some of its own files without the `.js` extension; add it (`sed`) to run it under Node, the library's code is otherwise unchanged. The
resolver reproduces both files exactly (`tools/tokens/tests/tokens_test.sh`).

Colour difference: `ciede2000.tsv` holds nine of the pairs that Sharma, Wu and Dalal publish with their implementation notes (Color Research
and Application 30, 2005, table 1): two CIELAB colours and their CIEDE2000 difference. `tools/tokens/tests/apart_probe.awk` must give them.
