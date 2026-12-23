#!/usr/bin/env bash
# tools/ci/tests/nightly_issue_test.sh: nightly_issue.sh against a stand-in gh: only main, only failed jobs, one issue titled
# "nightly: <job> failed" with the run link and the failing step, and a comment on the open issue of that title instead of a second.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/bin"
cat > "$work/bin/gh" <<'STUB'
#!/usr/bin/env bash
printf '%s\t' "$@" >> "$FAKE_GH_LOG"
printf '\n' >> "$FAKE_GH_LOG"
[ "$1 $2" != "issue list" ] || printf '%s' "${FAKE_LIST:-[]}"
[ "$1" != api ] || printf '2026-12-22T20:52:17.8Z FAIL scenarios/packages/toast.jsonl\n2026-12-22T20:52:17.9Z   toast [theme dark] 3.7:1\n2026-12-22T20:52:18.0Z ok   scenarios/basic/button.jsonl\n'
STUB
chmod +x "$work/bin/gh"
failed=0
check() { if eval "$2"; then echo "ok   $1"; else echo "FAIL $1"; failed=1; fi; }
run() { # run REF RUN_JSON LIST [FILE_ISSUES]
  : > "$work/gh.log"
  printf '%s' "$2" > "$work/run.json"
  PATH="$work/bin:$PATH" FAKE_GH_LOG="$work/gh.log" FAKE_LIST="$3" GITHUB_REF="$1" GITHUB_SERVER_URL=https://github.com \
    GITHUB_REPOSITORY=o/r GITHUB_RUN_ID=50603345804 GITHUB_SHA=abc FILE_ISSUES="${4:-1}" \
    "$root/tools/ci/nightly_issue.sh" "$work/run.json" > "$work/out" 2>&1
}
failed_run='{"jobs": [{"name": "variants", "conclusion": "success"}, {"name": "webkit", "conclusion": "failure", "steps": [{"name": "The live scenarios", "conclusion": "failure"}, {"name": "Upload", "conclusion": "skipped"}]}]}'
run refs/heads/main "$failed_run" '[]'
check "a failed job on main opens one issue with its title" 'grep -q "issue	create	--title	nightly: webkit failed	" "$work/gh.log"'
check "the body has the run link" 'grep -q "Run: https://github.com/o/r/actions/runs/50603345804" "$work/gh.log"'
check "the body has the failing step" 'grep -q "Failing step: The live scenarios" "$work/gh.log"'
check "passing jobs are not filed" '! grep -q "nightly: variants failed" "$work/gh.log"'
run refs/heads/main "$failed_run" '[{"number": 7, "title": "nightly: webkit failed"}]'
check "an open issue of the title gets a comment" 'grep -q "issue	comment	7	" "$work/gh.log"'
check "and no second issue" '! grep -q "issue	create" "$work/gh.log"'
check "the comment has the run link" 'grep -q "Run: https://github.com/o/r/actions/runs/50603345804" "$work/gh.log"'
check "the comment has the failing step" 'grep -q "Failing step: The live scenarios" "$work/gh.log"'
run refs/heads/topic "$failed_run" '[]'
check "another branch files nothing" '[ ! -s "$work/gh.log" ]'
run refs/heads/main '{"jobs": [{"databaseId": 9, "name": "variants", "conclusion": "failure", "steps": []}]}' '[{"number": 8, "title": "nightly: variants failed"}]'
check "a comment carries the FAIL lines of the job's log" 'grep -q "FAIL scenarios/packages/toast.jsonl" "$work/gh.log"'
check "with the findings under them" 'grep -q "toast \[theme dark\] 3.7:1" "$work/gh.log"'
check "and no passing line" '! grep -q "button.jsonl" "$work/gh.log"'
run refs/heads/main '{"jobs": [{"name": "webkit", "conclusion": "success", "steps": []}]}' '[]'
check "a green run files nothing" '[ ! -s "$work/gh.log" ]'
run refs/heads/main '{"jobs": [{"name": "android", "conclusion": "timed_out", "steps": [{"name": "Stop the emulator", "conclusion": "timed_out"}]}, {"name": "fuzz fold", "conclusion": "failure", "steps": [{"name": "14 minutes", "conclusion": "failure"}]}]}' '[]'
check "each failed job gets its title" '[ "$(grep -c "issue	create	--title	nightly:" "$work/gh.log")" = 2 ]'
check "a timed-out job names its timed-out step" 'grep -q "Failing step: Stop the emulator" "$work/gh.log"'
run refs/heads/main '{"jobs": [{"name": "android", "conclusion": "cancelled", "steps": [{"name": "An emulator", "conclusion": "cancelled"}]}]}' '[]'
check "a job cut off by its time limit is filed" 'grep -q "issue	create	--title	nightly: android failed	" "$work/gh.log"'
check "and names the step it was in" 'grep -q "Failing step: An emulator" "$work/gh.log"'
run refs/heads/main "$failed_run" '[]' 0
check "FILE_ISSUES=0 only reports" '[ ! -s "$work/gh.log" ]'
[ "$failed" = 0 ] || exit 1
echo "nightly_issue_test: ok"
