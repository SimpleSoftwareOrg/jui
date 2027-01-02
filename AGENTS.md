# Rules for coding agents in JUI

The rules in [c-rigor-gate/AGENTS.md](https://github.com/SimpleSoftwareOrg/c-rigor-gate/blob/main/AGENTS.md) apply in full.
Repository-specific additions:

1. **Static memory.** No allocation, ever: `malloc` and friends are denied. Every module takes caller storage or a fixed pool sized at
   startup; owned RAM is measured in CI against `budgets.json`.
2. **House style.** No comments; macros only for constants, include guards and single expressions; no `#pragma`; self-documenting names
   of three characters or more; short functions, small interfaces ([CONTRIBUTING.md](CONTRIBUTING.md)).
3. **Layout.** Libraries in their own directory with one public header, `src/`, `tests/` and one `BUCK`; platform glue in `platform/`;
   experiments in `spikes/<topic>/` with their notes in `docs/spikes/<topic>.md`; earlier work in `prototypes/`.
4. **Budgets.** A size or RAM number may grow past its budget only with a change of `budgets.json` in the same pull request, with one new sentence in `buys` that says what the raise gives (`tools/budget/reasons.sh` checks it).
5. **GPU.** Vulkan runs on lavapipe only unless the owner says otherwise (`prototypes/vksc/env.sh` pins it).
6. **This repository is public.** No token, key, password, real address, hostname, machine path, account identifier or personal data
   in the repo, its tests, fixtures, logs or reports.
7. **Kept values.** If your change keeps something for later use (a cache, a counter, a flag, a waiting request) or acts on something another event can move
   (the focus, a position, text still being typed): name in your result what can change in between, and add a test that changes exactly that in between.
   Where you can, read the source again at the moment of use instead.
8. **Shared numbers.** Never reuse, renumber, rename, remove, reorder or fill a gap in a numbered group (`records/records.tsv` enums, codes, ops and kinds;
   `core/sdk/sdk.tsv` enums; `tools/scenario/invariants/invariants.h` enum flags; `icons/src/names.c` with `icons/icons.h` and `tools/fonts/chunks/icons.tsv`).
   To take a new number, append it at the end of its group with the next free value past the current end (below `248` for downward-allocated `sdk_ref`),
   bump a sequential trailing `count` sentinel (`sdk_event`, `sdk_style`, `sdk_box`, `sdk_token`) or `icons_count`, update `tools/fonts/chunks/icons.tsv`
   for a new icon, regenerate the generated headers (`tools/records/gen.sh`, `tools/sdk/gen.sh`), and run `tools/registry/check.sh` against your base.
9. **In the factory's box.** An agent that works in a box of the software factory reads [`.github/factory/brief.md`](.github/factory/brief.md) before it
   changes anything: how to build there, which checks play the scenarios, and what often goes wrong.
10. **No deploy waits for a time.** A deploy, a release or a merge follows an event: a finished and green change, a report of a user, a metric. Never
   the clock: no quiet hours, no window, no closed days, no scheduled deploy, no hold until a date. Do not propose such a wait, and do not build or
   keep code, workflows or settings for it. What may refuse a deploy or take it back is what is seen of it: a red check, the rehearsal, health, the watch.
