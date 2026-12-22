#!/usr/bin/env bash
# tools/ci/tests/reuse_test.sh: reuse.sh against a stand-in for gh: it reuses only a merge group run of the commit whose `ci green` job
# succeeded and whose budget record is there; every other state, an unreadable answer included, writes no output.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cat > "$work/gh" <<'STUB'
#!/usr/bin/env bash
path="$2" filter="$4"
case "$path" in
  */runs\?*) file=runs ;;
  */jobs\?*) file=jobs ;;
  */artifacts\?*) file=artifacts ;;
esac
[ -f "$STUB/$file.json" ] || exit 1
jq -r "$filter" "$STUB/$file.json"
STUB
chmod +x "$work/gh"
sha=1111111111111111111111111111111111111111
run() { echo "{\"id\": 7, \"head_sha\": \"$1\", \"event\": \"$2\", \"status\": \"$3\", \"conclusion\": $4}"; }
failed=0
expect() { # expect WANT NAME RUNS JOBS ARTIFACTS ("-": the query fails)
  local want="$1" name="$2" at="$work/case" got file
  shift 2
  rm -rf "$at" && mkdir "$at"
  for file in runs jobs artifacts; do
    [ "$1" = - ] || echo "$1" > "$at/$file.json"
    shift
  done
  : > "$at/output"
  STUB="$at" PATH="$work:$PATH" GITHUB_REPOSITORY=o/r GITHUB_SHA="$sha" GITHUB_OUTPUT="$at/output" "$root/tools/ci/reuse.sh" > "$at/log"
  got="$(tr '\n' ' ' < "$at/output")"
  [ "$got" = "$want" ] || { echo "reuse_test: $name: output \"$got\", expected \"$want\"" >&2; cat "$at/log" >&2; failed=1; }
}
runs="{\"workflow_runs\": [$(run "$sha" merge_group completed '"success"')]}"
jobs='{"jobs": [{"name": "build linux", "conclusion": "success"}, {"name": "ci green", "conclusion": "success"}]}'
kept='{"artifacts": [{"expired": false}]}'
reused="run=7 record=budget-record-$sha "
expect "$reused" "a green run" "$runs" "$jobs" "$kept"
expect "$reused" "a run still closing, ci green done" "{\"workflow_runs\": [$(run "$sha" merge_group in_progress null)]}" "$jobs" "$kept"
expect "" "no run" '{"workflow_runs": []}' "$jobs" "$kept"
expect "" "another commit" "{\"workflow_runs\": [$(run 2222 merge_group completed '"success"')]}" "$jobs" "$kept"
expect "" "a pull request run" "{\"workflow_runs\": [$(run "$sha" pull_request completed '"success"')]}" "$jobs" "$kept"
expect "" "a failed run" "{\"workflow_runs\": [$(run "$sha" merge_group completed '"failure"')]}" "$jobs" "$kept"
expect "" "a cancelled run" "{\"workflow_runs\": [$(run "$sha" merge_group completed '"cancelled"')]}" "$jobs" "$kept"
expect "" "ci green failed" "$runs" '{"jobs": [{"name": "ci green", "conclusion": "failure"}]}' "$kept"
expect "" "ci green unfinished" "$runs" '{"jobs": [{"name": "ci green", "conclusion": null}]}' "$kept"
expect "" "no ci green job" "$runs" '{"jobs": [{"name": "build linux", "conclusion": "success"}]}' "$kept"
expect "" "no record" "$runs" "$jobs" '{"artifacts": []}'
expect "" "an expired record" "$runs" "$jobs" '{"artifacts": [{"expired": true}]}'
expect "" "runs unreadable" - "$jobs" "$kept"
expect "" "jobs unreadable" "$runs" - "$kept"
expect "" "artifacts unreadable" "$runs" "$jobs" -
expect "" "an error page" '<html>' "$jobs" "$kept"
[ "$failed" = 0 ] && echo "reuse_test: ok"
