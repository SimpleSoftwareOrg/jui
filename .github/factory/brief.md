# How an agent builds and checks in JUI

You work in `/work/repo`, in a box without a network. The compiler, Buck2 and the downloads of the gate are there. The commands run from the root of
the repository.

## While you work

Run this first, once. It returns at once and builds the repository in the background. Do not wait for it or read its log; your own builds go first, and the closing checks take minutes less:

    .github/factory/warm.sh

Build what you changed; a target `NAME_results` runs the test `NAME`. For example the icons:

    b2 build //icons/...

What a package has:

    b2 targets //icons:

The gate's limits: a function has at most 20 lines from `{` to `}`, both counted, and 4 parameters (in a test 30 and 4), a file 500 lines; no explicit
cast to a narrower integer, from `float` to an integer, to an enum or `bool`, nor from bytes or one object type to another. Look early, once the code is
written (it leaves out some rules, so it decides nothing):

    .github/factory/early.sh

It also names the steps of a new or changed scenario that no browser can play, or that one plays otherwise, each with what to write; `check.sh` is red for them.

## Checks before you end

All of them side by side. Keep twenty minutes of yours for it: it takes about ten, says little meanwhile, and repeats what ran out of time:

    .github/factory/closing.sh

It has every check of the hosted gate job, builds and tests everything in release and san, and judges what you changed: the scenarios, their relations,
the self test of the scenario tools, the sizes of core and packages, the hosted sweeps that take scenario files, and `limits.mjs` (a page that is too
large says so) and `fixed.mjs` (an input without a path is read-only) over all their pages; for each red one it prints
the command that plays it again, with `RUNNER` as below. When the core may have changed, it also counts its work (`counts.sh`: at most 2 % more than
before your change, and within `budgets.json`; make the change cheaper, the limits are not yours to raise) and plays the A2UI suites (`conformance.sh`,
or it says `NOT run here`). Other sweeps, sizes and the other browser tests are hosted only. When something was NOT PLAYED, play
it by hand, or say so in your result.

Repair your change when it is red. Change no file while it runs; run it again after your last edit. It must end with `CHECKS GREEN`; copy all its
lines into your result. Do not commit before it, or name the commit you began from: `.github/factory/closing.sh COMMIT`. While you work, one scenario alone:

    tools/scenario/run.sh scenarios/packages/NAME.jsonl
    tools/scenario/variants.sh scenarios/packages/NAME.jsonl

and in a real Chrome, by mouse and by touch, as the hosted jobs `web live` play it (`check.sh` does it with all that you added or changed):

    .github/factory/live.sh scenarios/packages/NAME.jsonl

and through one sweep, `both` for example:

    export RUNNER="$(b2 build --show-full-output --target-platforms toolchains//:linux_release //tools/scenario:runner | awk '{ print $2 }')"
    node tools/scenario/explore/both.mjs scenarios/packages/NAME.jsonl

- **A scenario you added or changed** passes with every relation, without a new exception in its header (`known`, `variants` and the like). When it needs
  one, say why in `open_questions`. A new file below `scenarios/demo/` or `scenarios/hosts/` needs `"page": true` in its first line, also when the text of
  your task leaves it out.
- **A scenario that fails and that you did not add** passed before your change. When your change is meant to alter its recorded lists or pictures, write only
  that one again with `UPDATE=1`, read the difference of every list, look at every picture, and say in your result which files changed and why. When
  your change is not meant to alter them, it has a fault: repair it, and keep the recorded files.
- **A size over its limit** is not taken: save the bytes in the same package, or in the core, without a change in what it does. When nothing can be saved,
  stop there and say so in `open_questions`. There is little room, in some places under 20 bytes. An advice to raise a budget is not for you. The
  JavaScript of `platform/web` and the fixed memory of the core are not measured here: when your change adds to them, say that too.
- **A new script test** runs green three times. Name the command and its last line in your result.

## What you may not loosen

`tools/guard/files.tsv` is the list of protected files: the budgets, the known gaps of the conformance suite, the scripts and workflows of the checks, and the tools
that measure or judge. Do not change them unless your task is
about them. A size that does not fit its budget is a question for a person: say it in `open_questions`.
When `tools/guard/tests/names_every_check.sh` names a file of yours, do not write its line, do not rename the file and do not change the tables of
that test: give the line in `open_questions`. The change then waits for a second reader or the owner.

## What often goes wrong

- A generated header belongs to its table: `tools/records/gen.sh` writes it again; `tools/sdk/gen.sh` and
  `tools/sdk/abi.sh` print one part each, `docs/sdk.md` says into which file.
- A new number goes to the end of its group; nothing is numbered anew.
- A hosted check with a browser on another graphics driver may see what this box does not. Say which pictures you looked at.
- A test counts only when it was red without your change.
- Each new line that keeps, clears or resets a state needs its own proof: take that line alone away once, see a test go red, and put it back.
  When none goes red, add a test that does. Take the line out only when you can say in your result why no input and no order of events needs it.
- A C test runs once it has a `c_test` target in the `BUCK` of its folder, a scenario once it lies under `scenarios/`. Nothing finds any other
  new test (`.mjs`, `.sh`, `.py`): look up which script calls the tests beside yours, call yours from there, and name that line in your
  result. When only a protected file could call it, keep the test, do not touch that file, and write the missing line in `open_questions`.
- A cure is wider than the fault. Try the case beside yours (another field, the option not given, the message in time): it must do what it
  did before.
- A document still tells the old behaviour. Search `docs/` for each sentence about what you changed and make it true.
