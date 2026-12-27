#!/usr/bin/env bash
# tools/ci/tests/factory_check_test.sh: .github/factory/check.sh names the scenario that failed, also when it is followed by hundreds of `ok`
# lines, and a red check makes the script red. A small repository with stand-ins for the runner and the scenario tools; nothing is built.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/repo/tools/scenario" "$work/repo/.github/factory" "$work/repo/demo"
cd "$work/repo"
cp "$root/.github/factory/check.sh" .github/factory/
echo '{"targets":{}}' > budgets.json
echo before > demo/a.c
printf '#!/bin/sh\necho "//tools/scenario:runner /bin/true"\n' > buck2
printf '#!/bin/sh\necho "relations: judged 0"\n' > tools/scenario/changed_variants.sh
cat > tools/scenario/run.sh <<'S'
#!/usr/bin/env bash
[ ! -e "$SAID/red" ] || printf 'FAIL scenarios/demo/one.jsonl (3 checks)\n  one: the golden differs\n'
[ ! -e "$SAID/long" ] || for number in {1..60}; do echo "  one: detail $number"; done
for number in {1..300}; do echo "ok   scenarios/demo/$number.jsonl (3 checks)"; done
[ ! -e "$SAID/red" ] || { echo "scenarios: 300 of 301 passed"; exit 1; }
echo "scenarios: 300 of 300 passed"
S
chmod +x buck2 tools/scenario/*.sh
git init -q . && git add -A && git -c user.name=t -c user.email=t@t commit -qm base
echo after > demo/a.c
export BUCK2="$PWD/buck2" SAID="$work"
fail() { echo "factory_check_test: $1" >&2; cat "$work/said" >&2; exit 1; }
judge() { # judge CODE LAST: check.sh ends with CODE and the last line LAST
  local code=0
  .github/factory/check.sh > "$work/said" 2>&1 || code=$?
  [ "$code" = "$1" ] || fail "exit $code, not $1"
  [ "$(tail -n 1 "$work/said")" = "$2" ] || fail "the last line is not \"$2\""
}
judge 0 "CHECKS GREEN: 2"
touch "$work/red"
judge 1 "CHECKS RED: all scenarios"
grep -q '^    FAIL scenarios/demo/one.jsonl' "$work/said" || fail "the failed scenario is not named"
grep -q '^      one: the golden differs' "$work/said" || fail "the reason is not said"
! grep -q '^    ok ' "$work/said" || fail "lines of green scenarios stand in the way"
touch "$work/long"
judge 1 "CHECKS RED: all scenarios"
grep -q '^    FAIL scenarios/demo/one.jsonl' "$work/said" || fail "with 60 lines of details the failed scenario is not named"
rm "$work/red" "$work/long"
# the same size and time as in the index, as after two writes in one second: only the content tells that the file differs
echo first > demo/a.c
touch -d '2026-01-01 00:00:00 UTC' demo/a.c
git config core.trustctime false
git add demo/a.c && git -c user.name=t -c user.email=t@t commit -qm first
echo other > demo/a.c
touch -d '2026-01-01 00:00:00 UTC' demo/a.c
[ -z "$(git diff --name-only)" ] || fail "git itself sees the change, so the case tries nothing"
judge 0 "CHECKS GREEN: 2"
git config core.ignoreStat true
judge 0 "CHECKS GREEN: 2"
git config --unset core.ignoreStat
git update-index --assume-unchanged demo/a.c
judge 0 "CHECKS GREEN: 2"
git update-index --no-assume-unchanged demo/a.c
rm demo/a.c && git checkout -q -- demo/a.c # git too would trust the time and leave it
nothing="CHECKS RED: no file differs from HEAD; give the commit your change began from"
judge 1 "$nothing"
# a file that the clone leaves out is no change; the same mark on a file that is there hides nothing
echo words > words.md
git add words.md && git -c user.name=t -c user.email=t@t commit -qm words
git update-index --skip-worktree words.md && rm words.md
judge 1 "$nothing"
git update-index --skip-worktree demo/a.c && echo hidden > demo/a.c
judge 0 "CHECKS GREEN: 2"
git update-index --no-skip-worktree demo/a.c && rm demo/a.c && git checkout -q -- demo/a.c
# a new file alone, which nobody added, also with a name that git writes in quotes
for name in demo/b.c $'demo/one\ntwo"\t.c'; do
  echo new > "$name"
  before="$(git ls-files --stage)"
  judge 0 "CHECKS GREEN: 2"
  [ "$(git ls-files --stage)" = "$before" ] || fail "the caller's index is another one afterwards"
  rm "$name"
done
echo "factory_check_test: ok"
