#!/usr/bin/env bash
# tools/ci/tests/factory_early_test.sh: .github/factory/early.sh is red for a step that no browser can play and for an Enter that comes too early
# after a message of the agent, each with file, line, step and cure, and only in scenarios that differ and for what the change brings
# (platform/web/tests/live/early.mjs). The real program and player in a small repository; nothing is built. factory_check_test.sh calls it.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/repo/.github/factory" "$work/repo/.github/ci" "$work/repo/scenarios/basic"
cd "$work/repo"
cp "$root/.github/factory/early.sh" .github/factory/
for each in platform protocol records catalogs tools; do ln -s "$root/$each" "$each"; done
printf '#!/bin/sh\necho core\n' > .github/ci/graded.sh
chmod +x .github/ci/graded.sh
echo buck-out > .gitignore
commit() { git add -A && git -c user.name=t -c user.email=t@t commit -qm "$1"; }
fail() { echo "factory_early_test: $1" >&2; cat "$work/said" >&2; exit 1; }
judge() { # judge CASE [START...]: exactly these findings, each named by how its line begins; without one early.sh is green
  local name="$1" code=0 at=0 found
  shift
  .github/factory/early.sh > "$work/said" 2>&1 || code=$?
  [ "$code" = "$(($# > 0))" ] || fail "$name: exit $code"
  mapfile -t found < <(grep '^FAIL ' "$work/said")
  [ "${#found[@]}" = "$#" ] || fail "$name: ${#found[@]} findings, not $#"
  for each; do [[ "${found[at++]}" == "FAIL $each"* ]] || fail "$name: finding $at does not begin with: $each"; done
  grep -q '^early_live: ' "$work/said" || fail "$name: the scenarios were not looked at"
  [ "$#" = 0 ] || [ "$(tail -n 1 "$work/said")" = 'early: RED: the scenarios, see the FAIL lines above' ] || fail "$name: the last line does not say it"
}
new=scenarios/basic/new.jsonl
scenario() { printf '%s\n' "$@" > "$new"; } # scenario LINE...
head='{"scenario": {"title": "planted"}}'
excused() { echo "{\"scenario\": {\"title\": \"planted\", $1}}"; } # excused KEYS: the first line with them
data='{"version": "1.0", "updateDataModel": {"surfaceId": "main", "path": "/a", "value": ["0", "1"]}}'
parts='{"version": "1.0", "updateComponents": {"surfaceId": "main", "components": []}}'
seen='{"expect": {"data": {"/a/0": "0"}}}'
enter='{"key": "Enter"}'
acts='{"expect": {"actions": [{"name": "pick"}]}}'
raw='{"record": "pointer", "values": {"phase": 1, "pointer": 0, "pos_x": 640, "pos_y": 640, "buttons": 256}}'
{ echo "$head"; printf '%s\n' "$data" "$seen" "$enter" "$acts"; } > scenarios/basic/old.jsonl
{ echo "$head"; printf '%s\n' "$raw" "$seen"; } > scenarios/basic/raw.jsonl
git init -q . && commit base

judge "what is there already"
# a step that the player does not know (#2232)
scenario "$head" "$seen" "$raw" "$seen"
judge "a raw press" "$new:3: unknown step {\"record\":\"pointer\",\"values\":{\"phase\":1,"
grep -q 'no browser can play it; write a "pointer"' "$work/said" || fail "the cure is not told"
scenario "$head" "{\"burst\": [$enter, $raw]}" "$seen"
judge "a raw press in a burst" "$new:2: unknown step"
scenario "$head" '{"record": "key", "values": {}}' '{"swipe": [1, 2]}' "$seen"
judge "other unknown steps" "$new:2: unknown step" "$new:3: unknown step"
scenario "$(excused '"notLive": {"all": "#1 no browser plays it"}')" "$raw" "$data" "$enter" "$acts"
judge "a page that no pass plays"
scenario "$(excused '"notLive": {"touch": "#1 not by touch yet"}')" "$raw" "$seen"
judge "a page that is excused by touch alone" "$new:2: unknown step"
scenario "$(excused '"notLive": {"sometimes:mouse,sometimes:touch,sometimes:webgl,sometimes:webkit": "#1 comes and goes"}')" "$raw" "$data" "$enter" "$acts"
judge "sometimes excuses no step" "$new:2: unknown step"
scenario "$(excused '"pointer": "mouse", "notLive": {"mouse,webgl": "#1 not by mouse yet"}')" "$raw" "$seen"
judge "a page of the mouse is not played by touch"
cp "$root/scenarios/basic/scroll_wheel_axis.jsonl" "$new"
grep -q '"record": "pointer"' "$new" || fail "scroll_wheel_axis.jsonl has no raw wheel, so the case tries nothing"
judge "a raw wheel"
# every line that docs/scenarios.md allows
scenario "$head" '{"viewport": [320, 400]}' "$data" '{"tap": "a"}' '{"pointer": ["down", 1, 1]}' '{"pointer": ["up", 1, 1]}' '{"hover": [1, 1]}' '{"leave": true}' \
  '{"scroll": [1, 1, 5]}' '{"type": "a"}' '{"ime": {"phase": "preedit", "text": "a"}}' '{"a11y": ["focus", "a"]}' '{"preferences": {}}' '{"frame": 1766000000000}' \
  '{"packages": "load"}' '{"record": "route", "values": {"route": "a"}}' '{"burst": [{"frame": 1}, {"key": "Tab"}]}' '// a remark' '' "$seen"
