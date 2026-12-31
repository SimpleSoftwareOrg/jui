#!/usr/bin/env bash
# Test tools/nopython/check.sh with one isolated planted fault per rule.
# No clock, no sleep, no Python.
set -uo pipefail
export LC_ALL=C
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
checker="$here/check.sh"
work="$(mktemp -d "${TMPDIR:-/tmp}/nopython-test.XXXXXX")"
trap 'chmod -R u+rwX -- "$work" 2>/dev/null || true; rm -rf -- "$work"' EXIT
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@localhost
export GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@localhost
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1

# Build interpreter/tool words dynamically so this test script is not flagged as calling them.
py="py""thon"
py3="${py}3"
alt_interp="py""py3"
uvword="u""v"
pipword="pi""p"
pyt="py""test"

passed=0
failed=0
ok() { passed=$((passed + 1)); }
bad() { failed=$((failed + 1)); printf 'FAIL: %s\n' "$1" >&2; }

fresh() {
  repo="$work/r$((passed + failed))"
  mkdir -p "$repo/tools/nopython"
  cp "$checker" "$repo/tools/nopython/check.sh"
  printf 'x = 1\ny = 2\n' > "$repo/keep.py"
  printf '#!/usr/bin/env %s\nprint(1)\n' "$py3" > "$repo/sheb"
  chmod +x "$repo/sheb"
  printf '#!/usr/bin/env bash\n%s -c "pass"\n%s -c "pass"\n' "$py3" "$py3" > "$repo/caller.sh"
  printf '# doc\n%s -c "pass"\n%s run x\n%s install y\n' "$py3" "$uvword" "$pipword" > "$repo/doc.md"
  cat > "$repo/prose.sh" <<EOF
#!/usr/bin/env bash
# ${py3} -c "commented"
// ${py3} -c "c comment"
/* ${py3} -c "block comment"
 * ${py3} -c "star comment"
echo "uses ${py3} for checks"
echo "needs the program ${uvword} with tool"
echo "debian ${py3}.13 3.13.5-2"
echo "usr/bin/${py3} -> ${py3}.12"
echo "--${py} --proxy"
EOF
  cat > "$repo/tools/nopython/left.tsv" <<'EOF'
# kind	file	count
calls	caller.sh	2
lines	keep.py	2
lines	sheb	2
EOF
  (
    cd "$repo" && git init -q && git add -A && git commit -qm base
  ) || { bad "setup $1"; exit 1; }
  base_rev="$(git -C "$repo" rev-parse HEAD)"
}

expect_rc() { # NAME WANT_RC PATTERN ARGS...
  local name="$1" want="$2" pat="$3" rc=0 outf="$work/out.log"
  shift 3
  (cd "$repo" && bash tools/nopython/check.sh "$@" >"$outf" 2>&1) || rc=$?
  if [ "$rc" -ne "$want" ]; then
    bad "$name: got exit $rc, want $want (out: $(cat "$outf"))"
  elif [ "$pat" = "^$" ] && [ -s "$outf" ]; then
    bad "$name: expected empty output, got $(wc -c < "$outf") bytes (out: $(cat "$outf"))"
  elif [ -n "$pat" ] && [ "$pat" != "^$" ] && ! grep -qE "$pat" "$outf"; then
    bad "$name: output did not match /$pat/ (out: $(cat "$outf"))"
  else
    ok
  fi
}

# 1. Clean baseline and subdirectory run
fresh "baseline"
expect_rc "baseline" 0 '^$'
mkdir -p "$repo/sub"
outf="$work/sub.log"
(cd "$repo/sub" && bash ../tools/nopython/check.sh >"$outf" 2>&1) && [ ! -s "$outf" ] && ok || bad "subdir run: $(cat "$outf")"

# 2. Check script line count cap (<= 90 lines)
[ "$(wc -l < "$checker")" -le 90 ] && ok || bad "check.sh exceeds 90 lines"

advice="No Python in this repository (owner's rule, 31 December 2026): write it in C or shell."
adv_pat="No Python in this repository \\(owner's rule, 31 December 2026\\): write it in C or shell\\."
mv_pat="a renamed or moved Python file counts as new"
badname_pat="a name this check cannot read"

# 3. New Python files (.py, .pyi, empty .py, shebangs, and extra Python/packaging files)
fresh "new-py"
printf 'x = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
expect_rc "new .py" 1 "^new\\.py:1: no-python: .*${mv_pat}.*${adv_pat}"

fresh "new-pyi"
printf 'x: int\n' > "$repo/new.pyi" && git -C "$repo" add new.pyi
expect_rc "new .pyi" 1 "^new\\.pyi:1: no-python: .*${mv_pat}.*${adv_pat}"

fresh "empty-py"
: > "$repo/empty.py" && git -C "$repo" add empty.py
expect_rc "empty .py" 1 "^empty\\.py:1: no-python: .*${mv_pat}.*${adv_pat}"

for sb_case in "py3:#!/usr/bin/env $py3" "pypy:#!/usr/bin/env -S $alt_interp -u" "uvrun:#!/usr/bin/env -S $uvword run --script" "uvbin:#!/usr/bin/$uvword"; do
  fresh "sheb-${sb_case%%:*}"
  printf '%s\nprint(1)\n' "${sb_case#*:}" > "$repo/tool" && git -C "$repo" add tool
  expect_rc "new shebang ${sb_case%%:*}" 1 "^tool:1: no-python: .*${mv_pat}.*${adv_pat}"
done

fresh "sheb-bom"
printf '\357\273\277#!/usr/bin/env %s\nprint(1)\n' "$py3" > "$repo/bomtool" && git -C "$repo" add bomtool
expect_rc "new shebang with BOM" 1 "^bomtool:1: no-python: .*${mv_pat}.*${adv_pat}"

for extra in a.pyw a.pyx a.py2 a.py3 a.pyzw a.pxd a.pxi a.ipynb a.whl requirements.txt requirements-dev.txt requirements.in sub/requirements.in constraints.txt constraints-dev.txt pyproject.toml setup.cfg Pipfile uv.lock poetry.lock pdm.lock tox.ini "${pyt}.ini" mypy.ini .python-version; do
  fresh "new-$extra"
  mkdir -p "$(dirname "$repo/$extra")"
  printf 'x = 1\n' > "$repo/$extra" && git -C "$repo" add "$extra"
  expect_rc "new $extra" 1 "^$(printf '%s' "$extra" | sed 's/\./\\./g'):1: no-python: new lines entry .*${mv_pat}.*${adv_pat}"
done

# 3b. Empty list of Python files (Finding 1)
fresh "last-py-gone"
git -C "$repo" rm -q keep.py
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "last .py removed keeps sheb and caller" 0 '^$'

fresh "no-py-first-write"
git -C "$repo" rm -q keep.py
mv "$repo/tools/nopython/left.tsv" "$repo/tools/nopython/left.gone"
expect_rc "write with no .py finds sheb and caller" 0 'wrote 2 entries' --write
expect_rc "check after write with no .py" 0 '^$'

# 3c. UTF-8 names, unreadable names, and symlinks (Findings 3, 5, 6)
fresh "utf8-py"
printf 'print(1)\n' > "$repo/café.py" && git -C "$repo" add café.py
expect_rc "utf8 .py caught" 1 "^café\\.py:1: no-python: new lines entry"

fresh "utf8-sh-clean"
printf 'echo ok\n' > "$repo/café.sh" && git -C "$repo" add café.sh
expect_rc "utf8 clean .sh ok" 0 '^$'

fresh "utf8-sh-call"
printf '%s -c "ok"\n' "$py3" > "$repo/café.sh" && git -C "$repo" add café.sh
expect_rc "utf8 .sh call caught" 1 "^café\\.sh:1: no-python: new calls entry"

for badname in $'a\tb.py' $'a\nb.py' 'a"b.py' 'a\b.py' 'a:b.sh' 'a:b:#c.sh'; do
  fresh "badname"
  printf '%s -c "x"\n' "$py3" > "$repo/$badname" && git -C "$repo" add -- "$badname"
  expect_rc "unreadable name finding" 1 "$badname_pat"
done

fresh "symlink-dangling-py"
ln -s payload "$repo/evil.py" && git -C "$repo" add evil.py
expect_rc "dangling symlink .py counts by name" 1 "^evil\\.py:1: no-python: new lines entry \(1\)"

fresh "symlink-target-py"
ln -s /usr/bin/env "$repo/env.py" && git -C "$repo" add env.py
expect_rc "symlink .py counts by name" 1 "^env\\.py:1: no-python: new lines entry \(1\)"

fresh "symlink-non-py"
ln -s /nonexistent "$repo/link.sh" && git -C "$repo" add link.sh
expect_rc "non-py dangling symlink ok" 0 '^$'

# 4. Python file grew / shrank (ceiling ok) / removed (gone) / renamed
fresh "grow-py"
printf 'z = 3\n' >> "$repo/keep.py"
expect_rc "grow .py" 1 "^keep\\.py:3: no-python: .*${adv_pat}"

fresh "shrink-py"
printf 'x = 1\n' > "$repo/keep.py"
expect_rc "shrink .py ceiling ok" 0 '^$'

fresh "remove-py"
git -C "$repo" rm -q keep.py
expect_rc "remove .py" 1 '^keep\.py:1: no-python: lines gone .*remove its line'

fresh "rename-py"
git -C "$repo" mv keep.py moved.py
expect_rc "rename .py" 1 "^moved\\.py:1: no-python: new lines entry .*${mv_pat}.*${adv_pat}"

# 5. Calls (including Finding 7 shapes and prose negative)
call_cases=(
  "py3-c|$py3 -c \"ok\""
  "py-script|$py helper.py"
  "py3-default|\"\${PROGRAM:-$py3}\" -I tool"
  "py3-default-unset|\"\${PROGRAM-$py3}\" -I tool"
  "py3-default-quoted|\${PROGRAM:-\"$py3\"} -I tool"
  "py3-default-set|: \${PROGRAM:=$py3 }"
  "py3-assign|program=\${PROGRAM:-/usr/bin/$py3}"
  "py3-heredoc|$py3<<'EOF'"
  "py3-herestr|$py3<<<\"print(1)\""
  "py3-pipe-eol|echo ok | $py3"
  "py3-cont|$py3 \\"
  "py3-sq-comma|['$py3', '-c', 'pass']"
  "py3-dq-comma|[\"$py3\", \"-c\", \"pass\"]"
  "uv-run|$uvword run tool"
  "uv-opt|$uvword --offline run tool"
  "uv-tab|$uvword	run tool"
  "uv-export|$uvword export"
  "uv-python|$uvword python install"
  "pip-install|$pipword install pkg"
  "pip-opt|$pipword --quiet install pkg"
  "pip-freeze|$pipword freeze"
  "pyt|$pyt tests"
)
for item in "${call_cases[@]}"; do
  label="${item%%|*}"; body="${item#*|}"
  fresh "call-$label"
  printf '%s\n' "$body" > "$repo/c.sh" && git -C "$repo" add c.sh
  expect_rc "call $label" 1 "^c\\.sh:1: no-python: .*${adv_pat}"
done
fresh honest-braces
printf '%s\n' "ls tests/{c,$py}" "sed 's/{$py}/sh/g' file" "msg=\"\${MSG:-no $py}\"" "awk '{print $py}' file" "echo \"set \${$py} to empty\"" "runtime: {lang: $py}" > "$repo/c.sh" && git -C "$repo" add c.sh
expect_rc "honest lines with braces" 0 '^$'

fresh "call-bare-script-not-flagged"
printf '%s myscript\n' "$py3" > "$repo/ok.sh" && git -C "$repo" add ok.sh
expect_rc "bare script without path not flagged" 0 '^$'

fresh "call-special-name"
printf '%s -c "ok"\n' "$py3" > "$repo/[a] b.sh" && git -C "$repo" add -- '[a] b.sh'
expect_rc "special filename call" 1 "^\\[a\\] b\\.sh:1: no-python: .*${adv_pat}"

# 5b. Two-phase grep case behavior for capitalized call
fresh "cap-only-miss"
printf 'Py''thon3 -c "ok"\n' > "$repo/cap_only.sh" && git -C "$repo" add cap_only.sh
expect_rc "capitalized only missed by pass 1" 0 '^$'

fresh "cap-with-lower-hit"
printf '# %s\nPy''thon3 -c "ok"\n' "$py" > "$repo/cap_both.sh" && git -C "$repo" add cap_both.sh
expect_rc "capitalized caught when lowercase word present" 1 "^cap_both\\.sh:2: no-python: .*${adv_pat}"

# 6. Multiple call places on one line, shrink calls (ceiling ok), remove calls (gone)
fresh "grow-calls-same-line"
printf '%s -c "a"; %s -c "b"\n' "$py3" "$py3" >> "$repo/caller.sh"
expect_rc "grow calls same line" 1 "^caller\\.sh:2: no-python: .*2 -> 4.*${adv_pat}"

fresh "shrink-calls"
printf '#!/usr/bin/env bash\n%s -c "pass"\n' "$py3" > "$repo/caller.sh"
expect_rc "shrink calls ceiling ok" 0 '^$'

fresh "remove-calls"
printf '#!/usr/bin/env bash\necho ok\n' > "$repo/caller.sh"
expect_rc "remove calls" 1 '^caller\.sh:1: no-python: calls gone .*remove its line'

# 7. Shebang file calling python3 inside counts only as lines, not calls
fresh "shebang-no-double"
printf '#!/usr/bin/env %s\nprint("%s -c hi")\n' "$py3" "$py3" > "$repo/sheb"
expect_rc "shebang not double counted" 0 '^$'

# 8. --write shrinks and removes; refuses to add or raise (byte-for-byte unchanged)
fresh "write-shrink"
printf 'x = 1\n' > "$repo/keep.py"
git -C "$repo" rm -q sheb
expect_rc "write shrink" 0 'wrote 2 entries' --write
expect_rc "after write shrink" 0 '^$'

beforef="$work/before.tsv"
fresh "write-refuse-new-py"
cp "$repo/tools/nopython/left.tsv" "$beforef"
printf 'a = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
expect_rc "write refuse new py" 1 "no-python: new lines entry .*${mv_pat}.*${adv_pat}" --write
cmp -s "$beforef" "$repo/tools/nopython/left.tsv" && ok || bad "write changed list on new py"

fresh "write-refuse-raise-py"
cp "$repo/tools/nopython/left.tsv" "$beforef"
printf 'z = 3\n' >> "$repo/keep.py"
expect_rc "write refuse raise py" 1 "no-python: lines grew .*${adv_pat}" --write
cmp -s "$beforef" "$repo/tools/nopython/left.tsv" && ok || bad "write changed list on raise py"

fresh "write-refuse-new-call"
cp "$repo/tools/nopython/left.tsv" "$beforef"
printf '%s -c "x"\n' "$py3" > "$repo/new.sh" && git -C "$repo" add new.sh
expect_rc "write refuse new call" 1 "no-python: new calls entry .*${adv_pat}" --write
cmp -s "$beforef" "$repo/tools/nopython/left.tsv" && ok || bad "write changed list on new call"

fresh "write-refuse-raise-call"
cp "$repo/tools/nopython/left.tsv" "$beforef"
printf '%s -c "x"\n' "$py3" >> "$repo/caller.sh"
expect_rc "write refuse raise call" 1 "no-python: calls grew .*${adv_pat}" --write
cmp -s "$beforef" "$repo/tools/nopython/left.tsv" && ok || bad "write changed list on raise call"

# 9. --base REV: allows shrink, refuses new or raised lines and calls entries
fresh "base-shrink"
printf 'x = 1\n' > "$repo/keep.py"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tkeep.py\t1\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base shrink" 0 '^$' --base "$base_rev"

fresh "base-new-entry"
printf 'a = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
printf 'lines\tnew.py\t1\n' >> "$repo/tools/nopython/left.tsv"
expect_rc "base new entry" 1 "^tools/nopython/left\\.tsv:5: no-python: new entry lines new\\.py .*${mv_pat}.*${adv_pat}" --base "$base_rev"

fresh "base-raised-entry"
printf 'z = 3\n' >> "$repo/keep.py"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t2\nlines\tkeep.py\t3\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base raised entry" 1 "^tools/nopython/left\\.tsv:3: no-python: entry lines keep\\.py raised.*${adv_pat}" --base "$base_rev"

fresh "base-new-calls"
printf '%s -c "x"\n' "$py3" > "$repo/new.sh" && git -C "$repo" add new.sh
printf 'calls\tnew.sh\t1\n' >> "$repo/tools/nopython/left.tsv"
expect_rc "base new calls entry" 1 "^tools/nopython/left\\.tsv:5: no-python: new entry calls new\\.sh .*${adv_pat}" --base "$base_rev"

fresh "base-raised-calls"
printf '%s -c "x"\n' "$py3" >> "$repo/caller.sh"
printf '# kind\tfile\tcount\ncalls\tcaller.sh\t3\nlines\tkeep.py\t2\nlines\tsheb\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "base raised calls entry" 1 "^tools/nopython/left\\.tsv:2: no-python: entry calls caller\\.sh raised.*${adv_pat}" --base "$base_rev"

# 9b. Portability (other directory path) and first-list onboarding
fresh "alt-dir-first-write"
mkdir -p "$repo/scripts/guard"
cp "$checker" "$repo/scripts/guard/check.sh"
out="$(cd "$repo" && bash scripts/guard/check.sh 2>&1)" && rc=0 || rc=$?
if [ "$rc" -eq 2 ] && printf '%s\n' "$out" | grep -qE 'missing scripts/guard/left\.tsv; to begin, run --write'; then ok
else bad "alt-dir missing msg: rc=$rc out=$out"; fi
out="$(cd "$repo" && bash scripts/guard/check.sh --write 2>&1)" && rc=0 || rc=$?
if [ "$rc" -eq 0 ] && [ -f "$repo/scripts/guard/left.tsv" ]; then ok
else bad "alt-dir first write: rc=$rc out=$out"; fi
outf="$work/alt.log"
(cd "$repo" && bash scripts/guard/check.sh >"$outf" 2>&1) && rc=0 || rc=$?
if [ "$rc" -eq 0 ] && [ ! -s "$outf" ]; then ok
else bad "alt-dir check: rc=$rc out=$(cat "$outf")"; fi

fresh "missing-list-write-and-base"
mv "$repo/tools/nopython/left.tsv" "$repo/tools/nopython/left.gone"
expect_rc "missing list says --write" 2 'missing tools/nopython/left\.tsv; to begin, run --write'
expect_rc "missing list check with base having list" 1 'missing tools/nopython/left\.tsv, which exists at' --base "$base_rev"
expect_rc "missing list write refused with base having list" 1 'missing tools/nopython/left\.tsv, which exists at' --write --base "$base_rev"
[ ! -e "$repo/tools/nopython/left.tsv" ] && ok || bad "write created list despite base having one"
empty_tree="$(git -C "$repo" mktree </dev/null)"
empty_base="$(git -C "$repo" commit-tree "$empty_tree" -m empty)"
expect_rc "missing list write ok with empty base" 0 'wrote 3 entries' --write --base "$empty_base"
[ -f "$repo/tools/nopython/left.tsv" ] && ok || bad "write did not create list with empty base"

# 9c. Base exists without list yet -> first-list mode with one-line notice (Finding 2)
fresh "base-no-list-first"
empty_tree="$(git -C "$repo" mktree </dev/null)"
empty_base="$(git -C "$repo" commit-tree "$empty_tree" -m empty)"
expect_rc "base without list checks as first list" 0 'no tools/nopython/left\.tsv at .* checking as the first list' --base "$empty_base"
printf 'a = 1\n' > "$repo/new.py" && git -C "$repo" add new.py
expect_rc "base without list still catches new py" 1 "^new\\.py:1: no-python: new lines entry" --base "$empty_base"

# 10. Exit 2 error conditions
nogit="$work/nogit"
mkdir -p "$nogit"
rc=0; out="$(cd "$nogit" && GIT_CEILING_DIRECTORIES="$work" bash "$checker" 2>&1)" || rc=$?
[ "$rc" -eq 2 ] && ok || bad "no git: got exit $rc, want 2 (out: $out)"

fresh "unreadable-list"
chmod 000 "$repo/tools/nopython/left.tsv"
expect_rc "unreadable list" 2 'unreadable'
expect_rc "write refuses unreadable list" 2 'unreadable' --write
chmod 644 "$repo/tools/nopython/left.tsv"

fresh "symlink-list"
mv "$repo/tools/nopython/left.tsv" "$repo/tools/nopython/left.real"
ln -s left.real "$repo/tools/nopython/left.tsv"
expect_rc "symlink list refused" 2 'unreadable'

fresh "bad-kind"
printf '# kind\tfile\tcount\nother\tkeep.py\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "bad kind" 2 'invalid'

fresh "dup-entry"
printf '# kind\tfile\tcount\nlines\tkeep.py\t2\nlines\tkeep.py\t2\n' > "$repo/tools/nopython/left.tsv"
expect_rc "dup entry" 2 'invalid'

fresh "empty-base"
expect_rc "empty base" 2 'empty revision for --base' --base ""

fresh "bad-base"
expect_rc "bad base" 2 'unknown base revision' --base nonexistent_rev_123

fresh "bad-flag"
expect_rc "unknown flag" 2 'usage:' --bogus
expect_rc "write with base" 2 'cannot combine' --write --base "$base_rev"

fresh "unreadable-py"
chmod 000 "$repo/keep.py"
expect_rc "unreadable py" 2 'cannot read Python file'
chmod 644 "$repo/keep.py"

fresh "unreadable-sh"
chmod 000 "$repo/prose.sh"
expect_rc "unreadable sh" 2 'git grep failed'
chmod 644 "$repo/prose.sh"

printf 'check-test: %d passed, %d failed\n' "$passed" "$failed"
[ "$failed" -eq 0 ]