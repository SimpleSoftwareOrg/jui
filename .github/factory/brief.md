# How an agent builds and checks in JUI

You work in `/work/repo`, in a box without a network. The compiler, Buck2 and the downloads of the gate are there. The commands run from the root of
the repository.

## While you work

Build what you changed; a target `NAME_results` runs the test `NAME`. For example the icons:

    b2 build //icons/...

What a package has:

    b2 targets //icons:

## Checks before you end

Run these two, in this order, and repair your change when one fails:

    .github/ci/gate_job.sh
    .github/ci/build.sh linux buck-out/factory-build

The first has every check of the hosted gate job; the second builds and tests everything in release and san. Together they take several
minutes: keep ten of yours for them.

Neither plays the scenarios. After your last edit play each scenario you added or changed, alone and with every relation:

    tools/scenario/run.sh scenarios/packages/NAME.jsonl
    tools/scenario/variants.sh scenarios/packages/NAME.jsonl

The last line of each must say `1 of 1`, without `UPDATE=1` and without a new exception in the scenario's header (`known`, `variants` and the
like). When it needs one, say why in `open_questions`. Run each new script test three times. Name these commands and their last lines in your
result.

When you added or changed a scenario, or anything in `tools/scenario/`, run the self test of the scenario tools after them. It must end with exit 0:

    RUNNER="$(gate/tools/buck2 build --config-file .github/ci/local.buckconfig --show-full-output \
      --target-platforms toolchains//:linux_release //tools/scenario:runner 2> /dev/null | awk '{print $2}')" \
      tools/scenario/tests/self_test.sh

It also reads the headers of the scenarios: a new file below `scenarios/demo/` or `scenarios/hosts/` needs `"page": true` in its first line, also when
the text of your task leaves it out.

When you changed anything in `core/`, `packages/`, `catalogs/`, `records/`, `theme/`, `render/`, `text/`, `icons/`, `protocol/`, `demo/`,
`tools/fonts/`, `tools/looks/` or `tools/scenario/`, also play all scenarios once, before the relations:

    tools/scenario/run.sh

It takes a few minutes. It must end with exit 0, and the two numbers in its last line must be the same. A scenario that fails here, and that you
did not add, passed before your change. When your change is meant to alter its recorded lists or pictures, write only that one again with
`UPDATE=1`, read the difference of every list, look at every picture, and say in your result which files changed and why. Then play it again
without `UPDATE=1`. When your change is not meant to alter them, it has a fault: repair it, and keep the recorded files.

None of these compares a size with `budgets.json`; the hosted checks do. Measure before you hand in. For a package, here `packages/dock`:

    tools/budget/measure.sh package_dock /tmp/size.json
    tools/budget/early.sh /tmp/size.json

For the core, after a change in `core/`, `catalogs/core/`, `records/`, `render/`, `text/`, `theme/`, `icons/` or `platform/web/host/`:

    tools/budget/measure.sh wasm32_recording /tmp/size.json
    tools/budget/early.sh /tmp/size.json
    jq '.gz_bytes - .over_gz_bytes' /tmp/size.json

`early.sh` must end with exit 0: it compares every number in the file with its limit. Its advice to raise a budget is not for you. The number that `jq`
prints may be at most `gz_bytes` of `wasm32` in `budgets.json`. `packages/shared/` has no target of its own: measure `package_code`, `package_mark`,
`package_track` and `package_work`. There is little room: on 27 December the core had 362 bytes left and Dock 12, and each merge changes that.

Write the numbers and their limits in your result. A change that goes over a limit is not taken: save the bytes in the same package, or in the core,
without a change in what it does. When nothing can be saved, stop there and say so in `open_questions`. The JavaScript of `platform/web` and the fixed
memory of the core cannot be measured like this here: when your change adds to them, say that too.

## What you may not loosen

`tools/guard/files.tsv` is the list of protected files: the budgets, the known gaps of the conformance suite, the scripts and workflows of the checks, and the tools
that measure or judge. Do not change them unless your task is
about them. A size that does not fit its budget is a question for a person: say it in `open_questions`.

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