judge "the lines that a scenario has"
scenario "$head" '{"key": '
judge "a line that is no JSON" "$new:"

# an Enter straight after a message (#2243)
scenario "$head" "$data" "$seen" "$enter" "$acts"
judge "Enter after new data" "$new:4: {\"key\":\"Enter\"}: write {\"key\":\"Enter\",\"time\":250000} "
grep -q 'within 200 ms of line 2, .*(#1334)$' "$work/said" || fail "the reason is not told"
scenario "$head" "$parts" '{"key": " "}' "$acts"
judge "Space after new components" "$new:3: {\"key\":\" \"}: write {\"key\":\" \",\"time\":250000} "
scenario "$head" "$data" '{"frame": 1766000000000}' "{\"burst\": [$enter]}" "$acts"
judge "Enter in a burst after a frame line" "$new:4: "
scenario "$head" "$data" "$seen" '{"key": "Enter", "time": 249999}' "$acts"
judge "a time that is too early" "$new:4: "
scenario "$head" "$data" "$seen" '{"key": "Enter", "time": 250000}' "$acts"
judge "Enter with a time"
scenario "$head" "$data" '{"frame": 1766000000000, "time": 300000}' "$enter" "$acts"
judge "a frame line that moves the clock"
scenario "$head" "$data" "$seen" "$enter" "$seen"
judge "Enter without an expected action"
scenario "$head" "$data" "$seen" "$enter" '{"expect": {"actions": []}}'
judge "Enter with no action expected"
scenario "$head" "$data" '{"tap": "a"}' "$enter" "$acts"
judge "a tap in between, which has the pause"
scenario "$(excused '"notLive": {"sometimes:mouse,sometimes:touch,sometimes:webgl,sometimes:webkit": "#1 comes and goes"}')" "$data" "$enter" "$acts"
judge "a page that may fail in every pass"
# as in jui#2240: the times that it tells are right all at once
scenario "$head" '{"key": "Tab"}' "$data" "$seen" "$enter" "$acts" '{"key": ["z", "control"]}' "$seen" "$data" "$seen" "$enter" "$acts"
judge "two of them" "$new:5: {\"key\":\"Enter\"}: write {\"key\":\"Enter\",\"time\":266000} " "$new:11: {\"key\":\"Enter\"}: write {\"key\":\"Enter\",\"time\":532000} "
sed -i '5s/.*/{"key": "Enter", "time": 266000}/; 11s/.*/{"key": "Enter", "time": 532000}/' "$new"
judge "both written as told"
rm "$new"

# in a changed file only what the change brings
old=scenarios/basic/old.jsonl
sed -i '3s/"0"}/"0", "\/a\/1": "1"}/' "$old"
judge "an expect changed between"
printf '%s\n' "$enter" "$data" "$seen" "$enter" "$acts" >> "$old"
judge "the same once more" "$old:9: "
git checkout -q -- "$old" && sed -i '2s/"1"/"2"/' "$old"
judge "another message" "$old:4: "
git checkout -q -- "$old" && git mv "$old" "$new"
judge "a file with a new name"
git rm -qf --cached "$new"
judge "and one that nobody added"
echo '{"key": "Tab"}' >> scenarios/basic/raw.jsonl
judge "a changed file is played whole" 'scenarios/basic/raw.jsonl:2: unknown step'
echo "factory_early_test: ok"
