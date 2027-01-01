#!/usr/bin/env bash
# tools/ci/tests/green_test.sh: green.sh against a stand-in for gh: green only when every job of the run is there and succeeded (reused:
# skipped), and red for one that failed, was cancelled or skipped, is missing, has not ended in time or cannot be read; it sees jobs that
# come late and looks every 120 s while more than four jobs are waited for, every 30 s for the last four. And its job names are those of ci.yml.
set -uo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
at="$(mktemp -d)"
trap 'rm -rf "$at"' EXIT
mkdir "$at/bin"
# answers with the file of this call, the last one from then on; a file that says "error" fails as gh does
cat > "$at/bin/gh" <<'STAND'
#!/usr/bin/env bash
n=$(($(cat "$AT/calls" 2> /dev/null || echo 0) + 1))
echo "$n" > "$AT/calls"
file="$AT/answer.$n"
[ -f "$file" ] || file="$AT/answer.$(ls "$AT" | grep -c '^answer\.')"
[ "$(cat "$file")" != error ] || exit 1
while [ "$1" != --jq ]; do shift; done
jq -r "$2" "$file"
STAND
printf '#!/usr/bin/env bash\necho "$1" >> "$AT/slept"\n' > "$at/bin/sleep"
chmod +x "$at/bin/gh" "$at/bin/sleep"

# the names ci.yml gives its jobs: `names full` filled in as GitHub lists them when they run, `names skipped` as when `if` skips them
names() {
  node - "$1" "$root/.github/workflows/ci.yml" <<'NODE'
const [mode, file] = process.argv.slice(2);
const jobs = require('fs').readFileSync(file, 'utf8').split(/^jobs:$/m)[1].split(/^  (?=[\w-]+:$)/m).slice(1);
const list = (text) => text.split(',').map((item) => item.trim());
for (const job of jobs) {
  const id = job.slice(0, job.indexOf(':'));
  if (['reuse', 'ledger', 'ci-green'].includes(id)) continue;
  const name = job.match(/^    name: (.*)$/m)?.[1] ?? id;
  const matrix = job.match(/^      matrix:\n((?:        .*\n|\n)*)/m)?.[1];
  if (mode === 'skipped' || !matrix) { console.log(name); continue; }
  let legs = [{}];
  const excluded = [];
  for (const line of matrix.split('\n').filter((each) => each.trim() && !each.trim().startsWith('#'))) {
    let found;
    if ((found = line.match(/^        (\w+): \[(.*)\]$/))) legs = legs.flatMap((leg) => list(found[2]).map((value) => ({ ...leg, [found[1]]: value })));
    else if ((found = line.match(/^          - \{(.*)\}$/))) excluded.push(list(found[1]).map((pair) => pair.split(': ')));
    else if ((found = line.match(/^          - target: (\S+)$/))) legs = [...legs.filter((leg) => leg.target), { target: found[1] }];
    else if (!/^        (include|exclude):$|^            measure: /.test(line)) throw new Error(`${id}: a matrix line not known: ${line}`);
  }
  for (const leg of legs) {
    if (excluded.some((pairs) => pairs.every(([key, value]) => leg[key] === value))) continue;
    console.log(name.replace(/\$\{\{ matrix\.(\w+) \}\}/g, (_, key) => leg[key]));
  }
}
NODE
}

# listing <jq filter over the jobs>: every job of a run that is green, changed by the filter; own jobs are there as in a real run
listing() {
  names "${2:-full}" | jq -R -s --arg conclusion "${3:-success}" '{jobs: ([split("\n")[] | select(. != "") | {name: ., status: "completed", conclusion: $conclusion}]
    + [{name: "ci green", status: "in_progress", conclusion: null}, {name: "reuse", status: "completed", conclusion: "skipped"}])}
    | .jobs |= ('"${1:-.}"')'
}

