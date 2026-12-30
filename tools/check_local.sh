#!/usr/bin/env bash
# tools/check_local.sh [--push] [--with-queue] [BASE]: check the tree that CI will test, before the push (CONTRIBUTING.md, "Check before you push").
# The tree is BASE (default origin/main; for a stacked branch, the branch it is stacked on), then with --with-queue the pull requests of
# main's merge queue in order (from their branches), then the committed HEAD, each squash-merged. It is built in a linked worktree of its
# own, so your branch and your uncommitted files are never touched (uncommitted changes are not checked), and a run that is killed leaves
# nothing to repair. That worktree and its build output are kept for the next run.
# Each step prints one line with its time; all steps run even after one fails. Exit 0: every step ran and passed (the stamp
# CHECK_LOCAL_OUT/<tree hash>.ok is written; with --push, HEAD is pushed). Exit 1: a step failed or was skipped. Exit 2: could not start.
#   BUCK2              the Buck2 command, run at the root of the checked tree (default gate/tools/buck2)
#   CHECK_LOCAL_TREE   the worktree the check builds in (default: this worktree's path with -check appended)
#   CHECK_LOCAL_OUT    logs, outputs and stamps (default: buck-out/check_local of this worktree)
#   CHECK_LOCAL_SERIAL 1: run the checks one after another (chosen anyway when memory pressure is over 10)
set -uo pipefail

say() { printf '%-4s %-13s %4s s  %s\n' "$1" "$2" "$3" "${4:-}"; }
die() { echo "check_local: $1" >&2; exit 2; }
note() { printf '     %s\n' "$@"; }

step() { # step NAME COMMAND...: runs it in the checked tree with its output in $out/NAME.log
  local name="$1" start=$SECONDS code=0
  shift
  # in the background and waited for, so that a signal stops the run at once, not after the step
  (cd "$tree" && exec "$@") < /dev/null > "$out/$name.log" 2>&1 9>&- &
  wait "$!" || code=$?
  if [ "$code" = 0 ]; then
    [ ! -d "$out/each" ] || { echo 0 > "$out/each/$name.code"; } 2> /dev/null
    say ok "$name" $((SECONDS - start)) "$(summary "$name")"
  else
    echo "$name" >> "$out/failed"
    [ ! -d "$out/each" ] || { echo "$code" > "$out/each/$name.code"; cp "$out/$name.log" "$out/each/$name.out"; } 2> /dev/null
    say FAIL "$name" $((SECONDS - start)) "exit $code, $out/$name.log"
    explain "$out/$name.log" | sed 's/^/     /'
  fi
  return "$code"
}

explain() { # explain LOG: the first lines that name a failure, else the last lines
  { grep -E $'^FAIL |^  |^[a-z-]+\t//|error:|Action failed|self_test:|gate_job: failed|^budget:' "$1" | grep -vE '^ *ok ' | awk '!seen[$0]++'; } \
    | head -n 12 | grep . || tail -n 5 "$1"
}

summary() {
  case "$1" in
    scenarios | variants | variants_changed | reach | hover | motion | twins | settings | swipe | press | limits | fixed | self_test | records_only | gate_job) tail -n 1 "$out/$1.log" ;;
  esac
}

skip() { # skip WHY NAME...
  local why="$1" name
  shift
  for name in "$@"; do
    echo "$name" >> "$out/failed"
    say SKIP "$name" 0 "SKIPPED: $why"
  done
}

fetch_queue() { # prints "number branch sha fork" per entry of main's merge queue, in order
  gh api graphql -F owner='{owner}' -F name='{repo}' -f query='query($owner:String!,$name:String!){repository(owner:$owner,name:$name){
    mergeQueue(branch:"main"){entries(first:50){nodes{pullRequest{number headRefName headRefOid isCrossRepository}}}}}}' \
    --jq '.data.repository.mergeQueue.entries.nodes[]?.pullRequest | "\(.number) \(.headRefName) \(.headRefOid) \(.isCrossRepository)"'
}

