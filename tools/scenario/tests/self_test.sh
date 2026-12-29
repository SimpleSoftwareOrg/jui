#!/usr/bin/env bash
# tools/scenario/tests/self_test.sh: a scenario that must fail does, and its report shows the first differing display-list record,
# the expected, actual and diff images, and the expected and actual action; the invariant cases (tests/invariants) fail with the frame, the
# line, the rule and the instance, a violation listed in "known" passes and a listed one that no longer occurs fails; an expect a11y line checks
# a node's name, value and description (tests/expect), and a wrong one of each fails; a deliberately
# cadence-dependent scenario (tests/variants) breaks the cadence relation of variants.sh, and an opt-out is listed; a field that the viewport
# cuts at 200 % text breaks the text scale relation; a saved session (a scenario's replay ring plus its JSON header) converts to a scenario
# with the same frame digests, and one wrong digest is reported as a replay gap at that frame; the explorer's shrinker cuts a planted
# failure with noise around it to the lines that still fail, and the same seed gives the same steps; ring_check (#276) replays the saved session
# with its digests, and a ring that draws a frame between two keys the scenario batches shows a violation only the browser's cadence has,
# and text_contrast judges the ring's frames too; a frame of 3840 x 7200 pixels is drawn in bands: its picture is whole and a low-contrast text
# at its lower end is found, and a frame that is too wide fails with its size and the reason;
# a message the browser's protocol refuses fails with its line and reason, unless the header lists the refusal (#1050);
# a key that nothing reads, a misspelled pointer phase, modifier or preference, a scenario without a check or with input after its last one,
# and a golden of a blank page fail (#1052), and so do a second step in one line and a hover that misses its button and names a golden of its own (#1762);
# the runner's stepping mode (steps on stdin, facts on stdout) gives every check and finding of batch mode; the LLM explorer's tool surface
# (ux.mjs, #280) starts, steps, saves and verifies a finding on the till and refuses one that does not replay;
# a session saved by touch with the site's Save session button (tests/sessions) converts to a till scenario with its touches; the scroll
# physics keep their reference curves per platform profile (tools/scenario/physics, #275); control_reachable (#472) reports the items of a
# Menu opened by its data when the arrow keys are left out, passes with them, and reports a knownReach entry that excuses nothing;
# every record kind that records.tsv marks as sent by the platform is taken by the core, not refused (#959);
# hover_expected (#870) fails on changed copies of catalogs/hover.tsv in every way a row can be wrong;
# motion_expected (#1501) passes planted animations that are right and fails each planted fault with its message; twins (#999) fails on pages whose
# copies differ; a runner built before a catalog changed is refused, and a scenario that would run in no matrix entry fails.
# the check of every setting (settings.mjs, #1158) fails on a setting that nothing reads and on a word drawn as another;
# rest (#1089) fails on a clock that tools/scenario/rest.tsv does not list, on a wake-up that is left and on a run it could not judge.
# The steps run side by side (beside.sh, which says how), each in a process and a folder of its own, $work: a step reads no file of another. What needs
# the result of something before it stands in the same step. A new step is a function step_NAME here and its name in the list of
# beside_test.sh, and nothing else; one that takes long belongs into `long`. `self_test.sh --step NAME` plays one alone.
# RUNNER as for run.sh; RING_CHECK the ring_check binary (default: built here); SELF_TEST_BESIDE and SELF_TEST_WITHIN: see beside.sh.
set -euo pipefail
root="$(cd "$(dirname "$0")/../../.." && pwd)"
work="${OUT:-$root/buck-out/scenarios}/self_test"
texts="$root/tools/scenario/tests/expect/a11y_texts.jsonl"
low="$root/tools/scenario/tests/ring/low_contrast.jsonl"
long=(both contrast_rows ux explore_tools explore_hooks)
built() { # built TARGET: the binary, built here
  "${BUCK2:-gate/tools/buck2}" build --config-file "$root/.github/ci/local.buckconfig" --show-full-output \
    --target-platforms toolchains//:linux_release "$1" 2> /dev/null | awk '{print $2}'
}
prepare() { # before the first step, for all of them
  RUNNER="${RUNNER:-$(built //tools/scenario:runner)}" && [ -x "$RUNNER" ] || stop "the runner does not build"
  RING_CHECK="${RING_CHECK:-$(built //tools/scenario:ring_check)}" && [ -x "$RING_CHECK" ] || stop "ring_check does not build"
  export RUNNER RING_CHECK
}
broken() { # broken REASON: the step is red, with what its last command said
  echo "self_test: $1" >&2
  [ -e "$report" ] || report="$(find "$work" -maxdepth 1 -name '*.report' -printf '%T@ %p\n' | sort -n | tail -n 1 | cut -d ' ' -f 2-)"
  [ -z "$report" ] || cat "$report" >&2
  exit 1
}
unlisted() { # the low-contrast ring case without the entry that excuses it
  sed -e 's/, "known": \["text_contrast:label#493"\]//' "$low"
}
step_wrong_scenario() {
  mkdir -p "$work/case/goldens"
  sed -e 's/"name": "pay", "surfaceId"/"name": "refund", "surfaceId"/' "$root/scenarios/basic/button.jsonl" > "$work/case/wrong.jsonl"
  for theme in ant-light-comfortable ant-dark-comfortable material-light-comfortable material-dark-comfortable; do
    cp "$root/scenarios/basic/goldens/button.pressed.$theme.png" "$work/case/goldens/wrong.variants.$theme.png"
    cp "$root/scenarios/basic/goldens/button.pressed.$theme.png" "$work/case/goldens/wrong.pressed.$theme.png"
    cp "$root/scenarios/basic/goldens/button.focused.$theme.png" "$work/case/goldens/wrong.focused.$theme.png"
  done
  for family in ant-comfortable material-comfortable; do
    cp "$root/scenarios/basic/goldens/button.pressed.$family.list" "$work/case/goldens/wrong.variants.$family.list"
    cp "$root/scenarios/basic/goldens/button.pressed.$family.list" "$work/case/goldens/wrong.pressed.$family.list"
    cp "$root/scenarios/basic/goldens/button.focused.$family.list" "$work/case/goldens/wrong.focused.$family.list"
  done
  code=0
  OUT="$work/out" "$root/tools/scenario/run.sh" "$work/case/wrong.jsonl" > "$work/report" || code=$?
  [ "$code" = 1 ] || broken "the wrong scenario exited $code, not 1"
  grep -q 'display list differs at record 1:' "$work/report" || broken "no first differing record"
  grep -Eq '    expected: 1 0 0 [0-9]+ 80 515 0 ""' "$work/report" || broken "no expected record"
  grep -Eq '    actual:   1 0 0 [0-9]+ 80 3 0 ""' "$work/report" || broken "no actual record"
  grep -q 'wrong.variants.ant-dark-comfortable.{expected,actual,diff}.png' "$work/report" || broken "no image paths"
  for image in expected actual diff; do
    [ -s "$work/out/case/wrong/ant-dark-comfortable/wrong.variants.ant-dark-comfortable.$image.png" ] || broken "no $image image"
  done
  grep -q 'actions: expected \[{"name":"refund"' "$work/report" || broken "no expected action"
  grep -q 'got \[{"name":"pay"' "$work/report" || broken "no actual action"
}
step_platform_kinds() {
  mkdir -p "$work/case"
  kinds="$work/case/platform_kinds.jsonl"
  head -n 4 "$root/scenarios/basic/a11y_step.jsonl" > "$kinds"
  awk -F '\t' '$1 == "kind" && $4 == "platform" { print "{\"record\": \"" $2 "\"}" }' "$root/records/records.tsv" >> "$kinds"
  grep -q '"a11y_action"' "$kinds" || broken "no platform kind found in records.tsv"
  echo '{"expect": {}}' >> "$kinds"
  OUT="$work/kinds" "$root/tools/scenario/run.sh" "$kinds" > "$work/report" || broken "the core refuses a record that a platform sends"
}
step_one_list_two_themes() {
  node --input-type=module -e '
  import assert from "node:assert";
  const { keptList } = await import(process.argv[1]);
  const written = new Map();
  assert.equal(keptList(written, "g/a.list", "ant-light", "1 box 0\n"), null);
  assert.equal(keptList(written, "g/a.list", "ant-dark", "1 box 0\n"), null);
  assert.match(keptList(written, "g/a.list", "ant-dark", "1 box 10\n"), /ant-dark draws other parts than ant-light.*a\.list: record 1:/s);
  ' "$root/tools/scenario/js/check.mjs" > "$work/report" 2>&1 || broken "UPDATE=1 lets two themes write other parts into one list"
}
step_invariants() {
  cases="$root/tools/scenario/tests/invariants"
  code=0
  OUT="$work/invariants" "$root/tools/scenario/run.sh" "$cases"/*.jsonl > "$work/invariants.report" || code=$?
  report="$work/invariants.report"
  [ "$code" = 1 ] || broken "the invariant cases exited $code, not 1"
  grep -q '^ok   tools/scenario/tests/invariants/known_listed.jsonl' "$report" || broken "a listed known violation fails"
  grep -q 'unnamed_button \[ant-light-comfortable\] frame 1 (after line 5): accessible_name: close: button without an accessible name; see .*/invariant-1.png' \
    "$report" || broken "an unlisted violation passes, or its report lacks the frame, line, rule, instance or image"
  grep -q 'unnamed_tablist \[ant-light-comfortable\] frame 1 (after line 5): accessible_name: tabs: tablist without an accessible name' \
    "$report" || broken "a focus stop without a name passes accessible_name"
  grep -q 'unnamed_dialog \[ant-light-comfortable\] frame 2 (after line 6): accessible_name: ask: dialog without an accessible name' \
    "$report" || broken "a dialog without a name passes accessible_name"
  grep -q 'unnamed_dialog .* frame 1 ' "$report" && broken "a dialog with a title fails"
  [ -s "$work/invariants/invariants/unnamed_button/ant-light-comfortable/invariant-1.png" ] || broken "no image of the failing frame"
  grep -q 'known_stale: fixed: remove accessible_name:close#1 from known' "$report" || broken "a stale known entry passes"
  grep -q 'unnamed_select_all \[ant-light-comfortable\] frame 1 (after line 6): accessible_name: root: checkbox without an accessible name' \
    "$report" || broken "a DataGrid's header box without selectAllLabel (an a11y row entry) passes accessible_name"
  grep -q 'focus_offscreen \[ant-light-comfortable\] frame 5 (after line 10): focus_visible_after_move: four: focused node is off the viewport' \
    "$report" || broken "Tab onto a node off the viewport passes"
  grep -q '^ok   tools/scenario/tests/invariants/caret_reflow.jsonl' "$report" \
    || broken "one_line judges the caret against the viewport after a scroll or a reflow that no input to the field caused"
  grep -q 'settles_long_wake \[ant-light-comfortable\] frame 5 (after line 10): settles: (no component): still animating 5 s after the last input' "$report" \
    || broken "a wake-up that changes the screen passes settles"
  grep -q 'settles_clock_and_toast \[ant-light-comfortable\] frame .*: settles:' "$report" \
    || broken "a running clock hides a Toast that closes a few seconds later"
  grep -q 'settles_clock_widens \[ant-light-comfortable\] frame .*: settles:' "$report" \
    || broken "a clock whose figure moves its neighbour passes settles"
  grep -q 'settles_clock_widens \[ant-light-comfortable\]: rest: it does not come to rest: 10 calls of the core' "$report" \
    || broken "a scenario that goes on by itself and is not listed in rest.tsv passes rest"
  grep -q 'item_without_id (after line 6): item_identity: runs: its items have no identity' "$report" \
    || broken "a List over data without ids passes item_identity"
  grep -q 'item_identity: grid: its items have no identity' "$report" \
    || broken "a DataGrid over bound rows without ids passes item_identity"
  ! grep -q 'item_identity: root:' "$report" || broken "item_identity judges a switch of one {} as a list"
  grep -q "^rest: judged $(ls "$cases"/*.jsonl | wc -l) scenarios" "$report" || broken "rest does not say that it judged every scenario of the run"
}
step_running_clock() {
  OUT="$work/clock" "$root/tools/scenario/run.sh" "$root/scenarios/demo/run_status_stop.jsonl" > "$work/clock.report" \
    || broken "a scenario with input and a running Elapsed clock fails settles"
  grep -q '^ok   scenarios/demo/run_status_stop.jsonl' "$work/clock.report" \
    || broken "the clock and Stop scenario does not pass"
}
step_not_shown() {
  mkdir -p "$work/shown"
  over="$root/scenarios/basic/not_shown_stream.jsonl"
  sed -e 's/"notShown":true//' "$over" > "$work/shown/not_expected.jsonl"
  sed -e 's/{"path":"\/cells"/{"path":"\/none"/' "$over" > "$work/shown/not_there.jsonl"
  code=0
  OUT="$work/shown_out" "$root/tools/scenario/run.sh" "$work"/shown/*.jsonl > "$work/shown.report" || code=$?
  report="$work/shown.report"
  [ "$code" = 1 ] || broken "the notShown cases exited $code, not 1"
  grep -q 'not_expected .*: notShown: the line "Some content is not shown" is shown' "$report" || broken "a page that says something is missing passes a check that does not expect it"
  grep -q 'not_there .*: notShown: the line "Some content is not shown" is missing' "$report" || broken "a page without the line passes notShown"
}
step_not_sent() {
  mkdir -p "$work/sent"
  over="$root/scenarios/basic/form_too_much_text.jsonl"
  sed -e 's/"notSent": true, //; s/"golden": "told", //' "$over" > "$work/sent/not_expected.jsonl"
  sed -e 's/{"tap": "send"}/{"tap": "text1"}/; s/"golden": "told", //' "$over" > "$work/sent/not_there.jsonl"
  code=0
  OUT="$work/sent_out" "$root/tools/scenario/run.sh" "$work"/sent/*.jsonl > "$work/sent.report" || code=$?
  report="$work/sent.report"
  [ "$code" = 1 ] || broken "the notSent cases exited $code, not 1"
  grep -q 'not_expected .*: notSent: the line "Not sent: too much text" is shown' "$report" || broken "a page that says it did not send passes a check that does not expect it"
  grep -q 'not_there .*: notSent: the line "Not sent: too much text" is missing' "$report" || broken "a page without the line passes notSent"
}
step_page_changed() {
  mkdir -p "$work/changed"
  over="$root/scenarios/basic/changed_enter.jsonl"
  sed -e 's/"pageChanged": true//; s/\[\], }/[]}/' "$over" > "$work/changed/not_expected.jsonl"
  sed -e 's/0\/sum", "value": 99/0\/none", "value": 99/' "$over" > "$work/changed/not_there.jsonl"
  code=0
  OUT="$work/changed_out" "$root/tools/scenario/run.sh" "$work"/changed/*.jsonl > "$work/changed.report" || code=$?
  report="$work/changed.report"
  [ "$code" = 1 ] || broken "the pageChanged cases exited $code, not 1"
  grep -q 'not_expected .*: pageChanged: the line "Not sent: the page has just changed" is shown' "$report" || broken "a page that says it changed passes a check that does not expect it"
  grep -q 'not_there .*: pageChanged: the line "Not sent: the page has just changed" is missing' "$report" || broken "a page without the line passes pageChanged"
}
step_refused_messages() {
  mkdir -p "$work/messages"
  plain="$work/messages/stale.jsonl"
  reason='/components/1/value: field_filled (TextField): "value" is an object; a string or {"@path"}'
  listed=${reason//\"/\\\\\"}
  sed -e 's/^{"expect".*/{"expect": {}}/' "$root/tools/scenario/tests/expect/a11y_texts.jsonl" > "$plain"
  sed -e 's|"value": {"@path": "/filled"}|"value": {"path": "/filled"}|' "$plain" > "$work/messages/refused.jsonl"
  sed -e "1s|\"title\"|\"refusedMessages\": [\"$listed\"], \"title\"|" "$work/messages/refused.jsonl" > "$work/messages/listed.jsonl"
  sed -e "1s|\"title\"|\"refusedMessages\": [\"$listed\"], \"title\"|" "$plain" > "$work/messages/unused.jsonl"
  code=0
  OUT="$work/messages/out" "$root/tools/scenario/run.sh" "$work/messages"/*.jsonl > "$work/messages.report" || code=$?
  report="$work/messages.report"
  [ "$code" = 1 ] || broken "the scenarios with a refused message exited $code, not 1"
  grep -q "  refused: line [0-9]*: the browser refuses this message: $reason" "$report" || broken "a message the browser refuses plays, or its report lacks the line or the reason"
  grep -q "^ok   .*/listed.jsonl" "$report" || broken "a refusal the header lists fails"
  grep -q "  unused: refusedMessages: no message is refused with \"$reason\"" "$report" || broken "a listed refusal that does not occur passes"
}
step_unknown_keys() {
  mkdir -p "$work/keys"
  sed -e '1s/"title"/"knownTwin": [], "title"/' "$texts" > "$work/keys/header.jsonl"
  sed -e 's/{"expect": {/{"expect": {"scroll": {"notes": 80}, /' "$texts" > "$work/keys/expect.jsonl"
  sed -e 's/"name": "Filled", "value"/"label": "Filled", "value"/' "$texts" > "$work/keys/a11y.jsonl"
  printf '%s\n' '{"pointer": ["dwon", 1, 1]}' '{"expect": {}}' > "$work/keys/phase.jsonl"
  printf '%s\n' '{"key": ["a", "shfit"]}' '{"expect": {}}' > "$work/keys/modifier.jsonl"
  printf '%s\n' '{"preferences": {"scheme": "drak"}}' '{"expect": {}}' > "$work/keys/scheme.jsonl"
  printf '%s\n' '{"preferences": {"textscale": 150}}' '{"expect": {}}' > "$work/keys/preference.jsonl"
  printf '%s\n' '{"viewport": [100, 100]}' > "$work/keys/none.jsonl"
  printf '%s\n' '{"viewport": [100, 100]}' '{"expect": {}}' '{"key": "Tab"}' > "$work/keys/after.jsonl"
  printf '%s\n' '{"viewport": [100, 100]}' '{"expect": {"golden": "empty"}}' > "$work/keys/blank.jsonl"
  printf '%s\n' '{"hover": [9, 9], "key": "Tab"}' '{"expect": {}}' > "$work/keys/second.jsonl"
  grep -v '^{"expect"\|^{"tap"\|^{"key"\|^{"pointer"' "$root/scenarios/basic/states.jsonl" > "$work/keys/missed.jsonl"
  printf '%s\n' '{"expect": {"golden": "rest"}}' '{"hover": [17, 336]}' '{"expect": {"golden": "slider-hover"}}' >> "$work/keys/missed.jsonl"
  word() { echo '{"version": "1.0", "updateComponents": {"surfaceId": "main", "components": [{"id": "root", "component": "Text", "text": "'"$1"'"}]}}'; }
  printf '%s\n' "$(word one)" '{"frame": 1766000000000}' "$(word two)" '{"pointer": ["down", 9, 9]}' '{"expect": {}}' > "$work/keys/unseen.jsonl"
  printf '%s\n' "$(word one)" '{"expect": {}}' "$(word two)" '{"frame": 1766000001000, "time": 1000000}' '{"pointer": ["down", 9, 9], "time": 1100000}' '{"expect": {}}' > "$work/keys/late.jsonl"
  printf '%s\n' '{"expect": {"a11yRows": {"notes": {"counts": 9}}}}' > "$work/keys/rows.jsonl"
  printf '%s\n' '{"expect": {"a11yRows": {"notes": {"entries": [{"row": 0, "selected": true}]}}}}' > "$work/keys/row.jsonl"
  code=0
  OUT="$work/keys/out" "$root/tools/scenario/run.sh" "$work/keys"/*.jsonl > "$work/keys.report" || code=$?
  report="$work/keys.report"
  [ "$code" = 1 ] || broken "the scenarios with an unknown key exited $code, not 1"
  for unknown in 'header.jsonl: line 1: scenario: unknown key knownTwin,' 'expect.jsonl: line [0-9]*: expect: unknown key scroll,' \
    'a11y.jsonl: line [0-9]*: expect a11y field_filled: unknown key label,' 'rows.jsonl: line 1: expect a11yRows notes: unknown key counts,' \
    'row.jsonl: line 1: expect a11yRows notes entry: unknown key selected,' 'phase.jsonl: line 1: unknown pointer dwon' \
    'modifier.jsonl: line 1: unknown modifier shfit' 'scheme.jsonl: line 1: unknown scheme drak' 'preference.jsonl: line 1: preferences: unknown key textscale,' \
    'none: it has no expect line' 'after: line 3: nothing checks what comes after the last expect' 'blank \[.*golden empty: the page is blank' \
    'second: line 1: hover: nothing reads key beside it' 'missed: line [0-9]*: golden slider-hover is the picture of rest before it' \
    'unseen: line 4: the page that line 3 replaces was never handed over' \
    'late: line 5: a browser draws line 3 1000 ms before the runner does'; do
    grep -q "^  $unknown" "$report" || broken "a scenario that checks less than it says passes, or its report lacks the reason: $unknown"
  done
}
step_a11y_texts() {
  OUT="$work/expect" "$root/tools/scenario/run.sh" "$texts" > "$work/expect.report" || { report="$work/expect.report"; broken "expect a11y fails a node's right name, value or description"; }
  mkdir -p "$work/expect/case"
  node -e 'const fs = require("fs"); const [from, to] = process.argv.slice(1); const lines = fs.readFileSync(from, "utf8").trim().split("\n").map((line) => JSON.parse(line));
    for (const key of ["name", "value", "description"]) {
      const wrong = lines.map((line) => (line.expect ? { expect: { a11y: { field_filled: { [key]: "Wrong" } } } } : line));
      fs.writeFileSync(`${to}/a11y_wrong_${key}.jsonl`, wrong.map((line) => JSON.stringify(line)).join("\n") + "\n");
    }' "$texts" "$work/expect/case"
  code=0
  OUT="$work/expect/out" "$root/tools/scenario/run.sh" "$work/expect/case"/*.jsonl > "$work/expect_wrong.report" || code=$?
  report="$work/expect_wrong.report"
  [ "$code" = 1 ] || broken "the wrong a11y texts exited $code, not 1"
  grep -q 'a11y field_filled: name "Filled", expected "Wrong"' "$report" && grep -q 'a11y field_filled: value "Filled text", expected "Wrong"' "$report" \
    && grep -q 'a11y field_filled: description "Printed on the receipt", expected "Wrong"' "$report" || broken "expect a11y passes a wrong name, value or description"
}
step_cadence() {
  code=0
  OUT="$work/variants" RELATIONS=cadence "$root/tools/scenario/variants.sh" "$root/tools/scenario/tests/variants/cadence_dependent.jsonl" \
    "$root/tools/scenario/tests/variants/cadence_scrolled.jsonl" \
    "$root/tools/scenario/tests/variants/opted_out.jsonl" > "$work/variants.report" || code=$?
  report="$work/variants.report"
  [ "$code" = 1 ] || broken "the cadence-dependent scenario exited $code, not 1"
  grep -q 'cadence_dependent cadence expect #0 (line 9): input and checks differ: action 0: {.*"row":"e".*} against {.*"row":"b".*}' "$report" \
    || broken "the cadence relation holds on a cadence-dependent scenario, or its report lacks the variants and the first difference"
  grep -q 'cadence_scrolled cadence expect #0 (line 6): input and checks differ: target 0: 1 [0-9]* 0 -[0-9]* ' "$report" \
    || broken "the cadence relation does not see that a List was scrolled in one variant only"
  grep -q "^ok   tools/scenario/tests/variants/opted_out.jsonl (opted out: cadence.checks: opt-out fixture" "$report" || broken "an opt-out is not listed"
}
step_text_scale() {
  code=0
  OUT="$work/variants" RELATIONS=textScale "$root/tools/scenario/variants.sh" "$root/tools/scenario/tests/variants/text_scale_cut.jsonl" \
    > "$work/text_scale.report" || code=$?
  report="$work/text_scale.report"
  [ "$code" = 1 ] || broken "the field cut at large text exited $code, not 1"
  grep -q 'text_scale_cut \[textScale 200\] frame 1 (after line 5): target_reachable: name: partly outside the viewport' "$report" \
    || broken "a field cut by the viewport at 200 % text keeps the text scale relation"
  ! grep -q 'textScale 100\]' "$report" || broken "the field fails at 100 % text, where it fits"
}
step_opening() {
  code=0
  OUT="$work/variants" RELATIONS=opening "$root/tools/scenario/variants.sh" "$root"/tools/scenario/tests/variants/opening_*.jsonl > "$work/opening.report" || code=$?
  report="$work/opening.report"
  [ "$code" = 1 ] || broken "the screens that open badly exited $code, not 1"
  grep -q 'opening_side opening: second is cut at the side when the screen opens' "$report" || broken "a Button cut at the side keeps the opening relation"
  grep -q 'opening_full \[opening high\].*nothing_refused' "$report" || broken "a screen whose text the frame refuses keeps the opening relation"
  grep -q 'fixed: remove target_reachable:first#894 from knownAtOpening' "$report" || broken "an entry in knownAtOpening that excuses nothing is not reported"
  grep -q 'opening_stale opening: fixed: remove first from cutAtOpening' "$report" || broken "an entry in cutAtOpening that excuses nothing is not reported"
  grep -q 'opening_unsaid.*cutAtOpening second: say why it may open cut' "$report" || broken "an entry in cutAtOpening without a reason is not reported"
}
step_session() {
  OUT="$work/native" "$root/tools/scenario/run.sh" "$root/scenarios/demo/till.jsonl" > "$work/native.report" || broken "the till scenario fails"
  { cat "$work/native/demo/till/ant-light-comfortable/replay.log"; printf '{"version":"self-test","screen":"till","matrix":"ant-light-comfortable","device":"desktop"}'; } \
    > "$work/till.bin"
  report="$work/convert.report"
  OUT="$work/convert" node "$root/tools/scenario/js/from_replay.mjs" "$work/till.bin" > "$work/till.jsonl" 2> "$report" \
    || broken "a session of the till scenario does not convert to a scenario with the same digests"
  grep -q "frames replay with the session's digests" "$report" || broken "the conversion does not say the digests hold"
  node -e 'const fs = require("fs"); const [from, to] = process.argv.slice(1); const known = JSON.parse(fs.readFileSync(from, "utf8").split("\n")[0]).scenario.known;
    const lines = fs.readFileSync(to, "utf8").split("\n"); const head = JSON.parse(lines[0]); head.scenario.known = known; lines[0] = JSON.stringify(head);
    fs.writeFileSync(to, lines.join("\n"));' "$root/scenarios/demo/till.jsonl" "$work/till.jsonl"
  report="$work/replayed.report"
  OUT="$work/replayed" "$root/tools/scenario/run.sh" "$work/till.jsonl" > "$report" || broken "the scenario made from the session fails"
  node "$root/tools/scenario/tests/flip_frame.mjs" "$work/till.bin" 3 > "$work/flipped.bin"
  code=0
  OUT="$work/convert" node "$root/tools/scenario/js/from_replay.mjs" "$work/flipped.bin" > /dev/null 2> "$work/flipped.report" || code=$?
  report="$work/flipped.report"
  [ "$code" = 3 ] || broken "a session with a wrong frame digest exited $code, not 3"
  grep -q 'replay gap at frame 4 (line [0-9]*): digest [0-9a-f]*, the session [0-9a-f]*' "$report" || broken "the replay gap does not name the first differing frame"
  OUT="$work/session" node "$root/tools/scenario/js/ring_check.mjs" "$work/till.bin" "$root/scenarios/demo/till.jsonl" 2> "$work/session.report" \
    || broken "ring_check does not replay a saved session (the ring, then its JSON) with the session's digests and no finding"
  grep -q '^ring_check: 16 frames, 0 differ, 0 invariant findings' "$work/session.report" || broken "ring_check does not stop at the ring's entry count"
}
step_ring_many() {
  report="$work/many.report"
  OUT="$work/many" "$root/tools/scenario/run.sh" "$root/tools/scenario/tests/ring/motion_many.jsonl" > "$report" 2>&1 \
    || broken "more boxes on their way than a snapshot carries: the replay from it, or past it, draws something else (#1501)"
}
step_ring_secret() {
  case="$root/scenarios/basic/textfield_obscured_undo.jsonl"
  report="$work/secret.report"
  OUT="$work/secret" "$root/tools/scenario/run.sh" "$case" > "$report" || broken "the obscured field's scenario fails"
  { cat "$work/secret/basic/textfield_obscured_undo/ant-light-comfortable/replay.log"; printf '{"version":"self-test","matrix":"ant-light-comfortable","device":"desktop"}'; } > "$work/secret.bin"
  OUT="$work/secret_convert" node "$root/tools/scenario/js/from_replay.mjs" "$work/secret.bin" --messages "$case" > "$work/secret.jsonl" 2> "$report" \
    || broken "dots of stand-ins do not draw what the dots of the letters drew (#1072)"
  grep -q 'from frame [0-9]* on stand-ins are played' "$report" || broken "the conversion does not say from where the letters are stand-ins (#1072)"
  ! grep -q '"type":"y"' "$work/secret.jsonl" || broken "a letter typed into an obscured field is in the recording (#1072)"
  grep -q '"type":"b"' "$work/secret.jsonl" || broken "a letter typed into an ordinary field is not in the recording as it was typed (#1072)"
}
step_ring_late_regex() {
  case="$root/tools/scenario/tests/ring/late_regex.jsonl"
  report="$work/late_regex.report"
  OUT="$work/late_regex" "$root/tools/scenario/run.sh" "$case" > "$report" || broken "the regular expressions do not come in the middle of a scenario"
  { cat "$work/late_regex/ring/late_regex/ant-light-comfortable/replay.log"; printf '{"version":"self-test","matrix":"ant-light-comfortable","device":"desktop"}'; } > "$work/late_regex.bin"
  OUT="$work/late_regex_convert" node "$root/tools/scenario/js/from_replay.mjs" "$work/late_regex.bin" --messages "$case" > "$work/late_regex.jsonl" 2> "$report" \
    || broken "a session in which the regular expressions come late does not convert to a scenario with the same digests"
}
step_ring_cadence() {
  mkdir -p "$work/ring"
  case="$root/tools/scenario/tests/ring/browser_cadence.jsonl"
  OUT="$work/batched" "$root/tools/scenario/run.sh" "$case" > "$work/batched.report" || broken "the ring case fails natively at its own cadence"
  sed -e 's/, "cadence": "checks"//' "$case" > "$work/ring/drawn.jsonl"
  code=0
  OUT="$work/drawn" "$root/tools/scenario/run.sh" "$work/ring/drawn.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] || broken "the ring case drawn between its keys exited $code, not 1"
  code=0
  OUT="$work/check" node "$root/tools/scenario/js/ring_check.mjs" "$work/drawn/ring/drawn/ant-light-comfortable/replay.log" "$case" \
    --native "$work/batched/ring/browser_cadence/ant-light-comfortable" > "$work/check.report" 2>&1 || code=$?
  report="$work/check.report"
  [ "$code" = 1 ] || broken "a ring whose extra frame shows a violation exited $code, not 1"
  grep -q '^browser frame 5 (after {"key":"Tab"} at [0-9]* µs): focus_visible_after_move: four: focused node is off the viewport (only at browser cadence)' \
    "$report" || broken "ring_check does not name the browser frame, the input before it, the rule and that only the browser's cadence shows it"
}
step_low_contrast() {
  OUT="$work/low" "$root/tools/scenario/run.sh" "$low" > "$report" 2>&1 || broken "the low-contrast ring case fails natively with its known entry"
  low_ring="$work/low/ring/low_contrast/ant-light-comfortable/replay.log"
  OUT="$work/low_known" node "$root/tools/scenario/js/ring_check.mjs" "$low_ring" "$low" > "$work/low_known.report" 2>&1 \
    || broken "ring_check fails a ring whose low-contrast text the scenario lists in known"
  unlisted > "$work/low.jsonl"
  code=0
  OUT="$work/low_check" node "$root/tools/scenario/js/ring_check.mjs" "$low_ring" "$work/low.jsonl" > "$work/low.report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'text_contrast: label: caption text at [0-9.]*:1' "$work/low.report" \
    || broken "ring_check does not run text_contrast on the browser's frames (exit $code)"
}
step_tall_frame() {
  mkdir -p "$work/tall"
  unlisted > "$work/low.jsonl"
  sed -e 's/\[360, 400\]/[1280, 2400, 3]/' -e 's/"children": \["save"\]/"justify": "end", "children": ["save"]/' -e 's/{"expect": {}}/{"expect": {"golden": "end"}}/' \
    "$work/low.jsonl" > "$work/tall/tall.jsonl"
  sed -e 's/\[1280, 2400, 3\]/[1281, 400, 3]/' "$work/tall/tall.jsonl" > "$work/tall/wide.jsonl"
  code=0
  report="$work/tall.report"
  OUT="$work/tall_out" "$root/tools/scenario/run.sh" "$work/tall/tall.jsonl" "$work/tall/wide.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'tall .*text_contrast: label: caption text at [0-9.]*:1' "$report" || broken "a low-contrast text far down a tall frame is not found"
  ! grep -q 'tall .*the runner stopped' "$report" || broken "the runner stops at a tall frame"
  grep -q 'of 3843 x 1200 pixels: it must have pixels and be at most 3840 wide' "$report" || broken "a frame that is too wide does not say so"
  grep -q 'wide .*contrast_unchecked: label: 1 texts' "$report" || broken "the contrast check skips a frame that is too wide without a word"
}
step_bands() {
  banded=()
  for name in basic/card basic/modal_scrolled basic/image_loaded packages/chart_donut_320 packages/chart_kinds packages/log; do
    banded+=("$root/scenarios/$name.jsonl")
  done
  for rows in 1 7 64; do
    code=0
    JUI_BAND_ROWS="$rows" OUT="$work/band_$rows" "$root/tools/scenario/run.sh" "${banded[@]}" > "$work/band_$rows.report" 2>&1 || code=$?
    report="$work/band_$rows.report"
    [ "$code" -le 1 ] && grep -q "^scenarios: [0-9]* of ${#banded[@]} passed" "$report" || broken "the pictures in bands of $rows rows are not all drawn (exit $code)"
    ! grep -q 'image differs\|no picture' "$work/band_$rows.report" || broken "a picture drawn in bands of $rows rows differs from its golden"
  done
}
step_contrast_rows() {
  unlisted > "$work/low.jsonl"
  sed -e 's/"children": \["save"\]}/"children": ["above", "save"]}, {"id": "above", "component": "Text", "text": "Above"}/' "$work/low.jsonl" > "$work/edge.jsonl"
  for rows in $(seq 24 72); do
    code=0
    JUI_CONTRAST_ROWS="$rows" OUT="$work/edge" "$root/tools/scenario/run.sh" "$work/edge.jsonl" > "$work/edge.report" || code=$?
    [ "$code" = 1 ] && grep -q 'text_contrast: label: caption text at [0-9.]*:1' "$work/edge.report" && ! grep -q contrast_unchecked "$work/edge.report" \
      || broken "with bands of $rows rows the contrast check misses the low-contrast text"
  done
}
step_sdk_tables() {
  node --input-type=module -e "
  import { readFileSync } from 'node:fs';
  import { flagNames, roles } from '$root/tools/scenario/js/invariants.mjs';
  const rows = readFileSync('$root/core/sdk/sdk.tsv', 'utf8').split('\\n').map((line) => line.split('\\t'));
  const camel = (name) => name.replace(/_([a-z])/g, (all, letter) => letter.toUpperCase());
  const sdkRoles = rows.filter((row) => row[1] === 'sdk_role').map((row) => [Number(row[3]), row[2]]);
  const sdkFlags = rows.filter((row) => row[1] === 'sdk_a11y').map((row) => [Math.log2(Number(row[3])), camel(row[2])]);
  const wrong = [...sdkRoles.filter(([at, name]) => roles[at] !== name), ...sdkFlags.filter(([at, name]) => flagNames[at] !== name)];
  if (wrong.length > 0 || roles.length !== sdkRoles.length || flagNames.length !== sdkFlags.length) { console.error(JSON.stringify(wrong)); process.exit(1); }
  " || broken "invariants.mjs roles or flagNames differ from core/sdk/sdk.tsv"
}
step_touch_session() {
  fixture="$root/tools/scenario/tests/sessions/till_touch.bin"
  code=0
  OUT="$work/fixture" node "$root/tools/scenario/js/from_replay.mjs" "$fixture" > "$work/fixture.jsonl" 2> "$work/fixture.report" || code=$?
  [ "$code" = 0 ] || [ "$code" = 3 ] || broken "the touch session saved on the site does not convert (exit $code); if records changed, record it again: SAVE=$fixture site/test.sh DIR"
  grep -q '"device":"android"' "$work/fixture.jsonl" && grep -q '^{"agent":"start"}' "$work/fixture.jsonl" \
    && [ "$(grep -cE '"record":"pointer","values":{"phase":[12],"pointer":[1-9]' "$work/fixture.jsonl")" -ge 4 ] \
    || broken "the site's touch session does not become a till scenario with its touches and the session's header"
}
step_shrink() {
  node "$root/tools/scenario/tests/explore_test.mjs" "$work/shrink" > "$work/shrink.report" 2>&1 || { cat "$work/shrink.report" >&2; exit 1; }
}
step_same_seed() {
  for run in one two; do
    OUT="$work/$run" node "$root/tools/scenario/explore/explore.mjs" --start till --seed 5 --steps 25 --trace "$work/$run.trace" \
      --out "$work/$run.found" > "$report" 2>&1 || broken "the explorer stops on the till screen"
  done
  cmp -s "$work/one.trace" "$work/two.trace" || broken "the same seed and generator version give other steps"
  [ "$(wc -l < "$work/one.trace")" = 25 ] || broken "the explorer did not take 25 steps"
}
step_touch_run() {
  OUT="$work/touch" node "$root/tools/scenario/explore/explore.mjs" --start till --seed 11 --steps 25 --pointer touch --scale 3 \
    --trace "$work/touch.trace" --out "$work/touch.found" > "$report" 2>&1 || broken "the explorer stops on a touch run of the till"
  node -e 'const fs = require("fs"); const [trace, found] = process.argv.slice(1);
    const runs = fs.readFileSync(trace, "utf8").trim().split("\n").map((line) => JSON.parse(line));
    if (fs.existsSync(found)) for (const name of fs.readdirSync(found).filter((each) => each.endsWith(".jsonl"))) {
      runs.push(fs.readFileSync(`${found}/${name}`, "utf8").trim().split("\n").map((line) => JSON.parse(line)));
    }
    const mouse = (lines) => { let pressed = false; return lines.some((line) => { const phase = line.pointer?.[0]; pressed = phase === "down" || (phase !== "up" && pressed);
      return line.hover || line.scroll || (phase === "move" && !pressed) || (line.pointer ?? []).some((word) => word === "right" || word === "shift"); }); };
    const bad = runs.filter(mouse);
    if (bad.length) { console.error(JSON.stringify(bad[0])); process.exit(1); }' "$work/touch.trace" "$work/touch.found" \
    || broken "a touch run generated or kept a button-less pointer move, a wheel, a right click or a Shift+tap"
}
step_stepping() {
  node "$root/tools/scenario/tests/step_test.mjs" "$work/step" "$root/scenarios/found/one_line-textfield-2.jsonl" \
    "$root/scenarios/demo/till.jsonl" > "$work/step.report" 2>&1 || { cat "$work/step.report" >&2; broken "the runner's stepping mode differs from batch mode"; }
}
step_ux() {
  node "$root/tools/scenario/tests/ux_test.mjs" "$work/ux" > "$work/ux.report" 2>&1 \
    || { cat "$work/ux.report" >&2; broken "the LLM explorer's tool surface (ux.mjs) lost a fact, a replay check or a refusal"; }
}
step_reach() {
  fixture="$root/tools/scenario/tests/reach/menu.jsonl"
  code=0
  OUT="$work/tabs" node "$root/tools/scenario/explore/reach.mjs" --themes ant --densities comfortable --scales 100 --arrows off "$fixture" \
    > "$work/tabs.report" || code=$?
  [ "$code" = 1 ] && grep -q 'control_reachable: m_split: no Tab, Shift+Tab or arrow key reaches it (every entry)' "$work/tabs.report" \
    || broken "control_reachable does not report a Menu's items that only the arrow keys reach when the arrows are left out (exit $code)"
  code=0
  JUI_STALE=red OUT="$work/whole" node "$root/tools/scenario/explore/reach.mjs" "$fixture" > "$work/whole.report" || code=$?
  [ "$code" = 1 ] && grep -q 'fixed: remove control_reachable:go#472 from knownReach' "$work/whole.report" \
    && ! grep -q 'm_split' "$work/whole.report" || broken "control_reachable misses the arrow keys or a stale knownReach entry (exit $code)"
}
step_hover() {
  node "$root/tools/scenario/tests/hover_test.mjs" "$work/hover" > "$report" 2>&1 \
    || broken "hover_expected passes a wrong row of catalogs/hover.tsv, or fails it without its message"
}
step_motion() {
  node "$root/tools/scenario/tests/motion_test.mjs" "$work/motion" > "$report" 2>&1 \
    || broken "motion_expected passes a planted fault or a wrong row of catalogs/motion.tsv, or fails it without its message"
}
step_turn() {
  node "$root/tools/scenario/tests/turn_test.mjs" "$work/turn" > "$report" 2>&1 \
    || broken "turned_back passes a way cut off, or fails a Toast whose time runs out"
}
step_smooth() {
  node "$root/tools/scenario/tests/smooth_test.mjs" "$work/smooth" > "$report" 2>&1 \
    || broken "nothing_jumps passes a jump, calls a scroll one, or reads tools/scenario/smooth_known.tsv wrongly"
}
step_gestures() {
  node "$root/tools/scenario/tests/gestures_test.mjs" "$work/gestures" > "$report" 2>&1 \
    || broken "gesture_kept passes a wrong row of tools/scenario/gestures.tsv, or fails it without its message"
}
step_large() {
  node "$root/tools/scenario/tests/large_test.mjs" > "$report" 2>&1 \
    || broken "large_text_floats passes a lost or covered text, or fails a whole one"
}
step_swipe() {
  code=0
  OUT="$work/swipe" node "$root/tools/scenario/explore/swipe.mjs" --pointer mouse "$root/scenarios/basic/touch_field.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'touch_field.jsonl: swipe_scrolls: f0: a swipe from it does not scroll; .*changes selection' "$report" \
    || broken "swipe_scrolls passes a mouse, whose drag from a text field selects its text (exit $code)"
  code=0
  OUT="$work/swipe" node "$root/tools/scenario/explore/swipe.mjs" "$root/scenarios/basic/button.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'swiped from 0 controls' "$report" || broken "swipe_scrolls passes when no page scrolls (exit $code)"
  JUI_SLIDE_STAYS=1 OUT="$work/swipe" node "$root/tools/scenario/explore/swipe.mjs" "$root/scenarios/packages/keypad_cut.jsonl" > "$report" 2>&1 || true
  grep -qE 'known #1622|pad: .*presses the part where it began' "$report" || broken "swipe_scrolls passes a slide that presses the key where it began"
}
step_cut() {
  code=0
  JUI_CUT_STILL=1 OUT="$work/cut" node "$root/tools/scenario/explore/cut.mjs" "$root/scenarios/packages/log_sideways.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'log_sideways.jsonl: cut_reads: out (LogView): .* stays cut at 360 px' "$report" \
    || broken "cut_reads passes a line that nothing moves (exit $code)"
}
step_finger() {
  # one broken example per kind: a finger that does not move, over rows and over columns, and other keys in place of Page Down (and Page Up)
  finger() {
    code=0
    OUT="$work/finger" node "$root/tools/scenario/explore/finger.mjs" "$@" > "$report" 2>&1 || code=$?
    [ "$code" = 1 ]
  }
  JUI_FINGER_STILL=1 finger "$root/scenarios/basic/list.jsonl" && grep -q 'list.jsonl: finger_reaches: row: rows: ' "$report" \
    || broken "finger_reaches passes rows that a finger does not scroll (exit $code)"
  JUI_FINGER_STILL=1 finger "$root/scenarios/packages/table_scroll.jsonl" && grep -q 'table_scroll.jsonl: finger_reaches: grid: columns: ' "$report" \
    || broken "finger_reaches passes columns that a finger does not move (exit $code)"
  JUI_PAGE_KEY=Home finger "$root/scenarios/basic/list.jsonl" && grep -q 'list.jsonl: finger_reaches: row: page_down: ' "$report" \
    || broken "finger_reaches passes a list that Page Down does not scroll (exit $code)"
  JUI_PAGE_KEY=F7 finger "$root/scenarios/basic/finger_way.jsonl" && grep -q 'finger_way.jsonl: finger_reaches: level: page_down: ' "$report" \
    || broken "finger_reaches passes a Slider that does nothing at Page Down (exit $code)"
  JUI_PAGE_KEY='ArrowLeft End' finger "$root/scenarios/basic/slider_large_range.jsonl" && grep -q 'slider_large_range.jsonl: finger_reaches: s0: page_down: ' "$report" \
    || broken "finger_reaches passes a Slider at its lowest value that Page Down does not bring back there (exit $code)"
  JUI_PAGE_KEY='Home End' finger "$root/scenarios/basic/finger_way.jsonl" \
    && grep -q 'finger_way.jsonl: finger_reaches: level: page_down: .* level takes Page Down, and without the focus on it ' "$report" \
    || broken "finger_reaches passes a place that no key moves, since the Slider there takes Page Down (exit $code)"
  ! JUI_PAGE_KEY='Home End PageDown' finger "$root"/scenarios/basic/{finger_way,slider_large_range}.jsonl && [ "$code" = 0 ] \
    && grep -q ', 4 of them judged by the value that Page Down changes, ' "$report" \
    || broken "finger_reaches fails a Slider that takes the key itself, or does not count it (exit $code)"
}
step_nest() {
  code=0
  JUI_FINGER_STILL=1 OUT="$work/nest" node "$root/tools/scenario/explore/nest.mjs" "$root/scenarios/basic/touch_field.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'touch_field.jsonl: finger_leaves: f0 (TextField in List): swipes from .* the wheel goes on' "$report" \
    || broken "finger_leaves passes a finger that moves nothing (exit $code)"
}
step_over() {
  code=0
  JUI_TOAST_LOW=1 OUT="$work/over" node "$root/tools/scenario/explore/over.mjs" "$root/scenarios/packages/overlay_toast_bar.jsonl" > "$report" 2>&1 || code=$?
  [ "$code" = 1 ] && grep -q 'overlay_toast_bar.jsonl: under_a_toast: pay: toast: its middle .* lies under the Toast ' "$report" \
    || broken "under_a_toast passes a Toast that lies on the bottom buttons (exit $code)"
}
step_press() {
  node "$root/tools/scenario/tests/press_test.mjs" "$work/press" > "$report" 2>&1 \
    || broken "press.mjs passes a hold that does nothing or a control that moves under a tap, or fails it without its message"
}
step_both() {
  node "$root/tools/scenario/tests/both_test.mjs" "$work/both" > "$report" 2>&1 \
    || broken "both.mjs passes a press judged on a picture nobody saw, a glide that stops, a letter that is lost, another tab or a page that jumps, or fails it without its message"
}
step_twins() {
  node "$root/tools/scenario/tests/twins_test.mjs" "$work/twins" > "$report" 2>&1 \
    || broken "the rule twins passes a page whose second copy acts otherwise, or fails it without its message"
}
step_limits() {
  node "$root/tools/scenario/tests/limits_test.mjs" "$work/limits" > "$report" 2>&1 \
    || broken "the rule nothing_lost passes a page that loses something in silence, or a wrong line of limits.tsv"
}
step_settings() {
  node "$root/tools/scenario/tests/settings_test.mjs" "$work/settings" > "$report" 2>&1 \
    || broken "settings.mjs passes a setting that does nothing or a word read as another, or a wrong line of settings.tsv"
}
step_rules() {
  node "$root/tools/scenario/tests/rules_test.mjs" > "$report" 2>&1 || broken "rules_test: the invariants in C and their files in rules/ differ"
}
step_rest() {
  node --test "$root/tools/scenario/tests/rest_test.mjs" > "$report" 2>&1 || broken "rest_test: a verdict of the rest check (js/rest.mjs, #1089) changed"
}
step_same_look() {
  node --test "$root/tools/scenario/tests/same_look_test.mjs" > "$report" 2>&1 || broken "same_look_test: a verdict on two goldens that look the same (js/same_look.mjs, #1762) changed"
}
step_compile() {
  node "$root/tools/scenario/tests/compile_test.mjs" > "$report" 2>&1 || broken "compile_test: the compiler no longer writes the records the protocol writes"
}
step_late_change() {
  node "$root/tools/scenario/tests/late_change_test.mjs" > "$report" 2>&1 || broken "late_change_test: a press that a browser judges by another page is not refused, or a sound one is"
}
step_script() {
  node "$root/tools/scenario/tests/script_test.mjs" > "$report" 2>&1 || broken "script_test: the relation script no longer maps words only, or no longer tells another row"
}
step_stale_runner() {
  stale="$work/stale"
  mkdir -p "$stale/catalogs" "$stale/protocol/catalogs"
  ln -s "$root/records" "$root/theme" "$root/tools" "$stale/"
  ln -s "$root/protocol/catalogs/basic.c" "$stale/protocol/catalogs/basic.c"
  cp -r "$root"/catalogs/*/ "$stale/catalogs/"
  printf '\n' >> "$stale/catalogs/pos/catalog.json"
  report="$work/stale.report"
  code=0
  node "$root/tools/scenario/js/run.mjs" "$stale" "$RUNNER" "$work/stale.out" "$root/scenarios/packages/pos.jsonl" > "$report" || code=$?
  [ "$code" = 1 ] && grep -q 'built from another version of the catalog io.github.simplesoftwareorg.jui.pos.v1' "$report" \
    || broken "a runner built before a catalog changed is not refused (exit $code)"
}
step_template() {
  node "$root/tools/scenario/tests/template_test.mjs" "$RUNNER" > "$report" 2>&1 || broken "the runner's compiler writes other programs than the protocol (js/a2ui.mjs, js/template.mjs)"
}
step_catalog_examples() {
  node "$root/tools/scenario/tests/catalog_examples_test.mjs" "$RUNNER" > "$report" 2>&1 || broken "an example in a catalog's instructions is refused by the protocol"
}
step_no_matrix_entry() {
  mkdir -p "$work/case"
  sed -e '1s/"matrix": \[[^]]*\]/"matrix": ["no-such-entry"]/' "$root/scenarios/packages/pos.jsonl" > "$work/case/unmatched.jsonl"
  report="$work/unmatched.report"
  code=0
  OUT="$work/out" "$root/tools/scenario/run.sh" "$work/case/unmatched.jsonl" > "$report" || code=$?
  [ "$code" = 1 ] && grep -q 'so nothing ran' "$report" || broken "a scenario that runs in no matrix entry passes (exit $code)"
}
step_physics() {
  node "$root/tools/scenario/physics/physics.mjs" "$work/physics" > "$report" 2>&1 \
    || broken "the scroll physics left their reference curves or a known entry is stale (tools/scenario/physics, docs/scenarios.md)"
}
step_explore_tools_test() {
  "$root/tools/scenario/tests/explore_tools_test.sh" > "$work/explore_tools_test.report" 2>&1 \
    || { cat "$work/explore_tools_test.report" >&2; exit 1; }
}
step_explore_tools() {
  OUT="$work/explore_tests" "$root/tools/scenario/tests/explore_tools.sh" "$root"
}
step_explore_hooks() {
  node "$root/tools/scenario/tests/explore_hooks_test.mjs" "$work/explore_hooks" > "$report" 2>&1 \
    || broken "the explorer hooks, seed stability or until deadline failed"
}
. "$root/tools/scenario/tests/beside.sh"
beside "$@"
