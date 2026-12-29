#!/usr/bin/env bash
# tools/ci/tests/results_test.sh: what results.sh and fuzz.sh (.github/ci) call green and red, with made up listings and files and a stand-in for Buck2:
# a results file that is missing, empty or cut short, a fuzz target that the listing does not name and one without its numbers are red and named.
set -uo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
failed=0
good='{"asserts":1,"id":"a/holds","reason":"","status":"pass"}' red='{"asserts":1,"id":"a/breaks","reason":"no","status":"fail"}'
told() { echo "{\"summary\":{\"passed\":$1,\"total\":$1}}"; }
file() { # file NAME LINE...: a file of a target in $work/out
  mkdir -p "$(dirname "$work/out/$1")"
  printf '%s\n' "${@:2}" > "$work/out/$1"
}
lists() { echo "$1 $work/out/$2" >> "$work/out/fuzz.listing"; } # lists TARGET FILE
judge() { # judge NAME CODE TEXT COMMAND...: the exit code, and a line of its words; the case starts anew after it
  local name="$1" code=0
  "${@:4}" > "$work/log" 2>&1 || code=$?
  [ "$code" = "$2" ] || { echo "results_test: $name: exit $code, expected $2" >&2; tail -n 20 "$work/log" >&2; failed=1; }
  grep -qF -- "$3" "$work/log" || { echo "results_test: $name: the log lacks \"$3\"" >&2; tail -n 20 "$work/log" >&2; failed=1; }
  rm -rf "$work/out" && mkdir "$work/out" && : > "$work/out/fuzz.listing"
}
mkdir "$work/out"
results() { judge "$1" "$2" "$3" "$root/.github/ci/results.sh" "$work/out/fuzz.listing"; }
a=jui//made/up:a_test_results b=jui//made/up:b_test_results

file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; lists jui//made/up:a_test a/a_test
results "a whole file" 0 "result files 1, tests 1, passed 1"
file a/results.jsonl "$good" "$red" "$(told 2)"; lists $a a/results.jsonl
results "a red test" 1 "$a a/breaks: fail no"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; lists $b b/results.jsonl
results "a missing file" 1 "$b: no results"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; mkdir "$work/out/b"; : > "$work/out/b/results.jsonl"; lists $b b/results.jsonl
results "an empty file" 1 "$b: no results"
file a/results.jsonl "$(told 0)"; lists $a a/results.jsonl
results "a file without a test" 1 "$a: no test"
file a/results.jsonl "$good"; lists $a a/results.jsonl
results "a file cut before its summary" 1 "$a: cut short: 1 tests, the summary says nothing"
file a/results.jsonl "$good" "$(told 2)"; lists $a a/results.jsonl
results "a file with fewer tests than its summary says" 1 "$a: cut short: 1 tests, the summary says 2"
file a/results.jsonl "$good" "$(cut -c 1-30 <<< "$good")"; lists $a a/results.jsonl; file b/results.jsonl "$red" "$(told 1)"; lists $b b/results.jsonl
results "a file cut in a line, before a red one" 1 "$a: cut short: a line that is no JSON"
file a/results.jsonl "$good" "$(cut -c 1-30 <<< "$good")"; lists $a a/results.jsonl; file b/results.jsonl "$red" "$(told 1)"; lists $b b/results.jsonl
results "a red file after a cut one is still read" 1 "$b a/breaks: fail no"
file m/result.json '{"action":null,"verdict":"proved"}'; lists jui//made/up:lock_results m/result.json
results "a model that is proved" 0 "result files 1, tests 1, passed 1"
file m/result.json '{"action":"take","verdict":"violated"}'; lists jui//made/up:lock_results m/result.json
results "a model that is violated" 1 "jui//made/up:lock_results: violated"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; lists jui//made/up:lock_results m/result.json
results "a model without a result" 1 "jui//made/up:lock_results: no verdict"
file s/report.txt "steps 1"; file s/verdict pass; lists jui//made/up:world s/report.txt
results "a simulation that passes" 0 "result files 1, tests 1, passed 1"
file s/report.txt "steps 1"; file s/verdict "fail sim-invariant"; lists jui//made/up:world s/report.txt
results "a simulation that fails" 1 "jui//made/up:world: fail sim-invariant"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; file s/report.txt "steps 1"; lists jui//made/up:world s/report.txt
results "a simulation without a verdict" 1 "jui//made/up:world: no verdict"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; file p/perf.jsonl '{"n":1}'; lists jui//made/up:tree_perf p/perf.jsonl
results "a c_perf, which nobody judges" 1 "jui//made/up:tree_perf: a c_perf"
file a/results.jsonl "$good" "$(told 1)"; lists $a a/results.jsonl; file u/report.json '{"mutants":[]}'; lists jui//made/up:tree_mutants u/report.json
results "a c_mutants, which nobody judges" 1 "jui//made/up:tree_mutants: a c_mutants"

cat > "$work/buck2" <<'STUB'
#!/usr/bin/env bash
case "$1" in uquery) printf '%s\n' jui//made/up:a_fuzz jui//made/up:b_fuzz ;; build) cat "$STUB" ;; esac
STUB
chmod +x "$work/buck2"
fuzz() { cp "$work/out/fuzz.listing" "$work/told"; judge "$1" "$2" "$3" env BUCK2="$work/buck2" STUB="$work/told" "$root/.github/ci/fuzz.sh" "$work/out"; }
ran() { file "$1/report.txt" "$1 ran"; file "$1/verdict" "${2:-pass}"; file "$1/stats.json" "${3:-{\"budget\":10,\"runs_done\":10\}}"; lists "jui//made/up:$1" "$1/report.txt"; }
ran a_fuzz; ran b_fuzz
fuzz "two targets that pass" 0 "== jui//made/up:b_fuzz: pass, 10 of 10 runs"
ran a_fuzz; ran b_fuzz "fail rc=77"
fuzz "a target that crashed" 1 "== jui//made/up:b_fuzz: fail rc=77"
ran a_fuzz; ran b_fuzz pass '{"budget":10,"runs_done":9}'
fuzz "a target that stopped short" 1 "9 of 10 runs"
ran a_fuzz
fuzz "a target that the listing does not name" 1 "== jui//made/up:b_fuzz: asked for and not in the listing"
ran a_fuzz; ran b_fuzz; rm "$work/out/b_fuzz/stats.json"
fuzz "a target without its numbers" 1 "== jui//made/up:b_fuzz: pass, ? of ? runs"
ran a_fuzz; ran b_fuzz pass '{"budget":10,"runs_done":null}'
fuzz "a target whose runs nobody counted" 1 "== jui//made/up:b_fuzz: pass, ? of 10 runs"
ran a_fuzz; ran b_fuzz; rm "$work/out/b_fuzz/verdict"
fuzz "a target without a verdict" 1 "== jui//made/up:b_fuzz: no verdict"
[ "$failed" = 0 ] && echo "results_test: ok"