squash() { # squash COMMIT NAME: onto the checked tree; names the conflicting files
  if git -C "$tree" merge --squash -q "$1" > "$out/merge.log" 2>&1; then
    if git -C "$tree" diff --cached --quiet; then
      note "$2 adds nothing to the tree"
    else
      git -C "$tree" -c core.hooksPath=/dev/null -c commit.gpgsign=false -c user.name=agent -c user.email=agent@local \
        commit -q --no-verify -m "check_local $2" || return 1
      merged+=("$2")
    fi
  else
    note "CONFLICT $2: $(git -C "$tree" diff --name-only --diff-filter=U | tr '\n' ' ')"
    git -C "$tree" reset -q --hard
    return 1
  fi
}

prepare_tree() {
  if [ ! -e "$tree" ]; then
    git worktree prune
    git worktree add -q --detach "$tree" "$base_sha" || return 1
    touch "$(git -C "$tree" rev-parse --absolute-git-dir)/check_local"
  fi
  local gitdir
  gitdir="$(git -C "$tree" rev-parse --absolute-git-dir 2> /dev/null)" && [ -f "$gitdir/check_local" ] \
    || die "$tree exists and is not a check worktree of this script: remove it or set CHECK_LOCAL_TREE"
  rm -f "$gitdir/index.lock"
  git -C "$tree" reset -q --hard && git -C "$tree" clean -qfd && git -C "$tree" checkout -q --detach "$base_sha"
}

add_queue() {
  local entries number branch want fork got bad=0
  entries="$(fetch_queue)" || { note "the merge queue could not be read"; return 1; }
  while read -r number branch want fork; do
    [ -n "$number" ] || continue
    if [ "$branch" = "$own_branch" ]; then note "#$number is this branch: left out of the queue"; continue; fi
    if [ "$fork" = true ]; then note "#$number comes from a fork: not merged"; bad=1; continue; fi
    got="$(git rev-parse -q --verify "refs/remotes/origin/$branch")"
    [ "$got" = "$want" ] || { note "#$number: origin/$branch is ${got:-missing}, the queue has $want"; bad=1; continue; }
    queued+=("#$number")
    squash "$got" "#$number" || bad=1
  done <<< "$entries"
  return "$bad"
}

