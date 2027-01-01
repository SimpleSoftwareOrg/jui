#!/usr/bin/env bash
# .github/ci/gate-record-test.sh: gate-record keeps what an invented run left behind, masks what must not leave the machine, and always exits 0.
set -euo pipefail
export LC_ALL=C
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
export HOME="$work" GATE_RECORD_MIN_FREE_GB=0 GATE_RECORD=1 GIT_CONFIG_NOSYSTEM=1
unset GATE_RECORD_ACTOR
tree="$work/tree" given="$work/given" cases=0 failures=0
mkdir -p "$tree/core" "$given/red" "$given/x_fuzz" "$given/out.d/simple_2f_2fa_2db_3ax-long-seed-1" "$given/each"

record() { # record CASE OPTION...: one run into the spool of its own that `run` names
  run="$work/spool/$1"
  (cd "$tree" && GATE_RECORD_SPOOL="$run" "$here/gate-record" "${@:2}" < /dev/null > "$work/said" 2>&1) || holds "$1: exit 0" false
}
rows() { cat "$run"/rec-*/"$1.jsonl.gz" 2> /dev/null | gzip -dc; }
holds() { # holds WHAT COMMAND...
  cases=$((cases + 1))
  "${@:2}" > /dev/null 2>&1 || { echo "gate-record-test: $1" >&2; failures=$((failures + 1)); }
}
row() { holds "$1" jq -se "$3" <(rows "$2"); }
meta() { holds "$1" jq -e "$2" "$run"/rec-*/meta.json; }

printf 'int first(void) {\n    return 1;\n}\n\nint second(int number) {\n    return number;\n}\n' > "$tree/core/x.c"
git -C "$tree" init -q -b work
git -C "$tree" remote add origin https://example.test/some/tree.git
git -C "$tree" -c user.name=t -c user.email=t@example.test add core/x.c
git -C "$tree" -c user.name=t -c user.email=t@example.test commit -qm one
head="$(git -C "$tree" rev-parse HEAD)"

{ echo '{"id":"good","status":"pass"}'
  echo '{"id":"bad","status":"fail","reason":"core/x.c:6: want 3, mail me@example.test"}'
  echo '{"summary":{"total":2}}'; } > "$given/red/results.jsonl"
echo "the sanitizer says no" > "$given/red/san_report.txt"
printf 'fuzz: x verdict: crash\npassword: hidden\n\342\232\240\357\270\217PASSWORD=hidden\n\303\251PASSWORD=hidden\n' > "$given/x_fuzz/report.txt"
{ echo "tree//a:red $given/red/results.jsonl"; echo "tree//a:x_fuzz $given/x_fuzz/report.txt"; echo "tree//a:lib gen/lib.a"; } > "$given/listing"
action() { # action KIND FAILED SECOND COMMANDS
  printf '{"Event":{"timestamp":[%s,500000000],"data":{"SpanEnd":{"data":{"ActionExecution":{"execution_kind":%s,"failed":%s,"wall_time_us":7,"name":{"category":"c_compile",' "$3" "$1" "$2"
  printf '"identifier":"x.c"},"key":{"owner":{"TargetLabel":{"label":{"package":"tree//a","name":"lib"},"configuration":{"full_name":"toolchains//:linux_san#1"}}}},"commands":%s}}}}}}\n' "$4"
}
{ action 1 false 20 '[]'; action 3 false 10 '[]'; action 4 false 5 '[]'
  action 1 true 30 '[{"details":{"signed_exit_code":1,"stderr":"token=abcdefgh"}}]'; } > "$given/actions"
printf 'simple//a-b:x\t1\tfail rc=77\tlong\t2000\nsimple//a_b:x\t1\tpass\nsimple//a:p\t2\tpassed before (run 555)\n' > "$given/out.verdicts"
echo "report of a-b" > "$given/out.d/simple_2f_2fa_2db_3ax-long-seed-1/report.txt"
printf '\033[31mred\033[0m Bearer abcdefghijklmnop https://me:secretword@example.test ghp_abcdefghijklmnop\n' > "$given/console"
record red --wait --tool ci-test --source ci --exit 3 --platform linux_san --base "$head" --command 'x API_KEY=abc' --listing "$given/listing" \
  --actions "$given/actions" --verdicts "$given/out.verdicts" --console "$given/console"
meta "the run" ".complete and .exit_code == 3 and .command == \"x API_KEY=***\" and .log_read and .notes == [] and .counts.targets == 3"
meta "the tree" ".commit == \"$head\" and .base_commit == \"$head\" and .branch == \"work\" and .repo == \"some/tree\" and .dirty == false"
row "every target" targets 'length == 3 and all(.state == "success" and .mode == "linux_san")'
row "a red test" tests '.[0] | .total == 2 and .passed == 1 and .whole and .san == "the sanitizer says no\n" and .bad == [{id: "bad", status: "fail", reason: "core/x.c:6: want 3, mail <mail>"}]'
row "a verdict from the first line of the report, secrets masked behind any sign" verdicts '.[0] | .verdict == "crash" and (.report | contains("password: ***") and (contains("hidden") | not))'
row "colliding names keep their reports" verdicts '(.[1] | .kind == "long" and .tries == "2000" and .report == "report of a-b\n") and (.[2] | .verdict == "pass" and (has("report") | not))'
row "passed before is no failure" verdicts '.[3] | .passed_before == 555 and (has("report") | not)'
row "the sum of the actions" actions 'length == 1 and (.[0] | .ran == 2 and .cached == 1 and .failed == 1 and .us == 21 and .first == 10.5 and .last == 30.5 and .mode == "linux_san")'

