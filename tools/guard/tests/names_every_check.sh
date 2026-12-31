#!/usr/bin/env bash
# tools/guard/tests/names_every_check.sh [ROOT]: every file of the tree that a check calls or loads has its place.
set -euo pipefail
export LC_ALL=C

here="$(cd "$(dirname "$0")" && pwd)"
root="${1:-$(cd "$here/../../.." && pwd)}"
awk_bin="${NEC_AWK:-awk}"
work="$(mktemp -d "${TMPDIR:-/tmp}/nec.XXXXXX")"
trap 'rm -rf -- "$work"' EXIT

die() {
  printf 'names_every_check: %s\n' "$1" >&2
  exit 1
}

[ -d "$root" ] || die "not a directory: $root"
root="$(cd "$root" && pwd)" || die "cannot enter directory: $root"
tsv="$root/tools/guard/files.tsv"
[ -f "$tsv" ] && [ -r "$tsv" ] || die "cannot read tools/guard/files.tsv"

git -C "$root" ls-files -z --cached --others --exclude-standard > "$work/ls.raw" 2> "$work/git.err" \
  || die "git ls-files failed: $(tr '\n' ' ' < "$work/git.err")"
[ -s "$work/ls.raw" ] || die "empty tree"
tr '\0' '\n' < "$work/ls.raw" > "$work/all.txt" || die "cannot split git ls-files output"

tsv_nonl=0
if [ -s "$tsv" ]; then
  last_hex="$(tail -c 1 -- "$tsv" | od -An -tx1 | tr -d ' \n')" || die "cannot inspect tools/guard/files.tsv"
  [ "$last_hex" = 0a ] || tsv_nonl=1
fi
tr '\0' '\001' < "$tsv" > "$work/files.tsv" || die "cannot read tools/guard/files.tsv"

: > "$work/files.txt"
: > "$work/links.tsv"
: > "$work/need.txt"
while IFS= read -r rel; do
  [ -n "$rel" ] || continue
  full="$root/$rel"
  if [ -L "$full" ]; then
    target="$(readlink -- "$full")" || die "cannot read link: $rel"
    printf '%s\t%s\n' "$rel" "$target" >> "$work/links.tsv"
  fi
  [ -f "$full" ] || continue
  printf '%s\n' "$rel" >> "$work/files.txt"
  case "$rel" in
    .github/*|*.sh|*.mjs|*.js|*.py|*.awk|*.jq|*.bzl|BUCK|*/BUCK)
      printf '%s\n' "$rel" >> "$work/need.txt" ;;
    core/*.c|packages/*.c|catalogs/*.c|records/*.c|render/*.c|text/*.c|icons/*.c|protocol/*.c|platform/*.c|theme/*.c|demo/*.c|site/*.c)
      printf '%s\n' "$rel" >> "$work/need.txt" ;;
    *)
      base="${rel##*/}"
      case "$base" in
        *.*) ;;
        *) printf '%s\n' "$rel" >> "$work/need.txt" ;;
      esac ;;
  esac
done < "$work/all.txt"

: > "$work/pack.txt"
if [ -s "$work/need.txt" ]; then
  # each file as its name behind "./" and its lines behind a blank, so that no line of a file can look like a name;
  # xargs may start several, so each ends its last line itself
  (cd "$root" && sed 's|^|./|' "$work/need.txt" | xargs -r -d '\n' sh -c 'sed -s -n -e 1F -e "s/^/ /p" -- "$@" && echo' sed) 2> "$work/read.err" \
    | tr '\0' '\001' > "$work/pack.txt" \
    || die "cannot read files: $(tr '\n' ' ' < "$work/read.err")"
fi

rc=0
"$awk_bin" -v work="$work" -v tsv_nonl="$tsv_nonl" -f "$here/names_every_check.awk" > "$work/raw_faults" 2> "$work/awk.err" || rc=$?
[ "$rc" -eq 0 ] || die "$(tr '\n' ' ' < "$work/awk.err")"
[ ! -s "$work/awk.err" ] || die "$(tr '\n' ' ' < "$work/awk.err")"

if [ ! -s "$work/raw_faults" ]; then
  echo 'names_every_check: every file that a check calls has its place'
  exit 0
fi

awk -F'\t' '$1 == "A" { print $2 }' "$work/raw_faults"
awk -F'\t' '$1 == "B" { print $2 }' "$work/raw_faults" | sort
count="$(wc -l < "$work/raw_faults" | tr -d ' ')"
printf 'names_every_check: %s faults. A file that judges the changes of others needs its own line in tools/guard/files.tsv: its path, a tab, sealed.\n' "$count"
echo 'An agent does not write that line, does not rename the file for this test and does not change the tables above: it names the line in its result'
echo '(open_questions), and the change waits for a second reader or the owner. brief.md says the same.'
exit 1
