#!/usr/bin/env bash
# tools/scenario/tests/changed_variants_test.sh: which scenarios and relations tools/scenario/changed_variants.sh plays, in a small repository
# with a stand-in for variants.sh: a branch that changes how typed text is handled plays coalescing on the pages that type (#1859).
set -uo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cd "$work"
typing=(platform/web/js/text_input.js core/frame/src/{edit_input,editor,number,typed}.c)
mkdir -p tools/scenario scenarios/basic scenarios/packages platform/web/js core/frame/src
cp "$here/../changed_variants.sh" tools/scenario/
cat > tools/scenario/variants.sh <<'STUB'
#!/usr/bin/env bash
echo "${RELATIONS:-all} $*" >> "$PLAYED"
case " $* " in *" ${BAD:-none} "*) exit 1 ;; esac
STUB
chmod +x tools/scenario/variants.sh
touch "${typing[@]}" core/frame/src/other.c
echo '{"type": "abc"}' > scenarios/basic/letters.jsonl
echo '{"burst": [{"key": "a"}, {"ime": ["commit", "a"]}]}' > scenarios/packages/composed.jsonl
echo '{"tap": "a_node"}' > scenarios/basic/tapped.jsonl
export PLAYED="$work/played" GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
commit() { git add -A && git -c user.name=t -c user.email=t@t -c commit.gpgsign=false commit -qm "$1"; }
git init -q . && echo played > .gitignore && commit base && git tag base
failed=0
expect() { # expect WHAT EXIT PLAYED: what the branch as it stands plays, then back to the base
  local code=0
  commit "$1"
  : > "$PLAYED"
  tools/scenario/changed_variants.sh base HEAD > "$work.out" 2>&1 || code=$?
  if [ "$code" != "$2" ] || [ "$(cat "$PLAYED")" != "$3" ]; then
    echo "changed_variants_test: FAIL $1: exit $code, played:"; cat "$PLAYED" "$work.out"; failed=1
  fi
  rm -f "$work.out"
  git reset -q --hard base
}
both='coalescing scenarios/basic/letters.jsonl scenarios/packages/composed.jsonl'
for path in "${typing[@]}"; do
  echo change > "$path"
  expect "a change of $path plays the pages that type" 0 "$both"
done
echo change > core/frame/src/typed.c
BAD=scenarios/packages/composed.jsonl expect "it is red when one of them fails" 1 "$both"
echo change > core/frame/src/other.c
expect "a change of another file plays nothing" 0 ''
echo '{"tap": "b"}' > scenarios/basic/tapped.jsonl
expect "a changed scenario plays every relation" 0 'all scenarios/basic/tapped.jsonl'
echo '{"type": "b"}' > scenarios/basic/letters.jsonl
echo change > core/frame/src/typed.c
expect "a changed scenario that types is played once" 0 $'all scenarios/basic/letters.jsonl\ncoalescing scenarios/packages/composed.jsonl'
echo '{"type": "b"}' > scenarios/basic/letters.jsonl
echo change > core/frame/src/typed.c
BAD=scenarios/basic/letters.jsonl expect "a failure of the first part stays when the second holds" 1 $'all scenarios/basic/letters.jsonl\ncoalescing scenarios/packages/composed.jsonl'
git mv core/frame/src/typed.c core/frame/src/letters.c
expect "a file that moved must be named anew" 2 ''
[ "$failed" = 0 ] && echo "changed_variants_test: ok"
exit "$failed"
