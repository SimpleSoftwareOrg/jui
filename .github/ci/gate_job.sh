#!/usr/bin/env bash
# .github/ci/gate_job.sh: every check of ci.yml's gate job, in its order, so a local run that passes passes in CI too. CI's gate job runs
# this script after setup.sh. Locally run it from the root (no setup.sh needed when gate/ is checked out): RUNNER_TEMP defaults to
# buck-out/gate-job, BUCK2 to gate/tools/buck2 (set it to your Buck2 client if that wrapper does not run here).
# Each check runs even after one fails; the last lines of each failed check, again with FAIL in front, and the list of failed checks end
# the output, and the job summary gets a table when GITHUB_STEP_SUMMARY is set. Writes RUNNER_TEMP/budget/webgl2.json (the budget-webgl2 artifact). Exit 0: every check passed.
set -uo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$root"
export RUNNER_TEMP="${RUNNER_TEMP:-$root/buck-out/gate-job}"
export BUCK2="${BUCK2:-gate/tools/buck2}"
mkdir -p "$RUNNER_TEMP/budget"
failed=()
endings=()
rows=()
log="$RUNNER_TEMP/gate-check.log"
check() {
  local name="$1"
  shift
  local start=$SECONDS
  echo "::group::$name"
  if bash -euo pipefail -c "$*" 2>&1 | tee "$log"; then
    rows+=("| $name | pass | $((SECONDS - start)) s |")
  else
    failed+=("$name")
    endings+=("$(tail -n 20 "$log" | sed "s/^/FAIL   /")")
    rows+=("| $name | **fail** | $((SECONDS - start)) s |")
  fi
  echo "::endgroup::"
}
check "House rules of the C files (tools/style)" 'tools/style/tests/style_test.sh > /dev/null; tools/style/check.sh'
check "Every key of a component is in its catalog (tools/scenario)" 'tools/scenario/tests/unknown_keys_test.sh; node tools/scenario/js/unknown_keys.mjs scenarios'
check "A change to typed text plays coalescing on the scenarios that type (tools/scenario/tests)" 'tools/scenario/tests/changed_variants_test.sh'
check "The self test of the scenario tools plays every step and names what is red (tools/scenario/tests)" 'tools/scenario/tests/beside_test.sh'
check "Tests of the budget tools (tools/budget/tests)" 'tools/budget/tests/check_test.sh; tools/budget/tests/reasons_test.sh; tools/budget/tests/ledger_test.sh'
check "The meter of the check work counts right (tools/work/tests)" 'node tools/work/tests/meter_test.mjs'
check "Main reuses only a green merge group run (tools/ci/tests)" 'tools/ci/tests/reuse_test.sh'
check "ci green is green only when every job succeeded (tools/ci/tests)" 'tools/ci/tests/green_test.sh'
check "A results file that is cut short and a fuzz target that nobody read are red (tools/ci/tests)" 'tools/ci/tests/results_test.sh'
check "The nightly list of changes that no test noticed is made, or is red (tools/ci/tests)" 'tools/ci/tests/mutants_test.sh'
check "The factory's own checks name what is red (tools/ci/tests)" 'tools/ci/tests/factory_check_test.sh'
check "The recorder of a run keeps what was left behind, and masks it (.github/ci)" '.github/ci/gate-record-test.sh'
check "A stalled apt-get is retried and ends (tools/ci/tests)" 'tools/ci/tests/apt_test.sh'
check "What the night keeps is what the jobs read, and a wrong wasm-opt is thrown away (tools/ci/tests)" 'tools/ci/tests/kept_test.sh'
check "A failed nightly job opens one issue (tools/ci/tests)" 'tools/ci/tests/nightly_issue_test.sh'
check "The component SDK header matches its table (tools/sdk)" 'tools/sdk/tests/gen_test.sh'
check "The Android app's font chunks match faces.tsv" 'platform/android/fonts_check.sh'
check "The fonts' pinned files are held to their SHA-256, kept or fetched (tools/fonts/tests)" 'tools/fonts/tests/fetch_test.sh'
check "The line break and grapheme table is made of Unicode's files as they are sorted (tools/fonts/tests)" 'tools/fonts/tests/breaks_test.sh'
check "The Wayland opcodes are what the protocol files say (platform/linux/wayland/tools/tests)" 'platform/linux/wayland/tools/tests/opcodes_test.sh'
check "signs.json says what the fonts' table says" 'tools/fonts/signs_check.sh'
check "Tests of the theme compiler (tools/tokens/tests)" 'tools/tokens/tests/tokens_test.sh'
check "Minifier of the web JS (tools/web/tests)" 'tools/web/tests/minify_test.sh'
check "The list of downloaded programs agrees with the scripts below tools/ (tools/outside)" 'tools/outside/tests/check_test.sh'
check "The web test's parts play the full list, and CI starts each (platform/web/tests/parts_test.sh)" 'platform/web/tests/parts_test.sh'
check "Budget numbers of the WebGL2 backend" 'platform/web/gl/budget.sh "$RUNNER_TEMP/budget/webgl2.json"'
check "The generated record header is current (tools/records/tests)" 'tools/records/tests/gen_test.sh'
check "The package catalogs' protocol tables are current" 'tools/catalog/tests/gen_test.sh'
check "Build script globs and header names match Buck2 targets (tools/buck_checks)" 'tools/buck_checks/tests/check_test.sh; tools/buck_checks/check.sh'
check "Package windows and catalogs (tools/packages/tests)" 'tools/packages/tests/windows_test.sh; tools/packages/tests/stack_test.sh; tools/packages/tests/wasm_opt_test.sh'
check "Triage and ledger of the nightly fuzz campaign (tools/fuzz/tests)" 'tools/fuzz/tests/triage_test.sh > /dev/null'
check "Shared numbers are used once and only appended (tools/registry)" '[ -z "${BASE:-}" ] || git cat-file -e "$BASE^{commit}" 2> /dev/null || git fetch -q --no-recurse-submodules --depth=1 origin "$BASE"; tools/registry/tests/check_test.sh > /dev/null; tools/registry/check.sh'
check "No module grows past its size (tools/modules)" 'tools/modules/tests/check_test.sh > /dev/null; if [ -n "${BASE:-}" ]; then git cat-file -e "$BASE^{commit}" 2> /dev/null || git fetch -q --no-recurse-submodules --depth=1 origin "$BASE"; tools/modules/check.sh --base "$BASE"; else tools/modules/check.sh; fi'
check "The build files call only the macros of the gate (gate/tools/buildfiles.sh)" 'BUILDFILES_ALLOW=tools/facts_rules/build_files.tsv gate/tools/buildfiles.sh .'
check "What the nightly jobs memory and mutants forgive (.github/ci)" '.github/ci/memory-test.sh; .github/ci/mutants-test.sh'
check "No C file asks which sanitizer builds it: the tests run the code that ships" 'found="$(git grep -nE "__has_feature|__SANITIZE_[A-Z]+__|__SANITIZER_" -- "*.c" "*.h")" || [ $? = 1 ]; printf "%s\n" "$found"; [ -z "$found" ]'
check "Each folder uses only the folders below it (tools/modules)" 'tools/modules/tests/layers_test.sh > /dev/null; tools/modules/layers.sh'
check "No new Python, and the list of what is left only gets shorter (tools/nopython)" 'tools/nopython/check-test.sh > /dev/null; if [ -n "${BASE:-}" ]; then git cat-file -e "$BASE^{commit}" 2> /dev/null || git fetch -q --no-recurse-submodules --depth=1 origin "$BASE"; tools/nopython/check.sh --base "$BASE"; else tools/nopython/check.sh; fi'
check "No script of a test reads a real clock or waits for a fixed time (gate/tools/testtime.sh)" 'if [ -n "${BASE:-}" ]; then git cat-file -e "$BASE^{commit}" 2> /dev/null || git fetch -q --no-recurse-submodules --depth=1 origin "$BASE"; gate/tools/testtime.sh --base "$BASE"; else gate/tools/testtime.sh; fi'
check "The build files name what the sources use, and nothing else (gate/tools/links.sh)" 'LINKS_CONFIG=.github/ci/local.buckconfig gate/tools/links.sh'
check "The list of the files that judge a change has a place for every file a check calls (tools/guard)" 'tools/guard/tests/names_every_check_test.sh; tools/guard/tests/names_every_check.sh .'
check "No answer of the judge is no green (tools/facts_rules/tests; build.sh runs the check on the real facts)" 'tools/facts_rules/tests/check_test.sh'
check "The gate's structure check, no baseline (.github/ci/gate.sh)" '.github/ci/gate.sh'
if [ -n "${GITHUB_STEP_SUMMARY:-}" ]; then
  { echo "### Gate job"; echo; echo "| Check | Result | Time |"; echo "|---|---|---|"; printf '%s\n' "${rows[@]}"; } >> "$GITHUB_STEP_SUMMARY"
fi
if [ "${#failed[@]}" -gt 0 ]; then
  printf '%s\n' "${endings[@]}" >&2
  printf 'gate_job: failed: %s\n' "${failed[@]}" >&2
  exit 1
fi
echo "gate_job: every check passed"