failed=0
# expect <case> <ok> <judge> <text the log holds> <answer>...
expect() {
  local case="$1" ok="$2" judge="$3" text="$4" n=0 got
  shift 4
  rm -f "$at"/answer.* "$at"/calls "$at"/slept "$at"/out
  for answer in "$@"; do n=$((n + 1)); printf '%s\n' "$answer" > "$at/answer.$n"; done
  AT="$at" PATH="$at/bin:$PATH" GITHUB_REPOSITORY=o/r GITHUB_RUN_ID=1 GITHUB_RUN_ATTEMPT=1 GITHUB_OUTPUT="$at/out" \
    REUSED="${reused:-}" GREEN_LIMIT="${within:-30}" timeout 60 "$root/tools/ci/green.sh" > "$at/log" 2>&1
  got="$(tr '\n' ' ' < "$at/out" 2> /dev/null)"
  [ "$got" = "ok=$ok judge=$judge " ] || { echo "green_test: $case: \"$got\", expected ok=$ok judge=$judge" >&2; tail -n 20 "$at/log" >&2; failed=1; }
  grep -qF -- "$text" "$at/log" || { echo "green_test: $case: the log lacks \"$text\"" >&2; tail -n 20 "$at/log" >&2; failed=1; }
}
# slept <case> <seconds between the looks of the case before>
slept() {
  local got
  got="$(paste -sd' ' "$at/slept" 2> /dev/null)"
  [ "$got" = "$2" ] || { echo "green_test: $1: slept \"$got\", expected \"$2\"" >&2; failed=1; }
}

green="$(listing)"
one() { listing "map(if .name == \"$1\" then $2 else . end)"; }
without() { listing "map(select(.name != \"$1\"))"; }

# the lists of green.sh are the jobs of ci.yml, both ways: here the full names, under "reused: all skipped" the others
expect "all green" true true "every job succeeded" "$green"
for end in failure cancelled skipped timed_out neutral action_required; do
  expect "a job ended $end" false true "web live 3 ended $end, not success" "$(one "web live 3" ".conclusion = \"$end\"")"
done
for end in failure cancelled timed_out skipped; do
  expect "a job beside the others ended $end" true true "every job succeeded" "$(one "web own 2" ".conclusion = \"$end\"")"
done
for end in failure cancelled timed_out; do
  expect "a job beside the others ended $end: a warning" true true "::warning title=ci green::web own 2 ended $end" "$(one "web own 2" ".conclusion = \"$end\"")"
done
within=0 expect "a job beside the others has not ended" true true "::notice title=ci green::web own 2 had not ended" "$(one "web own 2" '.status = "in_progress" | .conclusion = null')"
within=0 expect "a job beside the others is not there" true true "every job succeeded" "$(without "web own 2")"
expect "a measuring job failed: not judged" false false "build wasm32 ended failure" "$(one "build wasm32" '.conclusion = "failure"')"
expect "a job not named" false true "surprise is not named" "$(listing '. + [{name: "surprise", status: "completed", conclusion: "success"}]')"
within=0 expect "a job is missing" false true "fuzz is not there after 0 s" "$(without fuzz)"
within=0 expect "a measuring job is missing" false false "vulkan is not there" "$(without vulkan)"
within=0 expect "a job has not ended" false true "fuzz has not ended (queued) after 0 s" "$(one fuzz '.status = "queued" | .conclusion = null')"
within=0 expect "no job at all" false false "gate is not there" '{"jobs": []}'
expect "a job comes late" true true "waiting for 1: fuzz" "$(without fuzz)" "$(one fuzz '.status = "in_progress" | .conclusion = null')" "$green"
slept "a job comes late" "30 30"
# unended <names...>: a green run in which these have not ended yet
unended() {
  local names
  names="$(printf '"%s",' "$@")"
  listing "map(if .name | IN(${names%,}) then .status = \"queued\" | .conclusion = null else . end)"
}
five="$(unended gate fuzz fonts vulkan conformance)"
four="$(unended gate fuzz fonts vulkan)"
expect "more than four, then four" true true "waiting for 4:" "$five" "$five" "$four" "$(unended gate)" "$green"
slept "more than four, then four" "120 120 30 30"
expect "nothing is listed yet" true true "waiting for 28:" '{"jobs": []}' "$green"
slept "nothing is listed yet" "120"
expect "a late job fails" false true "fuzz ended failure" "$(without fuzz)" "$(one fuzz '.conclusion = "failure"')"
expect "an unread answer is asked again" true true "could not be read" error "$green"
within=0 expect "never an answer" false false "gate is not there" error
reused=9 expect "reused: all skipped" true false "run 9 did them" "$(listing . skipped skipped)"
reused=9 expect "reused: a job ran" false false "fuzz ended success, not skipped" "$(listing 'map(if .name == "fuzz" then .conclusion = "success" else . end)' skipped skipped)"
reused=9 within=0 expect "reused: a job is missing" false false "gate is not there" "$(listing 'map(select(.name != "gate"))' skipped skipped)"

[ "$failed" = 0 ] && echo "green_test: ok"
