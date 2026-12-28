# How an agent builds and checks in JUI

You work in `/work/repo`, in a box without a network. The compiler, Buck2 and the downloads of the gate are there. The commands run from the root of
the repository.

## While you work

Build what you changed; a target `NAME_results` runs the test `NAME`. For example the icons:

    b2 build //icons/...

What a package has:

    b2 targets //icons:

## Checks before you end

Run these three, in this order, and repair your change when one fails:

    .github/ci/gate_job.sh
    .github/ci/build.sh linux buck-out/factory-build
    .github/factory/check.sh

The first has every check of the hosted gate job; the second builds and tests everything in release and san. The third looks at the files you changed and
runs a part of what the hosted jobs judge beyond that: the scenarios, their relations, the self test of the scenario tools and the sizes of the core and
the packages. The scenarios you added or changed also go through the hosted sweeps that take scenario files; for each red one it prints the command
that plays it again, with `RUNNER` as below. The sweeps over all pages, the browser tests and the other sizes run only there. Together
the three take several minutes: keep fifteen of yours for them. When it says that a sweep was NOT PLAYED, play it by hand, or say so in your result.

Run the third again after your last edit. It must end with `CHECKS GREEN`; copy all its lines into your result. Do not commit before it, or give it the
commit you began from: `.github/factory/check.sh COMMIT`. While you work you can play one scenario alone:

    tools/scenario/run.sh scenarios/packages/NAME.jsonl
    tools/scenario/variants.sh scenarios/packages/NAME.jsonl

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
When `tools/guard/tests/names_every_check.py` names a file of yours, do not write its line, do not rename the file and do not change the tables of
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
