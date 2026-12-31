#!/usr/bin/env bash
# Guard against new Python files and python/uv/pip calls (left.tsv beside this script).
# Exit 0: within ceilings. Exit 1: finding (new, raised, or gone). Exit 2: cannot judge.
set -uo pipefail
export LC_ALL=C
die() { printf 'no-python: %s\n' "$1" >&2; exit 2; }
advice="No Python in this repository (owner's rule, 31 December 2026): write it in C or shell."
moved=" (a renamed or moved Python file counts as new)"
mode=check base="" has_base=0
while [ $# -gt 0 ]; do
  case "$1" in
    --write) mode=write; shift ;;
    --base) [ $# -ge 2 ] || die "missing revision for --base"; [ -n "$2" ] || die "empty revision for --base"; base="$2"; has_base=1; shift 2 ;;
    *) die "usage: check.sh [--write] [--base REV]" ;;
  esac
done
root="$(git rev-parse --show-toplevel 2>/dev/null)" && root="$(cd "$root" && pwd -P)" || die "not inside a git repository"
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd -P)" || die "cannot locate script directory"
case "$here" in "$root"/*) list="${here#"$root"/}/left.tsv" ;; *) list="left.tsv" ;; esac
cd "$root" || die "cannot enter repository root"
read_ok='/^(#|$)/ { next }; NF != 3 || ($1 != "lines" && $1 != "calls") || $3 !~ /^[0-9]+$/ { exit 2 }
  { key = $1 SUBSEP $2; if (key in seen) exit 2; seen[key] = $3 }'
work="$(mktemp -d "${TMPDIR:-/tmp}/nopython.XXXXXX")" || die "cannot create temp directory"
trap 'rm -rf -- "$work"' EXIT
bfile="" first_base=0; : > "$work/badnames"; : > "$work/syms"
if [ "$has_base" -eq 1 ]; then
  git rev-parse --verify "${base}^{commit}" >/dev/null 2>&1 || die "unknown base revision $base"
  if git cat-file -e "$base:$list" 2>/dev/null; then
    [ "$(git cat-file -t "$base:$list" 2>/dev/null)" = blob ] || die "invalid $list at $base"
    git show "$base:$list" > "$work/base.tsv" || die "cannot read $list at $base"
    awk -F'\t' "$read_ok" "$work/base.tsv" || die "invalid $list at $base"; bfile="$work/base.tsv"
  else first_base=1; fi
fi
has_list=0
if [ -e "$list" ] || [ -L "$list" ]; then
  [ ! -L "$list" ] && [ -f "$list" ] && [ -r "$list" ] || die "unreadable $list"
  awk -F'\t' "$read_ok" "$list" || die "invalid $list"; has_list=1
elif [ -n "$bfile" ]; then
  printf 'no-python: missing %s, which exists at %s; restore it (a new list cannot replace it)\n' "$list" "$base" >&2; exit 1
elif [ "$mode" = check ]; then die "missing $list; to begin, run --write to create the first list"
fi
[ "$has_list" -eq 0 ] || [ "$mode" != write ] || [ "$has_base" -eq 0 ] || die "cannot combine --write and --base"
[ "$has_list" -eq 0 ] || [ "$first_base" -eq 0 ] || printf 'no-python: no %s at %s; checking as the first list\n' "$list" "$base" >&2
git -c core.quotepath=false ls-files -sz | awk -v RS='\0' -v badf="$work/badnames" -v syms="$work/syms" -v advice="$advice" '
  { tab = index($0, "\t"); if (tab == 0) next; mode = substr($0, 1, 6); file = substr($0, tab + 1)
    if (mode !~ /^100/ && mode != "120000") next
    if (file ~ /[\t\n"\\:]/) { safe = file; gsub(/[\t\n]/, "?", safe)
      printf "%s:1: no-python: a name this check cannot read; %s\n", safe, advice > badf; next }
    if (mode == "120000") print file > syms; else print file }' > "$work/tracked" || die "git ls-files failed"
pypat='\.(py[a-z23]?|pyzw|px[di]|ipynb|whl)$|(^|/)(requirements[^/]*\.(txt|in)|constraints[^/]*\.txt|pyproject\.toml|setup\.cfg|pipfile[^/]*|(uv|poetry|pdm)\.lock|(tox|pyt''est|mypy)\.ini|\.python-version)$'
cat "$work/tracked" "$work/syms" | grep -iE "$pypat" > "$work/py" || [ $? -eq 1 ] || die "grep failed"
pre=py; rc=0; : > "$work/sheb"
git -c core.quotepath=false grep -IlFz -e "${pre}thon" -e "${pre}py" -e "u""vx" -e "${pre}test" -e "pi""p" -e 'u''v' -- . ':!*.py' ':!*.pyi' ':!*.pyw' ':!*.pyx' ':!*.py2' ':!*.py3' ':!*.pyz' ':!*.pyzw' ':!*.pxd' ':!*.pxi' ':!*.ipynb' ':!*.whl' > "$work/cand" 2>"$work/err" || rc=$?
[ "$rc" -le 1 ] && [ ! -s "$work/err" ] || die "git grep failed: $(cat "$work/err")"
awk -v pyf="$work/py" -v symf="$work/syms" -v sheb="$work/sheb" '
  BEGIN { while ((getline p < pyf) > 0) skip[p] = 1; close(pyf); while ((getline p < symf) > 0) issym[p] = 1; close(symf); RS = "\0" }
  { if ($0 in skip || $0 in issym || $0 ~ /[\t\n"\\:]/) next; RS = "\n"; ret = (getline row < $0); close($0); RS = "\0"; if (ret < 0) exit 2
    sub(/^\357\273\277/, "", row)
    if (ret > 0 && tolower(row) ~ /^#!((.*[[:space:]\/])?((python|pypy)[0-9.]*|uv)([^a-z0-9_-]|$))/) print $0 > sheb
    else if (tolower($0) !~ /\.md$/) print $0 }' "$work/cand" > "$work/scan" || die "cannot read candidate file"
cat "$work/sheb" >> "$work/py"; sort -u "$work/py" -o "$work/py"
awk -v symf="$work/syms" 'BEGIN { while ((getline p < symf) > 0) issym[p] = 1; close(symf) }
  { file = $0; if (file in issym) { print "lines\t" file "\t1\t1"; next }
    lines = 0; while ((ret = (getline row < file)) > 0) lines++; if (ret < 0) exit 2; close(file); print "lines\t" file "\t" lines "\t1" }' "$work/py" > "$work/now.tsv" || die "cannot read Python file"
export NP_PAT='([$][{][a-z0-9_]+:?[-=]["'\'']?([^[:space:]}]*/)?(python|pypy)[0-9.]*[[:space:]]*["'\'']?[}])|(\|[[:space:]]*(python[0-9.]*|pypy[0-9.]*)[[:space:]]*$)|((^|[^a-z0-9_-])((python[0-9.]*|pypy[0-9.]*)([[:space:]]+(-[^>[:space:]]|-[[:space:]]|-$|"|'\''|\$|\\([[:space:]]*$)|[^[:space:]]*/|[^[:space:]]*\.py[a-z23]?([^a-z0-9_]|$))|[[:space:]]*<|["'\''][[:space:]]*,)|([u]vx|[p]ytest|(pip[0-9.]*|pipx|uv)([[:space:]]+--?[a-z0-9][^[:space:]]*)*[[:space:]]+(add|download|export|freeze|install|lock|pip|python|run|sync|tool|venv|wheel))([^a-z0-9_]|$)))'
: > "$work/hits"; : > "$work/err"; rc=0
xargs -r -d '\n' sh -c 'git --literal-pathspecs -c core.quotepath=false grep -nIiE "$NP_PAT" -- "$@"; code=$?; [ "$code" -le 1 ] || exit "$code"' _ < "$work/scan" > "$work/hits" 2>"$work/err" || rc=$?
[ "$rc" -eq 0 ] && [ ! -s "$work/err" ] || die "git grep failed: $(cat "$work/err")"
awk -F: 'BEGIN { pat = ENVIRON["NP_PAT"] }
  { file = $1; lno = $2; row = $0; sub(/^[^:]*:[^:]*:/, "", row)
    if (row ~ /^[[:space:]]*(#|\/\/|\/\*|\*)/) next; low = tolower(row)
    while (match(low, pat) && RLENGTH > 0) { if (!(file in first)) first[file] = lno; calls[file]++; low = substr(low, RSTART + RLENGTH) } }
  END { for (file in calls) print "calls\t" file "\t" calls[file] "\t" first[file] }' "$work/hits" >> "$work/now.tsv" || die "cannot count calls"
sort -t $'\t' -k1,1 -k2,2 "$work/now.tsv" -o "$work/now.tsv"
bad=0; [ ! -s "$work/badnames" ] || { cat "$work/badnames" >&2; bad=1; }
[ "$has_list" -eq 0 ] || awk -F'\t' -v mode="$mode" -v list="$list" -v bfile="$bfile" -v advice="$advice" -v moved="$moved" '
  FILENAME == list { if (/^(#|$)/) next; key = $1 SUBSEP $2; old[key] = $3 + 0; olno[key] = FNR; next }
  bfile != "" && FILENAME == bfile { if (/^(#|$)/) next; bl[$1 SUBSEP $2] = $3 + 0; next }
  { key = $1 SUBSEP $2; cur = $3 + 0; lno = $4; seen[key] = 1; note = ($1 == "lines" ? moved : ""); tag = (mode == "write" ? " (--write refuses)" : "")
    if (!(key in old)) { printf "%s:%s: no-python: new %s entry (%d)%s%s; %s\n", $2, lno, $1, cur, note, tag, advice; bad = 1 }
    else if (cur > old[key]) { printf "%s:%s: no-python: %s grew (%d -> %d)%s; %s\n", $2, ($1 == "lines" ? old[key] + 1 : lno), $1, old[key], cur, tag, advice; bad = 1 } }
  END { if (mode == "write") exit bad + 0
    for (key in old) { split(key, parts, SUBSEP); note = (parts[1] == "lines" ? moved : "")
      if (!(key in seen)) { printf "%s:1: no-python: %s gone (was %d); remove its line from %s\n", parts[2], parts[1], old[key], list; bad = 1 }
      if (bfile != "" && !(key in bl)) { printf "%s:%d: no-python: new entry %s %s (%d) not in base%s; %s\n", list, olno[key], parts[1], parts[2], old[key], note, advice; bad = 1 }
      else if (bfile != "" && old[key] > bl[key]) { printf "%s:%d: no-python: entry %s %s raised (%d -> %d) vs base; %s\n", list, olno[key], parts[1], parts[2], bl[key], old[key], advice; bad = 1 } }
    exit bad + 0 }' "$list" ${bfile:+"$bfile"} "$work/now.tsv" || bad=1
[ "$bad" -eq 0 ] && [ "$mode" = write ] || exit "$bad"
{ printf '# kind\tfile\tcount\n'; cut -f1-3 "$work/now.tsv"; } > "$work/out.tsv" && mv "$work/out.tsv" "$list" || die "cannot write $list"
printf 'no-python: wrote %d entries to %s\n' "$(wc -l < "$work/now.tsv")" "$list"
