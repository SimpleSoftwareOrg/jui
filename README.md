# JUI — Just UI

A small UI library in C that renders [A2UI](https://github.com/a2ui-project/a2ui) v1.0 and adds what A2UI leaves
to catalogs: navigation, data tables, charts, rich inputs and theming.

- **Static memory:** fixed pools sized at startup, no allocation after it; CI holds `owned_ram_bytes` in `budgets.json`
  ([Budgets](CONTRIBUTING.md#budgets)): 1,048,576 B on x86-64, wasm32 and Android; 1,064,960 B for the Linux driver's render
  side; `cpu_fallback_owned_ram_bytes` are 1,409,093 B (x86-64), 1,096,000 B (Android) and 2,113,536 B (Linux); package
  targets have their own smaller lines.
- **Small:** CI holds each target's size limits in `budgets.json` ([Budgets](CONTRIBUTING.md#budgets)): wasm32 core
  `gz_bytes` 153,600 B, `js_gz_bytes` 16,384 B and `total_gz_bytes` 162,816 B; wasm32 protocol `gz_bytes` 61,440 B
  and `js_gz_bytes` 3,072 B; WebGL2 `js_gz_bytes` 6,144 B; Android `stripped_bytes` 589,824 B and `apk_bytes`
  753,664 B; x86-64 `stripped_bytes` 1,048,576 B; package targets have their own `gz_bytes` lines.
- **GPU:** Vulkan written under Vulkan SC rules on Linux and Android; WebGPU from wasm on the web; Mac and iOS later.
- **Replayable:** the core is one pure fold over A2UI messages and input records; a session replays from the
  server log plus a small client input ring.
- **Themes:** Ant Design and Material 3, compiled from W3C design tokens into constant tables.

Status: under development: there is no release yet and no real-GPU measurement (Vulkan runs on lavapipe). Nine catalogs
(A2UI Basic and the nav, overlay, table, form, display, pos, chart and edit packages), Linux, Android and web drivers, and
the public demo site ([simplesoftwareorg.github.io/jui](https://simplesoftwareorg.github.io/jui/)) exist. The plan is
[docs/plan.md](docs/plan.md), the research behind it is
[docs/research-2026-12-18.md](docs/research-2026-12-18.md), and the work is tracked as
[milestones 0.0–1.0](https://github.com/SimpleSoftwareOrg/jui/milestones).

Demo (WebGPU; works on a phone): [simplesoftwareorg.github.io/jui](https://simplesoftwareorg.github.io/jui/), built from `main` by
[site/build.sh](site/build.sh): the demo agent's gallery, rows and till run in the page, and every scenario of `scenarios/` plays there.

Building, the house rules, CI and the size and RAM budgets: [CONTRIBUTING.md](CONTRIBUTING.md). Earlier UI prototypes:
[prototypes/](prototypes/README.md).

Licence: [Elastic License 2.0](LICENSE).
