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
| `@babel/runtime` | 7.28.4 | `sha512-Q/N6JNWvIvPnLDvjlE1OUBLPQHH6l3CltCEsHIujp45zQUSSh8K+gHnaEX45yAT1nyngnINhvWtzN+Nb9D8RAQ==` |

To regenerate (needs Node, not part of CI): unpack the four tarballs into a `node_modules` (`antd`, `@ant-design/colors`,
`@ant-design/fast-color`, `@babel/runtime`) and run `MODE=light node extract.mjs <node_modules> theme/slots.txt`, and `MODE=dark` for dark;
`SEED='{"colorPrimary":"#00b96b"}'` overrides seed tokens.