masked() { # masked NAME TEXT WANTED: both with \n for a new line; the text of a secret is put together here, so that no scanner takes it for one
  local got
  got="$(printf '%b' "$2" | jq -L "$here" -Rrs 'include "gate-record"; clean(4000)')"
  holds "$1" test "$got" = "$(printf '%b' "$3")"
}
dashes=----- key_line="$(printf 'aB3/%.0s' {1..16})"
key_start="${dashes}BEGIN PRIVATE KEY$dashes" key_end="${dashes}END PRIVATE KEY$dashes"
masked "a name and a value in quotes" '"password": "two words", "next": 1' '"password": ***, "next": 1'
masked "single quotes" "'secret': 'two words' more" "'secret': *** more"
masked "quotes that are escaped" '\\\\"token\\\\":\\\\"two words\\\\",\\\\"b\\\\":1' '\\\\"token\\\\":***,\\\\"b\\\\":1'
masked "a quote inside the value" 'MY_TOKEN="a\\"b" c' 'MY_TOKEN=*** c'
masked "an option and its value" 'x --password abc --api-key=abc d' 'x --password *** --api-key=*** d'
masked "a header" 'Authorization: token abc\nnext' 'Authorization: ***\nnext'
masked "a header in quotes" '-H "Authorization: token abc" next' '-H "Authorization: ***" next'
masked "cookies" 'Set-Cookie: a=b; c=d\nnext' 'Set-Cookie: ***\nnext'
masked "a whole key" "$key_start\n$key_line\nab=\n$key_end\nnext" '***\nnext'
masked "a key that is cut" "$key_start\n$key_line\nab=" '***'
masked "a line of a key alone" "a\n$key_line\nb" 'a\n***\nb'
masked "a checksum stays" "$(printf 'a1%.0s' {1..32})" "$(printf 'a1%.0s' {1..32})"
masked "a compiler's word stays" "x.c:3: expected token ';' before 'x'" "x.c:3: expected token ';' before 'x'"
row "a failed action" failed_actions '.[0] | .exit == 1 and .stderr == "token=***" and .identifier == "x.c"'
row "the console is masked" console '.[0].text == " [31mred [0m *** https://me:***@example.test ***\n"'
row "the code around a place" places '. == [{file: "core/x.c", line: 6, from: 3, near: ["}", "", "int second(int number) {", "    return number;", "}", ""], function: "second", function_from: 5, function_to: 7, function_hash: .[0].function_hash}]'
holds "the hash of the function" test "$(rows places | jq -r .function_hash)" = "$(printf 'int second(int number) {\nreturn number;\n}' | sha256sum | cut -c 1-32)"

printf '{"rule":"a","severity":"high","file":"core/x.c","line":2}\n{"rule":"b","severity":"info"}\n{"rule":"b","severity":"info"}\n' > "$given/findings"
printf 'count\ta\t1\ncredited\tcore/x.c:1\ncore/x.c:6: high a {near core/x.c:1}\n' > "$given/said"
echo 1 > "$given/each/0.code"; echo "red secret=abc" > "$given/each/0.out"
touch "$tree/new one.c" "$tree/other.c"
record debt --tool gate-job --exit 1 --findings "$given/findings" --debt-text "$given/said" --each "$given/each" --started 1700000000
row "findings, without the information" debt 'length == 1 and .[0].rule == "a"'
row "their counts" debt_counts 'map({(.rule): .n}) | add == {a: 1, b: 2}'
row "the printed ones" said 'map(.line) == ["count\ta\t1", "core/x.c:6: high a {near core/x.c:1}"]'
row "places only of the printed ones" places 'map(.line) == [6]'
row "several checks" each '. == [{n: "0", exit: 1, command: null, out: "red secret=***\n"}]'
meta "each changed file by its name" '.dirty and .dirty_files == ["new one.c", "other.c"] and .dirty_n == 2 and .started_at == 1700000000'

head -c 20000 /dev/urandom > "$given/noise"
record noise --exit 1 --listing "$given/noise" --actions "$given/noise" --findings "$given/noise" --console "$given/none"
meta "noise and a missing file are noted, and the run is kept" '.complete and .log_read == false and (.notes | length) >= 2'
record nothing --nonsense 1
holds "an unknown option keeps nothing" test ! -e "$run"
GATE_RECORD=0 record off --exit 0
holds "switched off" test ! -e "$run"
mkfifo "$work/pipe"
(cd "$tree" && GATE_RECORD_SPOOL="$work/spool/cut" exec "$here/gate-record" --exit 1 --listing "$given/listing" --actions "$work/pipe") & recorder=$!
exec 5> "$work/pipe" # returns when the recorder has come to the actions, which never end
pkill -TERM -P "$recorder" || true
kill -TERM "$recorder"
exec 5>&-
wait "$recorder" || holds "ended early: exit 0" false
run="$work/spool/cut"
row "ended early: what was read is kept" targets 'length == 3'
[ "$failures" = 0 ] || { echo "gate-record-test: $failures of $cases failed" >&2; exit 1; }
echo "gate-record-test: $cases cases hold"
