#!/usr/bin/env bash
# tools/outside/check.sh [ROOT]: holds tools/outside/programs.tsv to the scripts that download a program. A folder for a machine without a network is
# made from that list alone, so a program that is missing there would be missing on such a machine. A file below tools/ with the word curl or wget on
# a line that is no comment has exactly one such line, names version and url at the start of a line, and has one row with both, with the sum
# of the archive (integrity or archive_sha256) and with program_sha256, where it names one; and every row has its file. Left out: Markdown, tests, and tools/fonts/, whose files are the sources of the
# fonts and no programs. Not seen: a download in another way (Python, git, a rule of Buck2). Needs no network. Exit 1: the rows and the files differ.
set -euo pipefail
export LC_ALL=C
root="${1:-$(cd "$(dirname "$0")/../.." && pwd)}"
cd "$root"
list=tools/outside/programs.tsv
failed=0
bad() { echo "outside: $1" >&2; failed=1; }
row='^[A-Za-z0-9_][A-Za-z0-9._-]*(/[A-Za-z0-9_][A-Za-z0-9._-]*)+'$'\t''[0-9a-f]{64}'$'\t''https://[A-Za-z0-9.-]+/[A-Za-z0-9@._/-]+'$'\t''(sha256:[0-9a-f]{64}|sha512:[A-Za-z0-9+/]{86}==)'$'\t''[A-Za-z0-9_][A-Za-z0-9._-]*(/[A-Za-z0-9_][A-Za-z0-9._-]*)*$'
rows="$(grep -v '^#' "$list" || true)"
while IFS= read -r line; do
  [[ "$line" =~ $row ]] || bad "a row of $list is not PLACE, SHA-256, URL, SUM and MEMBER: ${line:0:120}"
done <<< "$rows"
[ -z "$(cut -f 1 <<< "$rows" | sort | uniq -d)" ] || bad "a place stands twice in $list"
pin() { sed -n -E "s/^$2=\"(.*)\"\$/\1/p" "$1"; }
loads='^[[:space:]]*([^#[:space:]].*)?\b(curl|wget)\b'
found=""
while IFS= read -r script; do
  [ "$(grep -c -E "$loads" "$script")" = 1 ] || bad "$script names curl or wget on more than one line: one script for each program"
  version="$(pin "$script" version)"
  url="$(pin "$script" url | sed -E 's/^\$\{[A-Z_]+:-(.*)\}$/\1/')"
  url="${url//\$version/$version}"
  mine="$(awk -F '\t' -v url="$url" '$3 == url' <<< "$rows")"
  if [ -z "$version" ] || [ -z "$mine" ]; then
    bad "$script downloads a program that has no row in $list (version \"$version\", $url)"
    continue
  fi
  [[ "$(cut -f 1 <<< "$mine")" == *"-$version/"* ]] || bad "the place of $script does not name its version $version"
  packed="$(pin "$script" integrity | sed 's/^/sha512:/')$(pin "$script" archive_sha256 | sed 's/^/sha256:/')"
  [ "$(cut -f 4 <<< "$mine")" = "$packed" ] || bad "$script and $list name different sums of the archive"
  sum="$(pin "$script" program_sha256)"
  [ -z "$sum" ] || [ "$(cut -f 2 <<< "$mine")" = "$sum" ] || bad "$script and $list name different sums of the program"
  found+="$url"$'\n'
done < <(find tools -type f ! -name '*.md' ! -path '*/tests/*' ! -path 'tools/fonts/*' ! -path 'tools/outside/*' -exec grep -l -I -E "$loads" {} + | sort)
while IFS=$'\t' read -r place _ url _; do
  grep -q -x -F -- "$url" <<< "$found" || bad "no script downloads $place"
done <<< "$rows"
exit "$failed"
