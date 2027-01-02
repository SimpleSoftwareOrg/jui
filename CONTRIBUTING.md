# Contributing to JUI

JUI is built with Buck2 and graded by [c-rigor-gate](https://github.com/SimpleSoftwareOrg/c-rigor-gate), the same toolchain and rules as
Simple. The rules of the gate's [AGENTS.md](https://github.com/SimpleSoftwareOrg/c-rigor-gate/blob/main/AGENTS.md) apply in full to every C
file here; [AGENTS.md](AGENTS.md) adds JUI's own.

## Build

The gate is the git submodule `gate/`, at the commit JUI pins. Its `tools/buck2` runs only the Buck2 client whose sha256 is
`gate/tools/buck2.version` (`BUCK2_BIN` names the binary; CI downloads it from the gate's release `tools-buck2-<first 8 hex>`). Every
toolchain (LLVM 19.1.7, the glibc sysroot, Android NDK r29) is downloaded by Buck2 and checked against its sha256: nothing is taken from
the machine but a POSIX userland, `bash`, `git`, `jq`, Info-ZIP `unzip`, `xz` and `zstd`.

```sh
git submodule update --init gate
C=".github/ci/local.buckconfig"   # every action on this machine; without it actions go to the remote-execution farm of .buckconfig.local
gate/tools/buck2 build --config-file $C //...                                                   # x86-64 Linux, release; runs the tests
gate/tools/buck2 build --config-file $C --target-platforms toolchains//:linux_san //...         # ASan + UBSan + LSan
gate/tools/buck2 build --config-file $C --target-platforms toolchains//:wasm32_release //catalogs/core:wasm
gate/tools/buck2 build --config-file $C --target-platforms toolchains//:android_release //...
```

Building a `c_test`'s `<name>_results` runs the test and writes its results, one JSON line per case; `.github/ci/results.sh` reads
them. `buck2 test` needs the farm: the gate's test executor is remote only.

| Target | Platform | What ships |
|---|---|---|
| x86-64 Linux | `toolchains//:linux_release` (and `linux_san`) | static libraries; tests run here |
| wasm32 | `toolchains//:wasm32_release`, freestanding: clang builtin headers and the gate's `<string.h>`, no libc, no Emscripten | `//catalogs/core:wasm`, a `.wasm` in the core window of one fixed shared linear memory |
| Android arm64 | `toolchains//:android_release` (NDK r29, API 28, 16 KB pages) | `//platform/android:jui`, `libjui.so`, exactly the exports listed |

## Layout

- `core/` and every later library directory: one public header, `src/`, `tests/`, one `BUCK`, built with the gate's macros only
  (`c_library`, `c_test`, `c_fuzz`, ...). Tests use the module's public header only.
- `platform/<name>/`: the per-platform glue (`c_wasm`, `c_android_so`; later the Wayland, Vulkan and WebGPU drivers).
- `spikes/<topic>/`: experiments of milestone 0.0, measured, not graded; code that stays moves into a library directory.
- `prototypes/`: earlier work kept for reference ([prototypes/README.md](prototypes/README.md)); not built by Buck2.
- `tools/`: the repository's own checks, POSIX shell, bash, awk and jq, each with tests under its `tests/`.

## Check before you push

`tools/check_local.sh [--push] [--with-queue] [BASE]` checks the tree CI will test: BASE (default `origin/main`; for a stacked branch the
branch under it), the pull requests of the merge queue with `--with-queue`, then the committed `HEAD`, squash-merged in a linked worktree
of its own (`<worktree>-check`, kept with its build output), so your branch and files are never touched. It runs the gate job, build and
tests in release and san, the scenario checks of the two `scenarios` jobs and the sizes of every target of `budgets.json` that can be measured here,
one line with a time per step; a step that fails or does not run makes it exit non-zero. `--push` pushes `HEAD` only after every step
passed. Environment variables are listed at the top of the script. Not covered, CI only: the web, Vulkan, Android, fonts, conformance and
fuzz jobs, and the wasm32 and Android builds beyond the artefacts that are measured.

## C house rules

The gate's limits hold for every function: at most 20 lines and 20 statements, 4 parameters, nesting 3, cyclomatic complexity 10, files
of 500 lines, lines of 160 characters, no recursion, no VLAs, every return value checked. On top of them:

- **No comments.** A name, a type, an enum value or a test named after the behaviour says what a comment would.
- **Macros only for constants, the include guard and single expressions.** No `#pragma` (no `#pragma once`), no multi-statement macros;
  prefer `enum` and `static const`, and functions over function-like macros.
- **Self-documenting names.** No name shorter than three characters but `i` and `j`.
- **Short functions, small interfaces.** One public header per module, as few functions in it as the callers need.
- **Modules that stay small, and use only what is below them.** A folder with a `BUCK` file holds at most 2,000 lines of code without its tests;
  `tools/modules/sizes.tsv` names the larger ones with a limit of their own, and that list only gets shorter. `tools/modules/layers.tsv` says which
  folder may use which. The gate job checks both.
- **Static memory.** No `malloc` or any other allocation, ever: fixed pools sized at startup, caller storage handed in.

`tools/style/check.sh` checks the text rules (comments, pragmas, macros, short names, allocation calls, a text drawn without the width it was measured with) on every C file but those of
`gate/`, `prototypes/`, `spikes/` and `tools/facts_rules/plants/` (faults on purpose); `.github/ci/gate.sh` runs the gate's structure check (`gate/tools/debt.sh`) without a baseline on
every graded directory (`.github/ci/graded.sh`), so any finding fails. `.github/ci/gate_job.sh` runs every check of CI's gate job
(style, the tools' tests, generated files current, the WebGL2 budget numbers, then `gate.sh`) in the same order; CI's gate job runs that
script, so run it before pushing: when it passes locally, the gate job passes in CI.

## CI

`.github/workflows/ci.yml` runs on every pull request to `main`, every merge group and every push to `main`, on standard GitHub-hosted
runners (`.github/ci/guard.sh` stops any other). No secret, no farm, no build cache, and from the Actions cache only what is pinned: the LLVM archive, checked byte by byte (`.github/actions/llvm-tree`), `wasm-opt`, held to its SHA-256 (`tools/packages/wasm_opt.sh`), and the files the fonts are cut from, each held to its SHA-256 (`tools/fonts/fetch.sh`): each job builds what it needs from nothing.

| Job | What |
|---|---|
| `build linux` | `//...` in release, then in san; every test result must pass (`.github/ci/build.sh`, `results.sh`); two stages of the gate over the facts that the release build left (`tools/facts_rules/check.sh`): the rules of `blocks.tsv` fail, the others are counted; budget numbers of x86_64 |
| `scenarios relations`, `scenarios changed` | the relations of `tools/scenario` on every scenario (`variants.sh`); every relation on the scenarios a change adds or edits (`changed_variants.sh`); each builds the runner alone |
| `scenarios sweeps`, `scenarios gestures`, `scenarios presses` | every scenario natively, the sweeps of `tools/scenario/explore` (swipes and settings in the second, presses, limits and both-at-once in the third) and the self test; each builds the runner alone |
| `build wasm32` | every `c_wasm` module; budget numbers of wasm32 |
| `web core tests`, `web page tests`, `web input tests` | the web driver's tests but its live passes (`platform/web/tests/run.sh`, `LIVE_PART=core`, `page` and `input`), the frame-time and fling tests among them; the first also the site (`site/test.sh`), the second the instruction counts (`tools/work`) |
| `web live`, `web webgl` | the live passes of the web driver: by mouse and by touch dealt out to eight runners, WebGL2 to three (`platform/web/tests/parts_test.sh` holds the parts to the full list) |
| `web own` | the same scenarios by mouse and by touch where the time of the page is the test's (`platform/web/tests/live/own_time.mjs`), on four runners; beside the others: `ci green` does not wait for them |
| `fuzz` | every `c_fuzz` target as the gate runs it (`.github/ci/fuzz.sh`) |
| `build android` | `//...` for Android arm64; budget numbers of arm64_android |
| `gate` | house rules, the tests of `tools/`, the gate's structure check, the committed shaders against naga |
| `reuse` | on `main` only: finds the green merge group run of the same commit (`tools/ci/reuse.sh`); found, only `ledger` runs after it |
| `ledger` | on `main` only: adds the record to the branch `ledger` |
| `ci green` | joins the numbers into one record and holds them to `budgets.json` (below), when the jobs that measure succeeded; the one check to require: every job above is there and succeeded (on a reused `main` commit: none had to run). It needs only `gate` and asks GitHub for the others, every 120 s while more than four are left and every 30 s then (the token's 1,000 calls an hour are the repository's), 60 minutes at most (`tools/ci/green.sh`), so it does not get in line for a runner after everything else; a new job has to be named in that script. After one job alone is run again, run `ci green` again too |

`.github/workflows/nightly.yml` runs every night and by hand, outside `ci green`. Besides the scenario relations, WebKit and Android,
its `fuzz` jobs give each `c_fuzz` target 14 minutes of fork-mode libFuzzer under ASan + UBSan, one process per processor
(`tools/fuzz/campaign.sh`). The grown corpus and a ledger of nights stay in the Actions cache (`fuzz-<target>-*`); the job summary
prints the fuzzing hours since the last finding (`tools/fuzz/ledger.sh`). A finding on `main` is minimised and filed as an issue
titled `fuzz: <target>: <kind> in <function>`, with the reproducer as Base64 and the report, or commented on the open issue of that
title (`tools/fuzz/triage.sh`). Add the reproducer to the target's `tests/corpus/` with the fix, so `fuzz` replays it.

A last job of the nightly, when any job failed on `main`, opens an issue titled `nightly: <job> failed` with the run link and the
failing step, or comments on the open issue of that title instead of opening a second one (`tools/ci/nightly_issue.sh`). It only files
for `main`; a failed run on a branch or a manual run elsewhere stays in the run summary. A job cut off by its time limit counts as
failed. A fuzz finding is filed twice: by `triage.sh` with its reproducer, and here as the failed fuzz job.

## Budgets

`budgets.json` holds, per target, the platform, the artefact that ships, the libraries whose static data count as owned RAM, and the
budgets. `tools/budget/measure.sh` builds and measures (with the gate's pinned LLVM):

| Number | What |
|---|---|
| `owned_ram_bytes` | data and bss symbols of `ram_from` (llvm-nm types D d B b S s G g V v): static data and fixed pools. On wasm32 read-only data counts too, since wasm has no read-only memory. GPU buffers and driver memory are not library-owned (decision J1) and are reported elsewhere |
| `file_bytes` | the artefact as built |
| `stripped_bytes` | after `llvm-strip --strip-all` (a static archive: `--strip-unneeded`) |
| `gz_bytes`, `br_bytes` | the stripped artefact after `gzip -9` and `brotli -q 11` |
| `linear_memory_bytes` | wasm32: the module's fixed linear memory, stack included |

A step whose time becomes a number in `budgets.json` never shares its cores with another step of ours.

A number over its budget fails `ci green`. The only way past it is a change of `budgets.json` in the same pull request, where review sees
it. Every push to `main` adds its record to `history.jsonl` on the branch `ledger` (and `latest.json`, which pull requests are compared
against); each run also keeps its record as the artifact `budget-record-<commit>` for 90 days.

A shipped size (`gz`, `br`, `stripped`, `file` and `apk` bytes) passes up to 0.5 % above its budget. The budget stays the fixed point, so
small steps cannot add up; the run says how far above it a size is and what is left. Exact are the web's total (its parts have the 0.5 %),
memory, counts, times and work ([`tolerance.jq`](tools/budget/tolerance.jq)). So that the budget itself does not walk, a pull request may
not raise a size's budget by 0.5 % or less, holds a size whose budget it raises to the new one exactly, and may not take the budget away
from a number that is still measured.

**A raised limit says what it buys.** Whoever raises a number in `budgets.json` writes one sentence in the same target, beside `budgets` and under the
same name:

```json
"buys": {"gz_bytes": "a person can move the bars between the docks with the keyboard"},
"budgets": {"gz_bytes": 6656}
```

[`tools/budget/reasons.sh`](tools/budget/reasons.sh) compares with `main` and makes `ci green` red when the sentence is missing, has fewer than five different
words, or stood there before: the next raise replaces it. A limit that falls, stays or is new needs none. A dearer line in `tools/budget/raises` is held to
the same. Before the push: `tools/budget/reasons.sh origin/main`.

A total or a raised size that a pull request changes and that has 16 bytes or less left is a warning in its `ci green` (#1908): compressed sizes do not
add up, so the merge queue may find it over together with another change.

## Commits and pull requests

Work on a branch, open a pull request to `main`; `main` takes changes only through pull requests with `ci green`. Never push to `main`.
