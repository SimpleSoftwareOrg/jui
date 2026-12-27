#!/usr/bin/env bash
# tools/outside/check.sh [ROOT]: holds tools/outside/programs.tsv to the scripts that download a program. A folder for a machine without a network is
# made from that list alone, so a program that is missing there would be missing on such a machine. Every script below tools/ that calls curl or wget
# has one row with its version and address (and its program_sha256, where it names one), and every row has its script. Left out: tests, and
# tools/fonts/, which fetches the sources of the fonts by hand and never in a build. Needs no network. Exit 1: the rows and the scripts differ.
set -euo pipefail
export LC_ALL=C
root="${1:-$(cd "$(dirname "$0")/../.." && pwd)}"
cd "$root"
list=tools/outside/programs.tsv
failed=0
bad() { echo "outside: $1" >&2; failed=1; }
row='^[A-Za-z0-9_][A-Za-z0-9._-]*(/[A-Za-z0-9_][A-Za-z0-9._-]*)+'$'\t''[0-9a-f]{64}'$'\t''https://[A-Za-z0-9.-]+/[A-Za-z0-9@._/-]+'$'\t''[A-Za-z0-9_][A-Za-z0-9._-]*(/[A-Za-z0-9_][A-Za-z0-9._-]*)*$'
rows="$(grep -v '^#' "$list" || true)"
while IFS= read -r line; do
  [[ "$line" =~ $row ]] || bad "a row of $list is not PLACE, SHA-256, URL and MEMBER: ${line:0:120}"
done <<< "$rows"
[ -z "$(cut -f 1 <<< "$rows" | sort | uniq -d)" ] || bad "a place stands twice in $list"
pin() { sed -n -E "s/^$2=\"(.*)\"\$/\1/p" "$1"; }
found=""
while IFS= read -r script; do
  version="$(pin "$script" version)"
  url="$(pin "$script" url | sed -E 's/^\$\{[A-Z_]+:-(.*)\}$/\1/')"
  url="${url//\$version/$version}"
  mine="$(awk -F '\t' -v url="$url" '$3 == url' <<< "$rows")"
  if [ -z "$version" ] || [ -z "$mine" ]; then
    bad "$script downloads a program that has no row in $list (version \"$version\", $url)"
    continue
  fi
  [[ "$(cut -f 1 <<< "$mine")" == *"-$version/"* ]] || bad "the place of $script does not name its version $version"
  sum="$(pin "$script" program_sha256)"
  [ -z "$sum" ] || [ "$(cut -f 2 <<< "$mine")" = "$sum" ] || bad "$script and $list name different sums"
  found+="$url"$'\n'
done < <(find tools -name '*.sh' ! -path '*/tests/*' ! -path 'tools/fonts/*' ! -path 'tools/outside/*' -exec grep -l -E '^[^#]*\b(curl|wget) ' {} + | sort)
while IFS=$'\t' read -r place _ url _; do
  grep -q -x -F -- "$url" <<< "$found" || bad "no script downloads $place"
done <<< "$rows"
exit "$failed"
