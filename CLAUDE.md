# Rules for coding agents in JUI

The rules in [c-rigor-gate/AGENTS.md](https://github.com/SimpleSoftwareOrg/c-rigor-gate/blob/main/AGENTS.md) apply in full.
Repository-specific additions:

1. **Static memory.** No allocation, ever: `malloc` and friends are denied. Every module takes caller storage or a fixed pool sized at
   startup; owned RAM is measured in CI against `budgets.json`.
2. **House style.** No comments; macros only for constants, include guards and single expressions; no `#pragma`; self-documenting names
   of three characters or more; short functions, small interfaces ([CONTRIBUTING.md](CONTRIBUTING.md)).
3. **Layout.** Libraries in their own directory with one public header, `src/`, `tests/` and one `BUCK`; platform glue in `platform/`;
   experiments in `spikes/<topic>/` with their notes in `docs/spikes/<topic>.md`; earlier work in `prototypes/`.
4. **Budgets.** A size or RAM number may grow past its budget only with a change of `budgets.json` in the same pull request.
5. **GPU.** Vulkan runs on lavapipe only unless the owner says otherwise (`prototypes/vksc/env.sh` pins it).
6. **This repository is public.** No token, key, password, real address, hostname, machine path, account identifier or personal data
   in the repo, its tests, fixtures, logs or reports.
7. **Rules that only report.** While `tools/report_only.tsv` says `trial on`, the rules it names only report in the packages it calls `free`: write there
   what reads best, and spend no work on these findings, new or old. Everywhere else, and for every other rule, nothing changes. Never edit that list.