still_working() { # pids of an earlier run's steps that outlived it (killed with -9, say); a Buck2 daemon may stay
  local proc
  for proc in /proc/[0-9]*; do
    case "$(readlink "$proc/cwd" 2> /dev/null)/" in "$tree"/*) ;; *) continue ;; esac
    case "$(cat "$proc/comm" 2> /dev/null)" in buck2* | "") ;; *) echo -n "${proc#/proc/} " ;; esac
  done
}

build_tree() {
  local start=$SECONDS bad=0
  git fetch -q --no-recurse-submodules origin || { note "git fetch failed: origin may be old"; bad=1; }
  base_sha="$(git rev-parse -q --verify "$base^{commit}")" || die "no commit $base"
  prepare_tree || die "cannot prepare $tree"
  [ "$with_queue" = 0 ] || add_queue || bad=1
  local head_ok=1
  squash "$head_sha" HEAD || head_ok=0
  git -C "$tree" submodule update --init -q --force gate > "$out/submodule.log" 2>&1 || { note "gate submodule: $out/submodule.log"; head_ok=0; }
  tree_hash="$(git -C "$tree" rev-parse 'HEAD^{tree}')"
  local shown="$base ${base_sha:0:8} + ${merged[*]:-nothing}, tree ${tree_hash:0:12}"
  if [ "$bad" = 0 ] && [ "$head_ok" = 1 ]; then say ok tree $((SECONDS - start)) "$shown"; else
    echo tree >> "$out/failed"
    say FAIL tree $((SECONDS - start)) "$shown"
  fi
  [ "$head_ok" = 1 ]
}

lengths() { # the gate limits a file to 500 lines; two changes that each add a line pass alone and fail together
  local file now before bad=0 start=$SECONDS near=()
  while read -r file; do
    now="$(wc -l < "$tree/$file")"
    [ "$now" -ge 480 ] || continue
    before="$(git -C "$tree" show "$base_sha:$file" 2> /dev/null | wc -l)"
    if [ "$now" -gt 500 ] && [ "$before" -le 500 ]; then
      near+=("LENGTH $file: $now lines, limit 500 (base has $before)")
      bad=1
    else
      near+=("warning: $file has $now of 500 lines")
    fi
  done < <(git -C "$tree" diff --name-only --diff-filter=AMR "$base_sha" HEAD -- '*.c' '*.h' ':!gate' ':!prototypes' ':!spikes')
  if [ "$bad" = 0 ]; then say ok lengths $((SECONDS - start)); else
    echo lengths >> "$out/failed"
    say FAIL lengths $((SECONDS - start))
  fi
  [ "${#near[@]}" = 0 ] || note "${near[@]}"
}

built_path() { # built_path NAME: the binary //tools/scenario:NAME of the release listing, else built on its own
  local path
  path="$(awk -v label="jui//tools/scenario:$1" '$1 == label { print $2 }' "$out/linux.linux_release.listing" 2> /dev/null)"
  [ -n "$path" ] || path="$(cd "$tree" && "$buck2" build --config-file .github/ci/local.buckconfig --show-full-output \
    --target-platforms toolchains//:linux_release "//tools/scenario:$1" 2> "$out/$1.build.log" 9>&- | awk '{ print $2 }')"
  [ -x "$path" ] && cp -f "$path" "$out/bin/$1"
}

drop_on_pass() { "$@" || return; rm -rf "${drop:?}"; }

scenario_checks() { # the checks of the scenarios jobs that need the runner, side by side unless memory is short
  local pids=() pid
  run_one() { if [ "$serial" = 1 ]; then "$@"; else "$@" & pids+=("$!"); fi; }
  scenarios_and_self_test() {
    local bad=0
    step scenarios env RUNNER="$out/bin/runner" OUT="$out/scenarios" tools/scenario/run.sh || bad=1
    if [ -x "$out/bin/ring_check" ]; then
      step self_test env RUNNER="$out/bin/runner" RING_CHECK="$out/bin/ring_check" OUT="$out/scenarios" tools/scenario/tests/self_test.sh || bad=1
    else
      skip "ring_check did not build ($out/ring_check.build.log)" self_test
      bad=1
    fi
    [ "$bad" = 1 ] || rm -rf "$out/scenarios"
  }
  run_one scenarios_and_self_test
  drop="$out/variants" run_one drop_on_pass step variants env RUNNER="$out/bin/runner" OUT="$out/variants" \
    RELATIONS=cadence,density,textScale,opening,desktop,bound,script tools/scenario/variants.sh
  drop="$out/variants_changed" run_one drop_on_pass step variants_changed env RUNNER="$out/bin/runner" OUT="$out/variants_changed" \
    tools/scenario/changed_variants.sh "$base_sha" HEAD
  drop="$out/reach" run_one drop_on_pass step reach env RUNNER="$out/bin/runner" OUT="$out/reach" \
    node tools/scenario/explore/reach.mjs --densities touch,compact --scales 100
  drop="$out/hover" run_one drop_on_pass step hover env RUNNER="$out/bin/runner" OUT="$out/hover" node tools/scenario/explore/hover.mjs --sweep
  drop="$out/motion" run_one drop_on_pass step motion env RUNNER="$out/bin/runner" OUT="$out/motion" node tools/scenario/explore/motion.mjs
  drop="$out/twins" run_one drop_on_pass step twins env RUNNER="$out/bin/runner" OUT="$out/twins" node tools/scenario/explore/twins.mjs
  drop="$out/settings" run_one drop_on_pass step settings env RUNNER="$out/bin/runner" OUT="$out/settings" node tools/scenario/explore/settings.mjs
  drop="$out/editors" run_one drop_on_pass step editors env RUNNER="$out/bin/runner" OUT="$out/editors" node tools/scenario/explore/editors.mjs
  drop="$out/swipe" run_one drop_on_pass step swipe env RUNNER="$out/bin/runner" OUT="$out/swipe" node tools/scenario/explore/swipe.mjs
  drop="$out/press" run_one drop_on_pass step press env RUNNER="$out/bin/runner" OUT="$out/press" node tools/scenario/explore/press.mjs
  drop="$out/both" run_one drop_on_pass step both env RUNNER="$out/bin/runner" OUT="$out/both" node tools/scenario/explore/both.mjs --since "$base_sha"
  drop="$out/limits" run_one drop_on_pass step limits env RUNNER="$out/bin/runner" OUT="$out/limits" node tools/scenario/explore/limits.mjs
  drop="$out/fixed" run_one drop_on_pass step fixed env RUNNER="$out/bin/runner" OUT="$out/fixed" node tools/scenario/explore/fixed.mjs
  for pid in "${pids[@]}"; do wait "$pid"; done
}

build_for_measure() { # one Buck2 command per platform with everything measure.sh asks for, its listings kept in $out
  local platform
  for platform in $(jq -r '[.targets[].platform // empty] | unique[]' budgets.json); do
    local -a labels=()
    mapfile -t labels < <(jq -r --arg platform "$platform" '[.targets[] | select(.platform == $platform)
      | .artefact, .ram_from[], (.package // empty), .cpu_fallback_ram_from[]?] | unique[]' budgets.json)
    "$buck2" build --config-file .github/ci/local.buckconfig --console simple --target-platforms "$platform" --show-full-output \
      "${labels[@]}" > "$out/build.${platform##*:}.listing" || rm -f "$out/build.${platform##*:}.listing"
  done
  "$buck2" build --config-file .github/ci/local.buckconfig --console simple --show-full-output //tools/llvm:llvm > "$out/build.llvm.listing" \
    || rm -f "$out/build.llvm.listing"
}

measure_all() { # every target of budgets.json with a platform; measure.sh reads the listings of build_for_measure in place of Buck2
  local target bad=0
  mkdir -p "$out/sizes"
  build_for_measure
  cat > "$out/listed_buck2" <<'STUB'
#!/usr/bin/env bash
# answers measure.sh's `build` from the listing of its platform; without one (that build failed) the real Buck2 runs
platform=llvm previous=""
for word in "$@"; do
  [ "$previous" != --target-platforms ] || platform="${word##*:}"
  previous="$word"
done
[ -s "$CHECK_OUT/build.$platform.listing" ] || exec "$CHECK_BUCK2" "$@"
cat "$CHECK_OUT/build.$platform.listing"
STUB
  chmod +x "$out/listed_buck2"
  for target in $(jq -r '.targets | to_entries[] | select(.value.platform) | .key' budgets.json); do
    CHECK_OUT="$out" CHECK_BUCK2="$buck2" BUCK2="$out/listed_buck2" tools/budget/measure.sh "$target" "$out/sizes/$target.json" || { echo "error: $target could not be measured"; bad=1; }
  done
  return "$bad"
}

sizes() {
  local bad=0
  cp -f "$out/gate-job/budget/webgl2.json" "$out/sizes/webgl2.json" 2> /dev/null
  jq '.targets |= with_entries(select(.value.platform or .key == "webgl2"))' budgets.json > "$out/budgets.local.json" || return
  tools/budget/record.sh "$head_sha" "$out"/sizes/*.json > "$out/record.json" || return
  git show "$base_sha:budgets.json" > "$out/budgets.base.json" || return
  jq -r -n -L tools/budget --slurpfile record "$out/record.json" --slurpfile spec "$out/budgets.local.json" 'include "tolerance";
    $record[0].targets as $have | $spec[0].targets | to_entries[] | .key as $target | .value.budgets | to_entries[]
    | $have[$target][.key] as $value
    | (if $value == null then "MISSING" elif $value > allowed(.key; .value) then "OVER" elif $value > .value then "ABOVE"
       elif (.key | IN("window_bytes", "linear_memory_bytes") | not) and (.value - $value) * 50 < .value then "LOW" else "ok" end) as $mark
    | "\($mark) \($target) \(.key) \($value // "-") of \(.value), left \(if $value == null then "-" elif $mark == "ABOVE" then "\(allowed(.key; .value) - $value) of the 0.5 % above it" else .value - $value end)"' > "$out/sizes.txt" || return
  cat "$out/sizes.txt"
  tools/budget/reasons.sh "$base_sha" || bad=1
  BASE_BUDGETS="$out/budgets.base.json" tools/budget/check.sh "$out/record.json" "$out/budgets.local.json" > "$out/sizes.md" || bad=1
  return "$bad"
}

show_sizes() {
  grep -E '^(OVER|ABOVE|LOW|MISSING) |^ok (wasm32 total_gz_bytes|arm64_android (apk|stripped)_bytes) ' "$out/sizes.txt" 2> /dev/null | sed 's/^/     /'
  note "not measured here: $(jq -r '[.targets | to_entries[] | select((.value.platform | not) and .key != "webgl2") | .key] | join(", ")' "$tree/budgets.json") (CI only)"
}

checks() {
  local gate_runtime="$out/gate-job" runner_built=0 measured=0 background=""
  step gate_job env RUNNER_TEMP="$gate_runtime" BUCK2="$buck2" .github/ci/gate_job.sh
  step build_linux env BUCK2="$buck2" .github/ci/build.sh linux "$out/linux"
  if compgen -G "$out/linux.*.listing" > /dev/null; then
    step records_only core/tests/records_only.sh "$out"/linux.*.listing
  else
    skip "the linux build wrote no listing" records_only
  fi
  built_path runner && runner_built=1
  built_path ring_check
  [ "${CHECK_LOCAL_SERIAL:-0}" = 1 ] && serial=1
  awk '$1 == "some" { split($2, a, "="); exit !(a[2] > 10) }' /proc/pressure/memory 2> /dev/null && serial=1
  if [ "$runner_built" = 1 ] && [ "$serial" = 0 ]; then
    scenario_checks &
    background=$!
  fi
  export -f build_for_measure measure_all
  step measure env out="$out" buck2="$buck2" BUCK2="$buck2" bash -uo pipefail -c measure_all && measured=1
  if [ "$runner_built" = 0 ]; then
    skip "no scenario runner ($out/runner.build.log)" scenarios self_test variants variants_changed reach hover motion twins settings swipe press limits fixed
  elif [ "$serial" = 1 ]; then
    scenario_checks
  else
    wait "$background"
  fi
  if compgen -G "$out/sizes/*.json" > /dev/null; then
    export -f sizes
    step sizes env out="$out" head_sha="$head_sha" base_sha="$base_sha" bash -uo pipefail -c sizes
    [ "$measured" = 1 ] || note "only the targets that could be measured"
    show_sizes
  else
    skip "nothing was measured" sizes
  fi
}

push_head() {
  local start=$SECONDS remote lease=()
  case "$own_branch" in "" | main | master) echo push >> "$out/failed"; say FAIL push 0 "no branch of your own checked out"; return ;; esac
  remote="$(git ls-remote origin "refs/heads/$own_branch" | cut -f1)"
  if [ -n "$remote" ] && ! git merge-base --is-ancestor "$remote" "$head_sha" 2> /dev/null; then
    if git reflog show --format=%H "refs/heads/$own_branch" | grep -qx "$remote"; then
      lease=("--force-with-lease=refs/heads/$own_branch:$remote")
    else
      echo push >> "$out/failed"
      say FAIL push 0 "origin/$own_branch has commits this branch never had"
      return
    fi
  fi
  if git push -q "${lease[@]}" origin "$head_sha:refs/heads/$own_branch" > "$out/push.log" 2>&1; then
    say ok push $((SECONDS - start)) "$own_branch at ${head_sha:0:8}"
  else
    echo push >> "$out/failed"
    say FAIL push $((SECONDS - start)) "$out/push.log"
  fi
}

record() { # record CODE: keeps what the steps of this check gave in the folder GATE_RECORD_SPOOL, for a statistic of the checks; without that folder it does nothing
  local recorder=$tree/.github/ci/gate-record
  [ -d "${GATE_RECORD_SPOOL:-}" ] && [ "${GATE_RECORD:-1}" != 0 ] && [ -x "$recorder" ] || return 0
  { GATE_RECORD_SECONDS=8 timeout -k 1 10 "$recorder" --exit "$1" --tool check-local --checkout "$tree" --base "$base_sha" --started "$began" --command "check_local.sh $base" \
    --each "$out/each" --debt-text "$out/gate-job/gate-check.log" --findings "$out/gate-job/gate-findings.jsonl" < /dev/null > /dev/null 2>&1 9>&- || true; } 2> /dev/null
}

stop_children() {
  local pid
  for pid in $(jobs -p); do kill -TERM -- "-$pid" 2> /dev/null; done
}

main() {
  push=0 with_queue=0 base=origin/main serial=0
  while [ $# -gt 0 ]; do
    case "$1" in
      --push) push=1 ;;
      --with-queue) with_queue=1 ;;
      -*) die "unknown option $1" ;;
      *) base="$1" ;;
    esac
    shift
  done
  local top start=$SECONDS began
  began="$(date +%s)"
  top="$(git rev-parse --show-toplevel)" || die "not in a git worktree"
  cd "$top" || exit 2
  head_sha="$(git rev-parse HEAD)"
  own_branch="$(git symbolic-ref -q --short HEAD || true)"
  tree="${CHECK_LOCAL_TREE:-$top-check}"
  out="${CHECK_LOCAL_OUT:-$top/buck-out/check_local}"
  mkdir -p "$out" || die "cannot write $out"
  out="$(cd "$out" && pwd)"
  buck2="${BUCK2:-gate/tools/buck2}"
  merged=() queued=() tree_hash=""
  exec 9> "$tree.lock" && flock -n 9 || die "another check is running in $tree"
  local busy
  busy="$(still_working 9>&-)"
  [ -z "$busy" ] || die "processes of an earlier run still work in $tree: ${busy}(stop them by PID)"
  rm -rf "$out"/{failed,listed_buck2,bin,sizes,scenarios,variants,variants_changed,reach,hover,motion,twins,settings,swipe,press,limits,fixed,gate-job/budget} "$out"/linux.*.listing "$out"/build.*.listing "$out"/*.log "$out"/record.json "$out"/sizes.txt
  rm -rf "$out/each"; rm -f "$out"/gate-job/gate-findings.jsonl
  mkdir -p "$out/bin" "$out/each"
  : > "$out/failed"
  set -m
  trap stop_children EXIT
  trap 'exit 130' INT TERM HUP
  [ -z "$(git status --porcelain)" ] || note "warning: uncommitted changes are not part of the checked tree"
  if build_tree; then
    rm -f "$out/$tree_hash.ok"
    lengths
    checks
  else
    skip "HEAD does not merge" lengths gate_job build_linux records_only scenarios self_test variants variants_changed reach hover motion twins settings swipe press limits fixed measure sizes
  fi
  if [ -s "$out/failed" ]; then
    record 1
    [ "$push" = 0 ] || say SKIP push 0 "SKIPPED: not pushed, the check failed"
    echo "check_local: FAILED or SKIPPED: $(tr '\n' ' ' < "$out/failed")($((SECONDS - start)) s)"
    exit 1
  fi
  printf 'head %s\nbase %s %s\nqueue %s\ntree %s\n' "$head_sha" "$base" "$base_sha" "${queued[*]:-none}" "$tree_hash" > "$out/$tree_hash.ok"
  record 0
  [ "$push" = 0 ] || push_head
  [ ! -s "$out/failed" ] || { echo "check_local: the checks passed, the push failed"; exit 1; }
  echo "check_local: every step passed in $((SECONDS - start)) s, stamp $out/$tree_hash.ok"
}

main "$@"
exit
