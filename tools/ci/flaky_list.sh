#!/usr/bin/env bash
# tools/ci/flaky_list.sh: the lines of the artifacts flaky-* of the last 26 hours (ci.yml, job web) on stdout, each once per artifact. GH_REPO and
# GH_TOKEN as gh reads them; HOURS changes the window. NAMES (paths below scenarios/ without .jsonl) takes the place of the artifacts:
# each of them in Chrome and on WebGL2, by mouse and by touch.
set -euo pipefail
if [ -n "${NAMES:-}" ]; then
  for name in $NAMES; do
    [[ "$name" =~ ^[a-z0-9_]+(/[a-z0-9_]+)+$ && -f "$(dirname "$0")/../../scenarios/$name.jsonl" ]] || { echo "flaky_list: $name is no scenario" >&2; exit 2; }
    printf "$name\t%s\t%s\t-\n" chrome 0 chrome 1 webgl 0 webgl 1
  done
  exit 0
fi
since="$(date -u -d "-${HOURS:-26} hours" +%Y-%m-%dT%H:%M:%SZ)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
: > "$work/list"
for page in $(seq 30); do
  gh api "repos/$GH_REPO/actions/artifacts?per_page=100&page=$page" \
    --jq '.artifacts[] | [.created_at, .id, .name, .expired] | @tsv' > "$work/page"
  [ -s "$work/page" ] || break
  while IFS=$'\t' read -r created id name expired; do
    [[ "$created" > "$since" && "$name" == flaky-* && "$expired" == false ]] || continue
    gh api "repos/$GH_REPO/actions/artifacts/$id/zip" > "$work/one.zip"
    unzip -p "$work/one.zip" flaky.tsv | sort -u >> "$work/list"
  done < "$work/page"
  # newest first: a page that ends before the window ends the search
  [[ "$(tail -n 1 "$work/page" | cut -f1)" > "$since" ]] || break
done
sort "$work/list"
